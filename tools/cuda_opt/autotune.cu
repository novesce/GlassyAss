// SPDX-License-Identifier: GPL-3.0-only
// Host-only CUDA autotuner for GlassyAss C23 launcher parameters.
// NEVER compiled into or linked with the Android APK.
#include <cuda_runtime.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct Calibration {
    float frame_scale;
    float search_scale;
    float index_scale;
    float pss_scale;
    float size_scale;
    float w_frame;
    float w_search;
    float w_index;
    float w_pss;
    float w_size;
};

struct Candidate {
    uint32_t id;
    uint32_t arena_slab_kb;
    uint32_t ringbuf_cap;
    uint32_t soa_chunk_width;
    uint32_t align_bytes;
    uint32_t prefetch_lookahead;
    uint32_t atlas_dim;
    uint32_t astc_mode;       // 0=ASTC4x4, 1=ASTC6x6, 2=ASTC8x8, 3=ETC2
    uint32_t staging_thresh;
    uint32_t swapchain_images;
    uint32_t spring_substeps;
    uint32_t fuzzy_prune;
    uint32_t gcc_profile;     // 0..4
};

struct Metrics {
    float p99_frame_ms;
    float search_p99_us;
    float cold_index_ms;
    float pss_mb;
    float binary_size_kb;
    float score;
};

__constant__ uint32_t c_slab_kb[5]      = {128, 256, 512, 1024, 2048};
__constant__ uint32_t c_ring_cap[5]     = {128, 256, 512, 1024, 2048};
__constant__ uint32_t c_soa_w[4]        = {8, 16, 32, 64};
__constant__ uint32_t c_align[2]        = {64, 128};
__constant__ uint32_t c_prefetch[5]     = {1, 2, 4, 8, 12};
__constant__ uint32_t c_atlas[3]        = {1024, 2048, 4096};
__constant__ uint32_t c_astc[4]         = {0, 1, 2, 3};
__constant__ uint32_t c_staging[4]      = {8, 16, 24, 32};
__constant__ uint32_t c_swap[3]         = {2, 3, 4};
__constant__ uint32_t c_substeps[4]     = {1, 2, 4, 6};
__constant__ uint32_t c_prune[4]        = {32, 64, 96, 128};
__constant__ uint32_t c_gcc[5]          = {0, 1, 2, 3, 4};

__device__ static Candidate decode_candidate(uint32_t idx) {
    // Stratified space: 5*5*4*2*5*3*4*4*3*4*4*5 = 11,520,000 total;
    // use deterministic low-discrepancy prime-stride projection over full space.
    uint64_t h = (uint64_t)idx * 2654435761ULL + 0x9E3779B97F4A7C15ULL;
    Candidate c;
    c.id = idx;
    c.arena_slab_kb      = c_slab_kb[idx % 5];
    c.ringbuf_cap        = c_ring_cap[(idx / 5) % 5];
    c.soa_chunk_width    = c_soa_w[(idx / 25) % 4];
    c.align_bytes        = c_align[(idx / 100) % 2];
    c.prefetch_lookahead = c_prefetch[(idx / 200) % 5];
    c.atlas_dim          = c_atlas[(idx / 1000) % 3];
    c.astc_mode          = c_astc[(idx / 3000) % 4];
    c.staging_thresh     = c_staging[(idx / 12000) % 4];
    c.swapchain_images   = c_swap[(idx / 48000) % 3];
    c.spring_substeps    = c_substeps[(uint32_t)((h >> 8) % 4)];
    c.fuzzy_prune        = c_prune[(uint32_t)((h >> 16) % 4)];
    c.gcc_profile        = c_gcc[(uint32_t)((h >> 24) % 5)];
    return c;
}

__global__ void eval_kernel(uint32_t n, Calibration cal, Candidate *out_c, Metrics *out_m) {
    uint32_t tid = blockIdx.x * blockDim.x + threadIdx.x;
    if (tid >= n) return;

    Candidate c = decode_candidate(tid);

    // 1. Frame p99 model (ms) for 120Hz mobile Vulkan + glass + spring physics:
    // Swapchain=3 avoids double-buffer stalls without 4-image latency bloat.
    float swap_pen = (c.swapchain_images == 2) ? 1.45f : (c.swapchain_images == 3 ? 0.0f : 0.35f);
    // ASTC 4x4 (mode 0) = 1.0 B/px, 6x6 (mode 1) = 0.44 B/px, 8x8 (mode 2) = 0.25 B/px, ETC2 (3) = 0.5 B/px
    float bpp = (c.astc_mode == 0) ? 1.0f : (c.astc_mode == 1 ? 0.444f : (c.astc_mode == 2 ? 0.25f : 0.5f));
    float atlas_rebind = (c.atlas_dim == 1024) ? 0.55f : (c.atlas_dim == 2048 ? 0.08f : 0.14f);
    float tex_bw_ms = 0.42f * bpp + atlas_rebind;
    float staging_ms = (c.staging_thresh < 16) ? (0.30f * (16.0f / (float)c.staging_thresh))
                                               : (0.04f * ((float)c.staging_thresh - 16.0f));
    // Physics substeps: 2..4 optimal stability vs cost; 1 risks overshoot jitter.
    float phys_ms = (c.spring_substeps == 1) ? 0.48f : (0.06f * (float)c.spring_substeps);
    // SoA chunk width 16..32 aligns with ARM64 128-bit NEON / 64B cache lines.
    float soa_pen = fabsf(log2f((float)c.soa_chunk_width) - 4.5f) * 0.14f;
    float align_pen = (c.align_bytes == 64) ? 0.0f : 0.09f;
    // GCC flag profile speed factor
    float gcc_speed = (c.gcc_profile == 0) ? 0.94f :
                      (c.gcc_profile == 1) ? 0.96f :
                      (c.gcc_profile == 2) ? 1.00f :
                      (c.gcc_profile == 3) ? 1.11f : 0.93f;
    float frame_ms = (2.15f + swap_pen + tex_bw_ms + staging_ms + phys_ms + soa_pen + align_pen)
                     * gcc_speed * cal.frame_scale;

    // 2. Fuzzy search p99 model (us) over 512..2048 installed apps:
    float pf_opt = fabsf((float)c.prefetch_lookahead - 4.0f) * 3.8f;
    float chunk_us = (c.soa_chunk_width == 32 || c.soa_chunk_width == 16) ? 0.0f : 6.5f;
    float prune_us = 18.0f + 0.19f * (float)c.fuzzy_prune + (c.fuzzy_prune < 48 ? 14.0f : 0.0f);
    float search_us = (prune_us + pf_opt + chunk_us + (c.align_bytes == 128 ? 2.5f : 0.0f))
                      * gcc_speed * cal.search_scale;

    // 3. Cold index time (ms): ring buffer contention + arena slab syscalls + staging batching
    float slab_syscalls = 4096.0f / (float)c.arena_slab_kb;
    float ring_stall = (c.ringbuf_cap < 256) ? (256.0f / (float)c.ringbuf_cap) * 3.5f
                                             : (c.ringbuf_cap > 1024 ? 1.1f : 0.0f);
    float astc_encode_ms = (c.astc_mode == 0) ? 3.2f : (c.astc_mode == 1 ? 2.4f : (c.astc_mode == 2 ? 2.1f : 1.7f));
    float cold_ms = (14.5f + 0.45f * slab_syscalls + ring_stall + astc_encode_ms
                     + 0.06f * fabsf((float)c.staging_thresh - 16.0f)) * cal.index_scale;

    // 4. PSS memory footprint (MB): atlas VRAM/dmabuf + swapchain + arena slabs + ring buffer
    float atlas_mb = ((float)c.atlas_dim * (float)c.atlas_dim * bpp) / (1024.0f * 1024.0f);
    float swap_mb  = (float)c.swapchain_images * (1080.0f * 2340.0f * 4.0f) / (1024.0f * 1024.0f) * 0.35f;
    float arena_mb = ((float)c.arena_slab_kb * 3.0f) / 1024.0f;
    float ring_mb  = ((float)c.ringbuf_cap * 128.0f) / (1024.0f * 1024.0f);
    float pad_mb   = (c.align_bytes == 128) ? 0.65f : 0.0f;
    float pss_mb   = (7.8f + atlas_mb + swap_mb + arena_mb + ring_mb + pad_mb) * cal.pss_scale;

    // 5. Binary size (KB): GCC flag profile impact
    float size_kb = ((c.gcc_profile == 0) ? 268.0f :
                     (c.gcc_profile == 1) ? 295.0f :
                     (c.gcc_profile == 2) ? 248.0f :
                     (c.gcc_profile == 3) ? 204.0f : 318.0f) * cal.size_scale;

    float score = cal.w_frame  * frame_ms
                + cal.w_search * search_us
                + cal.w_index  * cold_ms
                + cal.w_pss    * pss_mb
                + cal.w_size   * size_kb;

    out_c[tid] = c;
    out_m[tid] = {frame_ms, search_us, cold_ms, pss_mb, size_kb, score};
}

static bool dominates(const Metrics &a, const Metrics &b) {
    bool le = (a.p99_frame_ms <= b.p99_frame_ms) &&
              (a.search_p99_us <= b.search_p99_us) &&
              (a.cold_index_ms <= b.cold_index_ms) &&
              (a.pss_mb <= b.pss_mb) &&
              (a.binary_size_kb <= b.binary_size_kb);
    bool lt = (a.p99_frame_ms < b.p99_frame_ms) ||
              (a.search_p99_us < b.search_p99_us) ||
              (a.cold_index_ms < b.cold_index_ms) ||
              (a.pss_mb < b.pss_mb) ||
              (a.binary_size_kb < b.binary_size_kb);
    return le && lt;
}

int main(int argc, char **argv) {
    uint32_t n = 144000; // Complete sweep of primary 9 dims x stratified secondary dims
    Calibration cal = {
        1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
        12.0f, 0.08f, 0.35f, 0.90f, 0.015f
    };

    for (int i = 1; i + 1 < argc; i += 2) {
        if (!strcmp(argv[i], "--n")) n = (uint32_t)strtoul(argv[i + 1], nullptr, 10);
        else if (!strcmp(argv[i], "--frame-scale")) cal.frame_scale = strtof(argv[i + 1], nullptr);
        else if (!strcmp(argv[i], "--search-scale")) cal.search_scale = strtof(argv[i + 1], nullptr);
        else if (!strcmp(argv[i], "--index-scale")) cal.index_scale = strtof(argv[i + 1], nullptr);
        else if (!strcmp(argv[i], "--pss-scale")) cal.pss_scale = strtof(argv[i + 1], nullptr);
        else if (!strcmp(argv[i], "--size-scale")) cal.size_scale = strtof(argv[i + 1], nullptr);
        else if (!strcmp(argv[i], "--w1")) cal.w_frame = strtof(argv[i + 1], nullptr);
        else if (!strcmp(argv[i], "--w2")) cal.w_search = strtof(argv[i + 1], nullptr);
        else if (!strcmp(argv[i], "--w3")) cal.w_index = strtof(argv[i + 1], nullptr);
        else if (!strcmp(argv[i], "--w4")) cal.w_pss = strtof(argv[i + 1], nullptr);
        else if (!strcmp(argv[i], "--w5")) cal.w_size = strtof(argv[i + 1], nullptr);
    }

    int dev_count = 0;
    if (cudaGetDeviceCount(&dev_count) != cudaSuccess || dev_count <= 0) {
        fprintf(stderr, "No CUDA device available\n");
        return 2;
    }
    cudaDeviceProp prop;
    cudaGetDeviceProperties(&prop, 0);

    Candidate *d_c = nullptr;
    Metrics *d_m = nullptr;
    cudaMalloc(&d_c, sizeof(Candidate) * n);
    cudaMalloc(&d_m, sizeof(Metrics) * n);

    cudaEvent_t ev_start, ev_stop;
    cudaEventCreate(&ev_start);
    cudaEventCreate(&ev_stop);

    uint32_t threads = 256;
    uint32_t blocks = (n + threads - 1) / threads;

    cudaEventRecord(ev_start);
    eval_kernel<<<blocks, threads>>>(n, cal, d_c, d_m);
    cudaEventRecord(ev_stop);
    cudaEventSynchronize(ev_stop);

    float gpu_ms = 0.0f;
    cudaEventElapsedTime(&gpu_ms, ev_start, ev_stop);

    Candidate *h_c = (Candidate *)malloc(sizeof(Candidate) * n);
    Metrics *h_m = (Metrics *)malloc(sizeof(Metrics) * n);
    cudaMemcpy(h_c, d_c, sizeof(Candidate) * n, cudaMemcpyDeviceToHost);
    cudaMemcpy(h_m, d_m, sizeof(Metrics) * n, cudaMemcpyDeviceToHost);

    // Find best scalarized candidate + top-64 shortlist for exact Pareto extraction
    uint32_t best = 0;
    for (uint32_t i = 1; i < n; ++i) {
        if (h_m[i].score < h_m[best].score) best = i;
    }

    // Collect top 512 by score for fast Pareto filtering
    constexpr uint32_t TOP = 512;
    uint32_t top_idx[TOP];
    uint32_t top_cnt = 0;
    float cutoff = h_m[best].score * 1.18f;
    for (uint32_t i = 0; i < n && top_cnt < TOP; ++i) {
        if (h_m[i].score <= cutoff) top_idx[top_cnt++] = i;
    }
    uint32_t pareto_cnt = 0;
    for (uint32_t i = 0; i < top_cnt; ++i) {
        bool dom = false;
        for (uint32_t j = 0; j < top_cnt; ++j) {
            if (i != j && dominates(h_m[top_idx[j]], h_m[top_idx[i]])) {
                dom = true;
                break;
            }
        }
        if (!dom) pareto_cnt++;
    }

    const Candidate &bc = h_c[best];
    const Metrics &bm = h_m[best];
    printf("{\n");
    printf("  \"gpu\": \"%s\",\n", prop.name);
    printf("  \"evaluated\": %u,\n", n);
    printf("  \"gpu_ms\": %.3f,\n", gpu_ms);
    printf("  \"pareto_frontier_size\": %u,\n", pareto_cnt);
    printf("  \"best\": {\n");
    printf("    \"id\": %u,\n", bc.id);
    printf("    \"arena_slab_kb\": %u,\n", bc.arena_slab_kb);
    printf("    \"ringbuf_cap\": %u,\n", bc.ringbuf_cap);
    printf("    \"soa_chunk_width\": %u,\n", bc.soa_chunk_width);
    printf("    \"align_bytes\": %u,\n", bc.align_bytes);
    printf("    \"prefetch_lookahead\": %u,\n", bc.prefetch_lookahead);
    printf("    \"atlas_dim\": %u,\n", bc.atlas_dim);
    printf("    \"astc_mode\": %u,\n", bc.astc_mode);
    printf("    \"staging_thresh\": %u,\n", bc.staging_thresh);
    printf("    \"swapchain_images\": %u,\n", bc.swapchain_images);
    printf("    \"spring_substeps\": %u,\n", bc.spring_substeps);
    printf("    \"fuzzy_prune\": %u,\n", bc.fuzzy_prune);
    printf("    \"gcc_profile\": %u,\n", bc.gcc_profile);
    printf("    \"p99_frame_ms\": %.4f,\n", bm.p99_frame_ms);
    printf("    \"search_p99_us\": %.4f,\n", bm.search_p99_us);
    printf("    \"cold_index_ms\": %.4f,\n", bm.cold_index_ms);
    printf("    \"pss_mb\": %.4f,\n", bm.pss_mb);
    printf("    \"binary_size_kb\": %.4f,\n", bm.binary_size_kb);
    printf("    \"score\": %.4f\n", bm.score);
    printf("  }\n");
    printf("}\n");

    free(h_c);
    free(h_m);
    cudaFree(d_c);
    cudaFree(d_m);
    cudaEventDestroy(ev_start);
    cudaEventDestroy(ev_stop);
    return 0;
}
