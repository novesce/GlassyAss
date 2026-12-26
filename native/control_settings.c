// SPDX-License-Identifier: GPL-3.0-only
#include "control_settings.h"
#include "ported.h"
#include "launcher_math.h"
#include "gnu23.h"
#include <math.h>
#include <string.h>

struct control_options control_options(float d, int screen_width) {
    return (struct control_options){
        .plain = {ga_dp(16,d), ga_dp(12,d), ga_dp(42,d), 0},
        .icon = {ga_dp(64,d), ga_dp(16,d), ga_dp(40,d), ga_dp(18,d)},
        .start = ga_dp(16,d), .symbol = ga_dp(30,d), .vertical = ga_dp(5,d),
        .gap = ga_dp(6,d), .next = ga_dp(25,d), .track_w = ga_dp(60,d),
        .track_h = ga_dp(26,d), .line = gnu_max(1, ga_dp(1,d)),
        .check = screen_width * 4 / 100
    };
}

int control_setup(int event, bool enable, bool enabled, bool wanted, bool granted) {
    int flags = enable || enabled ? SETUP_ENABLED : 0;
    switch (event) {
    case SETUP_OPEN:
        // A stale preference alone must not opt a user back in.
        wanted &= granted;
        break;
    case SETUP_TOGGLE:
        if (!granted) flags |= SETUP_PROMPT;
        wanted = !granted || !wanted;
        break;
    case SETUP_CHECK:
        // Preserve a pending request on denial or a return via Back.
        break;
    default:
        return 0;
    }
    if (wanted) flags |= SETUP_WANTED;
    if (wanted && granted) flags |= SETUP_GRANTED;
    return flags;
}

// This switch interpolates unpremultiplied ARGB channels, including the
// translucent off state. Truncate each channel before packing the result.
static uint32_t mix(uint32_t off, uint32_t on, float progress) {
    uint32_t result = 0;
    for (int shift = 0; shift < 32; shift += 8) {
        int a = (off >> shift) & 255, b = (on >> shift) & 255;
        result |= (uint32_t)(a + (b - a) * progress) << shift;
    }
    return result;
}

struct control_switch control_switch_frame(int width, int height, float density,
                                           bool dark, bool rtl, float start, bool on, float fraction) {
    float progress = start + ((on ? 1.f : 0.f) - start) * fminf(1, fmaxf(0, fraction));
    progress = fminf(1, fmaxf(0, progress));
    uint32_t track = mix(dark ? 0x33ffffffu : 0x1a000000u,
                         dark ? 0xff30d158u : 0xff34c759u, progress);
    // Match individually rounded Android dimensions. The nominal thumb is
    // 35 x 22 dp inside a 60 x 26 dp track, with two dp on every edge.
    float w = fmaxf(0, width), h = fmaxf(0, height);
    float pad = fminf(fminf(w, h) * .5f, fmaxf(0, roundf(2 * density)));
    float size = fminf(w - 2 * pad, fmaxf(0, roundf(35 * density)));
    float left = pad + (w - 2 * pad - size) * (rtl ? 1 - progress : progress);
    return (struct control_switch){track, progress, left, pad, left + size, h - pad};
}

void control_slides(void *rows, int count, float density, bool dark) {
    static_assert(sizeof(struct control_slide)==24 && sizeof(struct control_switch)==24);
    unsigned char *ptr = rows;
    for (int i=0; i<count; ++i) {
        struct control_slide s;
        memcpy(&s,ptr,sizeof s);
        struct control_switch result = control_switch_frame(s.width,s.height,density,dark,
                                                           s.rtl,s.start,s.on,s.fraction);
        memcpy(ptr,&result,sizeof result);
        ptr += sizeof result;
    }
}

struct control_style control_style(float density, int width, bool dark, int ink) {
    return (struct control_style){control_options(density,width), port_control_style_accent(dark),
        port_control_style_ripple(dark), port_control_style_stroke(dark), port_control_style_hint(dark), port_control_style_note(dark), port_control_style_arrow(true,ink), port_control_style_arrow(false,ink)};
}

void control_switch_rows(int32_t *rows, int count, float density, bool dark) {
    for (int i=0; i<count; ++i, rows+=CONTROL_SLIDE_WORDS) {
        if (!rows[0]) continue;
        control_slides(rows+1,1,density,dark);
        rows[0] = 0;
    }
}
