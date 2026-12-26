// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// All three images share a transparent exterior. Keep exactly the same
// origin, filtering footprint and full bitmap dimensions during rotation.
enum { HAND_COUNT = 3, HAND_MAX = 2048, HAND_BYTES = 256 * 1024 };
struct hand_patch { uint32_t left, top, width, height; };

static inline size_t hand_bytes(struct hand_patch p, unsigned w, unsigned h) {
    if (!w || !h || w > HAND_MAX || h > HAND_MAX || p.left >= w || p.top >= h ||
        !p.width || !p.height || p.width > w - p.left || p.height > h - p.top)
        return 0;
    size_t bytes = p.width * p.height * sizeof(uint32_t);
    return bytes <= HAND_BYTES && bytes * 4 <= (size_t)w * h * 4 ? bytes : 0;
}

// The common PNG case has long transparent rows. Follow the two edges
// only until the row is inside the already-known union.
static inline struct hand_patch hand_union(const uint8_t *const pixels[HAND_COUNT],
        const unsigned stride[HAND_COUNT], unsigned w, unsigned h) {
    if (!w || !h || w > HAND_MAX || h > HAND_MAX) return (struct hand_patch){};
    unsigned left = w, right = 0, top = h, bottom = 0;
    for (unsigned i = 0; i < HAND_COUNT; ++i) {
        if (!pixels[i] || stride[i] < w * 4 || stride[i] % 4) return (struct hand_patch){};
        for (unsigned y = 0; y < h; ++y) {
            const uint32_t *row = (const uint32_t *)(pixels[i] + (size_t)y * stride[i]);
            unsigned x = 0, end = w;
            unsigned stop = y >= top && y < bottom ? left : w;
            while (x < stop && !row[x]) ++x;
            if (x == w) continue;
            if (x < left) left = x;
            while (end > right && !row[end - 1]) --end;
            right = end;
            if (y < top) top = y;
            if (y >= bottom) bottom = y + 1;
        }
    }
    if (!right) return (struct hand_patch){};
    return (struct hand_patch){left, top, right - left, bottom - top};
}

static inline bool hand_restore(uint8_t *dst, unsigned stride, unsigned w, unsigned h,
                                const uint8_t *packed, size_t length, unsigned index) {
    struct hand_patch p;
    if (!dst || !packed || length < sizeof p || index > HAND_COUNT) return false;
    memcpy(&p, packed, sizeof p);
    const size_t size = hand_bytes(p, w, h);
    if (!size || length != sizeof p + HAND_COUNT * size || stride < w * 4) return false;
    dst += (size_t)p.top * stride + p.left * 4;
    if (index == HAND_COUNT) {
        for (unsigned y = 0; y < p.height; ++y)
            memset(dst + (size_t)y * stride, 0, p.width * 4);
        return true;
    }
    const uint8_t *src = packed + sizeof p + index * size;
    for (unsigned y = 0; y < p.height; ++y)
        memcpy(dst + (size_t)y * stride, src + y * p.width * 4, p.width * 4);
    return true;
}
