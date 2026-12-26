// SPDX-License-Identifier: GPL-3.0-only
// Output is a deterministic sequence of complete pixel planes. Compile this
// driver against both trees to catch differences shared by both current paths.
#include "launcher_glass.h"
#include "glass/mobile.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { SIDE = 1025 };
static uint32_t src[SIDE * SIDE], dst[SIDE * SIDE];

static int next(int bound) {
    static uint32_t state = 221;
    state = state * 1664525u + 1013904223u;
    return (state >> 4) % bound;
}

int main(void) {
    for (int i = 0; i < SIDE * SIDE; ++i)
        src[i] = next(1 << 24) | 0xff000000u;
    for (int t = 0; t < 225; ++t) {
        int w = 3 + next(495);
        int h = 3 + next(377);
        int pad = next(((w < h ? w : h) + 1) / 2);
        if (t < 6) {
            w = 1023 + t % 3;
            h = 1023 + (t + 2) % 3;
        }
        size_t size = (size_t)w * h;
        int p[19] = {1 + t % 7, 99, t % 4 ? next(101) : -1};
        for (int i = 3; i < 17; ++i) p[i] = next(101);
        memset(dst, 0xab, size * sizeof *dst);
        float density = .5f + .01f * next(441);
        float depth = .01f * (next(30) + 1);
        float radius = next(180);
        assert(paint_lens(src, dst, w, h, pad, radius, depth, density, p));
        assert(fwrite(dst, sizeof *dst, size, stdout) == size);
        if (t % 11 == 0) scratch_idle();
        if (t % 23 == 0) scratch_trim();
        struct grid g = {.width = w, .height = h, .dock = {0, 0, w, h},
                         .search = {w / 4, h / 4, w / 2, h / 2}};
        assert(launcher_glass(&g, src, dst, -1, .2f, next(90)));
        assert(fwrite(dst, sizeof *dst, size, stdout) == size);
    }
    return fflush(stdout) != 0;
}
