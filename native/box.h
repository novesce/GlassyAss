// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>

// Three separable boxes with replicated borders. For radius 1..48 the divisor
// d <= 97, n = sum + radius <= 24783. Rounding 2^24/d up adds < n/2^24,
// less than 1/d, so this gives floor(n/d) exactly. n*mul fits 32 bits.
static inline unsigned box_multiplier(int radius) {
    return ((1u << 24) + 2 * radius) / (2 * radius + 1);
}
static inline unsigned box_mean(unsigned sum, unsigned r, unsigned mul) {
    return ((sum + r) * mul) >> 24;
}

// Four independent sums in a word. Lanes are R B G A in order of increasing
// significance. Subtract the departing sample first so no lane borrows.
static inline uint64_t box_channels(uint32_t p) {
    return (p & 0x00ff00ffu) | ((uint64_t)(p & 0xff00ff00u) << 24);
}
static inline uint32_t box_pack(uint64_t sum, unsigned r, unsigned mul) {
    return box_mean((uint16_t)sum, r, mul) |
           box_mean((uint16_t)(sum >> 16), r, mul) << 16 |
           box_mean((uint16_t)(sum >> 32), r, mul) << 8 |
           box_mean(sum >> 48, r, mul) << 24;
}

// Generate separate one-byte coverage and RGBA kernels. Sweep vertical
// stripes in row order with a small running sum per column. Adjacent
// independent columns let GCC vectorize on both ARM64 and x86-64.
static inline unsigned box_byte(uint8_t p) { return p; }
#define BOX_FILTER(name, pixel, accum, expand, pack)                                   \
static inline void name(pixel *restrict img, pixel *restrict tmp, int w, int h, int r) { \
    const unsigned mul = box_multiplier(r);                                            \
    for (int pass = 0; pass < 3; ++pass) {                                            \
        for (int y = 0; y < h; ++y) {                                                 \
            const pixel *row = img + y * w;                                           \
            pixel *dst = tmp + y * w;                                                 \
            accum sum = expand(row[0]) * (r + 1);                                     \
            for (int i = 1; i <= r; ++i) sum += expand(row[i < w ? i : w - 1]);       \
            for (int x = 0; x < w; ++x) {                                             \
                dst[x] = pack(sum, r, mul);                                           \
                sum -= expand(row[x > r ? x - r : 0]);                                \
                sum += expand(row[x + r + 1 < w ? x + r + 1 : w - 1]);                \
            }                                                                         \
        }                                                                             \
        enum { STRIPE = 256 };                                                        \
        for (int x = 0; x < w; x += STRIPE) {                                         \
            _Alignas(64) accum sums[STRIPE];                                          \
            int n = w - x < STRIPE ? w - x : STRIPE;                                  \
            for (int k = 0; k < n; ++k) sums[k] = expand(tmp[x + k]) * (r + 1);       \
            for (int y = 1; y <= r; ++y) {                                            \
                const pixel *row = tmp + x + (y < h ? y : h - 1) * w;                 \
                for (int k = 0; k < n; ++k) sums[k] += expand(row[k]);                  \
            }                                                                         \
            for (int y = 0; y < h; ++y) {                                             \
                pixel *dst = img + y * w + x;                                         \
                const pixel *out = tmp + (y > r ? y - r : 0) * w + x;                 \
                const pixel *in = tmp + (y + r + 1 < h ? y + r + 1 : h - 1) * w + x; \
                for (int k = 0; k < n; ++k) {                                         \
                    dst[k] = pack(sums[k], r, mul);                                   \
                    sums[k] = sums[k] - expand(out[k]) + expand(in[k]);                 \
                }                                                                     \
            }                                                                         \
        }                                                                             \
    }                                                                                 \
}
BOX_FILTER(box_mask, uint8_t, uint32_t, box_byte, box_mean)
BOX_FILTER(box_rgba, uint32_t, uint64_t, box_channels, box_pack)
#undef BOX_FILTER
