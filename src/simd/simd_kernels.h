// SPDX-License-Identifier: GPL-3.0-only
// Runtime-Dispatched SIMD Kernels (Scalar, SSE2, AVX2, NEON, DotProd, SVE, SVE2).
#pragma once

#include "../core/ipc_protocol.h"
#include <stddef.h>
#include <stdint.h>

typedef void (*ga_simd_fuzzy_score_fn)(
    const char *restrict query, uint32_t query_len,
    uint64_t query_char_mask, uint64_t query_bigram_mask,
    const char *restrict label_arena,
    const uint32_t *restrict label_off,
    const uint16_t *restrict label_len,
    const uint64_t *restrict char_mask,
    const uint64_t *restrict bigram_mask,
    const uint32_t *restrict indices,
    uint32_t count,
    int32_t *restrict out_scores);

typedef void (*ga_simd_downscale_2x_fn)(
    const uint8_t *restrict src_rgba, uint32_t src_w, uint32_t src_h, uint32_t src_stride_bytes,
    uint8_t *restrict dst_rgba, uint32_t dst_stride_bytes);

typedef void (*ga_simd_atlas_mask_fn)(
    const uint8_t *restrict src_rgba,
    uint8_t *restrict dst_rgba,
    uint32_t width, uint32_t height,
    uint32_t src_stride_bytes, uint32_t dst_stride_bytes,
    float corner_radius);

typedef uint32_t (*ga_simd_cull_soa_fn)(
    const float *restrict x,
    const float *restrict y,
    const float *restrict w,
    const float *restrict h,
    uint32_t count,
    float view_l, float view_t, float view_r, float view_b,
    uint64_t *restrict out_vis_bits);

// ---------------------------------------------------------------------------
// Scalar Reference Implementations (always available on all architectures)
// ---------------------------------------------------------------------------
void ga_simd_fuzzy_score_scalar(
    const char *restrict query, uint32_t query_len,
    uint64_t query_char_mask, uint64_t query_bigram_mask,
    const char *restrict label_arena,
    const uint32_t *restrict label_off,
    const uint16_t *restrict label_len,
    const uint64_t *restrict char_mask,
    const uint64_t *restrict bigram_mask,
    const uint32_t *restrict indices,
    uint32_t count,
    int32_t *restrict out_scores);

void ga_simd_downscale_2x_scalar(
    const uint8_t *restrict src_rgba, uint32_t src_w, uint32_t src_h, uint32_t src_stride_bytes,
    uint8_t *restrict dst_rgba, uint32_t dst_stride_bytes);

void ga_simd_atlas_mask_scalar(
    const uint8_t *restrict src_rgba,
    uint8_t *restrict dst_rgba,
    uint32_t width, uint32_t height,
    uint32_t src_stride_bytes, uint32_t dst_stride_bytes,
    float corner_radius);

GA_NODISCARD uint32_t ga_simd_cull_soa_scalar(
    const float *restrict x,
    const float *restrict y,
    const float *restrict w,
    const float *restrict h,
    uint32_t count,
    float view_l, float view_t, float view_r, float view_b,
    uint64_t *restrict out_vis_bits);

// ---------------------------------------------------------------------------
// Host x86-64 SSE2 & AVX2 Kernels
// ---------------------------------------------------------------------------
#if defined(__x86_64__)
void ga_simd_fuzzy_score_sse2(
    const char *restrict query, uint32_t query_len,
    uint64_t query_char_mask, uint64_t query_bigram_mask,
    const char *restrict label_arena,
    const uint32_t *restrict label_off,
    const uint16_t *restrict label_len,
    const uint64_t *restrict char_mask,
    const uint64_t *restrict bigram_mask,
    const uint32_t *restrict indices,
    uint32_t count,
    int32_t *restrict out_scores);

void ga_simd_downscale_2x_sse2(
    const uint8_t *restrict src_rgba, uint32_t src_w, uint32_t src_h, uint32_t src_stride_bytes,
    uint8_t *restrict dst_rgba, uint32_t dst_stride_bytes);

void ga_simd_atlas_mask_sse2(
    const uint8_t *restrict src_rgba,
    uint8_t *restrict dst_rgba,
    uint32_t width, uint32_t height,
    uint32_t src_stride_bytes, uint32_t dst_stride_bytes,
    float corner_radius);

GA_NODISCARD uint32_t ga_simd_cull_soa_sse2(
    const float *restrict x,
    const float *restrict y,
    const float *restrict w,
    const float *restrict h,
    uint32_t count,
    float view_l, float view_t, float view_r, float view_b,
    uint64_t *restrict out_vis_bits);

void ga_simd_fuzzy_score_avx2(
    const char *restrict query, uint32_t query_len,
    uint64_t query_char_mask, uint64_t query_bigram_mask,
    const char *restrict label_arena,
    const uint32_t *restrict label_off,
    const uint16_t *restrict label_len,
    const uint64_t *restrict char_mask,
    const uint64_t *restrict bigram_mask,
    const uint32_t *restrict indices,
    uint32_t count,
    int32_t *restrict out_scores);

void ga_simd_downscale_2x_avx2(
    const uint8_t *restrict src_rgba, uint32_t src_w, uint32_t src_h, uint32_t src_stride_bytes,
    uint8_t *restrict dst_rgba, uint32_t dst_stride_bytes);

void ga_simd_atlas_mask_avx2(
    const uint8_t *restrict src_rgba,
    uint8_t *restrict dst_rgba,
    uint32_t width, uint32_t height,
    uint32_t src_stride_bytes, uint32_t dst_stride_bytes,
    float corner_radius);

GA_NODISCARD uint32_t ga_simd_cull_soa_avx2(
    const float *restrict x,
    const float *restrict y,
    const float *restrict w,
    const float *restrict h,
    uint32_t count,
    float view_l, float view_t, float view_r, float view_b,
    uint64_t *restrict out_vis_bits);
#endif

// ---------------------------------------------------------------------------
// ARM64 NEON, DotProd, SVE, and SVE2 Kernels
// ---------------------------------------------------------------------------
#if defined(__aarch64__)
void ga_simd_fuzzy_score_neon(
    const char *restrict query, uint32_t query_len,
    uint64_t query_char_mask, uint64_t query_bigram_mask,
    const char *restrict label_arena,
    const uint32_t *restrict label_off,
    const uint16_t *restrict label_len,
    const uint64_t *restrict char_mask,
    const uint64_t *restrict bigram_mask,
    const uint32_t *restrict indices,
    uint32_t count,
    int32_t *restrict out_scores);

void ga_simd_downscale_2x_neon(
    const uint8_t *restrict src_rgba, uint32_t src_w, uint32_t src_h, uint32_t src_stride_bytes,
    uint8_t *restrict dst_rgba, uint32_t dst_stride_bytes);

void ga_simd_atlas_mask_neon(
    const uint8_t *restrict src_rgba,
    uint8_t *restrict dst_rgba,
    uint32_t width, uint32_t height,
    uint32_t src_stride_bytes, uint32_t dst_stride_bytes,
    float corner_radius);

GA_NODISCARD uint32_t ga_simd_cull_soa_neon(
    const float *restrict x,
    const float *restrict y,
    const float *restrict w,
    const float *restrict h,
    uint32_t count,
    float view_l, float view_t, float view_r, float view_b,
    uint64_t *restrict out_vis_bits);

void ga_simd_fuzzy_score_dotprod(
    const char *restrict query, uint32_t query_len,
    uint64_t query_char_mask, uint64_t query_bigram_mask,
    const char *restrict label_arena,
    const uint32_t *restrict label_off,
    const uint16_t *restrict label_len,
    const uint64_t *restrict char_mask,
    const uint64_t *restrict bigram_mask,
    const uint32_t *restrict indices,
    uint32_t count,
    int32_t *restrict out_scores);

void ga_simd_downscale_2x_dotprod(
    const uint8_t *restrict src_rgba, uint32_t src_w, uint32_t src_h, uint32_t src_stride_bytes,
    uint8_t *restrict dst_rgba, uint32_t dst_stride_bytes);

#if (defined(__GNUC__) && !defined(__clang__) && __has_include(<arm_sve.h>)) || defined(__ARM_FEATURE_SVE)
#define GA_HAVE_ARM_SVE 1
void ga_simd_fuzzy_score_sve(
    const char *restrict query, uint32_t query_len,
    uint64_t query_char_mask, uint64_t query_bigram_mask,
    const char *restrict label_arena,
    const uint32_t *restrict label_off,
    const uint16_t *restrict label_len,
    const uint64_t *restrict char_mask,
    const uint64_t *restrict bigram_mask,
    const uint32_t *restrict indices,
    uint32_t count,
    int32_t *restrict out_scores);

void ga_simd_downscale_2x_sve(
    const uint8_t *restrict src_rgba, uint32_t src_w, uint32_t src_h, uint32_t src_stride_bytes,
    uint8_t *restrict dst_rgba, uint32_t dst_stride_bytes);

void ga_simd_atlas_mask_sve(
    const uint8_t *restrict src_rgba,
    uint8_t *restrict dst_rgba,
    uint32_t width, uint32_t height,
    uint32_t src_stride_bytes, uint32_t dst_stride_bytes,
    float corner_radius);

GA_NODISCARD uint32_t ga_simd_cull_soa_sve(
    const float *restrict x,
    const float *restrict y,
    const float *restrict w,
    const float *restrict h,
    uint32_t count,
    float view_l, float view_t, float view_r, float view_b,
    uint64_t *restrict out_vis_bits);

void ga_simd_fuzzy_score_sve2(
    const char *restrict query, uint32_t query_len,
    uint64_t query_char_mask, uint64_t query_bigram_mask,
    const char *restrict label_arena,
    const uint32_t *restrict label_off,
    const uint16_t *restrict label_len,
    const uint64_t *restrict char_mask,
    const uint64_t *restrict bigram_mask,
    const uint32_t *restrict indices,
    uint32_t count,
    int32_t *restrict out_scores);

void ga_simd_downscale_2x_sve2(
    const uint8_t *restrict src_rgba, uint32_t src_w, uint32_t src_h, uint32_t src_stride_bytes,
    uint8_t *restrict dst_rgba, uint32_t dst_stride_bytes);
#endif
#endif
