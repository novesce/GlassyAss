// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>
#include "box_factors.h"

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

// Vertical pass operates on individual bytes, even for RGBA. At most
// 97 * 255 + 48 fits in one 16-bit lane. The high half of each product
// and a small residual shift exactly reproduce the scalar quotient.
// No unaligned SIMD loads are assumed. GCC vectorizes adjacent columns.
#ifndef BOX_STRIPE
#define BOX_STRIPE 1024
#endif
static inline void vertical_box(uint8_t *restrict dst, const uint8_t *restrict src,
                                int stride, int height, int r, int reflected_height) {
    const struct box_factor f = box_factors[r];
    for (int x = 0; x < stride; x += BOX_STRIPE) {
        _Alignas(64) uint16_t sums[BOX_STRIPE];
        int n = stride - x < BOX_STRIPE ? stride - x : BOX_STRIPE;
        for (int k = 0; k < n; ++k)
            sums[k] = src[x+k] * (r+1) + r;
        for (int y = 1; y <= r; ++y) {
            const uint8_t *row = src + x + (y < height ? y : height-1) * stride;
            for (int k = 0; k < n; ++k)
                sums[k] += row[k];
        }
        for (int y = 0; y < height; ++y) {
            uint8_t *row = dst + x + y*stride;
            const uint8_t *out = src + x + (y > r ? y-r : 0)*stride;
            int enter = y+r+1;
            if (enter >= height)
                enter = reflected_height ? reflected_height - 1 - enter : height-1;
            const uint8_t *in = src + x + enter*stride;
            for (int k = 0; k < n; ++k) {
                uint16_t high = ((uint32_t)sums[k] * f.scale) >> 16;
                row[k] = high >> f.post;
                sums[k] += in[k] - out[k];
            }
        }
    }
}


// Radius is at most one third of the padding. The entering sample can
// cross the centre line only once. Odd extents share the centre pixel.
// Reflect coverage only. The directional highlights remain independent.
static inline void box_quadrant(uint8_t *restrict img, uint8_t *restrict tmp,
                                int width, int height, int r) {
    int w = (width+1)/2, h = (height+1)/2;
    const unsigned mul = box_multiplier(r);
    for (int pass = 0; pass < 3; ++pass) {
        for (int y = 0; y < h; ++y) {
            const uint8_t *row = img + y*w;
            uint8_t *dst = tmp + y*w;
            unsigned sum = row[0] * (r+1);
            for (int i = 1; i <= r; ++i) sum += row[i];
            for (int x = 0; x < w; ++x) {
                dst[x] = box_mean(sum, r, mul);
                int next = x+r+1;
                sum -= row[x > r ? x-r : 0];
                sum += row[next < w ? next : width-1-next];
            }
        }
        vertical_box(img, tmp, w, h, r, height);
    }
}

static inline void box_rgba(uint32_t *restrict img, uint32_t *restrict tmp, int w, int h, int r) {
    const unsigned mul = box_multiplier(r);
    for (int pass = 0; pass < 3; ++pass) {
        for (int y = 0; y < h; ++y) {
            const uint32_t *row = img + y*w;
            uint32_t *dst = tmp + y*w;
            uint64_t sum = box_channels(row[0]) * (r+1);
            for (int i = 1; i <= r; ++i) sum += box_channels(row[i < w ? i : w-1]);
            for (int x = 0; x < w; ++x) {
                dst[x] = box_pack(sum, r, mul);
                sum -= box_channels(row[x > r ? x-r : 0]);
                sum += box_channels(row[x+r+1 < w ? x+r+1 : w-1]);
            }
        }
        vertical_box((uint8_t *)img, (const uint8_t *)tmp, w*4, h, r, 0);
    }
}
