// SPDX-License-Identifier: GPL-3.0-only
// Host-only replay of original Android spring samples, one thread per policy.
// Input pairs are monotonic microseconds and physical pixels. Zero ends a spring.
#include <cuda_runtime.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

struct Sample { long long time; float pos; };
struct Score { unsigned held; float error; };

constexpr int windows = 40, limits = 8, configs = windows * limits;

// Independent reference. Reject a change in rounded Android window position,
// preserve the sample after a hold, and never delay the terminal sample.
static Score reference(const std::vector<Sample>& samples, int window, float limit) {
    Sample shown{};
    bool held = false;
    Score score{};
    for (auto v : samples) {
        const float delta = std::abs(v.pos - shown.pos);
        held = !held && shown.pos && v.pos && v.time - shown.time <= window &&
            delta < limit && std::floor(v.pos + .5f) == std::floor(shown.pos + .5f);
        if (held) {
            ++score.held;
            score.error = std::fmax(score.error, delta);
        } else shown = v;
    }
    return score;
}

__global__ static void sweep(const Sample *samples, int n, Score *scores) {
    int i = blockIdx.x * blockDim.x + threadIdx.x;
    if (i >= configs) return;
    const int window = (1 + i % windows) * 1000;
    const float limit = (1 + i / windows) / 16.f;
    Score out{};
    // A held sample makes the next sample mandatory. Compare adjacent
    // original samples only when the previous one was presented.
    for (int j = 1; j < n; ++j) {
        Sample a = samples[j-1], b = samples[j];
        if (!a.pos || !b.pos || b.time - a.time > window) continue;
        float error = fabsf(b.pos - a.pos);
        if (error >= limit || floorf(a.pos + .5f) != floorf(b.pos + .5f)) continue;
        ++out.held;
        out.error = fmaxf(out.error, error);
        ++j;
    }
    scores[i] = out;
}

#define CHECK(call) do { cudaError_t e = (call); if (e != cudaSuccess) { \
    fprintf(stderr, "%s\n", cudaGetErrorString(e)); return 1; } } while (0)
int main() {
    std::vector<Sample> frames;
    Sample v{};
    int fields;
    while ((fields = scanf("%lld %f", &v.time, &v.pos)) == 2) {
        if (v.time < 0 || (!frames.empty() && v.time <= frames.back().time) ||
            !std::isfinite(v.pos) || frames.size() >= 1000000) return 2;
        frames.push_back(v);
    }
    if (fields != EOF || ferror(stdin) || frames.size() < 2 || frames.back().pos != 0) return 2;
    Sample *d;
    Score *s, scores[configs];
    size_t bytes = frames.size() * sizeof(Sample);
    CHECK(cudaMalloc(&d, bytes));
    CHECK(cudaMalloc(&s, sizeof scores));
    CHECK(cudaMemcpy(d, frames.data(), bytes, cudaMemcpyHostToDevice));
    sweep<<<(configs + 63)/64,64>>>(d, (int)frames.size(), s);
    CHECK(cudaGetLastError());
    CHECK(cudaMemcpy(scores, s, sizeof scores, cudaMemcpyDeviceToHost));
    CHECK(cudaFree(d));
    CHECK(cudaFree(s));
    int best = 0;
    for (int i = 0; i < configs; ++i) {
        Score cpu = reference(frames, (1 + i % windows)*1000, (1 + i / windows)/16.f);
        if (cpu.held != scores[i].held || cpu.error != scores[i].error || cpu.error >= .5f)
            return 1;
        if (cpu.held > scores[best].held ||
            (cpu.held == scores[best].held && i % windows < best % windows)) best = i;
    }
    printf("%d CPU/CUDA matches, %zu samples. Shortest window for %u holds is %d ms. "
           "Limit %.4f px, max observed displacement %.6f px.\n", configs, frames.size(),
           scores[best].held, 1+best%windows, (1+best/windows)/16.f, scores[best].error);
}
