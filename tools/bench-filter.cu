// SPDX-License-Identifier: GPL-3.0-only
// CUDA generates the reference with no sharing between adjacent pixels.
// Measure only the C candidates on the CPU. No GPU code ships in the APK.
#ifdef FILTER_C
#include "../native/glass/software_glass.c"
float diffusion_step(int d, int scale) {
    return glass_material(2, d, 100, scale).spread;
}
void cpu_filter(uint32_t *in, uint32_t *out, int w, int h, float spread, int strip) {
    struct image src = {.w = (w + 1) / 2, .h = (h + 1) / 2, .pixels = in};
    unsigned char tiles[64 * 64];
    struct image dst = {w, h, (w + TW - 1) / TW, (h + TH - 1) / TH, out, tiles};
    if (strip == TH) {
        if ((size_t)dst.cols * dst.rows > sizeof tiles) abort();
        memset(tiles, NEEDED, dst.cols * dst.rows);
        struct blur_pass pass = {&src, &dst, spread, true};
        filter_tiles(&pass, 0, dst.rows);
    } else {
        if (strip < 1 || strip > TH) abort();
        for (int y = 0; y < h; y += strip)
            for (int x = 0; x < w; x += TW)
                reconstruct(&src, &dst, spread, x, gnu_min(x + TW, w), y, gnu_min(y + strip, h));
    }
}
void cpu_reduce(uint32_t *in, uint32_t *out, int w, int h, bool optimized) {
    struct image src = {.w = w, .h = h, .pixels = in};
    int xdim = (w + 1) / 2, ydim = (h + 1) / 2;
    unsigned char tiles[64 * 64];
    struct image dst = {xdim, ydim, (xdim + TW - 1) / TW, (ydim + TH - 1) / TH, out, tiles};
    if ((size_t)dst.cols * dst.rows > sizeof tiles) abort();
    memset(tiles, NEEDED, dst.cols * dst.rows);
    struct blur_pass pass = {&src, &dst, .5f, false};
    filter_range(&pass, 0, dst.rows, optimized);
}
#else
#include <cuda_runtime.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <vector>
extern "C" void cpu_filter(uint32_t *, uint32_t *, int, int, float, int);
extern "C" void cpu_reduce(uint32_t *, uint32_t *, int, int, bool);
extern "C" float diffusion_step(int, int);

static void check(cudaError_t e) {
    if (e != cudaSuccess) {
        std::fprintf(stderr, "CUDA error: %s\n", cudaGetErrorString(e));
        std::exit(1);
    }
}

struct Axis { int a, b; float t; };
__device__ static Axis axis(int pos, int n, int size, int tap, float spread) {
    float uv = (pos + .5f) / n + tap * ((1.f / size) * spread);
    float p = fminf(size - 1.f, fmaxf(0, uv * size - .5f));
    return {int(p), min(int(p) + 1, size - 1), rintf((p - int(p)) * 256.f) / 256.f};
}
__device__ static float channel(uint32_t p, int shift) {
    return ((p >> shift) & 255u) * (1.f / 255.f);
}
__device__ static float interp(float a, float b, float f) { return a + (b - a) * f; }

__global__ void oracle(const uint32_t *data, uint32_t *out, int w, int h, float spread,
                       int sw, int sh, bool reduce) {
    int x = blockIdx.x * blockDim.x + threadIdx.x, y = blockIdx.y * blockDim.y + threadIdx.y;
    if (x >= w || y >= h) return;
    const int dx[] = {0, 1,-1, 1,-1, 1,-1, 0, 0, 2,-2, 0, 0};
    const int dy[] = {0, 1,-1,-1, 1, 0, 0, 1,-1, 0, 0, 2,-2};
    uint32_t pixel = 0;
    for (int s = 0; s < 32; s += 8) {
        float c[13];
        for (int k = reduce ? 1 : 0; k < (reduce ? 5 : 13); k++) {
            Axis u = axis(x, w, sw, dx[k], spread), v = axis(y, h, sh, dy[k], spread);
            const uint32_t *a = data + v.a * sw, *b = data + v.b * sw;
            c[k] = interp(interp(channel(a[u.a], s), channel(a[u.b], s), u.t),
                          interp(channel(b[u.a], s), channel(b[u.b], s), u.t), v.t);
        }
        float diag = (c[1] + c[2]) + (c[3] + c[4]);
        float sum = diag * .25f;
        if (!reduce) {
            sum = c[0] * .10546875f + diag * .07708740234375f;
            sum += ((c[5] + c[6]) + (c[7] + c[8])) * .0902099609375f;
            sum += ((c[9] + c[10]) + (c[11] + c[12])) * .05633544921875f;
        }
        pixel |= uint32_t(sum * 255.f + .5f) << s;
    }
    out[y * w + x] = pixel;
}

int main() {
    constexpr int maxPixels = 512 * 384;
    uint32_t *src, *dst;
    check(cudaMalloc(&src, maxPixels * sizeof *src));
    check(cudaMalloc(&dst, maxPixels * sizeof *dst));
    std::vector<uint32_t> field(maxPixels), cpu(maxPixels), gpu(maxPixels);
    uint32_t seed = 917;
    for (auto &p : field) {
        seed = seed * 1664525u + 1013904223u;
        p = seed ^ (seed >> 15);
    }
    check(cudaMemcpy(src, field.data(), field.size() * 4, cudaMemcpyHostToDevice));
    unsigned cases = 0, pixels = 0;
    auto compare = [&](int w, int h, float spread) {
        oracle<<<dim3((w + 15) / 16, (h + 15) / 16), dim3(16, 16)>>>(src, dst, w, h, spread,
            (w + 1) / 2, (h + 1) / 2, false);
        check(cudaGetLastError());
        check(cudaMemcpy(gpu.data(), dst, w * h * 4, cudaMemcpyDeviceToHost));
        for (int rows : {4, 8, 16}) {
            cpu_filter(field.data(), cpu.data(), w, h, spread, rows);
            for (int i = 0; i < w * h; i++)
                if (cpu[i] != gpu[i]) {
                    std::fprintf(stderr, "%dx%d spread %.8g strip %d at %d,%d: CPU %08x CUDA %08x\n",
                                 w, h, spread, rows, i % w, i / w, cpu[i], gpu[i]);
                    std::exit(1);
                }
        }
        cases++;
        pixels += w * h;
    };
    // Spread depends only on diffusion and scale, shared by all six styles.
    for (int scale = 1; scale <= 8; scale++)
        for (int d = 0; d <= 100; d++) {
            float spread = diffusion_step(d, scale);
            compare(63 + d % 5, 31 + scale % 3, spread);
            compare(129, 51, spread);
        }
    for (int h : {1, 2, 3, 15, 16, 17, 33, 217, 384})
        for (int w : {1, 3, 64, 65, 243, 512})
            for (float spread : {.75f, 1.25f, 2.f})
                compare(w, h, spread);
    // Exercise both fractional and texel-aligned reductions. Include
    // incomplete tiles, replicated borders and every parity combination.
    for (int sw : {1, 2, 3, 30, 63, 64, 127, 128, 129, 243, 511, 512, 720, 1080})
        for (int sh : {1, 2, 3, 31, 32, 33, 127, 128, 217, 384}) {
            if (sw * sh > maxPixels) continue;
            int w = (sw + 1) / 2, h = (sh + 1) / 2;
            oracle<<<dim3((w + 15) / 16, (h + 15) / 16), dim3(16, 16)>>>(src, dst, w, h, .5f, sw, sh, true);
            check(cudaGetLastError());
            check(cudaMemcpy(gpu.data(), dst, w * h * 4, cudaMemcpyDeviceToHost));
            for (bool fast : {false, true}) {
                cpu_reduce(field.data(), cpu.data(), sw, sh, fast);
                for (int i = 0; i < w * h; i++)
                    if (cpu[i] != gpu[i]) {
                        std::fprintf(stderr, "reduce %dx%d, fast=%d at %d,%d: CPU %08x CUDA %08x\n",
                            sw, sh, fast, i % w, i / w, cpu[i], gpu[i]);
                        std::exit(1);
                    }
            }
            cases++;
            pixels += w * h;
        }
    check(cudaFree(src));
    check(cudaFree(dst));
    std::printf("Every CPU candidate matches CUDA: %u cases, %u reference pixels\n", cases, pixels);
    for (int w : {243, 512}) {
        int h = w == 243 ? 217 : 384;
        constexpr int runs = 15;
        double down[2][runs];
        for (int run = 0; run < runs; ++run)
            for (int k = 0; k < 2; ++k) {
                int i = (run + k) % 2;
                auto start = std::chrono::steady_clock::now();
                cpu_reduce(field.data(), cpu.data(), w, h, i);
                down[i][run] = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - start).count();
            }
        for (auto &samples : down) std::sort(samples, samples + runs);
        std::printf("%dx%d reduce: %.3f ms reference, %.3f ms optimized CPU wall median\n",
                    w, h, down[0][runs / 2], down[1][runs / 2]);
        int rows[] = {4, 8, 16};
        double ms[3][runs];
        for (int run = 0; run < runs; run++)
            for (int k = 0; k < 3; k++) {
                int i = (k + run) % 3;
                auto start = std::chrono::steady_clock::now();
                cpu_filter(field.data(), cpu.data(), w, h, diffusion_step(58, 2), rows[i]);
                ms[i][run] = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - start).count();
            }
        for (int i = 0; i < 3; i++) {
            std::sort(ms[i], ms[i] + runs);
            std::printf("%dx%d, strip %2d: %.3f ms CPU wall median\n", w, h, rows[i], ms[i][runs / 2]);
        }
    }
}
#endif
