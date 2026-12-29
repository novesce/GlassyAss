// SPDX-License-Identifier: GPL-3.0-only
#include "surface_plan.h"
#include "material.h"
#include "power.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int32_t ink(const float *p) {
    int32_t i;
    memcpy(&i, p, sizeof i);
    return i;
}

// Verify measurement and rounding independently of the native draw plan.
static void profiles(void) {
    const int small[] = {0, 499, 500, 599, 600, 719, 720, 840};
    for (int i = 0; i < 8192; ++i) {
        float d = .625f + (i >> 6) * .03125f;
        struct surface_screen input = {1081, 2399, 51, 99, 5, 21, 7,
            small[i & 7], i & 8 ? 600 : 599, i & 16, i & 32, i & 64, i & 128,
            89, 3, 2, 18, 9, 6, -5, d, (i % 67) * 1.125f};
        if (i & 256) input.density = d = nextafterf(d, 0);
        float width = input.text_width + (int)floor(10.f*d + .5) + (int)floor(4.f*d + .5);
        int32_t actual[SURFACE_SCREEN], bits;
        memcpy(&bits, &width, sizeof bits);
        int32_t expected[41] = {
            1081, 2399, 51, 99, 5, 21, 7, (int)ceil(width) + 2 * (int)floor(9.f*d + .5),
            small[i & 7] >= 720 ? 2 : small[i & 7] >= 500 || input.width_dp >= 600 ? 1 : 0,
            small[i & 7] >= 600 && input.hinge, input.rtl,
            !input.labels ? -1 : input.flexible ? 0 : 1, 89, 3, bits,
            [19] = 2, 18, 9, [28] = 6, -5
        };
        surface_profile(input, actual);
        assert(sizeof actual == sizeof expected && !memcmp(actual, expected, sizeof actual));
        actual[14] = 31;
        actual[15] = 91 + i % 127;
        actual[18] = 201;
        LookValues look = {};
        float plan[SCENE_LAYOUT];
        surface_scene(d, actual, look, (struct scene_options){.lite=i&1, .tiny=i&2}, plan);
        assert(plan[SCENE_FROST_W] == fmaxf(1, (int)plan[7]/3));
        assert(plan[SCENE_FROST_H] == fmaxf(1, (int)plan[8]/3));
        float radius = actual[15]*.2f;
        assert(plan[SCENE_BADGE_RADIUS] == radius && plan[SCENE_BADGE_WIDTH] == actual[15]*.03f);
        assert(plan[SCENE_BADGE_HALF] == radius*.45f);
    }
}

static void paints(void) {
    int32_t base[HOME_COLORS] = {[HOME_FLAT] = 21, [HOME_FROST] = 22, [HOME_CELL] = 23};
    int32_t ink[INK_COUNT] = {[INK_CAPTION] = 41, [INK_DOCK] = 42, [INK_PILL] = 43};
    int32_t defaults[LK_WIDGET_INK - LK_INK + 1], b[SURFACE_BRUSHES];
    for (int j = LK_INK; j <= LK_WIDGET_INK; ++j) defaults[j-LK_INK] = 1000+j;
    LookValues look = {[LK_CAPTIONS] = 1};
    for (int i = 0; i < 4096; ++i) {
        int mode = 1 + (i % 4), global = i % (LK_CLAY+1);
        look[LK_OFFSET] = global;
        look[LK_OFFSET+LK_STRIDE*LK_LEFT] = -1;
        look[LK_OFFSET+LK_STRIDE*LK_RIGHT] = (i>>1)%3;
        look[LK_OFFSET+LK_STRIDE*LK_FOLDERS] = i & 64 ? -1 : LK_GLASS;
        look[LK_WASH] = i%101;
        int32_t override = i & 128 ? (int32_t)0xffaabbcc : 0;
        for (int j = LK_INK; j <= LK_WIDGET_INK; ++j) look[j] = override;
        ink[INK_ACCENT] = i & 256;
        unsigned style = dial_style(look, i&4, i&8, mode != FULL);
        struct surface_material t = {style, mode, i&16, i&32, i&512};
        surface_brushes(look, defaults, base, ink, t, b);
        if (!i) {
            static_assert(BRUSH_BADGE == 20 && SURFACE_BRUSHES == 171);
            for (int t = -2; t <= 500; ++t) {
                float alpha = t < 0 ? 1 : fmaxf(0, fminf(1, (t - 50)/150.f));
                int age = t < 0 || t >= 200 ? 150 : t < 50 ? 0 : t-50;
                unsigned pair = b[20+age];
                assert(pair == (unsigned)dial_badge(t));
                assert((0xeeedefu | pair<<24) == (0xeeedefu | (unsigned)(alpha*243)<<24));
                assert((0x171719u | (pair & 0xff00)<<16) == (0x171719u | (unsigned)(alpha*255)<<24));
            }
            assert(dial_badge(INT64_MIN) == b[170] && dial_badge(INT64_MAX) == b[170]);
        }
        assert(b[BRUSH_DOCK] == 42 && b[BRUSH_SEARCH] == 43);
        assert(b[BRUSH_FLAT] == 21 && b[BRUSH_FROST] == 22);
        assert(b[BRUSH_FAST] == (t.night ? (int32_t)0xff263958 : 21));
        assert(b[BRUSH_FOLDER] == ((i&64) && global > LK_GLASS ? 0 : t.lens ? 23 : 21));
        for (int side = 0; side < 2; ++side) {
            int m = side ? (i>>1)%3 : global;
            assert(b[BRUSH_LEFT+side] == (!m ? -1 : m == LK_GLASS ? 0x44282939 : 0));
        }
        assert(b[BRUSH_TITLE] == (override ? override : 41));
        assert(b[BRUSH_FACE] == (override ? override : 1000+LK_FACE));
        assert(b[BRUSH_HOUR] == (override ? override : 1000+LK_CLOCK));
        assert(b[BRUSH_SECOND] == (override ? override : 1000+LK_HAND));
        assert(b[BRUSH_MARK] == (override ? override : 1000+LK_MARK));
        assert(b[BRUSH_NUMBER] == (override ? override : (int32_t)0xff000000));
        assert(b[BRUSH_DIGITAL] == (override ? override : -1));
        int sky = override ? override : 1000+LK_SKY;
        unsigned wash = look[LK_WASH] ? (sky & 0xffffff) | ((unsigned)(look[LK_WASH]*255/100) << 24) : 0;
        assert((unsigned)b[BRUSH_WASH] == wash);
        assert((unsigned)b[BRUSH_BACKGROUND] == (mode == FAST ? 0xff0a142c : 0xff1c3460));
        for (int selected = -1; selected <= 1; ++selected) {
            int controls = style | (mode << 9);
            if (selected == 0) controls &= ~4;
            if (selected == 1) controls &= ~8;
            if (t.reduced) controls |= 32;
            if (ink[INK_ACCENT]) controls |= 64;
            assert(b[BRUSH_CONTROLS+1+selected] == controls);
        }
    }
}

static void panes(void) {
    struct dial_buffer f = {.scene = {
        {DOCK, -1, 4.25f, 630, 302, 82.5f, 1, 0},
        {SEARCH, -4, 70, 580, 175, 51, .75f, 0}
    }};
    const struct surface_view screen = {400, 750, 0, 2, false};
    struct dial_view v = {.width=400, .height=750, .density=2, .elapsed=-1};
    for (int i = 0; i < 512; ++i) {
        int mode = 1 + (i & 3);
        v.controls = (mode << MODE_SHIFT) | (i&4 ? REDUCE_TINT : 0) | (i&8 ? PAN_SKY : 0)
            | (i&16 ? HAS_ACCENT : 0) | (i&32 ? REPLACE_PILL : 0) | (i&64 ? REPLACE_DOCK : 0);
        v.launcher = i & 128;
        v.glass_width = i&256 ? 400 : 0;
        v.glass_height = i&256 ? 750 : 0;
        assert(dial_frame(&v, f.scene, 2, f.draw));
        struct dial_row before[] = {f.draw[0], f.draw[1]};
        assert(surface_present(&f, 2, screen, 0, 0) == 2);
        for (int j = 0; j < 2; ++j) {
            int old = before[j].op, op = f.draw[j].op;
            const float *p = f.draw[j].words;
            assert((op & DRAW_SEARCH) == (old & DRAW_SEARCH));
            if (old & (DRAW_COATING_ONLY | DRAW_AERO)) {
                assert(op == old);
                continue;
            }
            bool solid = old & (DRAW_FAST | DRAW_FROST);
            int fill = solid ? (old & DRAW_FROST ? 4 : 3) : old & DRAW_FLAT ? 2 : j;
            assert(((op >> 4) & 7) == fill);
            assert(!!(op & CANVAS_MASK_PATH) == !!(old & (DRAW_LAUNCHER | DRAW_CLIP)));
            assert(p[19] == (solid ? before[j].pane.radius : before[j].pane.inner));
            if (old & DRAW_LAUNCHER) {
                float bounds[] = {f.scene[j].x, f.scene[j].y, p[4], p[5]};
                assert(!memcmp(bounds, p+14, sizeof bounds));
            }
        }
    }
}

static void signals(void) {
    struct dial_buffer f = {.scene = {
        {GRID_RUN, 0, 0, 0, 400, 800, 0, 1},
        {ICON, 0, 10, 10, 32, 32, 1, 0},
        {CLOCK, OPEN_CLOCK, 0, 50, 128, 128, 1, 0}
    }};
    struct dial_view v = {.width=400, .height=800, .density=2, .elapsed=-1, .retained=true};
    float *meta = f.draw[MAX_COMMANDS-1].words;
    for (int n = 0; n < 128; ++n) {
        struct surface_view screen = {400, 800, n&1, 2, false};
        f.scene[MAX_COMMANDS-1].slot = n&2 ? 0 : -1;
        f.scene[MAX_COMMANDS-1].alpha = n&4;
        uint16_t tag = n&8 ? 8 : n&16 ? 0 : UINT16_MAX;
        memcpy(meta+CANVAS_PAGES, &tag, sizeof tag);
        v.controls = (n&32 ? HAS_LEFT : 0) | (n&64 ? LIVE_SECONDS : 0);
        assert(dial_frame(&v, f.scene, 3, f.draw));
        assert(surface_present(&f, 3, screen, 7, 345) == 3);
        int status = meta[3];
        assert(!!(status&1) == !!(n&4));
        assert(!!(status&2) == (tag==8 || (!(n&32) && (n&64))));
        assert(!!(status&4) == !!meta[5]);
        assert(surface_present(&f, 0, screen, 7, 345) == 0);
        assert(!((int)meta[3] & 3));
    }
}

int main(void) {
    signals();
    profiles();
    paints();
    panes();
    enum { N = 11, LAST = MAX_COMMANDS - 1 };
    struct dial_buffer f = {.scene = {
        {GRID_RUN, 1, 0, 0, 1080, 2200, -127.75f, 2},
        {ICON, 0, -29.25f, 51.5f, 92.5f, 92.5f, 1, 0},
        {ICON, 1, 351, 219, 100, 100, .625f, 0},
        {ICON, 2, 1400, 99, 101, 101, 1, 0},
        {PAGE_START, 0, 201.75f, 301, .9f, -12, .5f, 3},
        {CLOCK, OPEN_CLOCK, 30.25f, 150, 250.5f, 199.75f, 1, 0},
        {MONTH, OPEN_MONTH, 303.25f, 140, 175, 212.75f, 1, 0},
        {.kind = PAGE_END},
        {DOCK, -1, -2.5f, 1800.5f, 999, 150, 1, 0},
        {SEARCH, -4, 370, 2010, 200, 65, .5f, 0},
        {DROP, 2, 41, 59, 66, 66, 1, 1},
        [LAST] = {231, -1, 0, 0, -.0591f, .09375f, 1, 48}
    }};
    struct command before[MAX_COMMANDS];
    memcpy(before, f.scene, sizeof before);
    struct dial_view v = {.density = 2.625f, .width = 1080, .height = 2200, .elapsed = -1,
        .retained = true, .glass_width = 540, .glass_height = 1100, .folder_unit = 1.4f};
    struct surface_view view = {1080, 2200, 0, 2.625f, false};
    float minute[DIAL_MINUTE];
    dial_minute(11, 57, minute);
    float *m = f.draw[LAST].words;
    for (int n = 0; n < 960; ++n) {
        int mode = n % 5;
        v.controls = (mode << MODE_SHIFT) | FOLDER_LENS | (n & 1 ? LIVE_SECONDS : 0)
            | (n & 2 ? HAS_LEFT : 0) | (n & 4 ? HAS_RIGHT : 0)
            | (n & 8 ? DIGITAL_DIAL : n & 16 ? BITMAP_DIAL : n & 32 ? BARE_DIAL : 0);
        assert(dial_frame(&v, f.scene, N, f.draw));
        struct dial_row clock = f.draw[5];
        float *tick = minute + 5 * (n % 60);
        int result = n & 64 ? -N : N;
        struct dial_buffer integrated;
        memcpy(&integrated, &f, sizeof f);
        assert(surface_batch(&f, result, view, tick) == N);
        assert(surface_present(&integrated, result, view, n % 60, 11 * 60 + 57) == result);
        assert(!memcmp(&integrated, &f, sizeof f));
        assert(m[1] == (result < 0 ? 0 : 48) && m[2] == (result < 0 ? 231 : 0));
        assert(m[3] && m[4] == -1 && !m[5]);
        float sky[] = {-.0591f * 1080, -(.09375f * 2200 * .5f),
                       (1 - .0591f + .09375f) * 1080, 2200 + .09375f * 2200 * .5f};
        assert(!memcmp(m + 6, sky, sizeof sky));
        float angles[] = {tick[0], tick[1], tick[4], 0, tick[2], tick[3], tick[4]};
        assert(!memcmp(m + 10, angles, sizeof angles));
        int row = m[0];
        const int visible[] = {0, 4, 5, 6, 7, 8, 9, 10};
        for (unsigned k = 0; k < sizeof visible / sizeof *visible; ++k) {
            assert(row == visible[k] * 32);
            row = f.draw[row / 32].words[1];
        }
        assert(row == -1 && f.draw[0].words[11] == 32 && f.draw[0].words[12] == 96);
        assert(f.draw[1].words[24] == 99 && f.draw[1].words[25] == 52 && f.draw[1].words[26] == 93);
        assert(f.draw[2].app.opacity == (159 | 159 << 8 | 30 << 16));
        assert(f.draw[4].words[13] == 12 && f.draw[4].words[14] == -8 * v.density);
        assert(f.draw[4].words[15] == -201.75f && f.draw[4].words[16] == -301);
        assert(ink(f.draw[10].words + 15) == (int32_t)0xff8af5dc);
        float *dock = f.draw[8].words;
        if (mode == 3) assert(dock[3] == 1 && dock[4] == -2 && dock[5] == 1801 && dock[6] == 997);
        else assert(dock[4] == 996.5f && dock[5] == 1950.5f);
        if (n & 2) assert(!memcmp(f.draw[5].words + 2, clock.words + 2, 30 * sizeof(float)));
        struct surface_backdrop b = {1080, 2200, 200, 400, m[17], m[18], true, 3, 0};
        assert(surface_folder(&f, N, b, tick) == REPLAY_HEADER + 4 * REPLAY_STRIDE);
        assert(m[19] == 32 && f.draw[1].words[29] == -29.25f - 99);
        assert(f.draw[2].words[1] == 160 && f.draw[5].words[1] == 192 && f.draw[6].words[1] == -1);
        float *q = f.draw[5].words + 9;
        assert(q[4] == 280.75f && q[5] == 349.75f && q[6] == clock.widget.corner);
        if (n & 8) assert(q[10] == -1 && q[20] == 199.75f * .28f);
        else if (n & 16) {
            assert(q[10] == ((n & 3) == 1 ? 4 : 3));
            for (int i = 1; i < q[10]; ++i) {
                float d = i == 1 ? 0 : i == 2 ? 8 : 13;
                float x = 30.25f + (250.5f - 199.75f) * .5f;
                float rect[] = {x + d, 150 + d, x + 199.75f - d, 150 + 199.75f - d};
                assert(!memcmp(rect, q + 11 + 4 * (i - 1), sizeof rect));
            }
        } else assert(q[10] == (n & 32 ? 2 : 1) && q[12] == clock.widget.radius);
        assert(!memcmp(before, f.scene, sizeof before));
    }
    assert(!surface_batch(&f, 0, view, minute) && m[0] == -1 && m[1] == -1 && m[4] == -1);
    assert(surface_batch(&f, INT32_MIN, view, minute) == -1);
    assert(surface_present(&f, 0, view, 0, 0) == 0 && m[0] == -1 && m[1] == -1);
    assert(surface_present(&f, 1, view, -1, 0) == INT32_MIN);
    assert(surface_present(&f, -1, view, 60, 0) == INT32_MIN);
    assert(surface_present(&f, 0, view, 0, 720) == INT32_MIN);
    assert(surface_present(&f, MAX_COMMANDS, view, 0, 0) == INT32_MIN);
    int32_t profile[SURFACE_PROFILE] = {[14]=27, [15]=122, [18]=201};
    for (int i = 0; i <= 14; ++i) {
        profile[32] = i; profile[36] = 14 - i;
        float layout[SURFACE_LAYOUT];
        surface_layout(1080, 2200, 2.625f, true, profile, layout);
        assert(layout[4] == 122 && layout[6] == roundf(25 * (float)sqrt(1250000. / 1080 / 2200)));
        assert(layout[17] == 324 + ((i ? i : 1) - 2) * 201);
        assert(layout[18] == 324 + ((i < 14 ? 14 - i : 1) - 2) * 201);
        assert(layout[19] == 4 * layout[9] && layout[20] == 4 * layout[10]);
    }
    puts("Surface Canvas batches, retained pages and replay passed.");
}
