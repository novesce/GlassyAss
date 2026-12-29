// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "gnu23.h"
#include <stdint.h>
#include <stddef.h>

// Pack two 16-bit dimensions for a procedural wallpaper. Work in 64 bits
// before scaling, even if a malformed size reaches the native boundary.
[[nodiscard, gnu::const]] static inline uint32_t wallpaper_size(int w, int h, int limit) {
    if (w <= 0 || h <= 0 || limit <= 0 || limit > 4096) return 0;
    int edge = gnu_max(w, h);
    if (edge > limit) {
        w = gnu_max(1, (int)(((int64_t)w * limit + edge / 2) / edge));
        h = gnu_max(1, (int)(((int64_t)h * limit + edge / 2) / edge));
    }
    return ((uint32_t)w << 16) | (uint32_t)h;
}

// Page displacement already includes the finger, fling and settle phases.
// Scale the existing bitmap uniformly, limit travel on long desktops and
// never expose an edge when a finger pulls past the first or last page.
struct wallpaper_pan { float left, extra; };
[[nodiscard, gnu::const, gnu::always_inline]] static inline struct wallpaper_pan wallpaper_position(
        int pages,float page,bool moving,bool reduced) {
    if(!moving || reduced || pages<=1) return (struct wallpaper_pan){0};
    float last=pages-1;
    float extra=pages>=4?.24f:.08f*last;
    float t=gnu_clamp(page,0.f,last)/last;
    return (struct wallpaper_pan){-extra*t,extra};
}

// Android RGBA_8888 in little-endian storage. Sample the interior of the
// cropped photo only when it is loaded. No per-frame bitmap readback.
[[nodiscard]] static inline bool wallpaper_light(const uint32_t *restrict rgba,
                                                 unsigned width,unsigned height) {
    if(!rgba || !width || !height) return false;
    unsigned total=0;
    for(unsigned y=1;y<18;y+=2) {
        const uint32_t *row=rgba+(size_t)(y*height/18)*width;
        for(unsigned x=1;x<14;x+=2) {
            uint32_t c=row[x*width/14];
            total+=54*(c&255)+183*(c>>8&255)+19*(c>>16&255);
        }
    }
    return total>=63*256*152;
}
