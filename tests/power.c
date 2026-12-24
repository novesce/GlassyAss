// SPDX-License-Identifier: GPL-3.0-only
#include "power.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    const uint64_t mb = UINT64_C(1) << 20;
    assert(automatic_mode(false, 0, -1, 0, 26) == FULL);
    assert(automatic_mode(false, 2048*mb, 8, 256, 35) == AERO);
    assert(automatic_mode(true, 512*mb, 1, 32, 26) == AERO);
    assert(automatic_mode(false, 0, 1, 16, 26) == AERO);
    assert(automatic_mode(true, 3072*mb, 4, 256, 35) == FROST);
    assert(automatic_mode(false, 3072*mb, 8, 256, 26) == FROST);
    assert(automatic_mode(false, 3072*mb, 8, 256, 29) == FULL);
    assert(automatic_mode(false, 8192*mb, 2, 128, 35) == FROST);
    assert(automatic_mode(false, 8192*mb, 8, 256, 35) == FULL);
    assert(wallpaper_shift(720, 1280, false) == 1);
    assert(wallpaper_shift(720, 1280, true) == 2);
    assert(wallpaper_shift(240, 320, true) == 0);
    assert(wallpaper_shift(INT32_MAX, INT32_MAX, true) == 23);
    for (unsigned mask = 0; mask < 8; ++mask) {
        struct work_budget b = work_budget(mask);
        assert(b.parallel == (mask == 0));
        uint64_t gib = UINT64_C(1) << 30;
        assert(slide_layers(b, gib, 720, 1280, 650, 400) == 0);
        assert(slide_layers(b, 2*gib, 720, 1280, 650, 400) == 0);
        assert(slide_layers(b, 3*gib, 720, 1280, 650, 400) == (mask ? 0 : CACHE_HOME + 4));
        assert(slide_layers(b, 0, 720, 1560, 650, 400) == (mask ? 0 : CACHE_HOME + 4));
        assert(slide_layers(b, 0, 1080, 2340, 960, 550) == (mask ? 0 : 2));
        assert(slide_layers(b, 0, 1, 1, 1, 0) == 0);
        assert(slide_layers(b, 0, INT32_MAX, INT32_MAX, INT32_MAX, INT32_MAX) == 0);
        assert(slide_layers(b, 0, 1, INT32_MAX, 1, 1) == (mask ? 0 : CACHE_HOME - 1));
        assert(b.prefetch == (mask ? 0u : 4194304u));
        assert(b.spare == ((mask & OFFSCREEN) ? 0u : (mask & LOW_MEMORY) ? 524288u : 3145728u));
    }
    puts("Heat, visibility and low-memory policies passed");
}
