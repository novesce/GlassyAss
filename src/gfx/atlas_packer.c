// SPDX-License-Identifier: GPL-3.0-only
// Pure C23 Texture Atlas Packer, ASTC/ETC2 Encoders, Staging Queue, Mmap Cache,
// and Embedded Native Bitmap/SDF Glyph Rasterizer.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "atlas_packer.h"

#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

// ---------------------------------------------------------------------------
// 1. Utility & Format Metadata
// ---------------------------------------------------------------------------

GA_NODISCARD uint64_t ga_atlas_fnv1a64(const void *data, size_t len) GA_REPRODUCIBLE {
    const uint8_t *p = (const uint8_t *)data;
    uint64_t h = 14695981039346656037ull;
    for (size_t i = 0; i < len; ++i) {
        h ^= (uint64_t)p[i];
        h *= 1099511628211ull;
    }
    return h;
}

void ga_tex_format_block_dim(enum ga_tex_format fmt,
                             uint32_t *out_bw,
                             uint32_t *out_bh,
                             uint32_t *out_bpb) {
    uint32_t bw = 1u, bh = 1u, bpb = 4u;
    switch (fmt) {
    case GA_TEX_ASTC_4x4:  bw = 4u; bh = 4u; bpb = 16u; break;
    case GA_TEX_ASTC_6x6:  bw = 6u; bh = 6u; bpb = 16u; break;
    case GA_TEX_ASTC_8x8:  bw = 8u; bh = 8u; bpb = 16u; break;
    case GA_TEX_ETC2_RGBA: bw = 4u; bh = 4u; bpb = 16u; break;
    case GA_TEX_RGBA8888:
    default:               bw = 1u; bh = 1u; bpb = 4u;  break;
    }
    if (out_bw) *out_bw = bw;
    if (out_bh) *out_bh = bh;
    if (out_bpb) *out_bpb = bpb;
}

static inline uint32_t ga_align_up(uint32_t v, uint32_t a) {
    if (a <= 1u) return v;
    return ((v + a - 1u) / a) * a;
}

static inline uint8_t ga_clamp_u8(int32_t v) {
    if (v < 0) return 0u;
    if (v > 255) return 255u;
    return (uint8_t)v;
}

static inline void ga_sample_rgba_clamped(const uint8_t *rgba,
                                          uint32_t stride_bytes,
                                          uint32_t img_w,
                                          uint32_t img_h,
                                          uint32_t x,
                                          uint32_t y,
                                          uint8_t out[4]) {
    uint32_t cx = (x < img_w) ? x : (img_w > 0u ? img_w - 1u : 0u);
    uint32_t cy = (y < img_h) ? y : (img_h > 0u ? img_h - 1u : 0u);
    const uint8_t *p = rgba + (size_t)cy * stride_bytes + (size_t)cx * 4u;
    out[0] = p[0];
    out[1] = p[1];
    out[2] = p[2];
    out[3] = p[3];
}

// ---------------------------------------------------------------------------
// 2. Pure C23 ASTC (4x4, 6x6, 8x8) Encoder & Decoder
//    - Emits valid 128-bit 2D LDR void-extent blocks when uniform.
//    - Otherwise emits valid 128-bit 1-partition CEM=12 (LDR RGBA direct)
//      blocks with 4x4 2-bit weight grid (block_mode = 0x042).
// ---------------------------------------------------------------------------

static inline void ga_set_bits_le128(uint64_t *lo, uint64_t *hi, uint32_t bit_pos, uint32_t nbits, uint64_t val) {
    uint64_t mask = (nbits >= 64u) ? ~0ull : ((1ull << nbits) - 1ull);
    val &= mask;
    if (bit_pos < 64u) {
        *lo |= (val << bit_pos);
        if (bit_pos + nbits > 64u) {
            *hi |= (val >> (64u - bit_pos));
        }
    } else {
        *hi |= (val << (bit_pos - 64u));
    }
}

static inline uint64_t ga_get_bits_le128(uint64_t lo, uint64_t hi, uint32_t bit_pos, uint32_t nbits) {
    uint64_t mask = (nbits >= 64u) ? ~0ull : ((1ull << nbits) - 1ull);
    if (bit_pos < 64u) {
        uint64_t v = lo >> bit_pos;
        if (bit_pos + nbits > 64u) {
            v |= (hi << (64u - bit_pos));
        }
        return v & mask;
    }
    return (hi >> (bit_pos - 64u)) & mask;
}

static inline void ga_store_le64(uint8_t *dst, uint64_t v) {
    for (int i = 0; i < 8; ++i) dst[i] = (uint8_t)((v >> (i * 8)) & 0xFFu);
}

static inline uint64_t ga_load_le64(const uint8_t *src) {
    uint64_t v = 0;
    for (int i = 0; i < 8; ++i) v |= ((uint64_t)src[i]) << (i * 8);
    return v;
}

void ga_encode_astc_block(const uint8_t *rgba,
                          uint32_t stride_bytes,
                          uint32_t img_w,
                          uint32_t img_h,
                          uint32_t bx,
                          uint32_t by,
                          uint32_t block_w,
                          uint32_t block_h,
                          uint8_t out_block[16]) {
    if (block_w == 0u) block_w = 4u;
    if (block_h == 0u) block_h = 4u;

    uint8_t min_c[4] = {255u, 255u, 255u, 255u};
    uint8_t max_c[4] = {0u, 0u, 0u, 0u};
    uint32_t sum_c[4] = {0u, 0u, 0u, 0u};
    uint32_t count = block_w * block_h;

    for (uint32_t py = 0; py < block_h; ++py) {
        for (uint32_t px = 0; px < block_w; ++px) {
            uint8_t p[4];
            ga_sample_rgba_clamped(rgba, stride_bytes, img_w, img_h, bx + px, by + py, p);
            for (int c = 0; c < 4; ++c) {
                if (p[c] < min_c[c]) min_c[c] = p[c];
                if (p[c] > max_c[c]) max_c[c] = p[c];
                sum_c[c] += p[c];
            }
        }
    }

    // Check uniformity (<= 1 LSB spread across all channels) -> ASTC 2D LDR Void-Extent block
    uint32_t spread = 0u;
    for (int c = 0; c < 4; ++c) {
        uint32_t d = (uint32_t)max_c[c] - (uint32_t)min_c[c];
        if (d > spread) spread = d;
    }

    if (spread <= 1u) {
        uint64_t lo = 0xFFFFFFFFFFFFFDFCull;
        uint64_t hi = 0ull;
        for (int c = 0; c < 4; ++c) {
            uint32_t avg = (sum_c[c] + count / 2u) / count;
            uint16_t u16 = (uint16_t)(avg * 257u);
            hi |= ((uint64_t)u16) << (c * 16);
        }
        ga_store_le64(out_block, lo);
        ga_store_le64(out_block + 8, hi);
        return;
    }

    // Non-uniform block: 1 partition, CEM=12 (LDR RGBA direct), 4x4 2-bit weight grid.
    // Block mode 0x042: D=0, H=0, B=00 (N=4), A=10 (M=4), R0=0, layout=00, R2R1=10 => R=4 (range 0..3).
    uint64_t lo = 0ull;
    uint64_t hi = 0ull;
    ga_set_bits_le128(&lo, &hi, 0u, 11u, 0x042ull);
    ga_set_bits_le128(&lo, &hi, 11u, 2u, 0ull);   // 1 partition (part_count - 1 = 0)
    ga_set_bits_le128(&lo, &hi, 13u, 4u, 12ull);  // CEM = 12 (LDR RGBA direct)

    // Since min_c[c] <= max_c[c] for all c, min_c[0]+min_c[1]+min_c[2] <= max_c[0]+max_c[1]+max_c[2],
    // so blue-contraction is never triggered and linear interpolation applies directly.
    ga_set_bits_le128(&lo, &hi, 17u, 8u, min_c[0]);
    ga_set_bits_le128(&lo, &hi, 25u, 8u, max_c[0]);
    ga_set_bits_le128(&lo, &hi, 33u, 8u, min_c[1]);
    ga_set_bits_le128(&lo, &hi, 41u, 8u, max_c[1]);
    ga_set_bits_le128(&lo, &hi, 49u, 8u, min_c[2]);
    ga_set_bits_le128(&lo, &hi, 57u, 8u, max_c[2]);
    ga_set_bits_le128(&lo, &hi, 65u, 8u, min_c[3]);
    ga_set_bits_le128(&lo, &hi, 73u, 8u, max_c[3]);

    // Compute projection direction vector from min_c to max_c
    int32_t dir[4] = {
        (int32_t)max_c[0] - (int32_t)min_c[0],
        (int32_t)max_c[1] - (int32_t)min_c[1],
        (int32_t)max_c[2] - (int32_t)min_c[2],
        (int32_t)max_c[3] - (int32_t)min_c[3],
    };
    int32_t dir_len2 = dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2] + dir[3] * dir[3];
    if (dir_len2 <= 0) dir_len2 = 1;

    // Sample 4x4 weight grid across the block footprint and write weights bit-reversed at bits [127:96].
    for (uint32_t gy = 0; gy < 4u; ++gy) {
        uint32_t py = (block_h > 1u) ? ((gy * (block_h - 1u) + 1u) / 3u) : 0u;
        for (uint32_t gx = 0; gx < 4u; ++gx) {
            uint32_t px = (block_w > 1u) ? ((gx * (block_w - 1u) + 1u) / 3u) : 0u;
            uint8_t p[4];
            ga_sample_rgba_clamped(rgba, stride_bytes, img_w, img_h, bx + px, by + py, p);

            int32_t dot = ((int32_t)p[0] - (int32_t)min_c[0]) * dir[0]
                        + ((int32_t)p[1] - (int32_t)min_c[1]) * dir[1]
                        + ((int32_t)p[2] - (int32_t)min_c[2]) * dir[2]
                        + ((int32_t)p[3] - (int32_t)min_c[3]) * dir[3];
            int32_t q = (dot * 3 + (dir_len2 / 2)) / dir_len2;
            if (q < 0) q = 0;
            if (q > 3) q = 3;

            uint32_t idx = gy * 4u + gx;
            uint32_t b0 = (uint32_t)(q & 1);
            uint32_t b1 = (uint32_t)((q >> 1) & 1);
            // Bit-reversed placement into bits [127:96]
            uint32_t pos0 = 127u - (idx * 2u);
            uint32_t pos1 = 126u - (idx * 2u);
            ga_set_bits_le128(&lo, &hi, pos0, 1u, b0);
            ga_set_bits_le128(&lo, &hi, pos1, 1u, b1);
        }
    }

    ga_store_le64(out_block, lo);
    ga_store_le64(out_block + 8, hi);
}

void ga_decode_astc_block(const uint8_t block[16],
                          uint32_t block_w,
                          uint32_t block_h,
                          uint8_t *out_rgba,
                          uint32_t out_stride_bytes) {
    if (block_w == 0u) block_w = 4u;
    if (block_h == 0u) block_h = 4u;

    uint64_t lo = ga_load_le64(block);
    uint64_t hi = ga_load_le64(block + 8);

    // Check 2D void-extent block (bits [8:0] == 0x1FC)
    if ((lo & 0x1FFull) == 0x1FCull) {
        uint8_t c[4];
        for (int i = 0; i < 4; ++i) {
            uint16_t u16 = (uint16_t)((hi >> (i * 16)) & 0xFFFFu);
            c[i] = (uint8_t)(u16 >> 8);
        }
        for (uint32_t y = 0; y < block_h; ++y) {
            uint8_t *row = out_rgba + (size_t)y * out_stride_bytes;
            for (uint32_t x = 0; x < block_w; ++x) {
                row[x * 4u + 0u] = c[0];
                row[x * 4u + 1u] = c[1];
                row[x * 4u + 2u] = c[2];
                row[x * 4u + 3u] = c[3];
            }
        }
        return;
    }

    // Decode our CEM=12 4x4 2-bit weight grid block
    uint8_t c0[4] = {
        (uint8_t)ga_get_bits_le128(lo, hi, 17u, 8u),
        (uint8_t)ga_get_bits_le128(lo, hi, 33u, 8u),
        (uint8_t)ga_get_bits_le128(lo, hi, 49u, 8u),
        (uint8_t)ga_get_bits_le128(lo, hi, 65u, 8u),
    };
    uint8_t c1[4] = {
        (uint8_t)ga_get_bits_le128(lo, hi, 25u, 8u),
        (uint8_t)ga_get_bits_le128(lo, hi, 41u, 8u),
        (uint8_t)ga_get_bits_le128(lo, hi, 57u, 8u),
        (uint8_t)ga_get_bits_le128(lo, hi, 73u, 8u),
    };

    static constexpr uint32_t k_unquant2[4] = {0u, 21u, 43u, 64u};
    uint32_t grid_w[16];
    for (uint32_t i = 0; i < 16u; ++i) {
        uint32_t b0 = (uint32_t)ga_get_bits_le128(lo, hi, 127u - i * 2u, 1u);
        uint32_t b1 = (uint32_t)ga_get_bits_le128(lo, hi, 126u - i * 2u, 1u);
        grid_w[i] = k_unquant2[(b1 << 1) | b0];
    }

    // Bilinearly infill 4x4 weight grid to (block_w x block_h) per ASTC spec
    for (uint32_t y = 0; y < block_h; ++y) {
        float fy = (block_h > 1u) ? ((float)y * 3.0f / (float)(block_h - 1u)) : 0.0f;
        uint32_t y0 = (uint32_t)fy;
        uint32_t y1 = (y0 < 3u) ? (y0 + 1u) : 3u;
        float ty = fy - (float)y0;
        uint8_t *row = out_rgba + (size_t)y * out_stride_bytes;

        for (uint32_t x = 0; x < block_w; ++x) {
            float fx = (block_w > 1u) ? ((float)x * 3.0f / (float)(block_w - 1u)) : 0.0f;
            uint32_t x0 = (uint32_t)fx;
            uint32_t x1 = (x0 < 3u) ? (x0 + 1u) : 3u;
            float tx = fx - (float)x0;

            float w00 = (float)grid_w[y0 * 4u + x0];
            float w10 = (float)grid_w[y0 * 4u + x1];
            float w01 = (float)grid_w[y1 * 4u + x0];
            float w11 = (float)grid_w[y1 * 4u + x1];
            float wf = (w00 * (1.0f - tx) + w10 * tx) * (1.0f - ty)
                     + (w01 * (1.0f - tx) + w11 * tx) * ty;
            uint32_t w = (uint32_t)(wf + 0.5f);
            if (w > 64u) w = 64u;

            for (int c = 0; c < 4; ++c) {
                uint32_t v = ((uint32_t)c0[c] * (64u - w) + (uint32_t)c1[c] * w + 32u) >> 6;
                row[x * 4u + (uint32_t)c] = (uint8_t)(v > 255u ? 255u : v);
            }
        }
    }
}

// ---------------------------------------------------------------------------
// 3. Pure C23 ETC2 RGBA8 Encoder & Decoder (EAC Alpha + ETC2 Differential RGB)
// ---------------------------------------------------------------------------

static constexpr int8_t k_eac_tables[16][8] = {
    {-3, -6,  -9, -15, 2, 5, 8, 14},
    {-3, -7, -10, -13, 2, 6, 9, 12},
    {-2, -5,  -8, -13, 1, 4, 7, 12},
    {-2, -4,  -6, -13, 1, 3, 5, 12},
    {-3, -6,  -8, -12, 2, 5, 7, 11},
    {-3, -7,  -9, -11, 2, 6, 8, 10},
    {-4, -7,  -8, -11, 3, 6, 7, 10},
    {-3, -5,  -8, -11, 2, 4, 7, 10},
    {-2, -6,  -8, -10, 1, 5, 7,  9},
    {-2, -5,  -8, -10, 1, 4, 7,  9},
    {-2, -4,  -8, -10, 1, 3, 7,  9},
    {-2, -5,  -7, -10, 1, 4, 6,  9},
    {-3, -4,  -7, -10, 2, 3, 6,  9},
    {-1, -2,  -3, -10, 0, 1, 2,  9},
    {-4, -6,  -8,  -9, 3, 5, 7,  8},
    {-3, -5,  -7,  -9, 2, 4, 6,  8},
};

static constexpr int16_t k_etc_mod_tables[8][4] = {
    {  2,   8,  -2,   -8},
    {  5,  17,  -5,  -17},
    {  9,  29,  -9,  -29},
    { 13,  42, -13,  -42},
    { 18,  60, -18,  -60},
    { 24,  80, -24,  -80},
    { 33, 106, -33, -106},
    { 47, 183, -47, -183},
};

static inline void ga_store_be64(uint8_t *dst, uint64_t v) {
    for (int i = 0; i < 8; ++i) dst[i] = (uint8_t)((v >> ((7 - i) * 8)) & 0xFFu);
}

static inline uint64_t ga_load_be64(const uint8_t *src) {
    uint64_t v = 0;
    for (int i = 0; i < 8; ++i) v = (v << 8) | src[i];
    return v;
}

static inline int32_t ga_extend_4to8(int32_t v4) {
    return (v4 << 4) | v4;
}

static inline int32_t ga_extend_5to8(int32_t v5) {
    return (v5 << 3) | (v5 >> 2);
}

void ga_encode_etc2_rgba_block(const uint8_t *rgba,
                               uint32_t stride_bytes,
                               uint32_t img_w,
                               uint32_t img_h,
                               uint32_t bx,
                               uint32_t by,
                               uint8_t out_block[16]) {
    uint8_t pix[16][4];
    int32_t a_min = 255, a_max = 0;
    for (uint32_t y = 0; y < 4u; ++y) {
        for (uint32_t x = 0; x < 4u; ++x) {
            uint8_t p[4];
            ga_sample_rgba_clamped(rgba, stride_bytes, img_w, img_h, bx + x, by + y, p);
            uint32_t idx = y * 4u + x;
            memcpy(pix[idx], p, 4u);
            if (p[3] < a_min) a_min = p[3];
            if (p[3] > a_max) a_max = p[3];
        }
    }

    // 1. Encode 64-bit EAC Alpha block (big-endian)
    uint32_t base_a = (uint32_t)((a_min + a_max) / 2);
    uint32_t range_a = (uint32_t)(a_max - a_min);
    uint32_t mult = (range_a == 0u) ? 0u : ((range_a + 28u) / 29u);
    if (mult > 15u) mult = 15u;
    if (range_a > 0u && mult == 0u) mult = 1u;
    uint32_t tbl_a = 0u; // {-3,-6,-9,-15, 2,5,8,14}

    uint64_t eac = ((uint64_t)base_a << 56) | ((uint64_t)mult << 52) | ((uint64_t)tbl_a << 48);
    for (uint32_t x = 0; x < 4u; ++x) {
        for (uint32_t y = 0; y < 4u; ++y) {
            int32_t target = pix[y * 4u + x][3];
            uint32_t best_k = 0u;
            int32_t best_err = 0x7FFFFFFF;
            for (uint32_t k = 0; k < 8u; ++k) {
                int32_t cand = (int32_t)base_a + (int32_t)k_eac_tables[tbl_a][k] * (int32_t)mult;
                if (cand < 0) cand = 0;
                if (cand > 255) cand = 255;
                int32_t err = abs(cand - target);
                if (err < best_err) {
                    best_err = err;
                    best_k = k;
                }
            }
            uint32_t col_idx = x * 4u + y;
            eac |= ((uint64_t)best_k) << (45u - col_idx * 3u);
        }
    }
    ga_store_be64(out_block, eac);

    // 2. Encode 64-bit ETC2 RGB block (flip=1: top 4x2 & bottom 4x2 subblocks)
    //    Automatically selects Differential (5+3 bit) when deltas fit [-4,+3],
    //    otherwise Individual (4+4 bit) for sharp high-contrast icon edges.
    int32_t avg0[3] = {0, 0, 0};
    int32_t avg1[3] = {0, 0, 0};
    for (uint32_t y = 0; y < 2u; ++y) {
        for (uint32_t x = 0; x < 4u; ++x) {
            for (int c = 0; c < 3; ++c) avg0[c] += pix[y * 4u + x][c];
        }
    }
    for (uint32_t y = 2u; y < 4u; ++y) {
        for (uint32_t x = 0; x < 4u; ++x) {
            for (int c = 0; c < 3; ++c) avg1[c] += pix[y * 4u + x][c];
        }
    }

    int32_t base0_5[3], delta_3[3];
    int32_t base0_4[3], base1_4[3];
    int32_t base0_8[3], base1_8[3];
    bool use_diff = true;
    for (int c = 0; c < 3; ++c) {
        int32_t a0 = (avg0[c] + 4) / 8;
        int32_t a1 = (avg1[c] + 4) / 8;
        int32_t b0 = (a0 * 31 + 127) / 255;
        int32_t b1 = (a1 * 31 + 127) / 255;
        if (b0 < 0) b0 = 0;
        if (b0 > 31) b0 = 31;
        if (b1 < 0) b1 = 0;
        if (b1 > 31) b1 = 31;
        int32_t d = b1 - b0;
        if (d < -4 || d > 3 || (b0 + d) < 0 || (b0 + d) > 31) {
            use_diff = false;
        }
        base0_5[c] = b0;
        delta_3[c] = d;
        base0_4[c] = (a0 * 15 + 127) / 255;
        base1_4[c] = (a1 * 15 + 127) / 255;
        if (base0_4[c] > 15) base0_4[c] = 15;
        if (base1_4[c] > 15) base1_4[c] = 15;
    }
    for (int c = 0; c < 3; ++c) {
        if (use_diff) {
            base0_8[c] = ga_extend_5to8(base0_5[c]);
            base1_8[c] = ga_extend_5to8(base0_5[c] + delta_3[c]);
        } else {
            base0_8[c] = ga_extend_4to8(base0_4[c]);
            base1_8[c] = ga_extend_4to8(base1_4[c]);
        }
    }

    uint32_t best_tbl[2] = {0u, 0u};
    uint32_t msb_bits = 0u;
    uint32_t lsb_bits = 0u;

    for (uint32_t sb = 0; sb < 2u; ++sb) {
        const int32_t *base8 = (sb == 0u) ? base0_8 : base1_8;
        uint32_t y_start = sb * 2u;
        int64_t best_sb_err = INT64_MAX;
        uint32_t best_t = 0u;
        uint8_t best_idx[8] = {0};

        for (uint32_t t = 0; t < 8u; ++t) {
            int64_t total_err = 0;
            uint8_t cur_idx[8];
            uint32_t n = 0u;
            for (uint32_t y = y_start; y < y_start + 2u; ++y) {
                for (uint32_t x = 0; x < 4u; ++x) {
                    const uint8_t *p = pix[y * 4u + x];
                    int32_t p_best_err = 0x7FFFFFFF;
                    uint8_t p_best_m = 0u;
                    for (uint8_t m = 0; m < 4u; ++m) {
                        int32_t mod = k_etc_mod_tables[t][m];
                        int32_t r = ga_clamp_u8(base8[0] + mod) - (int32_t)p[0];
                        int32_t g = ga_clamp_u8(base8[1] + mod) - (int32_t)p[1];
                        int32_t b = ga_clamp_u8(base8[2] + mod) - (int32_t)p[2];
                        int32_t err = r * r + g * g + b * b;
                        if (err < p_best_err) {
                            p_best_err = err;
                            p_best_m = m;
                        }
                    }
                    total_err += p_best_err;
                    cur_idx[n++] = p_best_m;
                }
            }
            if (total_err < best_sb_err) {
                best_sb_err = total_err;
                best_t = t;
                memcpy(best_idx, cur_idx, 8u);
            }
        }
        best_tbl[sb] = best_t;
        uint32_t n = 0u;
        for (uint32_t y = y_start; y < y_start + 2u; ++y) {
            for (uint32_t x = 0; x < 4u; ++x) {
                uint8_t m = best_idx[n++];
                uint32_t col_idx = x * 4u + y;
                // Map m in {0:+small, 1:+big, 2:-small, 3:-big} -> (msb, lsb)
                uint32_t msb = (m >> 1) & 1u;
                uint32_t lsb = m & 1u;
                msb_bits |= (msb << col_idx);
                lsb_bits |= (lsb << col_idx);
            }
        }
    }

    uint64_t rgb = 0ull;
    if (use_diff) {
        rgb |= ((uint64_t)(base0_5[0] & 0x1F) << 59);
        rgb |= ((uint64_t)(delta_3[0] & 0x07) << 56);
        rgb |= ((uint64_t)(base0_5[1] & 0x1F) << 51);
        rgb |= ((uint64_t)(delta_3[1] & 0x07) << 48);
        rgb |= ((uint64_t)(base0_5[2] & 0x1F) << 43);
        rgb |= ((uint64_t)(delta_3[2] & 0x07) << 40);
        rgb |= (1ull << 33); // diff = 1
    } else {
        rgb |= ((uint64_t)(base0_4[0] & 0x0F) << 60);
        rgb |= ((uint64_t)(base1_4[0] & 0x0F) << 56);
        rgb |= ((uint64_t)(base0_4[1] & 0x0F) << 52);
        rgb |= ((uint64_t)(base1_4[1] & 0x0F) << 48);
        rgb |= ((uint64_t)(base0_4[2] & 0x0F) << 44);
        rgb |= ((uint64_t)(base1_4[2] & 0x0F) << 40);
        // diff = 0 (Individual mode)
    }
    rgb |= ((uint64_t)(best_tbl[0] & 0x07) << 37);
    rgb |= ((uint64_t)(best_tbl[1] & 0x07) << 34);
    rgb |= (1ull << 32); // flip = 1 (top/bottom)
    rgb |= ((uint64_t)msb_bits << 16);
    rgb |= (uint64_t)lsb_bits;
    ga_store_be64(out_block + 8, rgb);
}

void ga_decode_etc2_rgba_block(const uint8_t block[16],
                               uint8_t out_rgba[4 * 4 * 4]) {
    uint64_t eac = ga_load_be64(block);
    uint64_t rgb = ga_load_be64(block + 8);

    int32_t base_a = (int32_t)((eac >> 56) & 0xFFu);
    int32_t mult   = (int32_t)((eac >> 52) & 0x0Fu);
    uint32_t tbl_a = (uint32_t)((eac >> 48) & 0x0Fu);

    bool diff = ((rgb >> 33) & 1u) != 0u;
    int32_t c0[3], c1[3];
    if (diff) {
        int32_t r0 = (int32_t)((rgb >> 59) & 0x1Fu);
        int32_t dr = (int32_t)((rgb >> 56) & 0x07u);
        if (dr >= 4) dr -= 8;
        int32_t g0 = (int32_t)((rgb >> 51) & 0x1Fu);
        int32_t dg = (int32_t)((rgb >> 48) & 0x07u);
        if (dg >= 4) dg -= 8;
        int32_t b0 = (int32_t)((rgb >> 43) & 0x1Fu);
        int32_t db = (int32_t)((rgb >> 40) & 0x07u);
        if (db >= 4) db -= 8;
        c0[0] = ga_extend_5to8(r0);      c0[1] = ga_extend_5to8(g0);      c0[2] = ga_extend_5to8(b0);
        c1[0] = ga_extend_5to8(r0 + dr); c1[1] = ga_extend_5to8(g0 + dg); c1[2] = ga_extend_5to8(b0 + db);
    } else {
        c0[0] = ga_extend_4to8((int32_t)((rgb >> 60) & 0x0Fu));
        c1[0] = ga_extend_4to8((int32_t)((rgb >> 56) & 0x0Fu));
        c0[1] = ga_extend_4to8((int32_t)((rgb >> 52) & 0x0Fu));
        c1[1] = ga_extend_4to8((int32_t)((rgb >> 48) & 0x0Fu));
        c0[2] = ga_extend_4to8((int32_t)((rgb >> 44) & 0x0Fu));
        c1[2] = ga_extend_4to8((int32_t)((rgb >> 40) & 0x0Fu));
    }

    uint32_t tbl0 = (uint32_t)((rgb >> 37) & 0x07u);
    uint32_t tbl1 = (uint32_t)((rgb >> 34) & 0x07u);
    bool flip     = ((rgb >> 32) & 1u) != 0u;
    uint32_t msb_bits = (uint32_t)((rgb >> 16) & 0xFFFFu);
    uint32_t lsb_bits = (uint32_t)(rgb & 0xFFFFu);

    for (uint32_t y = 0; y < 4u; ++y) {
        for (uint32_t x = 0; x < 4u; ++x) {
            uint32_t col_idx = x * 4u + y;
            uint32_t k = (uint32_t)((eac >> (45u - col_idx * 3u)) & 0x07u);
            int32_t alpha = base_a + (int32_t)k_eac_tables[tbl_a][k] * mult;

            bool second = flip ? (y >= 2u) : (x >= 2u);
            const int32_t *base = second ? c1 : c0;
            uint32_t t = second ? tbl1 : tbl0;
            uint32_t m = (((msb_bits >> col_idx) & 1u) << 1) | ((lsb_bits >> col_idx) & 1u);
            int32_t mod = k_etc_mod_tables[t][m];

            uint8_t *dst = out_rgba + (y * 4u + x) * 4u;
            dst[0] = ga_clamp_u8(base[0] + mod);
            dst[1] = ga_clamp_u8(base[1] + mod);
            dst[2] = ga_clamp_u8(base[2] + mod);
            dst[3] = ga_clamp_u8(alpha);
        }
    }
}

// ---------------------------------------------------------------------------
// 4. Atlas Hash Table, Guillotine/Shelf Allocator, and LRU Eviction
// ---------------------------------------------------------------------------

static inline uint32_t ga_hash_key(uint64_t key) {
    key ^= key >> 33;
    key *= 0xFF51AFD7ED558CCDuLL;
    key ^= key >> 33;
    key *= 0xC4CEB9FE1A85EC53uLL;
    key ^= key >> 33;
    return (uint32_t)(key & (GA_ATLAS_HASH_CAP - 1u));
}

static int32_t ga_hash_find_index(const struct ga_atlas_packer *atlas, uint64_t key_id) {
    uint32_t slot = ga_hash_key(key_id);
    for (uint32_t probe = 0; probe < GA_ATLAS_HASH_CAP; ++probe) {
        uint32_t idx_plus1 = atlas->hash_slots[slot];
        if (idx_plus1 == 0u) return -1;
        uint32_t idx = idx_plus1 - 1u;
        if (atlas->entries[idx].key_id == key_id && (atlas->entries[idx].flags & 1u)) {
            return (int32_t)idx;
        }
        slot = (slot + 1u) & (GA_ATLAS_HASH_CAP - 1u);
    }
    return -1;
}

static void ga_hash_rebuild(struct ga_atlas_packer *atlas) {
    memset(atlas->hash_slots, 0, sizeof(atlas->hash_slots));
    for (uint32_t i = 0; i < atlas->entry_count; ++i) {
        if ((atlas->entries[i].flags & 1u) == 0u) continue;
        uint32_t slot = ga_hash_key(atlas->entries[i].key_id);
        while (atlas->hash_slots[slot] != 0u) {
            slot = (slot + 1u) & (GA_ATLAS_HASH_CAP - 1u);
        }
        atlas->hash_slots[slot] = i + 1u;
    }
}

static void ga_free_rect_push(struct ga_atlas_packer *atlas, struct ga_atlas_rect r) {
    if (r.w == 0u || r.h == 0u) return;
    // Try coalescing with an adjacent existing free rect of matching span
    for (uint32_t i = 0; i < atlas->free_count; ++i) {
        struct ga_atlas_rect *f = &atlas->free_rects[i];
        if (f->y == r.y && f->h == r.h) {
            if (f->x + f->w == r.x) {
                f->w = (uint16_t)(f->w + r.w);
                return;
            }
            if (r.x + r.w == f->x) {
                f->x = r.x;
                f->w = (uint16_t)(f->w + r.w);
                return;
            }
        }
        if (f->x == r.x && f->w == r.w) {
            if (f->y + f->h == r.y) {
                f->h = (uint16_t)(f->h + r.h);
                return;
            }
            if (r.y + r.h == f->y) {
                f->y = r.y;
                f->h = (uint16_t)(f->h + r.h);
                return;
            }
        }
    }
    if (atlas->free_count < GA_ATLAS_MAX_FREE_RECTS) {
        atlas->free_rects[atlas->free_count++] = r;
    }
}

// Guillotine Best-Short-Side-Fit (BSSF) allocation with shelf fallback
static bool ga_pack_rect(struct ga_atlas_packer *atlas,
                         uint16_t rw,
                         uint16_t rh,
                         uint16_t *out_x,
                         uint16_t *out_y) {
    int32_t best_idx = -1;
    uint32_t best_short = UINT32_MAX;
    uint32_t best_long = UINT32_MAX;

    for (uint32_t i = 0; i < atlas->free_count; ++i) {
        struct ga_atlas_rect f = atlas->free_rects[i];
        if (f.w < rw || f.h < rh) continue;
        uint32_t rem_x = (uint32_t)f.w - rw;
        uint32_t rem_y = (uint32_t)f.h - rh;
        uint32_t short_s = rem_x < rem_y ? rem_x : rem_y;
        uint32_t long_s  = rem_x > rem_y ? rem_x : rem_y;
        if (short_s < best_short || (short_s == best_short && long_s < best_long)) {
            best_short = short_s;
            best_long = long_s;
            best_idx = (int32_t)i;
        }
    }

    if (best_idx >= 0) {
        struct ga_atlas_rect f = atlas->free_rects[best_idx];
        atlas->free_rects[best_idx] = atlas->free_rects[--atlas->free_count];
        *out_x = f.x;
        *out_y = f.y;

        // Shorter-axis guillotine split to maximize contiguous area
        uint16_t rem_w = (uint16_t)(f.w - rw);
        uint16_t rem_h = (uint16_t)(f.h - rh);
        struct ga_atlas_rect right_r, bottom_r;
        if (rem_w <= rem_h) {
            // Horizontal cut
            right_r  = (struct ga_atlas_rect){(uint16_t)(f.x + rw), f.y, rem_w, rh};
            bottom_r = (struct ga_atlas_rect){f.x, (uint16_t)(f.y + rh), f.w, rem_h};
        } else {
            // Vertical cut
            right_r  = (struct ga_atlas_rect){(uint16_t)(f.x + rw), f.y, rem_w, f.h};
            bottom_r = (struct ga_atlas_rect){f.x, (uint16_t)(f.y + rh), rw, rem_h};
        }
        ga_free_rect_push(atlas, right_r);
        ga_free_rect_push(atlas, bottom_r);
        return true;
    }

    // Shelf fallback (used if free list saturated)
    if ((uint32_t)atlas->shelf_x + rw > atlas->dim) {
        atlas->shelf_x = 0u;
        atlas->shelf_y = (uint16_t)(atlas->shelf_y + atlas->shelf_h);
        atlas->shelf_h = 0u;
    }
    if ((uint32_t)atlas->shelf_y + rh <= atlas->dim && (uint32_t)atlas->shelf_x + rw <= atlas->dim) {
        *out_x = atlas->shelf_x;
        *out_y = atlas->shelf_y;
        atlas->shelf_x = (uint16_t)(atlas->shelf_x + rw);
        if (rh > atlas->shelf_h) atlas->shelf_h = rh;
        return true;
    }

    return false;
}

// Evict least-recently-used entries until a rect of size (rw, rh) fits or atlas resets cleanly
static bool ga_evict_for_rect(struct ga_atlas_packer *atlas,
                              uint16_t rw,
                              uint16_t rh,
                              uint16_t *out_x,
                              uint16_t *out_y) {
    // First try evicting LRU entries that are at least as large as (rw, rh)
    for (uint32_t attempt = 0; attempt < 32u; ++attempt) {
        int32_t victim = -1;
        uint32_t oldest = UINT32_MAX;
        for (uint32_t i = 0; i < atlas->entry_count; ++i) {
            if ((atlas->entries[i].flags & 1u) == 0u) continue;
            uint16_t alloc_w = (uint16_t)ga_align_up(atlas->entries[i].w, atlas->block_w);
            uint16_t alloc_h = (uint16_t)ga_align_up(atlas->entries[i].h, atlas->block_h);
            if (alloc_w >= rw && alloc_h >= rh && atlas->entry_last_used[i] < oldest) {
                oldest = atlas->entry_last_used[i];
                victim = (int32_t)i;
            }
        }
        if (victim < 0) break;

        struct ga_atlas_entry *e = &atlas->entries[victim];
        uint16_t alloc_w = (uint16_t)ga_align_up(e->w, atlas->block_w);
        uint16_t alloc_h = (uint16_t)ga_align_up(e->h, atlas->block_h);
        ga_free_rect_push(atlas, (struct ga_atlas_rect){e->x, e->y, alloc_w, alloc_h});
        e->flags = 0u;
        e->key_id = 0ull;
        atlas->evictions++;
        ga_hash_rebuild(atlas);

        if (ga_pack_rect(atlas, rw, rh, out_x, out_y)) {
            return true;
        }
    }

    // Fallback: full generation reset (never crashes or overflows)
    if (rw <= atlas->dim && rh <= atlas->dim) {
        atlas->evictions += atlas->entry_count;
        ga_atlas_reset(atlas);
        return ga_pack_rect(atlas, rw, rh, out_x, out_y);
    }
    return false;
}

// ---------------------------------------------------------------------------
// 5. Atlas Lifecycle & Insertion
// ---------------------------------------------------------------------------

GA_NODISCARD bool ga_atlas_init(struct ga_atlas_packer *atlas,
                                uint32_t dim,
                                enum ga_tex_format format,
                                uint64_t context_hash,
                                bool keep_rgba_shadow) {
    if (!atlas) return false;
    memset(atlas, 0, sizeof(*atlas));

    if (dim == 0u) dim = TUNED_ATLAS_DIM;
    uint32_t bw = 1u, bh = 1u, bpb = 4u;
    ga_tex_format_block_dim(format, &bw, &bh, &bpb);
    dim = ga_align_up(dim, bw > bh ? bw : bh);

    uint32_t blocks_x = dim / bw;
    uint32_t blocks_y = dim / bh;
    uint32_t row_bytes = blocks_x * bpb;
    uint32_t total_bytes = row_bytes * blocks_y;

    atlas->tex_data = (uint8_t *)calloc(1u, total_bytes);
    if (!atlas->tex_data) return false;

    if (keep_rgba_shadow && format != GA_TEX_RGBA8888) {
        atlas->rgba_shadow = (uint8_t *)calloc(1u, (size_t)dim * dim * 4u);
        if (!atlas->rgba_shadow) {
            free(atlas->tex_data);
            atlas->tex_data = nullptr;
            return false;
        }
    }

    atlas->dim = dim;
    atlas->block_w = bw;
    atlas->block_h = bh;
    atlas->bytes_per_block = bpb;
    atlas->tex_row_bytes = row_bytes;
    atlas->tex_total_bytes = total_bytes;

    atlas->header.magic = GA_ATLAS_MAGIC;
    atlas->header.version = GA_ATLAS_VERSION;
    atlas->header.width = dim;
    atlas->header.height = dim;
    atlas->header.format = (uint32_t)format;
    atlas->header.context_hash = context_hash;

    atlas->staging.threshold = TUNED_STAGING_BATCH_THRESH;
    ga_atlas_reset(atlas);
    return true;
}

void ga_atlas_destroy(struct ga_atlas_packer *atlas) {
    if (!atlas) return;
    if (atlas->tex_mmapped && atlas->mmap_base) {
        munmap(atlas->mmap_base, atlas->mmap_size);
    } else {
        free(atlas->tex_data);
    }
    free(atlas->rgba_shadow);
    memset(atlas, 0, sizeof(*atlas));
}

void ga_atlas_reset(struct ga_atlas_packer *atlas) {
    if (!atlas) return;
    memset(atlas->entries, 0, sizeof(atlas->entries));
    memset(atlas->entry_last_used, 0, sizeof(atlas->entry_last_used));
    memset(atlas->hash_slots, 0, sizeof(atlas->hash_slots));
    atlas->entry_count = 0u;
    atlas->header.entry_count = 0u;
    atlas->free_count = 1u;
    atlas->free_rects[0] = (struct ga_atlas_rect){0u, 0u, (uint16_t)atlas->dim, (uint16_t)atlas->dim};
    atlas->shelf_x = 0u;
    atlas->shelf_y = 0u;
    atlas->shelf_h = 0u;
    atlas->staging.count = 0u;
}

GA_NODISCARD const struct ga_atlas_entry *ga_atlas_find(struct ga_atlas_packer *atlas,
                                                        uint64_t key_id) {
    if (!atlas) return nullptr;
    int32_t idx = ga_hash_find_index(atlas, key_id);
    if (idx < 0) return nullptr;
    atlas->entry_last_used[idx] = ++atlas->use_clock;
    return &atlas->entries[idx];
}

static void ga_atlas_encode_region(struct ga_atlas_packer *atlas,
                                   uint16_t dst_x,
                                   uint16_t dst_y,
                                   uint16_t w,
                                   uint16_t h,
                                   uint16_t alloc_w,
                                   uint16_t alloc_h,
                                   const uint8_t *rgba) {
    uint32_t src_stride = (uint32_t)w * 4u;
    enum ga_tex_format fmt = (enum ga_tex_format)atlas->header.format;

    if (atlas->rgba_shadow) {
        for (uint32_t y = 0; y < h; ++y) {
            memcpy(atlas->rgba_shadow + ((size_t)(dst_y + y) * atlas->dim + dst_x) * 4u,
                   rgba + (size_t)y * src_stride,
                   src_stride);
        }
    }

    if (fmt == GA_TEX_RGBA8888) {
        for (uint32_t y = 0; y < h; ++y) {
            memcpy(atlas->tex_data + (size_t)(dst_y + y) * atlas->tex_row_bytes + (size_t)dst_x * 4u,
                   rgba + (size_t)y * src_stride,
                   src_stride);
        }
        return;
    }

    uint32_t bw = atlas->block_w;
    uint32_t bh = atlas->block_h;
    for (uint32_t by = 0; by < alloc_h; by += bh) {
        uint32_t dst_block_y = (dst_y + by) / bh;
        for (uint32_t bx = 0; bx < alloc_w; bx += bw) {
            uint32_t dst_block_x = (dst_x + bx) / bw;
            uint8_t *dst_blk = atlas->tex_data
                             + (size_t)dst_block_y * atlas->tex_row_bytes
                             + (size_t)dst_block_x * atlas->bytes_per_block;
            if (fmt == GA_TEX_ETC2_RGBA) {
                ga_encode_etc2_rgba_block(rgba, src_stride, w, h, bx, by, dst_blk);
            } else {
                ga_encode_astc_block(rgba, src_stride, w, h, bx, by, bw, bh, dst_blk);
            }
        }
    }
}

GA_NODISCARD bool ga_atlas_insert_rgba(struct ga_atlas_packer *atlas,
                                       uint64_t key_id,
                                       uint64_t revision,
                                       const uint8_t *rgba,
                                       uint16_t w,
                                       uint16_t h,
                                       uint32_t flags,
                                       struct ga_atlas_entry *out_entry) {
    if (!atlas || !rgba || w == 0u || h == 0u || !atlas->tex_data) return false;

    uint16_t alloc_w = (uint16_t)ga_align_up(w, atlas->block_w);
    uint16_t alloc_h = (uint16_t)ga_align_up(h, atlas->block_h);
    if (alloc_w > atlas->dim || alloc_h > atlas->dim) return false;

    // Update in-place if key already exists with compatible footprint
    int32_t existing = ga_hash_find_index(atlas, key_id);
    uint16_t px = 0u, py = 0u;
    uint32_t entry_idx = 0u;

    if (existing >= 0) {
        struct ga_atlas_entry *e = &atlas->entries[existing];
        uint16_t cur_aw = (uint16_t)ga_align_up(e->w, atlas->block_w);
        uint16_t cur_ah = (uint16_t)ga_align_up(e->h, atlas->block_h);
        if (cur_aw >= alloc_w && cur_ah >= alloc_h) {
            px = e->x;
            py = e->y;
            entry_idx = (uint32_t)existing;
            goto encode_and_stage;
        }
        // Release old rect
        ga_free_rect_push(atlas, (struct ga_atlas_rect){e->x, e->y, cur_aw, cur_ah});
        e->flags = 0u;
        e->key_id = 0ull;
        ga_hash_rebuild(atlas);
    }

    if (!ga_pack_rect(atlas, alloc_w, alloc_h, &px, &py)) {
        if (!ga_evict_for_rect(atlas, alloc_w, alloc_h, &px, &py)) {
            return false;
        }
    }

    // Find reusable dead slot or append
    entry_idx = UINT32_MAX;
    for (uint32_t i = 0; i < atlas->entry_count; ++i) {
        if ((atlas->entries[i].flags & 1u) == 0u) {
            entry_idx = i;
            break;
        }
    }
    if (entry_idx == UINT32_MAX) {
        if (atlas->entry_count >= GA_ATLAS_MAX_ENTRIES) {
            // Evict oldest entry slot
            uint32_t oldest_clk = UINT32_MAX;
            entry_idx = 0u;
            for (uint32_t i = 0; i < atlas->entry_count; ++i) {
                if (atlas->entry_last_used[i] < oldest_clk) {
                    oldest_clk = atlas->entry_last_used[i];
                    entry_idx = i;
                }
            }
            atlas->evictions++;
        } else {
            entry_idx = atlas->entry_count++;
        }
    }

encode_and_stage:
    ga_atlas_encode_region(atlas, px, py, w, h, alloc_w, alloc_h, rgba);

    struct ga_atlas_entry *dst_e = &atlas->entries[entry_idx];
    dst_e->key_id = key_id;
    dst_e->revision = revision;
    dst_e->x = px;
    dst_e->y = py;
    dst_e->w = w;
    dst_e->h = h;
    dst_e->pad_l = 0u;
    dst_e->pad_t = 0u;
    dst_e->pad_r = (uint16_t)(alloc_w - w);
    dst_e->pad_b = (uint16_t)(alloc_h - h);
    dst_e->flags = (flags | 1u);
    dst_e->reserved = 0u;
    atlas->entry_last_used[entry_idx] = ++atlas->use_clock;
    atlas->header.entry_count = atlas->entry_count;
    ga_hash_rebuild(atlas);

    // Enqueue dirty rect in staging batch queue
    if (atlas->staging.count < GA_ATLAS_STAGING_CAP) {
        uint32_t by_blk = py / atlas->block_h;
        uint32_t bx_blk = px / atlas->block_w;
        uint32_t off = by_blk * atlas->tex_row_bytes + bx_blk * atlas->bytes_per_block;
        uint32_t len = (alloc_h / atlas->block_h) * atlas->tex_row_bytes;
        atlas->staging.items[atlas->staging.count++] = (struct ga_atlas_dirty_rect){
            .key_id = key_id,
            .x = px,
            .y = py,
            .w = alloc_w,
            .h = alloc_h,
            .format = atlas->header.format,
            .byte_offset = off,
            .byte_len = len,
        };
    }

    if (out_entry) *out_entry = *dst_e;
    return true;
}

GA_NODISCARD uint32_t ga_atlas_flush_staging(struct ga_atlas_packer *atlas,
                                             bool force,
                                             ga_atlas_upload_fn upload_cb,
                                             void *upload_ctx) {
    if (!atlas || atlas->staging.count == 0u) return 0u;
    uint32_t thresh = atlas->staging.threshold ? atlas->staging.threshold : TUNED_STAGING_BATCH_THRESH;
    if (!force && atlas->staging.count < thresh) return 0u;

    uint32_t n = atlas->staging.count;
    if (upload_cb) {
        if (!upload_cb(upload_ctx, atlas->staging.items, n, atlas->tex_data)) {
            return 0u;
        }
    }
    atlas->staging.count = 0u;
    atlas->staging.total_flushes++;
    atlas->staging.total_uploaded_rects += n;
    return n;
}

void ga_atlas_entry_uv(const struct ga_atlas_packer *atlas,
                       const struct ga_atlas_entry *entry,
                       float out_uv[4]) {
    if (!atlas || !entry || !out_uv || atlas->dim == 0u) return;
    float inv = 1.0f / (float)atlas->dim;
    out_uv[0] = (float)entry->x * inv;
    out_uv[1] = (float)entry->y * inv;
    out_uv[2] = (float)(entry->x + entry->w) * inv;
    out_uv[3] = (float)(entry->y + entry->h) * inv;
}

// ---------------------------------------------------------------------------
// 6. Disk Cache Serialization & Mmap Loader (MADV_WILLNEED / MADV_DONTNEED)
// ---------------------------------------------------------------------------

GA_NODISCARD bool ga_atlas_save_cache(struct ga_atlas_packer *atlas, const char *path) {
    if (!atlas || !path || !atlas->tex_data) return false;

    // Pack only active entries
    uint32_t active = 0u;
    for (uint32_t i = 0; i < atlas->entry_count; ++i) {
        if (atlas->entries[i].flags & 1u) active++;
    }

    struct ga_atlas_header hdr = atlas->header;
    hdr.magic = GA_ATLAS_MAGIC;
    hdr.version = GA_ATLAS_VERSION;
    hdr.entry_count = active;
    hdr.checksum = 0ull;

    // Compute FNV-1a checksum across active entries + tex_data
    uint64_t h = 14695981039346656037ull;
    for (uint32_t i = 0; i < atlas->entry_count; ++i) {
        if ((atlas->entries[i].flags & 1u) == 0u) continue;
        const uint8_t *p = (const uint8_t *)&atlas->entries[i];
        for (size_t b = 0; b < sizeof(struct ga_atlas_entry); ++b) {
            h ^= p[b];
            h *= 1099511628211ull;
        }
    }
    for (uint32_t b = 0; b < atlas->tex_total_bytes; ++b) {
        h ^= atlas->tex_data[b];
        h *= 1099511628211ull;
    }
    hdr.checksum = h;
    atlas->header = hdr;

    char tmp_path[512];
    int n = snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", path);
    if (n <= 0 || (size_t)n >= sizeof(tmp_path)) return false;

    int fd = open(tmp_path, O_CREAT | O_WRONLY | O_TRUNC, 0644);
    if (fd < 0) return false;

    bool ok = true;
    if (write(fd, &hdr, sizeof(hdr)) != (ssize_t)sizeof(hdr)) ok = false;
    for (uint32_t i = 0; ok && i < atlas->entry_count; ++i) {
        if ((atlas->entries[i].flags & 1u) == 0u) continue;
        if (write(fd, &atlas->entries[i], sizeof(struct ga_atlas_entry)) != (ssize_t)sizeof(struct ga_atlas_entry)) {
            ok = false;
        }
    }
    if (ok) {
        size_t written = 0u;
        while (written < atlas->tex_total_bytes) {
            ssize_t r = write(fd, atlas->tex_data + written, atlas->tex_total_bytes - written);
            if (r <= 0) {
                if (r < 0 && errno == EINTR) continue;
                ok = false;
                break;
            }
            written += (size_t)r;
        }
    }
    if (ok && fsync(fd) != 0) ok = false;
    close(fd);

    if (!ok) {
        unlink(tmp_path);
        return false;
    }
    if (rename(tmp_path, path) != 0) {
        unlink(tmp_path);
        return false;
    }
    return true;
}

GA_NODISCARD bool ga_atlas_load_cache_mmap(struct ga_atlas_packer *atlas,
                                           const char *path,
                                           uint64_t expected_context_hash,
                                           bool keep_rgba_shadow) {
    if (!atlas || !path) return false;
    memset(atlas, 0, sizeof(*atlas));

    int fd = open(path, O_RDONLY);
    if (fd < 0) return false;

    struct stat st;
    if (fstat(fd, &st) != 0 || (size_t)st.st_size < sizeof(struct ga_atlas_header)) {
        close(fd);
        return false;
    }

    size_t file_size = (size_t)st.st_size;
    void *base = mmap(nullptr, file_size, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    if (base == MAP_FAILED) return false;

    (void)madvise(base, file_size, MADV_WILLNEED);

    struct ga_atlas_header hdr;
    memcpy(&hdr, base, sizeof(hdr));
    if (hdr.magic != GA_ATLAS_MAGIC || hdr.version != GA_ATLAS_VERSION ||
        hdr.width == 0u || hdr.width != hdr.height ||
        hdr.entry_count > GA_ATLAS_MAX_ENTRIES ||
        (expected_context_hash != 0ull && hdr.context_hash != expected_context_hash)) {
        munmap(base, file_size);
        return false;
    }

    uint32_t bw = 1u, bh = 1u, bpb = 4u;
    ga_tex_format_block_dim((enum ga_tex_format)hdr.format, &bw, &bh, &bpb);
    uint32_t row_bytes = (hdr.width / bw) * bpb;
    uint32_t tex_bytes = row_bytes * (hdr.height / bh);
    size_t entries_bytes = (size_t)hdr.entry_count * sizeof(struct ga_atlas_entry);
    size_t expected_size = sizeof(hdr) + entries_bytes + tex_bytes;
    if (file_size != expected_size) {
        munmap(base, file_size);
        return false;
    }

    const uint8_t *payload = (const uint8_t *)base + sizeof(hdr);
    uint64_t calc = ga_atlas_fnv1a64(payload, entries_bytes + tex_bytes);
    if (calc != hdr.checksum) {
        munmap(base, file_size);
        return false;
    }

    // Copy tex_data into writable memory or keep mmapped read-only?
    // Keep mmapped read-only? Wait: if later insertions mutate tex_data, MAP_PRIVATE + PROT_WRITE
    // gives copy-on-write zero-copy load AND safe mutation! Let's remap or copy on demand:
    // Actually we can mmap PROT_READ|PROT_WRITE with MAP_PRIVATE directly so we get zero-copy CoW!
    // Re-check: let's simply copy entries and make tex_data writable via mprotect(PROT_READ|PROT_WRITE).
    if (mprotect(base, file_size, PROT_READ | PROT_WRITE) != 0) {
        // Fallback: copy to heap buffer
        uint8_t *copy = (uint8_t *)malloc(tex_bytes);
        if (!copy) {
            munmap(base, file_size);
            return false;
        }
        memcpy(copy, payload + entries_bytes, tex_bytes);
        memcpy(atlas->entries, payload, entries_bytes);
        munmap(base, file_size);
        atlas->tex_data = copy;
        atlas->tex_mmapped = false;
    } else {
        memcpy(atlas->entries, payload, entries_bytes);
        atlas->mmap_base = base;
        atlas->mmap_size = file_size;
        atlas->tex_mmapped = true;
        atlas->tex_data = (uint8_t *)base + sizeof(hdr) + entries_bytes;
    }

    atlas->header = hdr;
    atlas->dim = hdr.width;
    atlas->block_w = bw;
    atlas->block_h = bh;
    atlas->bytes_per_block = bpb;
    atlas->tex_row_bytes = row_bytes;
    atlas->tex_total_bytes = tex_bytes;
    atlas->entry_count = hdr.entry_count;
    atlas->staging.threshold = TUNED_STAGING_BATCH_THRESH;
    for (uint32_t i = 0; i < atlas->entry_count; ++i) {
        atlas->entry_last_used[i] = ++atlas->use_clock;
    }
    ga_hash_rebuild(atlas);

    // Reconstruct shelf cursor past max y
    uint16_t max_y = 0u;
    for (uint32_t i = 0; i < atlas->entry_count; ++i) {
        uint16_t bot = (uint16_t)(atlas->entries[i].y + ga_align_up(atlas->entries[i].h, bh));
        if (bot > max_y) max_y = bot;
    }
    atlas->free_count = 0u;
    if (max_y < atlas->dim) {
        atlas->free_rects[atlas->free_count++] =
            (struct ga_atlas_rect){0u, max_y, (uint16_t)atlas->dim, (uint16_t)(atlas->dim - max_y)};
    }
    atlas->shelf_x = 0u;
    atlas->shelf_y = max_y;
    atlas->shelf_h = 0u;

    if (keep_rgba_shadow && hdr.format != GA_TEX_RGBA8888) {
        atlas->rgba_shadow = (uint8_t *)calloc(1u, (size_t)atlas->dim * atlas->dim * 4u);
        if (atlas->rgba_shadow) {
            // Decode cached compressed blocks into RGBA shadow for software rendering
            for (uint32_t by = 0; by < atlas->dim; by += bh) {
                for (uint32_t bx = 0; bx < atlas->dim; bx += bw) {
                    const uint8_t *blk = atlas->tex_data
                                       + (size_t)(by / bh) * row_bytes
                                       + (size_t)(bx / bw) * bpb;
                    uint8_t *dst = atlas->rgba_shadow + ((size_t)by * atlas->dim + bx) * 4u;
                    if (hdr.format == GA_TEX_ETC2_RGBA) {
                        uint8_t tmp[4 * 4 * 4];
                        ga_decode_etc2_rgba_block(blk, tmp);
                        for (uint32_t r = 0; r < 4u; ++r) {
                            memcpy(dst + (size_t)r * atlas->dim * 4u, tmp + r * 16u, 16u);
                        }
                    } else {
                        ga_decode_astc_block(blk, bw, bh, dst, atlas->dim * 4u);
                    }
                }
            }
        }
    }

    return true;
}

void ga_atlas_advise_cache(const struct ga_atlas_packer *atlas, bool will_need) {
    if (!atlas || !atlas->tex_mmapped || !atlas->mmap_base || atlas->mmap_size == 0u) return;
    (void)madvise(atlas->mmap_base, atlas->mmap_size, will_need ? MADV_WILLNEED : MADV_DONTNEED);
}

// ---------------------------------------------------------------------------
// 7. Embedded Crisp 8x8 -> Scalable 8x16 / 16x24 Bitmap & SDF Glyph Rasterizer
//    Covers ASCII 0x20..0x7E plus common UI/calculator/weather symbols.
//    Each byte is 1 row (MSB = leftmost pixel bit 7 .. LSB = bit 0).
// ---------------------------------------------------------------------------

static constexpr uint8_t k_font8x8_ascii[95][8] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // ' ' 0x20
    {0x18,0x3C,0x3C,0x18,0x18,0x00,0x18,0x00}, // '!'
    {0x66,0x66,0x24,0x00,0x00,0x00,0x00,0x00}, // '"'
    {0x6C,0x6C,0xFE,0x6C,0xFE,0x6C,0x6C,0x00}, // '#'
    {0x18,0x3E,0x60,0x3C,0x06,0x7C,0x18,0x00}, // '$'
    {0x00,0xC6,0xCC,0x18,0x30,0x66,0xC6,0x00}, // '%'
    {0x38,0x6C,0x38,0x76,0xDC,0xCC,0x76,0x00}, // '&'
    {0x18,0x18,0x30,0x00,0x00,0x00,0x00,0x00}, // '\''
    {0x0C,0x18,0x30,0x30,0x30,0x18,0x0C,0x00}, // '('
    {0x30,0x18,0x0C,0x0C,0x0C,0x18,0x30,0x00}, // ')'
    {0x00,0x66,0x3C,0xFF,0x3C,0x66,0x00,0x00}, // '*'
    {0x00,0x18,0x18,0x7E,0x18,0x18,0x00,0x00}, // '+'
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x30}, // ','
    {0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00}, // '-'
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00}, // '.'
    {0x06,0x0C,0x18,0x30,0x60,0xC0,0x80,0x00}, // '/'
    {0x7C,0xC6,0xCE,0xDE,0xF6,0xE6,0x7C,0x00}, // '0'
    {0x18,0x38,0x18,0x18,0x18,0x18,0x7E,0x00}, // '1'
    {0x7C,0xC6,0x06,0x1C,0x30,0x60,0xFE,0x00}, // '2'
    {0x7C,0xC6,0x06,0x3C,0x06,0xC6,0x7C,0x00}, // '3'
    {0x1C,0x3C,0x6C,0xCC,0xFE,0x0C,0x1E,0x00}, // '4'
    {0xFE,0xC0,0xFC,0x06,0x06,0xC6,0x7C,0x00}, // '5'
    {0x38,0x60,0xC0,0xFC,0xC6,0xC6,0x7C,0x00}, // '6'
    {0xFE,0xC6,0x0C,0x18,0x30,0x30,0x30,0x00}, // '7'
    {0x7C,0xC6,0xC6,0x7C,0xC6,0xC6,0x7C,0x00}, // '8'
    {0x7C,0xC6,0xC6,0x7E,0x06,0x0C,0x78,0x00}, // '9'
    {0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x00}, // ':'
    {0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x30}, // ';'
    {0x0C,0x18,0x30,0x60,0x30,0x18,0x0C,0x00}, // '<'
    {0x00,0x00,0x7E,0x00,0x7E,0x00,0x00,0x00}, // '='
    {0x60,0x30,0x18,0x0C,0x18,0x30,0x60,0x00}, // '>'
    {0x7C,0xC6,0x0C,0x18,0x18,0x00,0x18,0x00}, // '?'
    {0x7C,0xC6,0xDE,0xDE,0xDE,0xC0,0x78,0x00}, // '@'
    {0x38,0x6C,0xC6,0xFE,0xC6,0xC6,0xC6,0x00}, // 'A'
    {0xFC,0x66,0x66,0x7C,0x66,0x66,0xFC,0x00}, // 'B'
    {0x3C,0x66,0xC0,0xC0,0xC0,0x66,0x3C,0x00}, // 'C'
    {0xF8,0x6C,0x66,0x66,0x66,0x6C,0xF8,0x00}, // 'D'
    {0xFE,0x62,0x68,0x78,0x68,0x62,0xFE,0x00}, // 'E'
    {0xFE,0x62,0x68,0x78,0x68,0x60,0xF0,0x00}, // 'F'
    {0x3C,0x66,0xC0,0xC0,0xCE,0x66,0x3E,0x00}, // 'G'
    {0xC6,0xC6,0xC6,0xFE,0xC6,0xC6,0xC6,0x00}, // 'H'
    {0x3C,0x18,0x18,0x18,0x18,0x18,0x3C,0x00}, // 'I'
    {0x1E,0x0C,0x0C,0x0C,0xCC,0xCC,0x78,0x00}, // 'J'
    {0xE6,0x66,0x6C,0x78,0x6C,0x66,0xE6,0x00}, // 'K'
    {0xF0,0x60,0x60,0x60,0x62,0x66,0xFE,0x00}, // 'L'
    {0xC6,0xEE,0xFE,0xFE,0xD6,0xC6,0xC6,0x00}, // 'M'
    {0xC6,0xE6,0xF6,0xDE,0xCE,0xC6,0xC6,0x00}, // 'N'
    {0x7C,0xC6,0xC6,0xC6,0xC6,0xC6,0x7C,0x00}, // 'O'
    {0xFC,0x66,0x66,0x7C,0x60,0x60,0xF0,0x00}, // 'P'
    {0x7C,0xC6,0xC6,0xC6,0xD6,0xDE,0x7C,0x06}, // 'Q'
    {0xFC,0x66,0x66,0x7C,0x6C,0x66,0xE6,0x00}, // 'R'
    {0x7C,0xC6,0x60,0x38,0x0C,0xC6,0x7C,0x00}, // 'S'
    {0x7E,0x5A,0x18,0x18,0x18,0x18,0x3C,0x00}, // 'T'
    {0xC6,0xC6,0xC6,0xC6,0xC6,0xC6,0x7C,0x00}, // 'U'
    {0xC6,0xC6,0xC6,0xC6,0x6C,0x38,0x10,0x00}, // 'V'
    {0xC6,0xC6,0xD6,0xFE,0xFE,0xEE,0xC6,0x00}, // 'W'
    {0xC6,0x6C,0x38,0x38,0x6C,0xC6,0xC6,0x00}, // 'X'
    {0x66,0x66,0x66,0x3C,0x18,0x18,0x3C,0x00}, // 'Y'
    {0xFE,0xC6,0x0C,0x18,0x30,0x66,0xFE,0x00}, // 'Z'
    {0x3C,0x30,0x30,0x30,0x30,0x30,0x3C,0x00}, // '['
    {0xC0,0x60,0x30,0x18,0x0C,0x06,0x02,0x00}, // '\\'
    {0x3C,0x0C,0x0C,0x0C,0x0C,0x0C,0x3C,0x00}, // ']'
    {0x10,0x38,0x6C,0xC6,0x00,0x00,0x00,0x00}, // '^'
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xFF}, // '_'
    {0x30,0x18,0x0C,0x00,0x00,0x00,0x00,0x00}, // '`'
    {0x00,0x00,0x78,0x0C,0x7C,0xCC,0x76,0x00}, // 'a'
    {0xE0,0x60,0x7C,0x66,0x66,0x66,0xDC,0x00}, // 'b'
    {0x00,0x00,0x7C,0xC6,0xC0,0xC6,0x7C,0x00}, // 'c'
    {0x1C,0x0C,0x7C,0xCC,0xCC,0xCC,0x76,0x00}, // 'd'
    {0x00,0x00,0x7C,0xC6,0xFE,0xC0,0x7C,0x00}, // 'e'
    {0x38,0x6C,0x60,0xF0,0x60,0x60,0xF0,0x00}, // 'f'
    {0x00,0x00,0x76,0xCC,0xCC,0x7C,0x0C,0x78}, // 'g'
    {0xE0,0x60,0x6C,0x76,0x66,0x66,0xE6,0x00}, // 'h'
    {0x18,0x00,0x38,0x18,0x18,0x18,0x3C,0x00}, // 'i'
    {0x06,0x00,0x0E,0x06,0x06,0x66,0x66,0x3C}, // 'j'
    {0xE0,0x60,0x66,0x6C,0x78,0x6C,0xE6,0x00}, // 'k'
    {0x38,0x18,0x18,0x18,0x18,0x18,0x3C,0x00}, // 'l'
    {0x00,0x00,0xEC,0xFE,0xD6,0xD6,0xC6,0x00}, // 'm'
    {0x00,0x00,0xDC,0x66,0x66,0x66,0x66,0x00}, // 'n'
    {0x00,0x00,0x7C,0xC6,0xC6,0xC6,0x7C,0x00}, // 'o'
    {0x00,0x00,0xDC,0x66,0x66,0x7C,0x60,0xF0}, // 'p'
    {0x00,0x00,0x76,0xCC,0xCC,0x7C,0x0C,0x1E}, // 'q'
    {0x00,0x00,0xDC,0x76,0x60,0x60,0xF0,0x00}, // 'r'
    {0x00,0x00,0x7C,0xC0,0x7C,0x06,0xFC,0x00}, // 's'
    {0x30,0x30,0x7C,0x30,0x30,0x34,0x18,0x00}, // 't'
    {0x00,0x00,0xCC,0xCC,0xCC,0xCC,0x76,0x00}, // 'u'
    {0x00,0x00,0xC6,0xC6,0x6C,0x38,0x10,0x00}, // 'v'
    {0x00,0x00,0xC6,0xD6,0xFE,0xFE,0x6C,0x00}, // 'w'
    {0x00,0x00,0xC6,0x6C,0x38,0x6C,0xC6,0x00}, // 'x'
    {0x00,0x00,0xC6,0xC6,0xC6,0x7E,0x06,0x7C}, // 'y'
    {0x00,0x00,0xFE,0x0C,0x38,0x60,0xFE,0x00}, // 'z'
    {0x0E,0x18,0x18,0x70,0x18,0x18,0x0E,0x00}, // '{'
    {0x18,0x18,0x18,0x00,0x18,0x18,0x18,0x00}, // '|'
    {0x70,0x18,0x18,0x0E,0x18,0x18,0x70,0x00}, // '}'
    {0x76,0xDC,0x00,0x00,0x00,0x00,0x00,0x00}, // '~'
};

GA_NODISCARD uint8_t ga_font8x8_row(uint32_t codepoint, uint32_t row) GA_UNSEQUENCED {
    if (row >= 8u) return 0u;
    if (codepoint >= 0x20u && codepoint <= 0x7Eu) {
        return k_font8x8_ascii[codepoint - 0x20u][row];
    }
    // Common Unicode symbols used in Weather, Calculator, and UI chrome
    switch (codepoint) {
    case 0x00B0u: { // degree '°'
        static constexpr uint8_t g[8] = {0x38,0x6C,0x6C,0x38,0x00,0x00,0x00,0x00};
        return g[row];
    }
    case 0x00D7u: { // multiply '×'
        static constexpr uint8_t g[8] = {0x00,0xC6,0x6C,0x38,0x6C,0xC6,0x00,0x00};
        return g[row];
    }
    case 0x00F7u: { // divide '÷'
        static constexpr uint8_t g[8] = {0x00,0x18,0x00,0x7E,0x00,0x18,0x00,0x00};
        return g[row];
    }
    case 0x00B1u: { // plus-minus '±'
        static constexpr uint8_t g[8] = {0x18,0x18,0x7E,0x18,0x18,0x00,0x7E,0x00};
        return g[row];
    }
    case 0x2212u: { // minus '−'
        static constexpr uint8_t g[8] = {0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00};
        return g[row];
    }
    case 0x2190u: { // left arrow '←'
        static constexpr uint8_t g[8] = {0x00,0x18,0x30,0x7E,0x30,0x18,0x00,0x00};
        return g[row];
    }
    case 0x2713u: { // check '✓'
        static constexpr uint8_t g[8] = {0x00,0x02,0x06,0x8C,0xD8,0x70,0x20,0x00};
        return g[row];
    }
    default:
        return k_font8x8_ascii['?' - 0x20u][row];
    }
}

GA_NODISCARD uint64_t ga_glyph_key(uint32_t codepoint, uint8_t size_bucket) GA_UNSEQUENCED {
    return ((uint64_t)GA_ATLAS_GLYPH_KEY_TAG << 32) | ((uint64_t)size_bucket << 24) | (codepoint & 0xFFFFFFu);
}

void ga_glyph_rasterize(uint32_t codepoint,
                        uint8_t size_bucket,
                        uint8_t *out_rgba,
                        uint16_t *out_w,
                        uint16_t *out_h) {
    uint16_t gw = (size_bucket == 0u) ? 8u : 16u;
    uint16_t gh = (size_bucket == 0u) ? 16u : 24u;
    if (out_w) *out_w = gw;
    if (out_h) *out_h = gh;
    if (!out_rgba) return;

    // Smooth supersampled + SDF-edge rasterization of 8x8 source into gw x gh
    for (uint16_t y = 0; y < gh; ++y) {
        float sy = ((float)y + 0.5f) * (8.0f / (float)gh) - 0.5f;
        for (uint16_t x = 0; x < gw; ++x) {
            float sx = ((float)x + 0.5f) * (8.0f / (float)gw) - 0.5f;

            // Bilinear filter on 8x8 bitmap + smoothstep sharpen for crisp edges
            int32_t x0 = (int32_t)floorf(sx);
            int32_t y0 = (int32_t)floorf(sy);
            float fx = sx - (float)x0;
            float fy = sy - (float)y0;

            float s00 = 0.0f, s10 = 0.0f, s01 = 0.0f, s11 = 0.0f;
            if (x0 >= 0 && x0 < 8 && y0 >= 0 && y0 < 8)
                s00 = (float)((ga_font8x8_row(codepoint, (uint32_t)y0) >> (7 - x0)) & 1u);
            if (x0 + 1 >= 0 && x0 + 1 < 8 && y0 >= 0 && y0 < 8)
                s10 = (float)((ga_font8x8_row(codepoint, (uint32_t)y0) >> (7 - (x0 + 1))) & 1u);
            if (x0 >= 0 && x0 < 8 && y0 + 1 >= 0 && y0 + 1 < 8)
                s01 = (float)((ga_font8x8_row(codepoint, (uint32_t)(y0 + 1)) >> (7 - x0)) & 1u);
            if (x0 + 1 >= 0 && x0 + 1 < 8 && y0 + 1 >= 0 && y0 + 1 < 8)
                s11 = (float)((ga_font8x8_row(codepoint, (uint32_t)(y0 + 1)) >> (7 - (x0 + 1))) & 1u);

            float v = (s00 * (1.0f - fx) + s10 * fx) * (1.0f - fy)
                    + (s01 * (1.0f - fx) + s11 * fx) * fy;
            // Smoothstep edge sharpening around 0.45..0.60
            float t = (v - 0.30f) / 0.35f;
            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;
            float alpha = t * t * (3.0f - 2.0f * t);

            uint8_t *dst = out_rgba + ((size_t)y * gw + x) * 4u;
            dst[0] = 255u;
            dst[1] = 255u;
            dst[2] = 255u;
            dst[3] = (uint8_t)(alpha * 255.0f + 0.5f);
        }
    }
}

GA_NODISCARD const struct ga_atlas_entry *ga_atlas_get_glyph(struct ga_atlas_packer *atlas,
                                                             uint32_t codepoint,
                                                             uint8_t size_bucket) {
    if (!atlas) return nullptr;
    uint64_t key = ga_glyph_key(codepoint, size_bucket);
    const struct ga_atlas_entry *found = ga_atlas_find(atlas, key);
    if (found) return found;

    uint8_t rgba[16 * 24 * 4];
    uint16_t gw = 0u, gh = 0u;
    ga_glyph_rasterize(codepoint, size_bucket, rgba, &gw, &gh);
    if (!ga_atlas_insert_rgba(atlas, key, 1ull, rgba, gw, gh, 0u, nullptr)) {
        return nullptr;
    }
    return ga_atlas_find(atlas, key);
}
