// SPDX-License-Identifier: GPL-3.0-only
#include "power.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    for (int automatic = FULL; automatic <= FAST; ++automatic)
        for (int choice = -1; choice <= FAST + 1; ++choice)
            for (int low = 0; low <= 1; ++low) {
                int plan = render_plan(choice, automatic, low);
                int saved = choice < 0 || choice > FAST ? AUTOMATIC : choice;
                int mode = saved ? saved : automatic;
                assert((plan & 7) == saved && ((plan >> 3) & 7) == mode);
                assert(!!(plan & RENDER_LEGACY) == (automatic == FAST && !saved));
                assert(!!(plan & RENDER_LOW) == (low || mode != FULL || automatic >= AERO));
            }
    assert(software_renderer("ANGLE (Google, Vulkan SwiftShader Device)"));
    assert(software_renderer("llvmpipe (LLVM 17)"));
    assert(software_renderer("SoFtPiPe"));
    assert(software_renderer("Software Rasterizer"));
    assert(!software_renderer(nullptr) && !software_renderer("Adreno 640"));
    const uint64_t mb = UINT64_C(1) << 20;
    assert(automatic_mode(false, 0, -1, 0, 26) == FULL);
    assert(automatic_mode(false, 2048*mb, 8, 256, 35) == AERO);
    assert(automatic_mode(false, 1024*mb+1, 4, 256, 26) == AERO);
    assert(automatic_mode(false, 1024*mb, 4, 256, 26) == FAST);
    assert(automatic_mode(true, 512*mb, 1, 32, 26) == FAST);
    assert(automatic_mode(true, 64*mb, 1, 16, 26) == FAST);
    assert(automatic_mode(false, 0, 1, 16, 26) == FAST);
    assert(automatic_mode(false, 0, 1, 48, 26) == AERO);
    assert(automatic_mode(true, 3072*mb, 4, 256, 35) == FROST);
    assert(automatic_mode(false, 3072*mb, 8, 256, 26) == FROST);
    assert(automatic_mode(false, 3072*mb, 8, 256, 29) == FULL);
    assert(automatic_mode(false, 8192*mb, 2, 128, 35) == FROST);
    assert(automatic_mode(false, 8192*mb, 8, 256, 35) == FULL);
    assert(wallpaper_shift(720, 1280, false) == 1);
    assert(wallpaper_shift(720, 1280, true) == 2);
    assert(wallpaper_shift(240, 320, true) == 0);
    assert(wallpaper_shift(INT32_MAX, INT32_MAX, true) == 23);
    const uint64_t ram = 740*mb;
    assert(solid_layers(ram,256*mb,192*mb,128*mb,4096,480,854,420,256) == 4);
    assert(solid_layers(ram,16*mb,192*mb,128*mb,4096,480,854,420,256) == 0);
    assert(solid_layers(ram,256*mb,192*mb,128*mb,4095,480,854,420,256) == 0);
    assert(solid_layers(64*mb,32*mb,16*mb,8*mb,4096,240,320,180,136) == 0);
    assert(software_layers(ram, 192*mb, 128*mb, 4096, 480,854,420,256) == CACHE_BACKDROP+5);
    assert(software_layers(ram, 192*mb, 128*mb, 16384, 480,854,420,256) == CACHE_BACKDROP+5);
    assert(software_layers(ram, 192*mb, mb, 4096, 480,854,420,256) == 0);
    assert(software_layers(ram, 16*mb, 8*mb, 4096, 480,854,420,256) == 0);
    assert(software_layers(ram, 64*mb, 32*mb, 4096, 480,854,0,0) == CACHE_BACKDROP);
    assert(software_layers(ram, 192*mb, 128*mb, -1, 480,854,420,256) == 0);
    assert(software_layers(UINT64_MAX, UINT64_MAX, UINT64_MAX, 4096,
        INT32_MAX, INT32_MAX, INT32_MAX, INT32_MAX) == 0);
    // Running trim: keep only the visible wallpaper when both the heap
    // and Linux have headroom. Count even a partially occupied last page.
    for (long page = 4096; page <= 65536; page *= 4) {
        uint64_t bytes = (480 * 854 * 4 + page - 1) / page * page;
        assert(retained_canvas(ram, bytes*64, 192*mb, 128*mb, page, 480,854) == CACHE_BACKDROP);
        assert(retained_canvas(ram, bytes*64-1, 192*mb, 128*mb, page, 480,854) == 0);
        assert(retained_canvas(ram, 256*mb, 192*mb, bytes*16-1, page, 480,854) == 0);
    }
    assert(retained_canvas(ram, 256*mb, 64*mb, 48*mb, 4096, 480,854) == 0);
    assert(retained_canvas(512*mb, 256*mb, 192*mb, 128*mb, 4096, 480,854) == 0);
    assert(retained_canvas(4096*mb, 512*mb, 256*mb, 128*mb, 4096, 720,1280) == 0);
    assert(retained_canvas(ram, 256*mb, 192*mb, 128*mb, 0, 480,854) == 0);
    assert(canvas_first(20, 256, 4, 0, 854, 9) == 0);
    assert(canvas_first(20, 256, 4, 851, 1705, 0) == 3);
    assert(canvas_first(20, 256, 4, 3900, 4754, 16) == 15);
    // Equally covered endpoints must not evict each other on reversal.
    assert(canvas_first(8, 100, 2, 60, 240, 0) == 0);
    assert(canvas_first(8, 100, 2, 60, 240, 1) == 1);
    assert(canvas_first(20, 256, 4, 0, 0, 7) == 0);
    assert(canvas_first(INT32_MAX, 1, 1, INT32_MAX-1, INT32_MAX, 0) == INT32_MAX-1);
    assert(canvas_margin(256, 4, 854) == 43);
    assert(canvas_margin(256, 5, 854) == 0);
    assert(canvas_margin(0, 5, 854) == 0);
    assert(canvas_margin(INT32_MAX, INT32_MAX, 1) == 0);
    // Brute-force the interval endpoints, including odd heights and ties.
    for (int pitch = 1; pitch <= 31; ++pitch) {
        for (int height = 1; height <= 5 * pitch; ++height) {
            int cap = (height + pitch - 1) / pitch;
            int margin = canvas_margin(pitch, cap, height);
            int lo = 2*pitch - margin, hi = (2+cap)*pitch - height + margin;
            for (int y = lo-1; y <= hi+1; ++y)
                assert((canvas_first(10, pitch, cap, y, y+height, 2) == 2) == (lo <= y && y <= hi));
        }
    }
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
