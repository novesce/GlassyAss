// SPDX-License-Identifier: GPL-3.0-only
#include "box.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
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
    unsigned seed = 58881;
    for (int i = 0; i < w*h; ++i) {
        seed = seed * 1664525u + 1013904223u;
        rgba[i] = ref[i] = seed;
    }
    for (int pass = 0; pass < 3; ++pass) {
        for (int y = 0; y < h; ++y) line(ref + y*w, tmp + y*w, w, 1, r);
        for (int x = 0; x < w; ++x) line(tmp + x, ref + x, h, w, r);
    }
    // A lens can be a subrectangle with untouched pixels on both sides.
    uint32_t *work = malloc(box_bytes(w, h, r));
    uint32_t *padded = malloc((w+3u)*h*sizeof *padded);
    assert(work && padded);
    memset(padded, 0xad, (w+3u)*h*sizeof *padded);
    for (int y = 0; y < h; ++y)
        memcpy(padded + y*(w+3)+1, rgba + y*w, w*sizeof *rgba);
    box_rgba(rgba, work, w, h, r);
    assert(!memcmp(rgba, ref, w*h*sizeof *ref));
    box_region(padded + 1, work, w+3, w, h, r);
    for (int y = 0; y < h; ++y) {
        const uint32_t *row = padded + y*(w+3);
        assert(row[0] == 0xadadadad && row[w+1] == 0xadadadad && row[w+2] == 0xadadadad);
        assert(!memcmp(row+1, ref + y*w, w*sizeof *ref));
    }
    free(padded);
    free(work);
}
static void mirror(int w, int h, int r) {
    // Compare the reflected quadrant with the actual full-size filter.
    enum { N = 320 * 320 };
    static uint32_t rgba[N], tmp[N];
    static uint8_t mask[N], work[N];
    int pad = 3*r;
    w += 2*pad;
    h += 2*pad;
    int cols = (w+1)/2;
    for (int i = 0; i < w*h; ++i) {
        int x = i%w, y = i/w;
        if (x >= cols) x = w-1-x;
        if (y >= (h+1)/2) y = h-1-y;
        mask[y*cols+x] = x < pad || y < pad ? 0 : (x * 113 + y * 97) & 255;
        rgba[i] = mask[y*cols+x];
    }
    box_rgba(rgba, tmp, w, h, r);
    box_quadrant(mask, work, w, h, r);
    for (int y = 0; y < (h+1)/2; ++y)
        for (int x = 0; x < cols; ++x)
            assert(mask[y*cols+x] == rgba[y*w+x]);
}
int main(void) {
    for (unsigned r = 1; r <= 48; ++r) {
        unsigned d = 2*r + 1;
        for (unsigned n = 0; n <= 255*d; ++n) {
            assert(box_mean(n, r, box_multiplier(r)) == (n + r) / d);
            struct box_factor f = box_factors[r];
            assert(((n+r)*f.scale >> (16+f.post)) == (n+r)/d);
        }
        mirror(1, 1, r);
        mirror(18, 9, r);
        mirror(11, 28, r);
        mirror(26, 30, r);
        compare(1, 1, r);
        compare(19, 2*r+4, r);
        compare(17, 2*r+5, r);
        compare(33, 6*r+15, r);
        compare(5 + r % 8, 3 + r % 7, r);
        compare(254 + r % 5, 3, r);
    }
    compare(521, 37, 48);
    puts("All 48 radii match scalar RGBA and coverage filters");
}
