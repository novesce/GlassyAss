// SPDX-License-Identifier: GPL-3.0-only
#include "box.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void line(const uint32_t *in, uint32_t *out, int n, int stride, int r) {
    for (int i = 0; i < n; ++i) {
        uint32_t pixel = 0;
        for (int lane = 0; lane < 32; lane += 8) {
            unsigned sum = r;
            for (int x = i - r; x <= i + r; ++x)
                sum += (in[(x < 0 ? 0 : x >= n ? n - 1 : x) * stride] >> lane) & 255;
            pixel |= sum / (2 * r + 1) << lane;
        }
        out[i * stride] = pixel;
    }
}

static void compare(int w, int h, int r) {
    enum { N = 521 * 37 };
    static uint32_t rgba[N], ref[N], tmp[N];
    static uint8_t mask[N], work[N];
    unsigned seed = 58881;
    for (int i = 0; i < w*h; ++i) {
        seed = seed * 1664525u + 1013904223u;
        rgba[i] = ref[i] = seed;
        mask[i] = (uint8_t)seed;
    }
    for (int pass = 0; pass < 3; ++pass) {
        for (int y = 0; y < h; ++y) line(ref + y*w, tmp + y*w, w, 1, r);
        for (int x = 0; x < w; ++x) line(tmp + x, ref + x, h, w, r);
    }
    box_rgba(rgba, tmp, w, h, r);
    box_mask(mask, work, w, h, r);
    assert(!memcmp(rgba, ref, w*h*sizeof *ref));
    for (int i = 0; i < w*h; ++i) assert(mask[i] == (uint8_t)ref[i]);
}
int main(void) {
    for (unsigned r = 1; r <= 48; ++r) {
        unsigned d = 2*r + 1;
        for (unsigned n = 0; n <= 255*d; ++n)
            assert(box_mean(n, r, box_multiplier(r)) == (n + r) / d);
        compare(1, 1, r);
        compare(5 + r % 8, 3 + r % 7, r);
        compare(254 + r % 5, 3, r);
    }
    compare(521, 37, 48);
    puts("All 48 radii match scalar RGBA and coverage filters");
}
