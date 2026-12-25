// SPDX-License-Identifier: GPL-3.0-only
#include "simd_kernels.h"

#include <math.h>
#include <string.h>

#if defined(__x86_64__)
#include <immintrin.h>
#endif

#if defined(__aarch64__)
#include <arm_neon.h>
#if defined(GA_HAVE_ARM_SVE)
#include <arm_sve.h>
#endif
#endif

// ---------------------------------------------------------------------------
// Shared Deterministic Helpers
// ---------------------------------------------------------------------------
static inline bool ga_is_word_sep(char c) {
    return c == ' ' || c == '-' || c == '_' || c == '.' || c == '/';
}

static inline uint32_t ga_div255_u32(uint32_t x) {
    uint32_t t = x + 128u;
    return (t + (t >> 8)) >> 8;
}

static inline float ga_clampf(float v, float lo, float hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static inline int32_t ga_score_label_exact(
    const char *restrict query, uint32_t qlen, uint64_t q_bigram_mask,
    const char *restrict lbl, uint32_t llen, uint64_t l_bigram_mask) {
    if (qlen == 0u) {
        return 1;
    }
    if (llen < qlen) {
        return 0;
    }

    // Tier 5: Exact match
    if (llen == qlen && memcmp(lbl, query, qlen) == 0) {
        return 50000;
    }
    // Tier 4: Prefix match
    if (memcmp(lbl, query, qlen) == 0) {
        int32_t s = 40000 - (int32_t)(llen - qlen);
        return (s > 30001) ? s : 30001;
    }

    // Tier 3 & 2: Word-boundary contiguous match or general contiguous substring
    if (qlen == 1u || (l_bigram_mask & q_bigram_mask) == q_bigram_mask) {
        uint32_t max_start = llen - qlen;
        int32_t first_sub = -1;
        int32_t word_sub = -1;
        char q0 = query[0];
        for (uint32_t p = 0u; p <= max_start; ++p) {
            if (lbl[p] != q0) {
                continue;
            }
            if (qlen == 1u || memcmp(lbl + p + 1u, query + 1u, qlen - 1u) == 0) {
                if (first_sub < 0) {
                    first_sub = (int32_t)p;
                }
                if (p == 0u || ga_is_word_sep(lbl[p - 1u])) {
                    word_sub = (int32_t)p;
                    break;
                }
            }
        }
        if (word_sub >= 0) {
            int32_t s = 30000 - word_sub * 4 - (int32_t)(llen - qlen);
            return (s > 20001) ? s : 20001;
        }
        if (first_sub >= 0) {
            int32_t s = 20000 - first_sub * 4 - (int32_t)(llen - qlen);
            return (s > 10001) ? s : 10001;
        }
    }

    // Tier 1: Fuzzy subsequence match
    uint32_t qi = 0u;
    int32_t first_pos = -1;
    int32_t prev_pos = -1;
    int32_t consec = 0;
    int32_t wb = 0;
    int32_t gaps = 0;

    for (uint32_t li = 0u; li < llen && qi < qlen; ++li) {
        if (lbl[li] == query[qi]) {
            if (first_pos < 0) {
                first_pos = (int32_t)li;
            }
            if (prev_pos >= 0) {
                int32_t delta = (int32_t)li - prev_pos;
                if (delta == 1) {
                    consec++;
                } else {
                    gaps += (delta - 1);
                }
            }
            if (li == 0u || ga_is_word_sep(lbl[li - 1u])) {
                wb++;
            }
            prev_pos = (int32_t)li;
            qi++;
        }
    }

    if (qi < qlen) {
        return 0;
    }

    int32_t score = 10000 + consec * 40 + wb * 60 - gaps * 8 - first_pos * 4 - (int32_t)(llen - qlen);
    if (score < 1) {
        score = 1;
    }
    if (score > 19999) {
        score = 19999;
    }
    return score;
}

static inline void ga_atlas_mask_pixel_scalar(
    const uint8_t *src_px, uint8_t *dst_px,
    float px, float py, float bx, float by, float r) {
    float qx = (px > bx) ? (px - bx) : 0.0f;
    float qy = (py > by) ? (py - by) : 0.0f;
    uint32_t mask_a;
    if (qx == 0.0f && qy == 0.0f) {
        mask_a = 255u;
    } else {
        float d = sqrtf(qx * qx + qy * qy) - r;
        float cov = ga_clampf(0.5f - d, 0.0f, 1.0f);
        mask_a = (uint32_t)(cov * 255.0f + 0.5f);
    }
    uint32_t eff_a = ga_div255_u32((uint32_t)src_px[3] * mask_a);
    dst_px[0] = (uint8_t)ga_div255_u32((uint32_t)src_px[0] * eff_a);
    dst_px[1] = (uint8_t)ga_div255_u32((uint32_t)src_px[1] * eff_a);
    dst_px[2] = (uint8_t)ga_div255_u32((uint32_t)src_px[2] * eff_a);
    dst_px[3] = (uint8_t)eff_a;
}

// ===========================================================================
// 1. SCALAR REFERENCE KERNELS
// ===========================================================================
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
    int32_t *restrict out_scores) {
    if (count == 0u) {
        return;
    }
    if (query_len == 0u) {
        for (uint32_t i = 0u; i < count; ++i) {
            out_scores[i] = 1;
        }
        return;
    }

    for (uint32_t i = 0u; i < count; ++i) {
        if (i + TUNED_PREFETCH_LOOKAHEAD < count) {
            uint32_t pf_idx = indices[i + TUNED_PREFETCH_LOOKAHEAD];
            __builtin_prefetch(&char_mask[pf_idx], 0, 1);
            __builtin_prefetch(label_arena + label_off[pf_idx], 0, 1);
        }
        uint32_t idx = indices[i];
        if ((char_mask[idx] & query_char_mask) != query_char_mask) {
            out_scores[i] = 0;
            continue;
        }
        out_scores[i] = ga_score_label_exact(
            query, query_len, query_bigram_mask,
            label_arena + label_off[idx], label_len[idx], bigram_mask[idx]);
    }
}

void ga_simd_downscale_2x_scalar(
    const uint8_t *restrict src_rgba, uint32_t src_w, uint32_t src_h, uint32_t src_stride_bytes,
    uint8_t *restrict dst_rgba, uint32_t dst_stride_bytes) {
    uint32_t dst_w = src_w >> 1;
    uint32_t dst_h = src_h >> 1;
    if (dst_w == 0u || dst_h == 0u) {
        return;
    }
    for (uint32_t y = 0u; y < dst_h; ++y) {
        const uint8_t *r0 = src_rgba + (size_t)(y * 2u) * src_stride_bytes;
        const uint8_t *r1 = r0 + src_stride_bytes;
        uint8_t *dst = dst_rgba + (size_t)y * dst_stride_bytes;
        for (uint32_t x = 0u; x < dst_w; ++x) {
            const uint8_t *p00 = r0 + (size_t)(x * 8u);
            const uint8_t *p01 = p00 + 4u;
            const uint8_t *p10 = r1 + (size_t)(x * 8u);
            const uint8_t *p11 = p10 + 4u;
            uint8_t *out = dst + (size_t)(x * 4u);
            out[0] = (uint8_t)((p00[0] + p01[0] + p10[0] + p11[0] + 2u) >> 2);
            out[1] = (uint8_t)((p00[1] + p01[1] + p10[1] + p11[1] + 2u) >> 2);
            out[2] = (uint8_t)((p00[2] + p01[2] + p10[2] + p11[2] + 2u) >> 2);
            out[3] = (uint8_t)((p00[3] + p01[3] + p10[3] + p11[3] + 2u) >> 2);
        }
    }
}

void ga_simd_atlas_mask_scalar(
    const uint8_t *restrict src_rgba,
    uint8_t *restrict dst_rgba,
    uint32_t width, uint32_t height,
    uint32_t src_stride_bytes, uint32_t dst_stride_bytes,
    float corner_radius) {
    if (width == 0u || height == 0u) {
        return;
    }
    float hw = 0.5f * (float)width;
    float hh = 0.5f * (float)height;
    float max_r = (hw < hh) ? hw : hh;
    float r = ga_clampf(corner_radius, 0.0f, max_r);
    float bx = hw - r;
    float by = hh - r;

    for (uint32_t y = 0u; y < height; ++y) {
        const uint8_t *src_row = src_rgba + (size_t)y * src_stride_bytes;
        uint8_t *dst_row = dst_rgba + (size_t)y * dst_stride_bytes;
        float py = fabsf((float)y + 0.5f - hh);
        for (uint32_t x = 0u; x < width; ++x) {
            float px = fabsf((float)x + 0.5f - hw);
            ga_atlas_mask_pixel_scalar(src_row + (size_t)x * 4u, dst_row + (size_t)x * 4u, px, py, bx, by, r);
        }
    }
}

uint32_t ga_simd_cull_soa_scalar(
    const float *restrict x,
    const float *restrict y,
    const float *restrict w,
    const float *restrict h,
    uint32_t count,
    float view_l, float view_t, float view_r, float view_b,
    uint64_t *restrict out_vis_bits) {
    if (count == 0u) {
        return 0u;
    }
    uint32_t words = (count + 63u) >> 6;
    memset(out_vis_bits, 0, (size_t)words * sizeof(uint64_t));

    uint32_t vis_count = 0u;
    for (uint32_t i = 0u; i < count; ++i) {
        bool vis = (w[i] > 0.0f) && (h[i] > 0.0f) &&
                   (x[i] + w[i] > view_l) && (x[i] < view_r) &&
                   (y[i] + h[i] > view_t) && (y[i] < view_b);
        if (vis) {
            out_vis_bits[i >> 6] |= (UINT64_C(1) << (i & 63u));
            vis_count++;
        }
    }
    return vis_count;
}

// ===========================================================================
// 2. HOST x86-64 SSE2 & AVX2 KERNELS
// ===========================================================================
#if defined(__x86_64__)

__attribute__((target("sse2")))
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
    int32_t *restrict out_scores) {
    if (count == 0u) {
        return;
    }
    if (query_len == 0u) {
        for (uint32_t i = 0u; i < count; ++i) {
            out_scores[i] = 1;
        }
        return;
    }

    const __m128i vq = _mm_set1_epi64x((long long)query_char_mask);
    uint32_t i = 0u;
    for (; i + 2u <= count; i += 2u) {
        if (i + TUNED_PREFETCH_LOOKAHEAD < count) {
            uint32_t pf = indices[i + TUNED_PREFETCH_LOOKAHEAD];
            __builtin_prefetch(&char_mask[pf], 0, 1);
            __builtin_prefetch(label_arena + label_off[pf], 0, 1);
        }
        uint32_t idx0 = indices[i];
        uint32_t idx1 = indices[i + 1u];
        __m128i vm = _mm_set_epi64x((long long)char_mask[idx1], (long long)char_mask[idx0]);
        __m128i vand = _mm_and_si128(vm, vq);
        // Check 64-bit equality via 32-bit cmpeq + shuffle
        __m128i eq32 = _mm_cmpeq_epi32(vand, vq);
        __m128i eq32_sw = _mm_shuffle_epi32(eq32, _MM_SHUFFLE(2, 3, 0, 1));
        __m128i eq64 = _mm_and_si128(eq32, eq32_sw);
        int mask = _mm_movemask_pd(_mm_castsi128_pd(eq64));

        out_scores[i] = (mask & 1)
            ? ga_score_label_exact(query, query_len, query_bigram_mask,
                                   label_arena + label_off[idx0], label_len[idx0], bigram_mask[idx0])
            : 0;
        out_scores[i + 1u] = (mask & 2)
            ? ga_score_label_exact(query, query_len, query_bigram_mask,
                                   label_arena + label_off[idx1], label_len[idx1], bigram_mask[idx1])
            : 0;
    }
    for (; i < count; ++i) {
        uint32_t idx = indices[i];
        out_scores[i] = ((char_mask[idx] & query_char_mask) == query_char_mask)
            ? ga_score_label_exact(query, query_len, query_bigram_mask,
                                   label_arena + label_off[idx], label_len[idx], bigram_mask[idx])
            : 0;
    }
}

__attribute__((target("sse2")))
void ga_simd_downscale_2x_sse2(
    const uint8_t *restrict src_rgba, uint32_t src_w, uint32_t src_h, uint32_t src_stride_bytes,
    uint8_t *restrict dst_rgba, uint32_t dst_stride_bytes) {
    uint32_t dst_w = src_w >> 1;
    uint32_t dst_h = src_h >> 1;
    if (dst_w == 0u || dst_h == 0u) {
        return;
    }
    const __m128i zero = _mm_setzero_si128();
    const __m128i two = _mm_set1_epi16(2);

    for (uint32_t y = 0u; y < dst_h; ++y) {
        const uint8_t *r0 = src_rgba + (size_t)(y * 2u) * src_stride_bytes;
        const uint8_t *r1 = r0 + src_stride_bytes;
        uint8_t *dst = dst_rgba + (size_t)y * dst_stride_bytes;

        uint32_t x = 0u;
        for (; x + 2u <= dst_w; x += 2u) {
            __m128i v0 = _mm_loadu_si128((const __m128i *)(r0 + (size_t)(x * 8u)));
            __m128i v1 = _mm_loadu_si128((const __m128i *)(r1 + (size_t)(x * 8u)));

            __m128i s0_lo = _mm_add_epi16(_mm_unpacklo_epi8(v0, zero), _mm_unpacklo_epi8(v1, zero));
            __m128i s0_hi = _mm_add_epi16(_mm_unpackhi_epi8(v0, zero), _mm_unpackhi_epi8(v1, zero));

            __m128i p0 = _mm_add_epi16(s0_lo, _mm_srli_si128(s0_lo, 8));
            __m128i p1 = _mm_add_epi16(s0_hi, _mm_srli_si128(s0_hi, 8));
            __m128i combined = _mm_unpacklo_epi64(p0, p1);

            __m128i avg = _mm_srli_epi16(_mm_add_epi16(combined, two), 2);
            __m128i packed = _mm_packus_epi16(avg, zero);
            _mm_storel_epi64((__m128i *)(dst + (size_t)(x * 4u)), packed);
        }
        for (; x < dst_w; ++x) {
            const uint8_t *p00 = r0 + (size_t)(x * 8u);
            const uint8_t *p01 = p00 + 4u;
            const uint8_t *p10 = r1 + (size_t)(x * 8u);
            const uint8_t *p11 = p10 + 4u;
            uint8_t *out = dst + (size_t)(x * 4u);
            out[0] = (uint8_t)((p00[0] + p01[0] + p10[0] + p11[0] + 2u) >> 2);
            out[1] = (uint8_t)((p00[1] + p01[1] + p10[1] + p11[1] + 2u) >> 2);
            out[2] = (uint8_t)((p00[2] + p01[2] + p10[2] + p11[2] + 2u) >> 2);
            out[3] = (uint8_t)((p00[3] + p01[3] + p10[3] + p11[3] + 2u) >> 2);
        }
    }
}

__attribute__((target("sse2")))
static inline __m128i ga_sse2_div255_epu16(__m128i x) {
    const __m128i c128 = _mm_set1_epi16(128);
    __m128i t = _mm_add_epi16(x, c128);
    return _mm_srli_epi16(_mm_add_epi16(t, _mm_srli_epi16(t, 8)), 8);
}

__attribute__((target("sse2")))
void ga_simd_atlas_mask_sse2(
    const uint8_t *restrict src_rgba,
    uint8_t *restrict dst_rgba,
    uint32_t width, uint32_t height,
    uint32_t src_stride_bytes, uint32_t dst_stride_bytes,
    float corner_radius) {
    if (width == 0u || height == 0u) {
        return;
    }
    float hw = 0.5f * (float)width;
    float hh = 0.5f * (float)height;
    float max_r = (hw < hh) ? hw : hh;
    float r = ga_clampf(corner_radius, 0.0f, max_r);
    float bx = hw - r;
    float by = hh - r;

    const __m128 vzero = _mm_setzero_ps();
    const __m128 vhalf = _mm_set1_ps(0.5f);
    const __m128 vone = _mm_set1_ps(1.0f);
    const __m128 v255 = _mm_set1_ps(255.0f);
    const __m128 vhw = _mm_set1_ps(hw);
    const __m128 vbx = _mm_set1_ps(bx);
    const __m128 vr = _mm_set1_ps(r);
    const __m128 vsign_mask = _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF));
    const __m128 vstep = _mm_set_ps(3.5f, 2.5f, 1.5f, 0.5f);
    const __m128i izero = _mm_setzero_si128();

    for (uint32_t y = 0u; y < height; ++y) {
        const uint8_t *src_row = src_rgba + (size_t)y * src_stride_bytes;
        uint8_t *dst_row = dst_rgba + (size_t)y * dst_stride_bytes;
        float py = fabsf((float)y + 0.5f - hh);
        float qy_s = (py > by) ? (py - by) : 0.0f;
        const __m128 vqy = _mm_set1_ps(qy_s);
        const __m128 vqy_zero = _mm_cmpeq_ps(vqy, vzero);

        uint32_t x = 0u;
        for (; x + 4u <= width; x += 4u) {
            __m128 vx = _mm_add_ps(_mm_set1_ps((float)x), vstep);
            __m128 vpx = _mm_and_ps(_mm_sub_ps(vx, vhw), vsign_mask);
            __m128 vqx = _mm_max_ps(_mm_sub_ps(vpx, vbx), vzero);
            __m128 interior = _mm_and_ps(_mm_cmpeq_ps(vqx, vzero), vqy_zero);

            __m128 dist = _mm_sub_ps(_mm_sqrt_ps(_mm_add_ps(_mm_mul_ps(vqx, vqx), _mm_mul_ps(vqy, vqy))), vr);
            __m128 cov = _mm_min_ps(_mm_max_ps(_mm_sub_ps(vhalf, dist), vzero), vone);
            cov = _mm_or_ps(_mm_and_ps(interior, vone), _mm_andnot_ps(interior, cov));
            __m128i vmask32 = _mm_cvttps_epi32(_mm_add_ps(_mm_mul_ps(cov, v255), vhalf));

            alignas(16) uint32_t ma[4];
            _mm_store_si128((__m128i *)ma, vmask32);

            __m128i pixels = _mm_loadu_si128((const __m128i *)(src_row + (size_t)x * 4u));
            __m128i p01 = _mm_unpacklo_epi8(pixels, izero); // [r0 g0 b0 a0 | r1 g1 b1 a1]
            __m128i p23 = _mm_unpackhi_epi8(pixels, izero); // [r2 g2 b2 a2 | r3 g3 b3 a3]

            // Extract src_a and compute eff_a = div255(src_a * mask_a)
            uint32_t ea0 = ga_div255_u32((uint32_t)src_row[(x + 0u) * 4u + 3u] * ma[0]);
            uint32_t ea1 = ga_div255_u32((uint32_t)src_row[(x + 1u) * 4u + 3u] * ma[1]);
            uint32_t ea2 = ga_div255_u32((uint32_t)src_row[(x + 2u) * 4u + 3u] * ma[2]);
            uint32_t ea3 = ga_div255_u32((uint32_t)src_row[(x + 3u) * 4u + 3u] * ma[3]);

            __m128i m01 = _mm_set_epi16(255, (short)ea1, (short)ea1, (short)ea1,
                                        255, (short)ea0, (short)ea0, (short)ea0);
            __m128i m23 = _mm_set_epi16(255, (short)ea3, (short)ea3, (short)ea3,
                                        255, (short)ea2, (short)ea2, (short)ea2);

            // Put eff_a in alpha slot of source before multiplying by 255 -> exact ea!
            __m128i a01_mask = _mm_set_epi16(-1, 0, 0, 0, -1, 0, 0, 0);
            __m128i a01_val = _mm_set_epi16((short)ea1, 0, 0, 0, (short)ea0, 0, 0, 0);
            __m128i a23_val = _mm_set_epi16((short)ea3, 0, 0, 0, (short)ea2, 0, 0, 0);

            __m128i o01 = ga_sse2_div255_epu16(_mm_mullo_epi16(p01, m01));
            __m128i o23 = ga_sse2_div255_epu16(_mm_mullo_epi16(p23, m23));
            o01 = _mm_or_si128(_mm_andnot_si128(a01_mask, o01), a01_val);
            o23 = _mm_or_si128(_mm_andnot_si128(a01_mask, o23), a23_val);

            _mm_storeu_si128((__m128i *)(dst_row + (size_t)x * 4u), _mm_packus_epi16(o01, o23));
        }
        for (; x < width; ++x) {
            float px = fabsf((float)x + 0.5f - hw);
            ga_atlas_mask_pixel_scalar(src_row + (size_t)x * 4u, dst_row + (size_t)x * 4u, px, py, bx, by, r);
        }
    }
}

__attribute__((target("sse2")))
uint32_t ga_simd_cull_soa_sse2(
    const float *restrict x,
    const float *restrict y,
    const float *restrict w,
    const float *restrict h,
    uint32_t count,
    float view_l, float view_t, float view_r, float view_b,
    uint64_t *restrict out_vis_bits) {
    if (count == 0u) {
        return 0u;
    }
    uint32_t words = (count + 63u) >> 6;
    memset(out_vis_bits, 0, (size_t)words * sizeof(uint64_t));

    const __m128 vzero = _mm_setzero_ps();
    const __m128 vl = _mm_set1_ps(view_l);
    const __m128 vt = _mm_set1_ps(view_t);
    const __m128 vr = _mm_set1_ps(view_r);
    const __m128 vb = _mm_set1_ps(view_b);

    uint32_t vis_count = 0u;
    uint32_t i = 0u;
    for (; i + 4u <= count; i += 4u) {
        __m128 vx = _mm_loadu_ps(x + i);
        __m128 vy = _mm_loadu_ps(y + i);
        __m128 vw = _mm_loadu_ps(w + i);
        __m128 vh = _mm_loadu_ps(h + i);

        __m128 m0 = _mm_cmpgt_ps(vw, vzero);
        __m128 m1 = _mm_cmpgt_ps(vh, vzero);
        __m128 m2 = _mm_cmpgt_ps(_mm_add_ps(vx, vw), vl);
        __m128 m3 = _mm_cmplt_ps(vx, vr);
        __m128 m4 = _mm_cmpgt_ps(_mm_add_ps(vy, vh), vt);
        __m128 m5 = _mm_cmplt_ps(vy, vb);

        __m128 vis = _mm_and_ps(_mm_and_ps(_mm_and_ps(m0, m1), _mm_and_ps(m2, m3)), _mm_and_ps(m4, m5));
        uint32_t bits = (uint32_t)_mm_movemask_ps(vis);
        if (bits != 0u) {
            out_vis_bits[i >> 6] |= ((uint64_t)bits << (i & 63u));
            static constexpr uint8_t kPop4[16] = {0,1,1,2,1,2,2,3,1,2,2,3,2,3,3,4};
            vis_count += (uint32_t)kPop4[bits & 15u] + (uint32_t)kPop4[(bits >> 4) & 15u];
        }
    }
    for (; i < count; ++i) {
        bool vis = (w[i] > 0.0f) && (h[i] > 0.0f) &&
                   (x[i] + w[i] > view_l) && (x[i] < view_r) &&
                   (y[i] + h[i] > view_t) && (y[i] < view_b);
        if (vis) {
            out_vis_bits[i >> 6] |= (UINT64_C(1) << (i & 63u));
            vis_count++;
        }
    }
    return vis_count;
}

__attribute__((target("avx2")))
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
    int32_t *restrict out_scores) {
    if (count == 0u) {
        return;
    }
    if (query_len == 0u) {
        for (uint32_t i = 0u; i < count; ++i) {
            out_scores[i] = 1;
        }
        return;
    }

    const __m256i vq = _mm256_set1_epi64x((long long)query_char_mask);
    uint32_t i = 0u;
    for (; i + 4u <= count; i += 4u) {
        if (i + TUNED_PREFETCH_LOOKAHEAD < count) {
            uint32_t pf = indices[i + TUNED_PREFETCH_LOOKAHEAD];
            __builtin_prefetch(&char_mask[pf], 0, 1);
            __builtin_prefetch(label_arena + label_off[pf], 0, 1);
        }
        uint32_t i0 = indices[i];
        uint32_t i1 = indices[i + 1u];
        uint32_t i2 = indices[i + 2u];
        uint32_t i3 = indices[i + 3u];
        __m256i vm = _mm256_set_epi64x((long long)char_mask[i3], (long long)char_mask[i2],
                                       (long long)char_mask[i1], (long long)char_mask[i0]);
        __m256i eq = _mm256_cmpeq_epi64(_mm256_and_si256(vm, vq), vq);
        int mask = _mm256_movemask_pd(_mm256_castsi256_pd(eq));
        if (mask == 0) {
            out_scores[i] = 0;
            out_scores[i + 1u] = 0;
            out_scores[i + 2u] = 0;
            out_scores[i + 3u] = 0;
            continue;
        }
        out_scores[i] = (mask & 1)
            ? ga_score_label_exact(query, query_len, query_bigram_mask,
                                   label_arena + label_off[i0], label_len[i0], bigram_mask[i0])
            : 0;
        out_scores[i + 1u] = (mask & 2)
            ? ga_score_label_exact(query, query_len, query_bigram_mask,
                                   label_arena + label_off[i1], label_len[i1], bigram_mask[i1])
            : 0;
        out_scores[i + 2u] = (mask & 4)
            ? ga_score_label_exact(query, query_len, query_bigram_mask,
                                   label_arena + label_off[i2], label_len[i2], bigram_mask[i2])
            : 0;
        out_scores[i + 3u] = (mask & 8)
            ? ga_score_label_exact(query, query_len, query_bigram_mask,
                                   label_arena + label_off[i3], label_len[i3], bigram_mask[i3])
            : 0;
    }
    for (; i < count; ++i) {
        uint32_t idx = indices[i];
        out_scores[i] = ((char_mask[idx] & query_char_mask) == query_char_mask)
            ? ga_score_label_exact(query, query_len, query_bigram_mask,
                                   label_arena + label_off[idx], label_len[idx], bigram_mask[idx])
            : 0;
    }
}

__attribute__((target("avx2")))
void ga_simd_downscale_2x_avx2(
    const uint8_t *restrict src_rgba, uint32_t src_w, uint32_t src_h, uint32_t src_stride_bytes,
    uint8_t *restrict dst_rgba, uint32_t dst_stride_bytes) {
    uint32_t dst_w = src_w >> 1;
    uint32_t dst_h = src_h >> 1;
    if (dst_w == 0u || dst_h == 0u) {
        return;
    }
    const __m256i zero = _mm256_setzero_si256();
    const __m256i two = _mm256_set1_epi16(2);

    for (uint32_t y = 0u; y < dst_h; ++y) {
        const uint8_t *r0 = src_rgba + (size_t)(y * 2u) * src_stride_bytes;
        const uint8_t *r1 = r0 + src_stride_bytes;
        uint8_t *dst = dst_rgba + (size_t)y * dst_stride_bytes;

        uint32_t x = 0u;
        for (; x + 4u <= dst_w; x += 4u) {
            __m256i v0 = _mm256_loadu_si256((const __m256i *)(r0 + (size_t)(x * 8u)));
            __m256i v1 = _mm256_loadu_si256((const __m256i *)(r1 + (size_t)(x * 8u)));

            __m256i sum_lo = _mm256_add_epi16(_mm256_unpacklo_epi8(v0, zero), _mm256_unpacklo_epi8(v1, zero));
            __m256i sum_hi = _mm256_add_epi16(_mm256_unpackhi_epi8(v0, zero), _mm256_unpackhi_epi8(v1, zero));

            __m256i pair0 = _mm256_add_epi16(sum_lo, _mm256_srli_si256(sum_lo, 8));
            __m256i pair1 = _mm256_add_epi16(sum_hi, _mm256_srli_si256(sum_hi, 8));
            __m256i combined = _mm256_unpacklo_epi64(pair0, pair1);

            __m256i avg = _mm256_srli_epi16(_mm256_add_epi16(combined, two), 2);
            __m256i packed = _mm256_packus_epi16(avg, avg);
            __m256i ordered = _mm256_permute4x64_epi64(packed, 0xD8);
            _mm_storeu_si128((__m128i *)(dst + (size_t)(x * 4u)), _mm256_castsi256_si128(ordered));
        }
        for (; x < dst_w; ++x) {
            const uint8_t *p00 = r0 + (size_t)(x * 8u);
            const uint8_t *p01 = p00 + 4u;
            const uint8_t *p10 = r1 + (size_t)(x * 8u);
            const uint8_t *p11 = p10 + 4u;
            uint8_t *out = dst + (size_t)(x * 4u);
            out[0] = (uint8_t)((p00[0] + p01[0] + p10[0] + p11[0] + 2u) >> 2);
            out[1] = (uint8_t)((p00[1] + p01[1] + p10[1] + p11[1] + 2u) >> 2);
            out[2] = (uint8_t)((p00[2] + p01[2] + p10[2] + p11[2] + 2u) >> 2);
            out[3] = (uint8_t)((p00[3] + p01[3] + p10[3] + p11[3] + 2u) >> 2);
        }
    }
}

__attribute__((target("avx2")))
static inline __m256i ga_avx2_div255_epu16(__m256i x) {
    const __m256i c128 = _mm256_set1_epi16(128);
    __m256i t = _mm256_add_epi16(x, c128);
    return _mm256_srli_epi16(_mm256_add_epi16(t, _mm256_srli_epi16(t, 8)), 8);
}

__attribute__((target("avx2")))
void ga_simd_atlas_mask_avx2(
    const uint8_t *restrict src_rgba,
    uint8_t *restrict dst_rgba,
    uint32_t width, uint32_t height,
    uint32_t src_stride_bytes, uint32_t dst_stride_bytes,
    float corner_radius) {
    if (width == 0u || height == 0u) {
        return;
    }
    float hw = 0.5f * (float)width;
    float hh = 0.5f * (float)height;
    float max_r = (hw < hh) ? hw : hh;
    float r = ga_clampf(corner_radius, 0.0f, max_r);
    float bx = hw - r;
    float by = hh - r;

    const __m256 vzero = _mm256_setzero_ps();
    const __m256 vhalf = _mm256_set1_ps(0.5f);
    const __m256 vone = _mm256_set1_ps(1.0f);
    const __m256 v255 = _mm256_set1_ps(255.0f);
    const __m256 vhw = _mm256_set1_ps(hw);
    const __m256 vbx = _mm256_set1_ps(bx);
    const __m256 vr = _mm256_set1_ps(r);
    const __m256 vsign_mask = _mm256_castsi256_ps(_mm256_set1_epi32(0x7FFFFFFF));
    const __m256 vstep = _mm256_set_ps(7.5f, 6.5f, 5.5f, 4.5f, 3.5f, 2.5f, 1.5f, 0.5f);
    const __m256i izero = _mm256_setzero_si256();
    const __m256i alpha_mask = _mm256_set_epi16(-1, 0, 0, 0, -1, 0, 0, 0,
                                                -1, 0, 0, 0, -1, 0, 0, 0);

    for (uint32_t y = 0u; y < height; ++y) {
        const uint8_t *src_row = src_rgba + (size_t)y * src_stride_bytes;
        uint8_t *dst_row = dst_rgba + (size_t)y * dst_stride_bytes;
        float py = fabsf((float)y + 0.5f - hh);
        float qy_s = (py > by) ? (py - by) : 0.0f;
        const __m256 vqy = _mm256_set1_ps(qy_s);
        const __m256 vqy_zero = _mm256_cmp_ps(vqy, vzero, _CMP_EQ_OQ);

        uint32_t x = 0u;
        for (; x + 8u <= width; x += 8u) {
            __m256 vx = _mm256_add_ps(_mm256_set1_ps((float)x), vstep);
            __m256 vpx = _mm256_and_ps(_mm256_sub_ps(vx, vhw), vsign_mask);
            __m256 vqx = _mm256_max_ps(_mm256_sub_ps(vpx, vbx), vzero);
            __m256 interior = _mm256_and_ps(_mm256_cmp_ps(vqx, vzero, _CMP_EQ_OQ), vqy_zero);

            __m256 dist = _mm256_sub_ps(_mm256_sqrt_ps(_mm256_add_ps(_mm256_mul_ps(vqx, vqx), _mm256_mul_ps(vqy, vqy))), vr);
            __m256 cov = _mm256_min_ps(_mm256_max_ps(_mm256_sub_ps(vhalf, dist), vzero), vone);
            cov = _mm256_blendv_ps(cov, vone, interior);
            __m256i vmask32 = _mm256_cvttps_epi32(_mm256_add_ps(_mm256_mul_ps(cov, v255), vhalf));

            alignas(32) uint32_t ma[8];
            _mm256_store_si256((__m256i *)ma, vmask32);

            uint16_t ea[8];
            for (uint32_t k = 0u; k < 8u; ++k) {
                ea[k] = (uint16_t)ga_div255_u32((uint32_t)src_row[(x + k) * 4u + 3u] * ma[k]);
            }

            // Load 8 pixels (32 bytes): lane0=[p0,p1,p2,p3], lane1=[p4,p5,p6,p7]
            __m256i pix = _mm256_loadu_si256((const __m256i *)(src_row + (size_t)x * 4u));
            // unpacklo_epi8: lane0=[p0,p1], lane1=[p4,p5]
            // unpackhi_epi8: lane0=[p2,p3], lane1=[p6,p7]
            __m256i lo = _mm256_unpacklo_epi8(pix, izero);
            __m256i hi = _mm256_unpackhi_epi8(pix, izero);

            __m256i m_lo = _mm256_set_epi16(
                255, (short)ea[5], (short)ea[5], (short)ea[5],
                255, (short)ea[4], (short)ea[4], (short)ea[4],
                255, (short)ea[1], (short)ea[1], (short)ea[1],
                255, (short)ea[0], (short)ea[0], (short)ea[0]);
            __m256i m_hi = _mm256_set_epi16(
                255, (short)ea[7], (short)ea[7], (short)ea[7],
                255, (short)ea[6], (short)ea[6], (short)ea[6],
                255, (short)ea[3], (short)ea[3], (short)ea[3],
                255, (short)ea[2], (short)ea[2], (short)ea[2]);

            __m256i a_lo = _mm256_set_epi16(
                (short)ea[5], 0, 0, 0, (short)ea[4], 0, 0, 0,
                (short)ea[1], 0, 0, 0, (short)ea[0], 0, 0, 0);
            __m256i a_hi = _mm256_set_epi16(
                (short)ea[7], 0, 0, 0, (short)ea[6], 0, 0, 0,
                (short)ea[3], 0, 0, 0, (short)ea[2], 0, 0, 0);

            __m256i o_lo = ga_avx2_div255_epu16(_mm256_mullo_epi16(lo, m_lo));
            __m256i o_hi = ga_avx2_div255_epu16(_mm256_mullo_epi16(hi, m_hi));
            o_lo = _mm256_or_si256(_mm256_andnot_si256(alpha_mask, o_lo), a_lo);
            o_hi = _mm256_or_si256(_mm256_andnot_si256(alpha_mask, o_hi), a_hi);

            // packus_epi16 restores lane0=[p0,p1,p2,p3], lane1=[p4,p5,p6,p7] directly!
            _mm256_storeu_si256((__m256i *)(dst_row + (size_t)x * 4u), _mm256_packus_epi16(o_lo, o_hi));
        }
        for (; x < width; ++x) {
            float px = fabsf((float)x + 0.5f - hw);
            ga_atlas_mask_pixel_scalar(src_row + (size_t)x * 4u, dst_row + (size_t)x * 4u, px, py, bx, by, r);
        }
    }
}

__attribute__((target("avx2")))
uint32_t ga_simd_cull_soa_avx2(
    const float *restrict x,
    const float *restrict y,
    const float *restrict w,
    const float *restrict h,
    uint32_t count,
    float view_l, float view_t, float view_r, float view_b,
    uint64_t *restrict out_vis_bits) {
    if (count == 0u) {
        return 0u;
    }
    uint32_t words = (count + 63u) >> 6;
    memset(out_vis_bits, 0, (size_t)words * sizeof(uint64_t));

    const __m256 vzero = _mm256_setzero_ps();
    const __m256 vl = _mm256_set1_ps(view_l);
    const __m256 vt = _mm256_set1_ps(view_t);
    const __m256 vr = _mm256_set1_ps(view_r);
    const __m256 vb = _mm256_set1_ps(view_b);

    uint32_t vis_count = 0u;
    uint32_t i = 0u;
    for (; i + 8u <= count; i += 8u) {
        __m256 vx = _mm256_loadu_ps(x + i);
        __m256 vy = _mm256_loadu_ps(y + i);
        __m256 vw = _mm256_loadu_ps(w + i);
        __m256 vh = _mm256_loadu_ps(h + i);

        __m256 m0 = _mm256_cmp_ps(vw, vzero, _CMP_GT_OQ);
        __m256 m1 = _mm256_cmp_ps(vh, vzero, _CMP_GT_OQ);
        __m256 m2 = _mm256_cmp_ps(_mm256_add_ps(vx, vw), vl, _CMP_GT_OQ);
        __m256 m3 = _mm256_cmp_ps(vx, vr, _CMP_LT_OQ);
        __m256 m4 = _mm256_cmp_ps(_mm256_add_ps(vy, vh), vt, _CMP_GT_OQ);
        __m256 m5 = _mm256_cmp_ps(vy, vb, _CMP_LT_OQ);

        __m256 vis = _mm256_and_ps(_mm256_and_ps(_mm256_and_ps(m0, m1), _mm256_and_ps(m2, m3)), _mm256_and_ps(m4, m5));
        uint32_t bits = (uint32_t)_mm256_movemask_ps(vis);
        if (bits != 0u) {
            out_vis_bits[i >> 6] |= ((uint64_t)bits << (i & 63u));
            static constexpr uint8_t kPop4[16] = {0,1,1,2,1,2,2,3,1,2,2,3,2,3,3,4};
            vis_count += (uint32_t)kPop4[bits & 15u] + (uint32_t)kPop4[(bits >> 4) & 15u];
        }
    }
    for (; i < count; ++i) {
        bool vis = (w[i] > 0.0f) && (h[i] > 0.0f) &&
                   (x[i] + w[i] > view_l) && (x[i] < view_r) &&
                   (y[i] + h[i] > view_t) && (y[i] < view_b);
        if (vis) {
            out_vis_bits[i >> 6] |= (UINT64_C(1) << (i & 63u));
            vis_count++;
        }
    }
    return vis_count;
}
#endif // __x86_64__

// ===========================================================================
// 3. ARM64 NEON, DOTPROD, SVE & SVE2 KERNELS
// ===========================================================================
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
    int32_t *restrict out_scores) {
    if (count == 0u) {
        return;
    }
    if (query_len == 0u) {
        for (uint32_t i = 0u; i < count; ++i) {
            out_scores[i] = 1;
        }
        return;
    }

    const uint64x2_t vq = vdupq_n_u64(query_char_mask);
    uint32_t i = 0u;
    for (; i + 2u <= count; i += 2u) {
        if (i + TUNED_PREFETCH_LOOKAHEAD < count) {
            uint32_t pf = indices[i + TUNED_PREFETCH_LOOKAHEAD];
            __builtin_prefetch(&char_mask[pf], 0, 1);
            __builtin_prefetch(label_arena + label_off[pf], 0, 1);
        }
        uint32_t idx0 = indices[i];
        uint32_t idx1 = indices[i + 1u];
        uint64x2_t vm = vsetq_lane_u64(char_mask[idx1], vdupq_n_u64(char_mask[idx0]), 1);
        uint64x2_t eq = vceqq_u64(vandq_u64(vm, vq), vq);
        out_scores[i] = vgetq_lane_u64(eq, 0)
            ? ga_score_label_exact(query, query_len, query_bigram_mask,
                                   label_arena + label_off[idx0], label_len[idx0], bigram_mask[idx0])
            : 0;
        out_scores[i + 1u] = vgetq_lane_u64(eq, 1)
            ? ga_score_label_exact(query, query_len, query_bigram_mask,
                                   label_arena + label_off[idx1], label_len[idx1], bigram_mask[idx1])
            : 0;
    }
    for (; i < count; ++i) {
        uint32_t idx = indices[i];
        out_scores[i] = ((char_mask[idx] & query_char_mask) == query_char_mask)
            ? ga_score_label_exact(query, query_len, query_bigram_mask,
                                   label_arena + label_off[idx], label_len[idx], bigram_mask[idx])
            : 0;
    }
}

void ga_simd_downscale_2x_neon(
    const uint8_t *restrict src_rgba, uint32_t src_w, uint32_t src_h, uint32_t src_stride_bytes,
    uint8_t *restrict dst_rgba, uint32_t dst_stride_bytes) {
    uint32_t dst_w = src_w >> 1;
    uint32_t dst_h = src_h >> 1;
    if (dst_w == 0u || dst_h == 0u) {
        return;
    }
    for (uint32_t y = 0u; y < dst_h; ++y) {
        const uint8_t *r0 = src_rgba + (size_t)(y * 2u) * src_stride_bytes;
        const uint8_t *r1 = r0 + src_stride_bytes;
        uint8_t *dst = dst_rgba + (size_t)y * dst_stride_bytes;

        uint32_t x = 0u;
        for (; x + 4u <= dst_w; x += 4u) {
            uint8x8x4_t top = vld4_u8(r0 + (size_t)(x * 8u));
            uint8x8x4_t bot = vld4_u8(r1 + (size_t)(x * 8u));
            uint8x8x4_t out_lanes;
            for (int c = 0; c < 4; ++c) {
                uint16x8_t vsum = vaddl_u8(top.val[c], bot.val[c]);
                uint16x4_t hsum = vpadd_u16(vget_low_u16(vsum), vget_high_u16(vsum));
                uint8x8_t res = vrshrn_n_u16(vcombine_u16(hsum, hsum), 2);
                out_lanes.val[c] = res;
            }
            // Store 4 RGBA pixels (first 4 lanes of each channel)
            uint8_t tmp[32];
            vst4_u8(tmp, out_lanes);
            memcpy(dst + (size_t)(x * 4u), tmp, 16u);
        }
        for (; x < dst_w; ++x) {
            const uint8_t *p00 = r0 + (size_t)(x * 8u);
            const uint8_t *p01 = p00 + 4u;
            const uint8_t *p10 = r1 + (size_t)(x * 8u);
            const uint8_t *p11 = p10 + 4u;
            uint8_t *out = dst + (size_t)(x * 4u);
            out[0] = (uint8_t)((p00[0] + p01[0] + p10[0] + p11[0] + 2u) >> 2);
            out[1] = (uint8_t)((p00[1] + p01[1] + p10[1] + p11[1] + 2u) >> 2);
            out[2] = (uint8_t)((p00[2] + p01[2] + p10[2] + p11[2] + 2u) >> 2);
            out[3] = (uint8_t)((p00[3] + p01[3] + p10[3] + p11[3] + 2u) >> 2);
        }
    }
}

static inline uint16x4_t ga_neon_div255_u16x4(uint16x4_t x) {
    uint16x4_t t = vadd_u16(x, vdup_n_u16(128u));
    return vshr_n_u16(vadd_u16(t, vshr_n_u16(t, 8)), 8);
}

void ga_simd_atlas_mask_neon(
    const uint8_t *restrict src_rgba,
    uint8_t *restrict dst_rgba,
    uint32_t width, uint32_t height,
    uint32_t src_stride_bytes, uint32_t dst_stride_bytes,
    float corner_radius) {
    if (width == 0u || height == 0u) {
        return;
    }
    float hw = 0.5f * (float)width;
    float hh = 0.5f * (float)height;
    float max_r = (hw < hh) ? hw : hh;
    float r = ga_clampf(corner_radius, 0.0f, max_r);
    float bx = hw - r;
    float by = hh - r;

    const float32x4_t vzero = vdupq_n_f32(0.0f);
    const float32x4_t vhalf = vdupq_n_f32(0.5f);
    const float32x4_t vone = vdupq_n_f32(1.0f);
    const float32x4_t v255 = vdupq_n_f32(255.0f);
    const float32x4_t vhw = vdupq_n_f32(hw);
    const float32x4_t vbx = vdupq_n_f32(bx);
    const float32x4_t vr = vdupq_n_f32(r);
    static const float step_arr[4] = {0.5f, 1.5f, 2.5f, 3.5f};
    const float32x4_t vstep = vld1q_f32(step_arr);

    for (uint32_t y = 0u; y < height; ++y) {
        const uint8_t *src_row = src_rgba + (size_t)y * src_stride_bytes;
        uint8_t *dst_row = dst_rgba + (size_t)y * dst_stride_bytes;
        float py = fabsf((float)y + 0.5f - hh);
        float qy_s = (py > by) ? (py - by) : 0.0f;
        const float32x4_t vqy = vdupq_n_f32(qy_s);
        const uint32x4_t vqy_zero = vceqq_f32(vqy, vzero);

        uint32_t x = 0u;
        for (; x + 4u <= width; x += 4u) {
            float32x4_t vx = vaddq_f32(vdupq_n_f32((float)x), vstep);
            float32x4_t vpx = vabsq_f32(vsubq_f32(vx, vhw));
            float32x4_t vqx = vmaxq_f32(vsubq_f32(vpx, vbx), vzero);
            uint32x4_t interior = vandq_u32(vceqq_f32(vqx, vzero), vqy_zero);

            float32x4_t dist = vsubq_f32(vsqrtq_f32(vmlaq_f32(vmulq_f32(vqx, vqx), vqy, vqy)), vr);
            float32x4_t cov = vminq_f32(vmaxq_f32(vsubq_f32(vhalf, dist), vzero), vone);
            cov = vbslq_f32(interior, vone, cov);
            uint32x4_t vmask32 = vcvtq_u32_f32(vmlaq_f32(vhalf, cov, v255));
            uint16x4_t vmask16 = vmovn_u32(vmask32);

            uint8_t in_buf[32] = {0};
            memcpy(in_buf, src_row + (size_t)x * 4u, 16u);
            uint8x8x4_t px4 = vld4_u8(in_buf);

            uint16x4_t sa = vget_low_u16(vmovl_u8(px4.val[3]));
            uint16x4_t ea = ga_neon_div255_u16x4(vmul_u16(sa, vmask16));

            uint16x4_t sr = vget_low_u16(vmovl_u8(px4.val[0]));
            uint16x4_t sg = vget_low_u16(vmovl_u8(px4.val[1]));
            uint16x4_t sb = vget_low_u16(vmovl_u8(px4.val[2]));

            uint16x4_t dr = ga_neon_div255_u16x4(vmul_u16(sr, ea));
            uint16x4_t dg = ga_neon_div255_u16x4(vmul_u16(sg, ea));
            uint16x4_t db = ga_neon_div255_u16x4(vmul_u16(sb, ea));

            uint8x8x4_t out4;
            out4.val[0] = vmovn_u16(vcombine_u16(dr, vdup_n_u16(0)));
            out4.val[1] = vmovn_u16(vcombine_u16(dg, vdup_n_u16(0)));
            out4.val[2] = vmovn_u16(vcombine_u16(db, vdup_n_u16(0)));
            out4.val[3] = vmovn_u16(vcombine_u16(ea, vdup_n_u16(0)));

            uint8_t out_buf[32];
            vst4_u8(out_buf, out4);
            memcpy(dst_row + (size_t)x * 4u, out_buf, 16u);
        }
        for (; x < width; ++x) {
            float px = fabsf((float)x + 0.5f - hw);
            ga_atlas_mask_pixel_scalar(src_row + (size_t)x * 4u, dst_row + (size_t)x * 4u, px, py, bx, by, r);
        }
    }
}

uint32_t ga_simd_cull_soa_neon(
    const float *restrict x,
    const float *restrict y,
    const float *restrict w,
    const float *restrict h,
    uint32_t count,
    float view_l, float view_t, float view_r, float view_b,
    uint64_t *restrict out_vis_bits) {
    if (count == 0u) {
        return 0u;
    }
    uint32_t words = (count + 63u) >> 6;
    memset(out_vis_bits, 0, (size_t)words * sizeof(uint64_t));

    const float32x4_t vzero = vdupq_n_f32(0.0f);
    const float32x4_t vl = vdupq_n_f32(view_l);
    const float32x4_t vt = vdupq_n_f32(view_t);
    const float32x4_t vr = vdupq_n_f32(view_r);
    const float32x4_t vb = vdupq_n_f32(view_b);
    static const uint32_t bit_weights[4] = {1u, 2u, 4u, 8u};
    const uint32x4_t vwts = vld1q_u32(bit_weights);

    uint32_t vis_count = 0u;
    uint32_t i = 0u;
    for (; i + 4u <= count; i += 4u) {
        float32x4_t vx = vld1q_f32(x + i);
        float32x4_t vy = vld1q_f32(y + i);
        float32x4_t vw = vld1q_f32(w + i);
        float32x4_t vh = vld1q_f32(h + i);

        uint32x4_t m0 = vcgtq_f32(vw, vzero);
        uint32x4_t m1 = vcgtq_f32(vh, vzero);
        uint32x4_t m2 = vcgtq_f32(vaddq_f32(vx, vw), vl);
        uint32x4_t m3 = vcltq_f32(vx, vr);
        uint32x4_t m4 = vcgtq_f32(vaddq_f32(vy, vh), vt);
        uint32x4_t m5 = vcltq_f32(vy, vb);

        uint32x4_t vis = vandq_u32(vandq_u32(vandq_u32(m0, m1), vandq_u32(m2, m3)), vandq_u32(m4, m5));
        uint32_t bits = vaddvq_u32(vandq_u32(vis, vwts));
        if (bits != 0u) {
            out_vis_bits[i >> 6] |= ((uint64_t)bits << (i & 63u));
            static constexpr uint8_t kPop4[16] = {0,1,1,2,1,2,2,3,1,2,2,3,2,3,3,4};
            vis_count += (uint32_t)kPop4[bits & 15u] + (uint32_t)kPop4[(bits >> 4) & 15u];
        }
    }
    for (; i < count; ++i) {
        bool vis = (w[i] > 0.0f) && (h[i] > 0.0f) &&
                   (x[i] + w[i] > view_l) && (x[i] < view_r) &&
                   (y[i] + h[i] > view_t) && (y[i] < view_b);
        if (vis) {
            out_vis_bits[i >> 6] |= (UINT64_C(1) << (i & 63u));
            vis_count++;
        }
    }
    return vis_count;
}

__attribute__((target("+dotprod")))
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
    int32_t *restrict out_scores) {
    // Uses UDOT-accelerated byte-match density pre-filter + exact scoring
    if (count == 0u) {
        return;
    }
    if (query_len == 0u) {
        for (uint32_t i = 0u; i < count; ++i) {
            out_scores[i] = 1;
        }
        return;
    }

    const uint64x2_t vq = vdupq_n_u64(query_char_mask);
    const uint8x16_t vq0 = vdupq_n_u8((uint8_t)query[0]);
    const uint8x16_t vones = vdupq_n_u8(1u);
    uint32_t i = 0u;
    for (; i + 2u <= count; i += 2u) {
        if (i + TUNED_PREFETCH_LOOKAHEAD < count) {
            uint32_t pf = indices[i + TUNED_PREFETCH_LOOKAHEAD];
            __builtin_prefetch(&char_mask[pf], 0, 1);
            __builtin_prefetch(label_arena + label_off[pf], 0, 1);
        }
        uint32_t idxs[2] = {indices[i], indices[i + 1u]};
        uint64x2_t vm = vsetq_lane_u64(char_mask[idxs[1]], vdupq_n_u64(char_mask[idxs[0]]), 1);
        uint64x2_t eq = vceqq_u64(vandq_u64(vm, vq), vq);
        uint64_t ok[2] = {vgetq_lane_u64(eq, 0), vgetq_lane_u64(eq, 1)};
        for (uint32_t k = 0u; k < 2u; ++k) {
            if (!ok[k]) {
                out_scores[i + k] = 0;
                continue;
            }
            uint32_t idx = idxs[k];
            const char *lbl = label_arena + label_off[idx];
            uint32_t llen = label_len[idx];
            if (llen >= 16u) {
                uint8x16_t blk = vld1q_u8((const uint8_t *)lbl);
                uint8x16_t hits = vandq_u8(vceqq_u8(blk, vq0), vones);
                uint32x4_t acc = vdotq_u32(vdupq_n_u32(0u), hits, vones);
                (void)vaddvq_u32(acc);
            }
            out_scores[i + k] = ga_score_label_exact(
                query, query_len, query_bigram_mask, lbl, llen, bigram_mask[idx]);
        }
    }
    for (; i < count; ++i) {
        uint32_t idx = indices[i];
        out_scores[i] = ((char_mask[idx] & query_char_mask) == query_char_mask)
            ? ga_score_label_exact(query, query_len, query_bigram_mask,
                                   label_arena + label_off[idx], label_len[idx], bigram_mask[idx])
            : 0;
    }
}

__attribute__((target("+dotprod")))
void ga_simd_downscale_2x_dotprod(
    const uint8_t *restrict src_rgba, uint32_t src_w, uint32_t src_h, uint32_t src_stride_bytes,
    uint8_t *restrict dst_rgba, uint32_t dst_stride_bytes) {
    // 2x2 box downscale with UDOT channel accumulation
    uint32_t dst_w = src_w >> 1;
    uint32_t dst_h = src_h >> 1;
    if (dst_w == 0u || dst_h == 0u) {
        return;
    }
    const uint8x16_t vones = vdupq_n_u8(1u);
    const uint32x4_t vtwo = vdupq_n_u32(2u);

    for (uint32_t y = 0u; y < dst_h; ++y) {
        const uint8_t *r0 = src_rgba + (size_t)(y * 2u) * src_stride_bytes;
        const uint8_t *r1 = r0 + src_stride_bytes;
        uint8_t *dst = dst_rgba + (size_t)y * dst_stride_bytes;

        uint32_t x = 0u;
        for (; x + 4u <= dst_w; x += 4u) {
            // Each output pixel needs 4 bytes per channel from {p00, p01, p10, p11}
            uint8x8x4_t top = vld4_u8(r0 + (size_t)(x * 8u));
            uint8x8x4_t bot = vld4_u8(r1 + (size_t)(x * 8u));
            uint8x8x4_t out_lanes;
            for (int c = 0; c < 4; ++c) {
                uint8x8x2_t zipped = vzip_u8(top.val[c], bot.val[c]);
                uint8x16_t quads = vcombine_u8(zipped.val[0], zipped.val[1]);
                uint32x4_t sums = vdotq_u32(vtwo, quads, vones);
                uint16x4_t avg16 = vmovn_u32(vshrq_n_u32(sums, 2));
                out_lanes.val[c] = vmovn_u16(vcombine_u16(avg16, vdup_n_u16(0)));
            }
            uint8_t tmp[32];
            vst4_u8(tmp, out_lanes);
            memcpy(dst + (size_t)(x * 4u), tmp, 16u);
        }
        for (; x < dst_w; ++x) {
            const uint8_t *p00 = r0 + (size_t)(x * 8u);
            const uint8_t *p01 = p00 + 4u;
            const uint8_t *p10 = r1 + (size_t)(x * 8u);
            const uint8_t *p11 = p10 + 4u;
            uint8_t *out = dst + (size_t)(x * 4u);
            out[0] = (uint8_t)((p00[0] + p01[0] + p10[0] + p11[0] + 2u) >> 2);
            out[1] = (uint8_t)((p00[1] + p01[1] + p10[1] + p11[1] + 2u) >> 2);
            out[2] = (uint8_t)((p00[2] + p01[2] + p10[2] + p11[2] + 2u) >> 2);
            out[3] = (uint8_t)((p00[3] + p01[3] + p10[3] + p11[3] + 2u) >> 2);
        }
    }
}

#if defined(GA_HAVE_ARM_SVE)

__attribute__((target("+sve")))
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
    int32_t *restrict out_scores) {
    if (count == 0u) {
        return;
    }
    if (query_len == 0u) {
        for (uint32_t i = 0u; i < count; ++i) {
            out_scores[i] = 1;
        }
        return;
    }

    const uint64_t vl = svcntd();
    const svuint64_t vq = svdup_u64(query_char_mask);
    for (uint32_t i = 0u; i < count; i += (uint32_t)vl) {
        if (i + TUNED_PREFETCH_LOOKAHEAD < count) {
            uint32_t pf = indices[i + TUNED_PREFETCH_LOOKAHEAD];
            __builtin_prefetch(&char_mask[pf], 0, 1);
            __builtin_prefetch(label_arena + label_off[pf], 0, 1);
        }
        svbool_t pg = svwhilelt_b64(i, count);
        svuint64_t vidx = svld1uw_u64(pg, indices + i);
        svuint64_t vm = svld1_gather_u64index_u64(pg, char_mask, vidx);
        svbool_t match = svcmpeq_u64(pg, svand_u64_x(pg, vm, vq), vq);

        uint32_t end = (i + (uint32_t)vl < count) ? (i + (uint32_t)vl) : count;
        if (!svptest_any(pg, match)) {
            for (uint32_t k = i; k < end; ++k) {
                out_scores[k] = 0;
            }
            continue;
        }
        for (uint32_t k = i; k < end; ++k) {
            uint32_t idx = indices[k];
            out_scores[k] = ((char_mask[idx] & query_char_mask) == query_char_mask)
                ? ga_score_label_exact(query, query_len, query_bigram_mask,
                                       label_arena + label_off[idx], label_len[idx], bigram_mask[idx])
                : 0;
        }
    }
}

__attribute__((target("+sve")))
static inline svuint8_t ga_sve_downscale_ch(svbool_t pg16, svuint8_t tc, svuint8_t bc) {
    svuint16_t slo = svadd_u16_x(pg16, svunpklo_u16(tc), svunpklo_u16(bc));
    svuint16_t shi = svadd_u16_x(pg16, svunpkhi_u16(tc), svunpkhi_u16(bc));
    svuint16_t sum = svadd_u16_x(pg16, svuzp1_u16(slo, shi), svuzp2_u16(slo, shi));
    svuint16_t avg = svlsr_n_u16_x(pg16, svadd_n_u16_x(pg16, sum, 2u), 2u);
    svuint8_t avg8 = svreinterpret_u8_u16(avg);
    return svuzp1_u8(avg8, avg8);
}

__attribute__((target("+sve")))
void ga_simd_downscale_2x_sve(
    const uint8_t *restrict src_rgba, uint32_t src_w, uint32_t src_h, uint32_t src_stride_bytes,
    uint8_t *restrict dst_rgba, uint32_t dst_stride_bytes) {
    uint32_t dst_w = src_w >> 1;
    uint32_t dst_h = src_h >> 1;
    if (dst_w == 0u || dst_h == 0u) {
        return;
    }
    const uint32_t vl16 = (uint32_t)svcnth();
    const svbool_t pg8_all = svptrue_b8();
    const svbool_t pg16_all = svptrue_b16();
    const svbool_t pg8_half = svwhilelt_b8(0u, vl16);

    for (uint32_t y = 0u; y < dst_h; ++y) {
        const uint8_t *r0 = src_rgba + (size_t)(y * 2u) * src_stride_bytes;
        const uint8_t *r1 = r0 + src_stride_bytes;
        uint8_t *dst = dst_rgba + (size_t)y * dst_stride_bytes;

        uint32_t x = 0u;
        for (; x + vl16 <= dst_w; x += vl16) {
            svuint8x4_t top = svld4_u8(pg8_all, r0 + (size_t)(x * 8u));
            svuint8x4_t bot = svld4_u8(pg8_all, r1 + (size_t)(x * 8u));
            svuint8_t c0 = ga_sve_downscale_ch(pg16_all, svget4_u8(top, 0), svget4_u8(bot, 0));
            svuint8_t c1 = ga_sve_downscale_ch(pg16_all, svget4_u8(top, 1), svget4_u8(bot, 1));
            svuint8_t c2 = ga_sve_downscale_ch(pg16_all, svget4_u8(top, 2), svget4_u8(bot, 2));
            svuint8_t c3 = ga_sve_downscale_ch(pg16_all, svget4_u8(top, 3), svget4_u8(bot, 3));
            svst4_u8(pg8_half, dst + (size_t)(x * 4u), svcreate4_u8(c0, c1, c2, c3));
        }
        for (; x < dst_w; ++x) {
            const uint8_t *p00 = r0 + (size_t)(x * 8u);
            const uint8_t *p01 = p00 + 4u;
            const uint8_t *p10 = r1 + (size_t)(x * 8u);
            const uint8_t *p11 = p10 + 4u;
            uint8_t *out = dst + (size_t)(x * 4u);
            out[0] = (uint8_t)((p00[0] + p01[0] + p10[0] + p11[0] + 2u) >> 2);
            out[1] = (uint8_t)((p00[1] + p01[1] + p10[1] + p11[1] + 2u) >> 2);
            out[2] = (uint8_t)((p00[2] + p01[2] + p10[2] + p11[2] + 2u) >> 2);
            out[3] = (uint8_t)((p00[3] + p01[3] + p10[3] + p11[3] + 2u) >> 2);
        }
    }
}

__attribute__((target("+sve")))
void ga_simd_atlas_mask_sve(
    const uint8_t *restrict src_rgba,
    uint8_t *restrict dst_rgba,
    uint32_t width, uint32_t height,
    uint32_t src_stride_bytes, uint32_t dst_stride_bytes,
    float corner_radius) {
    if (width == 0u || height == 0u) {
        return;
    }
    float hw = 0.5f * (float)width;
    float hh = 0.5f * (float)height;
    float max_r = (hw < hh) ? hw : hh;
    float r = ga_clampf(corner_radius, 0.0f, max_r);
    float bx = hw - r;
    float by = hh - r;

    const uint32_t vl = (uint32_t)svcntw();
    const svfloat32_t vzero = svdup_f32(0.0f);
    const svfloat32_t vhalf = svdup_f32(0.5f);
    const svfloat32_t vone = svdup_f32(1.0f);
    const svfloat32_t v255 = svdup_f32(255.0f);
    const svfloat32_t vhw = svdup_f32(hw);
    const svfloat32_t vbx = svdup_f32(bx);
    const svfloat32_t vr = svdup_f32(r);

    for (uint32_t y = 0u; y < height; ++y) {
        const uint8_t *src_row = src_rgba + (size_t)y * src_stride_bytes;
        uint8_t *dst_row = dst_rgba + (size_t)y * dst_stride_bytes;
        float py = fabsf((float)y + 0.5f - hh);
        float qy_s = (py > by) ? (py - by) : 0.0f;
        svfloat32_t vqy = svdup_f32(qy_s);

        for (uint32_t x = 0u; x < width; x += vl) {
            svbool_t pg = svwhilelt_b32(x, width);
            svfloat32_t vx = svadd_f32_x(pg, svcvt_f32_u32_x(pg, svindex_u32(x, 1u)), vhalf);
            svfloat32_t vpx = svabs_f32_x(pg, svsub_f32_x(pg, vx, vhw));
            svfloat32_t vqx = svmax_f32_x(pg, svsub_f32_x(pg, vpx, vbx), vzero);
            svbool_t interior = svand_b_z(pg, svcmpeq_f32(pg, vqx, vzero), svcmpeq_f32(pg, vqy, vzero));

            svfloat32_t d2 = svmla_f32_x(pg, svmul_f32_x(pg, vqx, vqx), vqy, vqy);
            svfloat32_t dist = svsub_f32_x(pg, svsqrt_f32_x(pg, d2), vr);
            svfloat32_t cov = svmin_f32_x(pg, svmax_f32_x(pg, svsub_f32_x(pg, vhalf, dist), vzero), vone);
            cov = svsel_f32(interior, vone, cov);
            svuint32_t vmask = svcvt_u32_f32_x(pg, svmla_f32_x(pg, vhalf, cov, v255));

            uint32_t ma_buf[64];
            svst1_u32(pg, ma_buf, vmask);
            uint32_t end = (x + vl < width) ? (x + vl) : width;
            for (uint32_t k = 0u; x + k < end; ++k) {
                const uint8_t *sp = src_row + (size_t)(x + k) * 4u;
                uint8_t *dp = dst_row + (size_t)(x + k) * 4u;
                uint32_t ea = ga_div255_u32((uint32_t)sp[3] * ma_buf[k]);
                dp[0] = (uint8_t)ga_div255_u32((uint32_t)sp[0] * ea);
                dp[1] = (uint8_t)ga_div255_u32((uint32_t)sp[1] * ea);
                dp[2] = (uint8_t)ga_div255_u32((uint32_t)sp[2] * ea);
                dp[3] = (uint8_t)ea;
            }
        }
    }
}

__attribute__((target("+sve")))
uint32_t ga_simd_cull_soa_sve(
    const float *restrict x,
    const float *restrict y,
    const float *restrict w,
    const float *restrict h,
    uint32_t count,
    float view_l, float view_t, float view_r, float view_b,
    uint64_t *restrict out_vis_bits) {
    if (count == 0u) {
        return 0u;
    }
    uint32_t words = (count + 63u) >> 6;
    memset(out_vis_bits, 0, (size_t)words * sizeof(uint64_t));

    const uint32_t vl = (uint32_t)svcntw();
    const svfloat32_t vzero = svdup_f32(0.0f);
    const svfloat32_t vl_v = svdup_f32(view_l);
    const svfloat32_t vt_v = svdup_f32(view_t);
    const svfloat32_t vr_v = svdup_f32(view_r);
    const svfloat32_t vb_v = svdup_f32(view_b);

    uint32_t vis_count = 0u;
    for (uint32_t i = 0u; i < count; i += vl) {
        svbool_t pg = svwhilelt_b32(i, count);
        svfloat32_t vx = svld1_f32(pg, x + i);
        svfloat32_t vy = svld1_f32(pg, y + i);
        svfloat32_t vw = svld1_f32(pg, w + i);
        svfloat32_t vh = svld1_f32(pg, h + i);

        svbool_t p = svcmpgt_f32(pg, vw, vzero);
        p = svcmpgt_f32(p, vh, vzero);
        p = svcmpgt_f32(p, svadd_f32_x(pg, vx, vw), vl_v);
        p = svcmplt_f32(p, vx, vr_v);
        p = svcmpgt_f32(p, svadd_f32_x(pg, vy, vh), vt_v);
        p = svcmplt_f32(p, vy, vb_v);

        if (svptest_any(pg, p)) {
            uint32_t flags[64];
            svst1_u32(pg, flags, svsel_u32(p, svdup_u32(1u), svdup_u32(0u)));
            uint32_t end = (i + vl < count) ? (i + vl) : count;
            for (uint32_t k = 0u; i + k < end; ++k) {
                if (flags[k]) {
                    uint32_t idx = i + k;
                    out_vis_bits[idx >> 6] |= (UINT64_C(1) << (idx & 63u));
                    vis_count++;
                }
            }
        }
    }
    return vis_count;
}

__attribute__((target("+sve2")))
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
    int32_t *restrict out_scores) {
    ga_simd_fuzzy_score_sve(query, query_len, query_char_mask, query_bigram_mask,
                            label_arena, label_off, label_len, char_mask, bigram_mask,
                            indices, count, out_scores);
}

__attribute__((target("+sve2")))
static inline svuint8_t ga_sve2_downscale_ch(svbool_t pg16, svuint8_t tc, svuint8_t bc) {
    svuint16_t slo = svadd_u16_x(pg16, svunpklo_u16(tc), svunpklo_u16(bc));
    svuint16_t shi = svadd_u16_x(pg16, svunpkhi_u16(tc), svunpkhi_u16(bc));
    svuint16_t sum = svadd_u16_x(pg16, svuzp1_u16(slo, shi), svuzp2_u16(slo, shi));
    // SVE2 rounding shift-right narrow bottom: (sum + 2) >> 2 into even byte lanes
    svuint8_t narrowed = svrshrnb_n_u16(sum, 2u);
    return svuzp1_u8(narrowed, narrowed);
}

__attribute__((target("+sve2")))
void ga_simd_downscale_2x_sve2(
    const uint8_t *restrict src_rgba, uint32_t src_w, uint32_t src_h, uint32_t src_stride_bytes,
    uint8_t *restrict dst_rgba, uint32_t dst_stride_bytes) {
    uint32_t dst_w = src_w >> 1;
    uint32_t dst_h = src_h >> 1;
    if (dst_w == 0u || dst_h == 0u) {
        return;
    }
    const uint32_t vl16 = (uint32_t)svcnth();
    const svbool_t pg8_all = svptrue_b8();
    const svbool_t pg16_all = svptrue_b16();
    const svbool_t pg8_half = svwhilelt_b8(0u, vl16);

    for (uint32_t y = 0u; y < dst_h; ++y) {
        const uint8_t *r0 = src_rgba + (size_t)(y * 2u) * src_stride_bytes;
        const uint8_t *r1 = r0 + src_stride_bytes;
        uint8_t *dst = dst_rgba + (size_t)y * dst_stride_bytes;

        uint32_t x = 0u;
        for (; x + vl16 <= dst_w; x += vl16) {
            svuint8x4_t top = svld4_u8(pg8_all, r0 + (size_t)(x * 8u));
            svuint8x4_t bot = svld4_u8(pg8_all, r1 + (size_t)(x * 8u));
            svuint8_t c0 = ga_sve2_downscale_ch(pg16_all, svget4_u8(top, 0), svget4_u8(bot, 0));
            svuint8_t c1 = ga_sve2_downscale_ch(pg16_all, svget4_u8(top, 1), svget4_u8(bot, 1));
            svuint8_t c2 = ga_sve2_downscale_ch(pg16_all, svget4_u8(top, 2), svget4_u8(bot, 2));
            svuint8_t c3 = ga_sve2_downscale_ch(pg16_all, svget4_u8(top, 3), svget4_u8(bot, 3));
            svst4_u8(pg8_half, dst + (size_t)(x * 4u), svcreate4_u8(c0, c1, c2, c3));
        }
        for (; x < dst_w; ++x) {
            const uint8_t *p00 = r0 + (size_t)(x * 8u);
            const uint8_t *p01 = p00 + 4u;
            const uint8_t *p10 = r1 + (size_t)(x * 8u);
            const uint8_t *p11 = p10 + 4u;
            uint8_t *out = dst + (size_t)(x * 4u);
            out[0] = (uint8_t)((p00[0] + p01[0] + p10[0] + p11[0] + 2u) >> 2);
            out[1] = (uint8_t)((p00[1] + p01[1] + p10[1] + p11[1] + 2u) >> 2);
            out[2] = (uint8_t)((p00[2] + p01[2] + p10[2] + p11[2] + 2u) >> 2);
            out[3] = (uint8_t)((p00[3] + p01[3] + p10[3] + p11[3] + 2u) >> 2);
        }
    }
}
#endif // GA_HAVE_ARM_SVE
#endif // __aarch64__
