// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>
#include <string.h>

// A month is mostly clear pixels. Keep short literal runs, grouping gaps
// smaller than the run header. Bound both storage and work on dense tiles.
enum { MONTH_SIDE = 512, MONTH_LIMIT = MONTH_SIDE * MONTH_SIDE * sizeof(uint32_t) / 4 };
struct month_run { uint32_t offset, count; };

static inline size_t month_pack(const uint32_t *src, unsigned stride, uint8_t *dst, size_t capacity) {
    if (!src || stride < MONTH_SIDE || stride > 8192) return 0;
    size_t used = 0;
    for (unsigned y = 0; y < MONTH_SIDE; ++y, src += stride) {
        for (unsigned x = 0; x < MONTH_SIDE;) {
            while (x < MONTH_SIDE && !src[x]) ++x;
            if (x == MONTH_SIDE) break;
            unsigned start = x, end = ++x;
            while (x < MONTH_SIDE && x - end <= 2) {
                if (src[x]) end = x + 1;
                ++x;
            }
            struct month_run run = {y * MONTH_SIDE + start, end - start};
            size_t n = run.count * sizeof *src;
            if (used + sizeof run + n > capacity) return 0;
            if (dst) {
                memcpy(dst + used, &run, sizeof run);
                memcpy(dst + used + sizeof run, src + start, n);
            }
            used += sizeof run + n;
        }
    }
    return used;
}

static inline bool month_blit(uint32_t *dst, unsigned stride, const uint8_t *data,
                              size_t size, bool clear) {
    if (!dst || !data || !size || size > MONTH_LIMIT || stride < MONTH_SIDE || stride > 8192)
        return false;
    while (size) {
        struct month_run run;
        if (size < sizeof run) return false;
        memcpy(&run, data, sizeof run);
        data += sizeof run;
        size -= sizeof run;
        unsigned y = run.offset / MONTH_SIDE, x = run.offset % MONTH_SIDE;
        if (y >= MONTH_SIDE || !run.count || run.count > MONTH_SIDE - x) return false;
        size_t n = run.count * sizeof *dst;
        if (n > size) return false;
        if (clear) memset(dst + y * stride + x, 0, n);
        else memcpy(dst + y * stride + x, data, n);
        data += n;
        size -= n;
    }
    return true;
}
