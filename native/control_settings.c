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

void control_setup_state(uint8_t out[4], int event, bool enable, bool enabled, bool wanted, bool granted) {
    int result = control_setup(event,enable,enabled,wanted,granted);
    out[0] = port_controls_setup_enabled(result);
    out[1] = port_controls_setup_pending(result);
    out[2] = port_controls_setup_granted(result);
    out[3] = (result & SETUP_PROMPT) != 0;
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

void control_style_words(int32_t out[CONTROL_STYLE_WORDS], float density, int width, bool dark, int ink) {
    struct control_style style = control_style(density,width,dark,ink);
    int32_t raw[24];
    static_assert(sizeof raw == sizeof style);
    memcpy(raw,&style,sizeof raw);
    // Emit each row in View setter order, including the common paddings.
    int at = 0;
    for (int i=0; i<8; i+=4) {
        out[at++] = raw[i];
        out[at++] = style.metrics.start;
        out[at++] = raw[port_offset_1(i)];
        out[at++] = raw[port_offset_2(i)];
        out[at++] = raw[port_offset_3(i)];
        out[at++] = style.metrics.vertical;
        out[at++] = style.metrics.gap;
    }
    out[at++] = style.metrics.symbol;
    memcpy(out+at,raw+12,10*sizeof *out);
    at += 10;
    // ControlSettings.Icon order, starting at BACK. CHECK uses the accent.
    out[at++] = raw[port_controls_arrow_ink_word(true)];
    out[at++] = raw[port_controls_arrow_ink_word(false)];
    static const uint32_t tiles[][2] = {
        {0xff52d7fb,0xff12aeed}, {0xff76b5ff,0xff375bef}, {0xffffbd62,0xffef9028},
        {0xffef7364,0xffeb4d3d}, {0xff5e99f5,0xff3377f6}, {0xff007aff,0xff007aff},
        {0xff41dd43,0xff24a126}
    };
    static_assert(27 + sizeof tiles/sizeof *out == CONTROL_MARKS);
    memcpy(out+at,tiles,sizeof tiles);
    // Each mark gets its final ink. Only the two directional marks can
    // mirror. The first three marks have no private icon or tile gradient.
    for (int index=0; index<10; ++index)
        out[CONTROL_MARKS+index]=port_cc_directional_mark(index) ? out[port_cc_arrow_ink_index(index)] :
                                 index==2 ? style.accent : -1;
    static constexpr int tick[]={20,2,3,10,8,15,18,5,7};
    static_assert(CONTROL_TICK+gnu_countof(tick)==CONTROL_TRANSFORMS);
    for (size_t i=0; i<gnu_countof(tick); ++i) out[CONTROL_TICK+i]=ga_dp(tick[i],density);
    // Match the fixed square layout params. Only Back and Next mirror.
    for (int i=0; i<10; ++i) {
        int side = i==0 ? ga_dp(40,density) : i==1 ? style.metrics.next :
                   i==2 ? style.metrics.check : style.metrics.symbol;
        float scale=side/30.f;
        float transform[]={scale,i==0 ? -1.f : 1.f,i==1 ? -1.f : 1.f,15.f};
        memcpy(out+CONTROL_TRANSFORMS+4*i,transform,sizeof transform);
    }
}

void control_switch_rows(int32_t *rows, int count, float density, bool dark) {
    for (int i=0; i<count; ++i, rows+=CONTROL_SLIDE_WORDS) {
        if (!rows[0]) continue;
        control_slides(rows+1,1,density,dark);
        rows[0] = 0;
    }
}
