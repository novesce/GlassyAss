// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "box_factors.h"
#include "gnu23.h"

// Three separable boxes with replicated borders. For radius 1..48 the divisor
// d <= 97, n = sum + radius <= 24783. Rounding 2^24/d up adds < n/2^24,
// less than 1/d, so this gives floor(n/d) exactly. n*mul fits 32 bits.
[[gnu::const, gnu::always_inline]]
static inline unsigned box_multiplier(int radius) {
    return ((1u << 24) + 2 * radius) / (2 * radius + 1);
}
[[gnu::const, gnu::always_inline]]
static inline unsigned box_mean(unsigned sum, unsigned r, unsigned mul) {
    return ((sum + r) * mul) >> 24;
}

// Four independent sums in a word. Lanes are R B G A in order of increasing
// significance. Subtract the departing sample first so no lane borrows.
[[gnu::const, gnu::always_inline]]
static inline uint64_t box_channels(uint32_t p) {
    return (p & 0x00ff00ffu) | ((uint64_t)(p & 0xff00ff00u) << 24);
}
[[gnu::const, gnu::always_inline]]
static inline uint32_t box_pack(uint64_t sum, unsigned r, unsigned mul) {
    return box_mean((uint16_t)sum, r, mul) |
           box_mean((uint16_t)(sum >> 16), r, mul) << 16 |
           box_mean((uint16_t)(sum >> 32), r, mul) << 8 |
           box_mean(sum >> 48, r, mul) << 24;
}

[[gnu::hot, gnu::always_inline]]
static inline void vertical_step(uint8_t *restrict row, const uint8_t *restrict in,
                                 const uint8_t *restrict out, uint16_t *restrict sums,
                                 int n, struct box_factor f) {
    for (int k = 0; k < n; ++k) {
        uint16_t high = ((uint32_t)sums[k] * f.scale) >> 16;
        row[k] = high >> f.post;
        sums[k] += in[k] - out[k];
    }
}

// Vertical pass operates on individual bytes, even for RGBA. At most
// 97 * 255 + 48 fits in one 16-bit lane. The high half of each product
// and a small residual shift exactly reproduce the scalar quotient.
// No unaligned SIMD loads are assumed. GCC vectorizes adjacent columns.
#ifndef BOX_STRIPE
#define BOX_STRIPE 1024
#endif
[[gnu::hot]]
static inline void vertical_box(uint8_t *restrict dst, const uint8_t *restrict src,
                                int pitch, int stride, int height, int r, int reflected_height) {
    const struct box_factor f = box_factors[r];
    for (int x = 0; x < stride; x += BOX_STRIPE) {
        alignas(64) uint16_t sums[BOX_STRIPE];
        int n = gnu_min(stride - x, BOX_STRIPE);
        const uint8_t *top = src + x;
        for (int k = 0; k < n; ++k)
            sums[k] = top[k] * (r + 1) + r;
        for (int y = 1; y <= r; ++y) {
            const uint8_t *row = top + gnu_min(y, height - 1) * stride;
            for (int k = 0; k < n; ++k)
                sums[k] += row[k];
        }
        if (gnu_likely(height > 2 * r + 1)) {
            int mid_end = height - r - 1;
            for (int y = 0; y <= r; ++y)
                vertical_step(dst + x + y * pitch, top + (y + r + 1) * stride, top, sums, n, f);
            for (int y = r + 1; y < mid_end; ++y)
                vertical_step(dst + x + y * pitch, top + (y + r + 1) * stride,
                              top + (y - r) * stride, sums, n, f);
            for (int y = mid_end; y < height; ++y) {
                int enter = reflected_height ? reflected_height - 1 - (y + r + 1) : height - 1;
                vertical_step(dst + x + y * pitch, top + enter * stride,
                              top + (y - r) * stride, sums, n, f);
            }
        } else {
            for (int y = 0; y < height; ++y) {
                int enter = y + r + 1;
                if (enter >= height)
                    enter = reflected_height ? reflected_height - 1 - enter : height - 1;
                vertical_step(dst + x + y * pitch, top + enter * stride,
                              top + (y > r ? y - r : 0) * stride, sums, n, f);
            }
        }
    }
}

// Radius is at most one third of the padding. The entering sample can
// cross the centre line only once. Odd extents share the centre pixel.
// Reflect coverage only. The directional highlights remain independent.
[[gnu::hot]]
static inline void box_quadrant(uint8_t *restrict img, uint8_t *restrict tmp,
                                int width, int height, int r) {
    int w = (width + 1) / 2, h = (height + 1) / 2;
    const unsigned mul = box_multiplier(r);
    for (int pass = 0; pass < 3; ++pass) {
        for (int y = 0; y < h; ++y) {
            const uint8_t *restrict row = img + y * w;
            uint8_t *restrict dst = tmp + y * w;
            unsigned sum = row[0] * (r + 1);
            for (int i = 1; i <= r; ++i) sum += row[i];
            if (gnu_likely(w > 2 * r + 1)) {
                int mid_end = w - r - 1;
                unsigned edge0 = row[0];
                for (int x = 0; x <= r; ++x) {
                    dst[x] = box_mean(sum, r, mul);
                    sum += row[x + r + 1] - edge0;
                }
                for (int x = r + 1; x < mid_end; ++x) {
                    dst[x] = box_mean(sum, r, mul);
                    sum += row[x + r + 1] - row[x - r];
                }
                for (int x = mid_end; x < w; ++x) {
                    dst[x] = box_mean(sum, r, mul);
                    sum += row[width - 1 - (x + r + 1)] - row[x - r];
                }
            } else {
                for (int x = 0; x < w; ++x) {
                    dst[x] = box_mean(sum, r, mul);
                    int next = x + r + 1;
                    sum -= row[x > r ? x - r : 0];
                    sum += row[next < w ? next : width - 1 - next];
                }
            }
        }
        vertical_box(img, tmp, w, w, h, r, height);
    }
}

static inline void horizontal_box(const uint32_t *restrict row, uint32_t *restrict dst,
                                  int w, int r, unsigned mul) {
    uint64_t edge0 = box_channels(row[0]);
    uint64_t sum = edge0 * (r + 1);
    for (int i = 1; i <= r; ++i) sum += box_channels(row[gnu_min(i, w - 1)]);
    if (gnu_likely(w > 2 * r + 1)) {
        int mid_end = w - r - 1;
        uint64_t edge1 = box_channels(row[w - 1]);
        for (int x = 0; x <= r; ++x) {
            dst[x] = box_pack(sum, r, mul);
            sum -= edge0;
            sum += box_channels(row[x + r + 1]);
        }
        for (int x = r + 1; x < mid_end; ++x) {
            dst[x] = box_pack(sum, r, mul);
            sum -= box_channels(row[x - r]);
            sum += box_channels(row[x + r + 1]);
        }
        for (int x = mid_end; x < w; ++x) {
            dst[x] = box_pack(sum, r, mul);
            sum -= box_channels(row[x - r]);
            sum += edge1;
        }
    } else {
        for (int x = 0; x < w; ++x) {
            dst[x] = box_pack(sum, r, mul);
            sum -= box_channels(row[x > r ? x - r : 0]);
            sum += box_channels(row[gnu_min(x + r + 1, w - 1)]);
        }
    }
}

// Keep one arriving row as well as the 2r+1 live rows. Four 16-bit sums
// per pixel cost two more rows. Tiny images use the smaller full plane.
[[gnu::const]]
static inline size_t box_bytes(int w, int h, int r) {
    return (size_t)w * gnu_min(h, 2 * r + 4) * sizeof(uint32_t);
}

// The previous horizontal row can be overwritten only after its last
// subtraction. The input row being replaced has already gone through the
// horizontal filter. No copying of the padded border or full-size plane.
[[gnu::hot]]
static inline void box_region(uint32_t *restrict img, uint32_t *restrict tmp, int pitch,
                              int w, int h, int r) {
    const unsigned mul = box_multiplier(r);
    const int ring = 2 * r + 2;
    if (h <= ring + 2) {
        for (int pass = 0; pass < 3; ++pass) {
            for (int y = 0; y < h; ++y)
                horizontal_box(img + y * pitch, tmp + y * w, w, r, mul);
            vertical_box((uint8_t *)img, (const uint8_t *)tmp, pitch * 4, w * 4, h, r, 0);
        }
        return;
    }
    const struct box_factor f = box_factors[r];
    uint16_t *sums = (uint16_t *)(tmp + w * ring);
    for (int pass = 0; pass < 3; ++pass) {
        horizontal_box(img, tmp, w, r, mul);
        for (int k = 0; k < 4 * w; ++k)
            sums[k] = ((const uint8_t *)tmp)[k] * (r + 1) + r;
        for (int y = 1; y <= r; ++y) {
            uint32_t *row = tmp + y * w;
            horizontal_box(img + y * pitch, row, w, r, mul);
            for (int k = 0; k < 4 * w; ++k)
                sums[k] += ((const uint8_t *)row)[k];
        }
        int entering = r, leaving = 0;
        for (int y = 0; y < h; ++y) {
            if (y + r + 1 < h) {
                if (++entering == ring) entering = 0;
                horizontal_box(img + (y + r + 1) * pitch, tmp + entering * w, w, r, mul);
            }
            vertical_step((uint8_t *)(img + y * pitch), (const uint8_t *)(tmp + entering * w),
                          (const uint8_t *)(tmp + leaving * w), sums, 4 * w, f);
            if (y >= r && ++leaving == ring) leaving = 0;
        }
    }
}

static inline void box_rgba(uint32_t *restrict img, uint32_t *restrict tmp, int w, int h, int r) {
    box_region(img, tmp, w, w, h, r);
}
