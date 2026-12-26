// SPDX-License-Identifier: GPL-3.0-only
// Host tool only. Synchronous, bounded batches on the default stream.
#include <cuda_runtime.h>
#include <stdint.h>

enum { metrics = 5, lanes = 32, warps = 8, threads = warps * lanes };

// Each block reads the coefficient table once. A warp evaluates the five
// log-response surfaces at one candidate, one lane per design column.
__global__ static void infer(int n, const uint32_t *masks, const double *model, double *out) {
    __shared__ double beta[metrics * lanes];
    int t = threadIdx.x;
    if (t < metrics * lanes) beta[t] = model[t];
    __syncthreads();
    int i = blockIdx.x * warps + t / lanes;
    if (i >= n) return;
    int lane = t % lanes;
    bool active = (masks[i] >> lane) & 1u;
    for (int m = 0; m < metrics; ++m) {
        double x = active ? beta[m * lanes + lane] : 0.0;
        for (int stride = 16; stride; stride /= 2)
            x += __shfl_down_sync(0xffffffffu, x, stride);
        if (!lane) out[i * metrics + m] = x;
    }
}

// Each lane checks one potential dominator. Equal objective vectors tie.
__global__ static void pareto(int n, int dims, const double *values, uint32_t *keep) {
    int i = blockIdx.x * warps + threadIdx.x / lanes;
    if (i >= n) return;
    int lane = threadIdx.x % lanes;
    bool dominated = false;
    for (int start = 0; start < n; start += lanes) {
        int j = start + lane;
        bool all = j < n, strict = false;
        if (all) {
            for (int d = 0; d < dims; ++d) {
                double x = values[j * dims + d], y = values[i * dims + d];
                all &= x <= y;
                strict |= x < y;
            }
        }
        dominated = __any_sync(0xffffffffu, all && strict);
        if (dominated) break;
    }
    if (!lane) keep[i] = !dominated;
}

#define CHECK(call) do { cudaError_t err = (call); if (err != cudaSuccess) return cudaGetErrorString(err); } while (0)

struct Batch {
    double *data = nullptr;
    ~Batch() { if (data) cudaFree(data); }
};

extern "C" const char *predict(int n, const uint32_t *masks, const double *model, double *out) {
    if (n < 1 || n > 4096) return "invalid prediction count";
    Batch batch;
    size_t table = lanes * metrics * sizeof(double);
    size_t result = n * metrics * sizeof(double);
    CHECK(cudaMalloc(&batch.data, table + result + n * sizeof(*masks)));
    double *dst = batch.data + lanes * metrics;
    auto *keys = reinterpret_cast<uint32_t *>(dst + n * metrics);
    CHECK(cudaMemcpy(batch.data, model, table, cudaMemcpyHostToDevice));
    CHECK(cudaMemcpy(keys, masks, n * sizeof(*masks), cudaMemcpyHostToDevice));
    infer<<<(n + warps - 1) / warps, threads>>>(n, keys, batch.data, dst);
    CHECK(cudaGetLastError());
    CHECK(cudaMemcpy(out, dst, result, cudaMemcpyDeviceToHost));
    return nullptr;
}

extern "C" const char *frontier(int n, int dims, const double *rows, uint32_t *out) {
    if (n < 1 || n > 4096 || dims < 1 || dims > metrics) return "invalid Pareto shape";
    Batch batch;
    size_t bytes = n * dims * sizeof(*rows);
    CHECK(cudaMalloc(&batch.data, bytes + n * sizeof(*out)));
    auto *dst = reinterpret_cast<uint32_t *>(batch.data + n * dims);
    CHECK(cudaMemcpy(batch.data, rows, bytes, cudaMemcpyHostToDevice));
    pareto<<<(n + warps - 1) / warps, threads>>>(n, dims, batch.data, dst);
    CHECK(cudaGetLastError());
    CHECK(cudaMemcpy(out, dst, n * sizeof(*out), cudaMemcpyDeviceToHost));
    return nullptr;
}
