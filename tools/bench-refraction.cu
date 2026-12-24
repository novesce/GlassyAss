// SPDX-License-Identifier: GPL-3.0-only
// Run tools/bench-refraction.sh. Only synthetic images are used.
#ifdef REFRACTION_C
// Keep the full-row baseline independent of the production half-row traversal.
#include "../native/launcher_glass.c"

static bool buffered(const struct grid *g, const uint32_t *src, uint32_t *dst, struct rect r, float radius,
                     float depth) {
    int w = g->width, h = g->height, x = lroundf(r.x), y = lroundf(r.y);
    int cols = lroundf(r.x + r.w) - x, rows = lroundf(r.y + r.h) - y;
    if (x < 0 || y < 0 || cols < 1 || rows < 1 || x > w - cols || y > h - rows)
        return false;
    int side = cols < rows ? cols : rows;
    uint32_t *buf = malloc((size_t)rows * cols * sizeof *buf);
    if (!buf)
        return false;
    struct field f = {src,
                      buf,
                      w,
                      cols,
                      x,
                      y,
                      cols,
                      rows,
                      fminf(radius, side * .5f),
                      fmaxf(.001f, side * depth),
                      side * (depth <= .1f ? .1f : .5f)};
    for (int j = 0; j < rows; ++j)
        for (int i = 0; i < cols; ++i) {
            float dx, dy;
            buf[j * cols + i] = offset(&f, i + .5f - cols * .5f, j + .5f - rows * .5f, &dx, &dy)
                                     ? sample(&f, i - dx, j - dy)
                                     : src[(y + j) * w + x + i];
        }
    for (int j = 0; j < rows; ++j)
        memcpy(dst + (y + j) * w + x, buf + j * cols, (size_t)cols * sizeof *dst);
    free(buf);
    return true;
}

bool before_glass(const struct grid *g, const uint32_t *src, uint32_t *dst, float r, float d, float blur) {
    (void)blur; // Called only with valid frame dimensions and zero blur radius.
    memcpy(dst, src, (size_t)g->width * (size_t)g->height * sizeof *dst);
    if (r >= 0)
        return buffered(g, src, dst, g->dock, r, d);
    return buffered(g, src, dst, g->dock, .35f * fminf(g->dock.w, g->dock.h), .2f) &&
           buffered(g, src, dst, g->search, .5f * g->search.h, .2f);
}
#else
#include <cuda_runtime.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>
extern "C" {
#include "../native/launcher_glass.h"
#include "../native/glass/mobile.h"
bool before_glass(const grid *, const uint32_t *, uint32_t *, float, float, float);
}

static void check(cudaError_t e) {
    if (e != cudaSuccess) {
        std::fprintf(stderr, "CUDA error: %s\n", cudaGetErrorString(e));
        std::exit(1);
    }
}

struct Lens {
    int x, y, w, h;
    float radius, depth;
};

// Independent, per-channel fixed-point interpolation with two rounding stages.
__device__ static uint32_t lerp8(uint32_t a, uint32_t b, unsigned weight) {
    uint32_t color = 0;
    for (int s = 0; s < 32; s += 8) {
        unsigned value = ((a >> s) & 255) * (256 - weight) + ((b >> s) & 255) * weight;
        color |= ((value + 128) >> 8) << s;
    }
    return color;
}

// One thread per pixel, without any symmetry or interior-span optimization.
// Each launch replaces its entire rectangle from the immutable input.
__global__ void reference(const uint32_t *src, uint32_t *dst, int stride, Lens p) {
    int i = blockIdx.x * blockDim.x + threadIdx.x, j = blockIdx.y * blockDim.y + threadIdx.y;
    if (i >= p.w || j >= p.h)
        return;
    int origin = p.y * stride + p.x;
    int dest = origin + j * stride + i;
    float x = i + .5f - p.w * .5f, y = j + .5f - p.h * .5f;
    float edgeX = p.w * .5f - fabsf(x), edgeY = p.h * .5f - fabsf(y);
    float side = min(p.w, p.h), radius = fminf(p.radius, side * .5f);
    float cx = fmaxf(radius - edgeX, 0.f), cy = fmaxf(radius - edgeY, 0.f);
    float inside = (cx > 0 && cy > 0) ? radius - sqrtf(cx * cx + cy * cy) : fminf(edgeX, edgeY);
    float band = fmaxf(.001f, p.depth * side);
    if (inside >= band) {
        dst[dest] = src[dest];
        return;
    }
    float t = fmaxf(inside, 0.f) / band;
    float length = side * (p.depth <= .1f ? .1f : .5f) * (1.f - sqrtf(t * (2.f - t)));
    float bend = fminf(radius * 1.5f, side * .5f);
    float nx = fmaxf(0.f, bend - edgeX), ny = fmaxf(0.f, bend - edgeY);
    float norm = sqrtf(nx * nx + ny * ny);
    if (norm <= .001f) {
        nx = edgeX <= edgeY ? 1.f : 0.f;
        ny = 1.f - nx;
    } else {
        nx /= norm;
        ny /= norm;
    }
    float radial = 1.f / fmaxf(.001f, sqrtf(x * x + y * y));
    nx = copysignf(nx, x) + x * radial;
    ny = copysignf(ny, y) + y * radial;
    float factor = length / fmaxf(.001f, sqrtf(nx * nx + ny * ny));
    float u = fminf(float(p.w - 1), fmaxf(0.f, i - nx * factor));
    float v = fminf(float(p.h - 1), fmaxf(0.f, j - ny * factor));
    int l = int(u), top = int(v), r = min(p.w - 1, l + 1), b = min(p.h - 1, top + 1);
    unsigned fx = unsigned((u - l) * 256.f + .5f), fy = unsigned((v - top) * 256.f + .5f);
    const uint32_t *a = src + origin + top * stride, *z = src + origin + b * stride;
    dst[dest] = lerp8(lerp8(a[l], a[r], fx), lerp8(z[l], z[r], fx), fy);
}

struct Test {
    int w, h;
    rect dock, search;
    float radius, depth;
    grid layout() const {
        grid g{};
        g.width = w;
        g.height = h;
        g.dock = dock;
        g.search = search;
        return g;
    }
};

static std::vector<uint32_t> pixels(int n) {
    unsigned seed = 0x1465ba;
    std::vector<uint32_t> image(n);
    for (auto &c : image) {
        seed = seed * 1664525u + 1013904223u;
        c = seed ^ (seed >> 9);
    }
    return image;
}

static uint32_t *gpuSrc, *gpuDst;
static size_t frames, total;
static void verify(const Test &test) {
    grid g = test.layout();
    int w = test.w, h = test.h, n = w * h;
    auto src = pixels(n), unchanged = src;
    std::vector<uint32_t> gpu(n), old(n), out(n);
    size_t bytes = n * sizeof(uint32_t);
    check(cudaMemcpy(gpuSrc, src.data(), bytes, cudaMemcpyHostToDevice));
    check(cudaMemcpy(gpuDst, gpuSrc, bytes, cudaMemcpyDeviceToDevice));
    auto render = [&](rect b, float radius, float depth) {
        int x = int(roundf(b.x)), y = int(roundf(b.y));
        Lens p{x, y, int(roundf(b.x + b.w)) - x, int(roundf(b.y + b.h)) - y, radius, depth};
        if (x < 0 || y < 0 || p.w <= 0 || p.h <= 0 || x + p.w > w || y + p.h > h)
            return false;
        reference<<<dim3((p.w + 15) / 16, (p.h + 15) / 16), dim3(16, 16)>>>(gpuSrc, gpuDst, w, p);
        check(cudaGetLastError());
        return true;
    };
    bool ok = test.radius >= 0 ? render(g.dock, test.radius, test.depth)
                               : render(g.dock, .35f * std::min(g.dock.w, g.dock.h), .2f) &&
                                     render(g.search, g.search.h * .5f, .2f);
    check(cudaMemcpy(gpu.data(), gpuDst, bytes, cudaMemcpyDeviceToHost));
    bool oldOK = before_glass(&g, src.data(), old.data(), test.radius, test.depth, 0);
    // Positive values which round to zero must use the same path.
    bool newOK =
        launcher_glass(&g, src.data(), out.data(), test.radius, test.depth, frames % 2 ? .8f : 0.f);
    if (ok != newOK || oldOK != ok || src != unchanged) {
        std::fprintf(stderr, "Invalid status or source modification, case %zu\n", frames);
        std::exit(1);
    }
    for (int k = 0; k < n; ++k)
        if (out[k] != old[k] || out[k] != gpu[k]) {
            std::fprintf(stderr, "Case %zu %dx%d pixel (%d,%d): CPU %08x, buffered %08x, GPU %08x\n",
                         frames, w, h, k % w, k / w, out[k], old[k], gpu[k]);
            std::exit(1);
        }
    total += n;
    ++frames;
}

using Renderer = decltype(&launcher_glass);
static volatile uint32_t sink;
static void benchmark(const Test &test) {
    grid g = test.layout();
    int n = test.w * test.h;
    auto src = pixels(n), dst = src;
    Renderer draw[] = {before_glass, launcher_glass};
    int reps = std::max(2, 500000 / n);
    double times[2][10];
    for (auto f : draw)
        f(&g, src.data(), dst.data(), test.radius, test.depth, 0);
    for (int trial = 0; trial < 10; ++trial) {
        for (int which : {trial % 2, 1 - trial % 2}) {
            auto start = std::chrono::steady_clock::now();
            for (int i = 0; i < reps; ++i)
                if (!draw[which](&g, src.data(), dst.data(), test.radius, test.depth, 0))
                    std::exit(1);
            auto elapsed = std::chrono::steady_clock::now() - start;
            sink = dst[n / 2];
            times[which][trial] = std::chrono::duration<double, std::micro>(elapsed).count() / reps;
        }
    }
    double med[2];
    for (int i = 0; i < 2; ++i) {
        std::sort(times[i], times[i] + 10);
        med[i] = (times[i][4] + times[i][5]) * .5;
    }
    std::printf("%4dx%-4d  %9.2f  %9.2f  %5.1f%%  %.2fx\n", test.w, test.h, med[0], med[1],
                100 * (1 - med[1] / med[0]), med[0] / med[1]);
}

int main() {
    cudaDeviceProp gpu;
    check(cudaGetDeviceProperties(&gpu, 0));
    std::printf("CUDA refraction check on %s\n", gpu.name);
    check(cudaMalloc(&gpuSrc, 4000000 * sizeof(uint32_t)));
    check(cudaMalloc(&gpuDst, 4000000 * sizeof(uint32_t)));
    Test fixtures[] = {{165, 165, {0, 0, 165, 165}, {}, 41.25f, .2f},
                       {432, 432, {0, 0, 432, 432}, {}, 78, .2f},
                       {1032, 164, {16, 16, 1000, 132}, {}, 66, .3f},
                       {1080, 2340, {38, 2024, 1004, 251}, {441, 1922, 198, 82}, -1, 0},
                       {960, 640, {8, 8, 944, 624}, {}, 120, .1f}};
    for (const auto &test : fixtures)
        verify(test);
    // Sweep each percent of the corner and depth ranges on an asymmetric
    // panel with an odd center row and a one-pixel guard on every side.
    for (int radius = 0; radius <= 100; ++radius)
        for (int depth = 0; depth <= 100; ++depth)
            verify({63, 47, {1, 1, 61, 45}, {}, radius * (22.5f / 100), depth / 100.f});
    for (int w : {1, 2, 3, 7, 16, 17, 63, 64, 101, 166, 233, 8192}) {
        int h = w > 500 ? 3 : w / 2 + 1;
        for (float d : {0.f, .1f, .10001f, .2f, .3f, .5f, .75f}) {
            for (float r : {0.f, .5f, w * .25f, 10000.f}) {
                verify({w, h, {0, 0, float(w), float(h)}, {}, r, d});
                verify({h, w, {0, 0, float(h), float(w)}, {}, r, d});
            }
        }
    }
    // Fractional boundaries, nested and partial overlaps, touching edges,
    // and rejected rectangles. Check the complete output even on failure.
    for (rect search : {rect{5, 6, 90, 80}, rect{10, 7, 23, 32}, rect{50, 60, 77, 35}, rect{95, 6, 28, 80},
                        rect{0, 0, 60, 60}, rect{127, 94, 1, 1}, rect{128, 94, 1, 1}, rect{-1, 3, 4, 4}}) {
        verify({128, 95, {4.6f, 5.8f, 90.2f, 80.1f}, search, -1, 0});
    }
    verify({6, 7, {3, 3, 0, 1}, {}, 1, .2f});
    verify({6, 7, {0, 0, 7, 7}, {}, 1, .2f});
    verify({9, 9, {2.5f, 1.5f, 6.49f, 6.49f}, {}, 3, .2f});
    grid bad = fixtures[0].layout();
    uint32_t pixel = 0, bad_dummy = 0;
    if (launcher_glass(&bad, &pixel, &pixel, 1, .2f, 0))
        return 1;
    bad.width = 8192;
    bad.height = 8192;
    if (launcher_glass(&bad, &pixel, &bad_dummy, 1, .2f, 0))
        return 1;
    start_tiles();
    verify({541, 391, {1, 1, 533, 385}, {14, 90, 400, 289}, -1, 0});
    verify(fixtures[3]);
    stop_tiles();
    check(cudaFree(gpuSrc));
    check(cudaFree(gpuDst));
    std::printf("Bit-exact CPU / buffered / CUDA: %zu frames, %zu pixels\n", frames, total);
    std::puts("CPU median us/frame, 10 alternating trials, one thread, full-frame copy included\n"
              "frame         buffered     direct    saved   ratio");
    for (const auto &test : fixtures)
        benchmark(test);
}
#endif
