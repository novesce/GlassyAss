// SPDX-License-Identifier: GPL-3.0-only
// Desktop-only differential benchmark. Run tools/bench-blur.sh.
#include <cuda_runtime.h>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

extern "C" bool panel_blur(uint32_t *, int, int);

static void check(cudaError_t error) {
    if (error != cudaSuccess) {
        std::fprintf(stderr, "CUDA: %s\n", cudaGetErrorString(error));
        std::exit(1);
    }
}

// An independent, direct convolution. Each block stages its clamped halo
// once and evaluates the 61 weights without the CPU's running sums.
constexpr int BX = 32, BY = 8, R = 30;
template<bool vertical>
__global__ void convolve(const uint32_t *src, uint32_t *dst, int w, int h) {
    constexpr int width = BX + (vertical ? 0 : 2 * R);
    constexpr int height = BY + (vertical ? 2 * R : 0);
    __shared__ uint32_t tile[height][width];
    int x0 = blockIdx.x * BX, y0 = blockIdx.y * BY;
    int tx = threadIdx.x, ty = threadIdx.y;
    for (int j = ty; j < height; j += BY) {
        int y = max(0, min(h - 1, y0 + j - (vertical ? R : 0)));
        for (int i = tx; i < width; i += BX) {
            int x = max(0, min(w - 1, x0 + i - (vertical ? 0 : R)));
            tile[j][i] = src[y * w + x];
        }
    }
    __syncthreads();
    if (x0 + tx >= w || y0 + ty >= h)
        return;
    unsigned r = 0, g = 0, b = 0;
    for (int i = 0; i <= 2 * R; ++i) {
        unsigned weight = R + 1 - abs(i - R);
        uint32_t p = vertical ? tile[ty + i][tx] : tile[ty][tx + i];
        r += weight * (p & 255);
        g += weight * ((p >> 8) & 255);
        b += weight * ((p >> 16) & 255);
    }
    dst[(y0 + ty) * w + x0 + tx] = 0xff000000u | r / 961 | (g / 961 << 8) | (b / 961 << 16);
}

static void measure(int w, int h) {
    using clock = std::chrono::steady_clock;
    using ms = std::chrono::duration<double, std::milli>;
    constexpr int reps = 21;
    size_t n = size_t(w) * h, bytes = n * sizeof(uint32_t);
    std::vector<uint32_t> input(n), cpu(n), gpu(n);
    uint32_t *pixels, *scratch;
    check(cudaMalloc(&pixels, bytes));
    check(cudaMalloc(&scratch, bytes));
    dim3 block(BX, BY), grid((w + BX - 1) / BX, (h + BY - 1) / BY);
    double host[reps], device[reps];
    uint32_t seed = 8479;
    for (int i = -2; i < reps; ++i) {
        for (auto &p : input)
            p = seed = 1664525u * seed + 1013904223u;
        cpu = input;
        auto start = clock::now();
        if (!panel_blur(cpu.data(), w, h))
            std::abort();
        auto split = clock::now();
        check(cudaMemcpy(pixels, input.data(), bytes, cudaMemcpyHostToDevice));
        convolve<false><<<grid, block>>>(pixels, scratch, w, h);
        check(cudaGetLastError());
        convolve<true><<<grid, block>>>(scratch, pixels, w, h);
        check(cudaGetLastError());
        check(cudaMemcpy(gpu.data(), pixels, bytes, cudaMemcpyDeviceToHost));
        auto end = clock::now();
        if (cpu != gpu) {
            size_t pos = std::mismatch(cpu.begin(), cpu.end(), gpu.begin()).first - cpu.begin();
            std::fprintf(stderr, "%dx%d mismatch at %zu: CPU %08x CUDA %08x\n",
                         w, h, pos, cpu[pos], gpu[pos]);
            std::exit(1);
        }
        if (i >= 0) {
            host[i] = ms(split - start).count();
            device[i] = ms(end - split).count();
        }
    }
    check(cudaFree(pixels));
    check(cudaFree(scratch));
    std::sort(host, host + reps);
    std::sort(device, device + reps);
    std::printf("%4dx%-4d exact    CPU %.4f ms    CUDA %.4f ms\n", w, h, host[reps / 2],
                device[reps / 2]);
}

int main() {
    std::puts("21-run medians. CUDA includes both transfers, with preallocated device buffers.");
    measure(1, 63);
    measure(31, 1);
    measure(96, 48);
    measure(144, 320);
    measure(216, 480);
    measure(288, 640);
    measure(481, 853);
    measure(1080, 2400);
}
