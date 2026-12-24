// SPDX-License-Identifier: GPL-3.0-only
// Run tools/bench-icons.sh on a CUDA desktop. No Android or artwork inputs.
#ifdef ICON_BENCH_C
// Keep static helpers local to this object. The benchmark calls icon_fit
// from the independently compiled native/icon.c, never the copy here.
#define icon_fit(...) bench_local_fit(__VA_ARGS__)
#include "../native/icon.c"
#undef icon_fit
typedef struct icon_fit Box;

Box bench_bounds(const uint8_t *p, int stride, int width, int height) {
    return alpha_bounds(p, stride, width, height);
}

Box bench_shape(const uint8_t *p, int stride, Box box, int x, int y, int w, int h) {
    return fit_shape(p, stride, box, x, y, w, h);
}

static int old_span(const uint8_t *p, int stride, int size, bool vertical, int *origin) {
    for (int i = 2; i <= 3; ++i) {
        int cross = size / i, lo = size, hi = -1;
        for (int j = 0; j < size; ++j) {
            if (alpha(p, stride, vertical ? cross : j, vertical ? j : cross) < 120)
                continue;
            if (lo == size)
                lo = j;
            hi = j;
        }
        if (lo < hi) {
            *origin = lo;
            return hi - lo + 1;
        }
    }
    return 0;
}

// Pre-optimization per-pixel extrema and center-line scans. The floating
// point corner test is unchanged and shared by both implementations.
Box before_fit(const uint8_t *p, int stride, int size) {
    if (!p || size <= 0 || size > 4096 || stride < 4 * size)
        return (Box){0};
    int x0 = size, x1 = -1, y0 = size, y1 = -1;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            if (!alpha(p, stride, x, y))
                continue;
            if (x < x0)
                x0 = x;
            if (x > x1)
                x1 = x;
            if (y < y0)
                y0 = y;
            y1 = y;
        }
    }
    if (x1 < x0)
        return (Box){0};
    Box box = {x0, y0, x1 + 1, y1 + 1, false};
    int left = 0, top = 0;
    int w = old_span(p, stride, size, false, &left), h = old_span(p, stride, size, true, &top);
    return fit_shape(p, stride, box, left, top, w, h);
}
#else
#include <cuda_runtime.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>
extern "C" {
#include "../native/home.h"
using Box = struct icon_fit;
Box before_fit(const uint8_t *, int, int);
Box bench_bounds(const uint8_t *, int, int, int);
Box bench_shape(const uint8_t *, int, Box, int, int, int, int);
}

static void check(cudaError_t status) {
    if (status != cudaSuccess) {
        std::fprintf(stderr, "CUDA error: %s\n", cudaGetErrorString(status));
        std::exit(1);
    }
}

// Independent brute-force reduction. Every nonzero alpha contributes,
// including faint disconnected pixels. Only the four cuts use alpha >= 120.
struct Stats {
    int left, top, right, bottom, lo[4], hi[4];
};
__global__ void scan(const uint8_t *src, int pitch, int w, int h, Stats *out) {
    int l = w, r = 0, t = h, b = 0;
    for (int i = blockDim.x * blockIdx.x + threadIdx.x; i < w * h; i += blockDim.x * gridDim.x) {
        int y = i / w, x = i % w;
        unsigned a = src[y * pitch + x * 4 + 3];
        if (!a)
            continue;
        l = min(l, x);
        r = max(r, x + 1);
        t = min(t, y);
        b = max(b, y + 1);
        if (a >= 120 && w == h) {
            for (int j = 0; j < 4; ++j) {
                if ((j < 2 ? y : x) == w / (2 + j % 2)) {
                    int pos = j < 2 ? x : y;
                    atomicMin(&out->lo[j], pos);
                    atomicMax(&out->hi[j], pos);
                }
            }
        }
    }
    if (r) {
        atomicMin(&out->left, l);
        atomicMax(&out->right, r);
        atomicMin(&out->top, t);
        atomicMax(&out->bottom, b);
    }
}

struct Mask {
    int w, h, stride, offset;
    std::vector<uint8_t> bytes;
    const uint8_t *data() const { return bytes.data() + offset; }
};

// Deliberately nonzero RGB and padding. The last row has no spare bytes.
static Mask mask(int w, int h, int kind, int seed, bool transpose = false, bool tight = false) {
    int pad = tight ? 0 : (seed * 7) % 32, off = tight ? 0 : seed % 16;
    int width = transpose ? h : w, height = transpose ? w : h, pitch = width * 4 + pad;
    Mask m{width, height, pitch, off, std::vector<uint8_t>(off + pitch * height - pad, 0xed)};
    unsigned state = 271828u + seed;
    const uint8_t thresholds[] = {0, 1, 59, 60, 119, 120, 254, 255};
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            state = state * 1664525u + 1013904223u;
            int dx = std::abs(2 * x + 1 - w), dy = std::abs(2 * y + 1 - h);
            int a = 0;
            switch (kind) {
            case 0:
                break;
            case 1:
                a = 255;
                break;
            case 2:
                a = dx < w * 4 / 5 && dy < h * 4 / 5 ? 255 : 0;
                break;
            case 3:
                a = dx * dx + dy * dy < w * w * 3 / 4 ? 255 : 0;
                break;
            case 4:
                a = x == w - 1 && y == h - 1 ? 1 : 0;
                break;
            case 5:
                a = (x == 0 && y == h - 1) || (x == w - 1 && y == 0) ? 59 : 0;
                break;
            case 6:
                a = dx < w / 7 && dy < h * 3 / 4 ? 255 : 0;
                break;
            case 7:
                a = x == w / 3 || y == h / 3 ? 120 : 0;
                break;
            case 8:
                a = thresholds[state >> 29];
                break;
            case 9:
                a = state % 601 == 0 ? 1 : 0;
                break;
            case 10:
                a = dx < w * 3 / 4 && dy < h * 3 / 4 ? thresholds[state >> 29] : 0;
                break;
            case 11:
                a = dx < w / 7 || (dy < h / 7 && dx < w * 3 / 4) ? 255 : 0;
                break;
            case 12:
                a = x == w / 2 && y == h / 2 ? 255 : 0;
                break;
            case 13:
                a = state % 37 == 0 ? 119 : 0;
                break;
            case 14:
                a = dx < w * 7 / 8 && dy < h * 7 / 8 && dx + dy < w * 5 / 4 ? 255 : 0;
                break;
            default:
                a = y == h / 3 && x >= w / 5 && x <= w * 3 / 5 ? 60 : 0;
            }
            int index = transpose ? x * pitch + 4 * y : y * pitch + 4 * x;
            m.bytes[off + index + 3] = (uint8_t)a;
        }
    }
    return m;
}

static void compare(const Mask &m, int kind, const char *label, Box got, Box expected) {
    if (got.left == expected.left && got.top == expected.top && got.right == expected.right &&
        got.bottom == expected.bottom && got.fill == expected.fill)
        return;
    std::fprintf(stderr,
                 "%s mismatch %dx%d stride %d offset %d pattern %d: "
                 "(%d,%d,%d,%d,%d) vs (%d,%d,%d,%d,%d)\n",
                 label, m.w, m.h, m.stride, m.offset, kind, got.left, got.top, got.right, got.bottom,
                 got.fill, expected.left, expected.top, expected.right, expected.bottom, expected.fill);
    std::exit(1);
}

static void validate(const Mask &m, int kind, uint8_t *device, Stats *out) {
    int w = m.w, h = m.h;
    Stats s{w, h, 0, 0, {w, w, h, h}, {-1, -1, -1, -1}};
    check(cudaMemcpy(device, m.bytes.data(), m.bytes.size(), cudaMemcpyHostToDevice));
    check(cudaMemcpy(out, &s, sizeof(s), cudaMemcpyHostToDevice));
    scan<<<std::min(128, (w * h + 255) / 256), 256>>>(device + m.offset, m.stride, w, h, out);
    check(cudaGetLastError());
    check(cudaMemcpy(&s, out, sizeof(s), cudaMemcpyDeviceToHost));
    Box raw = s.right ? Box{s.left, s.top, s.right, s.bottom, false} : Box{};
    compare(m, kind, "CUDA raw", bench_bounds(m.data(), m.stride, w, h), raw);
    if (w != h)
        return; // The Android entry point takes square icons only.
    Box actual = icon_fit(m.data(), m.stride, w);
    compare(m, kind, "scalar fit", actual, before_fit(m.data(), m.stride, w));
    int x = s.hi[0] > s.lo[0] ? 0 : 1, y = s.hi[2] > s.lo[2] ? 2 : 3;
    int sw = s.hi[x] > s.lo[x] ? s.hi[x] - s.lo[x] + 1 : 0;
    int sh = s.hi[y] > s.lo[y] ? s.hi[y] - s.lo[y] + 1 : 0;
    compare(m, kind, "CUDA cuts + C shape", actual,
            bench_shape(m.data(), m.stride, raw, s.lo[x], s.lo[y], sw, sh));
}

// Matched batches, warmed up and ordered AB/BA. The C calls are in separate
// objects with no LTO. No data creation, GPU work or copies in timed regions.
static volatile unsigned sink;
using Fit = Box (*)(const uint8_t *, int, int);
static double measure(const std::vector<Mask> &batch, Fit fit, int repeat) {
    unsigned sum = 0;
    auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < repeat; i++)
        for (const auto &m : batch) {
            Box b = fit(m.data(), m.stride, m.w);
            sum += b.left + b.top + b.right + b.bottom + b.fill;
        }
    auto elapsed = std::chrono::steady_clock::now() - start;
    sink = sum;
    return std::chrono::duration<double, std::nano>(elapsed).count() / (repeat * batch.size());
}

static void benchmark(int size) {
    std::vector<Mask> batch;
    int seed = 0;
    for (int shape : {1, 2, 3, 6, 11, 14, 0, 9, 1, 2, 3, 14}) {
        batch.push_back(mask(size, size, shape, seed++, false, true));
        auto &m = batch.back();
        compare(m, shape, "timing input", icon_fit(m.data(), m.stride, size),
                before_fit(m.data(), m.stride, size));
    }
    int repeats = std::max(4, 6000000 / (size * size * (int)batch.size()));
    double times[2][10];
    Fit fn[] = {before_fit, icon_fit};
    for (auto f : fn)
        measure(batch, f, 2);
    for (int i = 0; i < 10; i++)
        for (int j : {i % 2, 1 - i % 2})
            times[j][i] = measure(batch, fn[j], repeats);
    double ns[2];
    for (int j = 0; j < 2; ++j) {
        std::sort(times[j], times[j] + 10);
        ns[j] = (times[j][4] + times[j][5]) / 2;
    }
    std::printf("%4d   %11.1f   %11.1f   %6.2fx\n", size, ns[0], ns[1], ns[0] / ns[1]);
}

int main() {
    cudaDeviceProp gpu;
    check(cudaGetDeviceProperties(&gpu, 0));
    std::printf("CUDA validator: %s (SM %d.%d)\n", gpu.name, gpu.major, gpu.minor);
    uint8_t *device;
    Stats *out;
    check(cudaMalloc(&device, (4096 * 4 + 32) * 4096));
    check(cudaMalloc(&out, sizeof(Stats)));
    int squares = 0, rectangles = 0;
    for (int n : {1,  2,  3,   4,   7,   8,   15,  16,  17,  31,  32,  33,  47,  48,  49,  63,  64,
                  65, 96, 127, 128, 129, 165, 192, 213, 214, 255, 256, 257, 511, 512, 513, 4096}) {
        for (int k = 0; k < 16; k++) {
            validate(mask(n, n, k, n + k), k, device, out);
            ++squares;
        }
    }
    // Exercise both orientations of each generated byte pattern.
    for (int w : {1, 7, 15, 16, 17, 31, 32, 33, 97, 165, 214, 257, 4096}) {
        int h = w == 4096 ? 3 : 2 * w + 7;
        for (int k = 0; k < 16; k++)
            for (bool flip : {false, true}) {
                validate(mask(w, h, k, k + w, flip), k, device, out);
                ++rectangles;
            }
    }
    check(cudaFree(out));
    check(cudaFree(device));
    std::printf("Bit-exact: %d square fits, %d transposed/rectangular bounds\n", squares, rectangles);
    std::puts("CPU median ns/icon (10 alternating trials, 12 tightly packed masks)\nsize        before     "
              "    after    speedup");
    for (int n : {48, 96, 128, 165, 192, 214, 256, 512})
        benchmark(n);
}
#endif
