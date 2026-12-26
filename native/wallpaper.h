// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "gnu23.h"
#include <stdint.h>
#include <stddef.h>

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
