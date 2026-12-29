// SPDX-License-Identifier: GPL-3.0-only
#include "surface_plan.h"
#include "look.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void clocks(void) {
    float icon[DIAL_ICON], tick[DIAL_ANGLES];
    for (int h = 0; h < 12; ++h) for (int m = 0; m < 60; ++m) {
        int minute = dial_icon_minute(h, m, icon);
        for (int s = 0; s < 60; ++s) {
            float hour = h + m / 60.f;
            float expected[] = {hour * 30, m * 6, (hour + s / 3600.f) * 30, m * 6 + s * .1f, s * 6};
            dial_tick(minute, s, tick);
            assert(!memcmp(tick, expected, sizeof expected));
            assert(icon[0] == expected[0] && icon[1+s] == expected[3] && icon[61+s] == expected[4]);
        }
    }
}

static void resize(void) {
    int32_t profile[SURFACE_PROFILE] = {[0]=1081, [1]=2341, [14]=27, [15]=113, [18]=207};
    LookValues look = {[LK_FONT]=103};
    float full[SURFACE_LAYOUT], p[SCENE_LAYOUT];
    surface_layout(1081, 2341, 2.625f, true, profile, full);
    profile[27] = 200;
    surface_scene(2.625f, profile, look, (struct scene_options){.caption_scale=2}, p);
    assert(p[SCENE_FONT] == 27 * (103 / 100.f) * 1.35f);
    assert(p[SCENE_APP_LABEL] == 13 * 2.625f * (103 / 100.f) * 1.35f);
    profile[27] = 133;
    surface_scene(2.625f, profile, look, (struct scene_options){.caption_scale=2}, p);
    assert(p[SCENE_FONT] == 27 * (103 / 100.f));
    for (int i = 0; i < 4096; ++i) {
        profile[8] = i % 3;
        profile[9] = i & 1;
        look[LK_WEIGHT] = i >> 1 & 3;
        struct scene_options v = {.themed=true, .labels=true, .lite=i&8, .tiny=i&16,
            .refresh=i&32, .baking=i&64, .optics=i&128, .palette=(i&256) ? -1 : 4,
            .wallpaper_type=(i&512) ? 3 : 4};
        int w = full[7], h = full[8], shift = 0;
        int limit = (v.tiny ? 128 : 384) * 1024;
        for (int x=w, y=h; v.lite && x*y > limit; x=(x+1)/2, y=(y+1)/2) ++shift;
        w >>= shift; h >>= shift;
        bool first = i & 1024;
        if (!first) {
            v.wallpaper_width = w;
            v.wallpaper_height = h + !!(i&2048);
        }
        surface_scene(2.625f, profile, look, v, p);
        assert(p[SCENE_APP_LABEL] == 13 * 2.625f * (103 / 100.f));
        assert(p[7] == w && p[8] == h && p[SCENE_FONT] == 27 * (103 / 100.f));
        assert(p[SCENE_FACE] == (look[LK_WEIGHT] == 3 ? 0 : look[LK_WEIGHT]));
        assert(p[1] == (!look[LK_WEIGHT] ? full[1] : 0));
        assert(p[SCENE_STYLE] == dial_style(look, true, true, v.lite));
        int f = p[SCENE_FLAGS];
        assert(!!(f & TABLET_MOTION) == (profile[8] && !profile[9]));
        assert(!!(f & KEEP_SCENE) == (!v.refresh && (!first || v.baking)));
        assert(!!(f & REUSE_SKY) == (!first && v.wallpaper_type == v.palette &&
            v.palette >= 0 && v.wallpaper_width == w && v.wallpaper_height == h));
        assert(!!(f & COLD_SCENE) == (first && !v.lite && v.palette >= 0 && v.optics));
        int sw = 1 + i, sh = 4096 - i;
        float z = fmaxf((float)w/sw, (float)h/sh), x = (w-z*sw)/2, y = (h-z*sh)/2;
        float expected[] = {x,y,w-x,h-y};
        surface_cover(w,h,sw,sh,p);
        assert(!memcmp(expected, p, sizeof expected));
    }
}

static void primitives(void) {
    struct dial_buffer f = {.scene = {
        {PAGE_START, 0, 42.5f, 29.75f, .8f, -7, 1, 0},
        {DOT, 1, 8.25f, 22.5f, 7.75f, 6.5f, .58f, 0},
        {DROP, 1, 23, 35, 50, 51, 1, 0},
        {MONTH, OPEN_MONTH, 50, 100, 60, 93, 1, 0},
        {ICON, 0, 60, 100, 60, 60, .5f, 0}, {.kind=PAGE_END}
    }};
    struct dial_view v = {.width=400, .height=900, .density=2.625f, .elapsed=-1};
    struct surface_view screen = {400, 900, 0, 2.625f, false};
    struct surface_backdrop b = {400, 900, 100, 225, 0, 0, false, 1, 0};
    float tick[DIAL_ANGLES] = {};
    for (int i = 0; i < 10; ++i) {
        int t = i % 5;
        f.scene[0].flags = t;
        v.controls = i >= 5 ? HAS_RIGHT : 0;
        assert(dial_frame(&v, f.scene, 6, f.draw));
        assert(surface_batch(&f, 6, screen, tick) == 6);
        assert(f.draw[0].op == (t < 2 ? 8 : t + 9));
        if (t >= 2) {
            float page[] = {42.5f,29.75f,t == 2 ? -7 : t == 3 ? 7 : .8f};
            assert(!memcmp(page, f.draw[0].words+11, sizeof page));
        }
        float dot[] = {(int)(.58f*255), 8.25f+7.75f/2, 22.5f+6.5f/2, 7.75f/2};
        float drop[] = {2.625f, 50*.26f, 12.5f, 24.5f, 83.5f, 96.5f};
        assert(!memcmp(dot, f.draw[1].words+6, sizeof dot));
        assert(!memcmp(drop, f.draw[2].words+7, sizeof drop));
        assert(f.draw[4].app.opacity != 0x30ffff);
        for (int pass=0; pass<2; ++pass) {
            assert(surface_folder(&f, 6, b, tick));
            uint32_t color;
            memcpy(&color, f.draw[3].words+18, sizeof color);
            assert(color == 0xff1d1d1f && !f.draw[3].words[16]);
            assert(f.draw[4].app.opacity == 0x30ffff);
        }
    }
}

static void cached_grids(void) {
    enum { LAST = MAX_COMMANDS - 1, N = 6 };
    struct dial_buffer eager = {.scene = {
        {GRID_RUN, 2, 0, 0, 400, 800, -110.75f, 2},
        {ICON, 0, -60, 15, 60, 60, 1, 0},
        {ICON, 1, -10.25f, 20, 61, 61, 1, 0},
        {GRID_RUN, 3, 0, 0, 400, 800, 289.25f, 1},
        {ICON, 2, 299.75f, 30, 60, 60, 1, 0},
        {ICON, 3, 40, 700, 50, 50, 1, 0},
        [LAST] = {.slot = -1}
    }};
    const struct surface_view screen = {400, 800, 0, 2, false};
    const struct surface_backdrop b = {400, 800, 100, 200, 0, 0, false, 4, 0};
    struct dial_view v = {.width=400, .height=800, .density=2, .elapsed=-1,
        .folder_unit=1.375f, .controls=SHOW_LABELS | FOLDER_LENS, .glass_width=200};
    float tick[DIAL_ANGLES], a[REPLAY_FLOATS], z[REPLAY_FLOATS];
    dial_tick(388, 23, tick);
    for (int mode = 0; mode < 4; ++mode) {
        // Static hit, clock hit, tick change, eviction and software fallback.
        uint16_t tags[] = {mode == 2 ? UINT16_MAX : 64, mode == 1 ? 87 : 88};
        memset(eager.draw, 0xa5, sizeof eager.draw);
        memcpy(eager.draw[LAST].words + CANVAS_PAGES, tags, sizeof tags);
        struct dial_buffer lazy = eager;
        struct dial_row stale = lazy.draw[1];
        v.retained = mode != 3;
        v.page_tags = nullptr;
        assert(dial_frame(&v, eager.scene, N, eager.draw));
        v.page_tags = lazy.draw[LAST].words + CANVAS_PAGES;
        v.second = 23;
        assert(dial_frame(&v, lazy.scene, N, lazy.draw));
        assert(surface_present(&lazy, -N, screen, 23, 388) == -N);
        assert(surface_present(&eager, -N, screen, 23, 388) == -N);
        assert(!memcmp(lazy.draw + LAST, eager.draw + LAST, sizeof stale));
        for (int i = 0; i < N; ++i) {
            if (v.retained && lazy.scene[i].kind == GRID_RUN) {
                assert(!memcmp(lazy.draw[i].words + 9, eager.draw[i].words + 9, 8 * sizeof(float)));
                assert(lazy.draw[i].words[1] == eager.draw[i].words[1]);
            } else {
                bool skipped = v.retained && ((i == 1 || i == 2) ? mode != 2 : i == 4 && mode != 1);
                assert(!memcmp(lazy.draw + i, skipped ? &stale : eager.draw + i, sizeof stale));
            }
        }
        int n = surface_replay(&eager, N, b, a);
        assert(n == REPLAY_HEADER + 3 * REPLAY_STRIDE);
        assert(surface_replay(&lazy, N, b, z) == n && !memcmp(a, z, n * sizeof(float)));
        for (int pass = 0; pass < 2; ++pass) {
            assert(surface_folder(&eager, N, b, tick) == n);
            assert(surface_folder(&lazy, N, b, tick) == n);
            assert(lazy.draw[LAST].words[19] == 2 * DIAL_WORDS);
            for (int i = 2; i < N; ++i) {
                if (i == 3) continue;
                const float *p = lazy.draw[i].words, *q = eager.draw[i].words;
                assert(((int)p[0] & DRAW_KIND) == ICON && p[1] == q[1]);
                assert(!memcmp(p + 9, q + 9, 15 * sizeof(float)));
                assert(!memcmp(p + 27, q + 27, 3 * sizeof(float)));
            }
            assert(!memcmp(lazy.scene, eager.scene, sizeof lazy.scene));
        }
    }
}

int main(void) {
    cached_grids();
    clocks();
    resize();
    primitives();
    puts("Scene clock, resize, photo cover, Canvas primitives and replay passed.");
}
