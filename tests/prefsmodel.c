// SPDX-License-Identifier: GPL-3.0-only
#include "prefsmodel.h"
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void appearance(void) {
    const int starts[] = {0, 1, 419, 420, 1080, 1438, 1439};
    for (int system = 0; system <= 1; ++system) {
        assert(prefs_dark(-1, system, 0, 0, 0) == system);
        assert(prefs_dark(0, system, 0, 0, 0) == system);
        assert(!prefs_dark(1, system, 0, 0, 0));
        assert(prefs_dark(2, system, 0, 0, 0));
        assert(prefs_dark(42, system, 0, 0, 0) == system);
        for (size_t i = 0; i < sizeof starts / sizeof *starts; ++i)
            for (size_t j = 0; j < sizeof starts / sizeof *starts; ++j) {
                int light = starts[i], night = starts[j];
                int duration = (light + 1440 - night) % 1440;
                for (int t = 0; t < 1440; ++t)
                    assert(prefs_dark(3, system, t, light, night) == ((t + 1440 - night) % 1440 < duration));
            }
    }
    for (int t = 0; t < 1440; ++t) {
        assert(prefs_schedule(t / 60, t % 60, t) == -1);
        assert(prefs_schedule(t / 60, t % 60, (t + 1) % 1440) == t);
    }
    assert(prefs_schedule(0, 60, 5) == -1 && prefs_schedule(24, 0, 5) == -1);
    assert(prefs_schedule(-1, 0, 5) == -1 && prefs_schedule(1, -1, 5) == -1);
    struct prefs_theme dark = prefs_theme(true), light = prefs_theme(false);
    assert(dark.manual_mode == 2 && light.manual_mode == 1);
    assert(dark.ink == 0xffffffff && light.ink == 0xff000000);
    assert(dark.background == 0xff000000 && light.background == 0xfff2f1f6);
    assert(dark.fill == 0xff1c1c1e && light.fill == 0xffffffff);
    assert(dark.rule == 0x0dffffff && light.rule == 0x5c3c3c43);
    assert(dark.muted == 0xff8b8b8b && light.muted == dark.muted);
    assert(dark.fade == 0 && light.fade == 0x00ffffff);
    assert(dark.tint == 0x99212121 && light.tint == 0x99ffffff);
    assert(dark.pane == 0xff1d1d1d && light.pane == 0xfffbf9f9);
    assert(dark.stroke == 0x38ffffff && light.stroke == 0x99ffffff);
    assert(dark.selected == 0x0effffff && light.selected == 0x0d000000);
    assert(dark.track_on == 0xff30d158 && light.track_on == 0xff34c759);
    assert(dark.track_off == 0x33ffffff && light.track_off == 0x1a000000);
    assert(dark.detail == 0xffc6c6c6 && light.detail == 0xff5e5e5e);
    assert(dark.badge == 0xff4b4b4b && light.badge == 0xfff3f3f3);
    assert(dark.preview == 0xff434343 && light.preview == 0xffe8e8e8);
    assert(dark.tabs == 0xff303034 && light.tabs == 0x1f767680);
    assert(dark.tab == 0xff58585c && light.tab == 0xffffffff);
}

static int rounded(float n) { return (int)floor((double)n + .5); }

static void layouts(void) {
    for (int k = 8; k <= 64; ++k) {
        float d = k / 16.f;
        for (int w = 100; w < 2600; w += 91) {
            for (int h = 140; h < 2900; h += 97) {
                struct prefs_layout p = prefs_layout(w, h, 23, 87, d, 0, 499, 599);
                int available = h - 87 - rounded(292 * d);
                if (available < rounded(176 * d)) available = rounded(176 * d);
                if (available > rounded(458 * d)) available = rounded(458 * d);
                float scale = (w - rounded(52 * d)) / (float)w;
                if (scale > available / (float)h) scale = available / (float)h;
                assert(p.preview_width == fmax(1, rounded(w * scale)));
                assert(p.preview_height == fmax(1, rounded(h * scale)));
                assert(p.margin == fmax(rounded(16 * d), (w - 23 - rounded(640 * d)) / 2));
                assert(p.function_width == fmax(rounded(224 * d),
                    fmin(rounded(640 * d), w - 23 - rounded(32 * d)) - rounded(42 * d)));
                assert(p.short_edge == (w < h ? w : h));
                assert(p.nav_width == fmin(w - 23, 2 * (rounded(168 * d) + rounded(4 * d) + 1)));
                assert(p.compact == (w <= h));
                assert(p.pin_transition == (h - 87 >= rounded(440 * d)));
                assert(p.pitch == rounded(86 * d));
            }
        }
    }
    struct prefs_layout p = prefs_layout(400, 450, 0, 10, 1, 98, 500, 599);
    assert(!p.compact && p.pitch == 98 && p.pin_transition);
    p = prefs_layout(400, 449, 0, 10, 1, 0, 499, 600);
    assert(!p.compact && !p.pin_transition);
    p = prefs_layout(0, 0, 0, 0, 1, 0, 0, 0);
    assert(p.preview_width == 1 && p.preview_height == 1);
    assert(p.nav_width == 1);
}

static void grids(void) {
    const int columns[] = {0, 4, 5, 6};
    const int saved[] = {INT_MIN, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, INT_MAX};
    for (int c = 4; c <= 14; ++c)
        for (int max = 1; max <= 10; ++max) {
            unsigned shape = (c << 8) | max;
            for (int changed = 0; changed <= 1; ++changed)
                for (size_t i = 0; i < sizeof saved / sizeof *saved; ++i) {
                    struct prefs_grid g = prefs_grid(shape, saved[i], changed);
                    assert(!memcmp(columns, g.columns, sizeof columns));
                    assert(g.effective_columns == c && g.last == max);
                    assert(g.first == (max < 3 ? max : 3));
                    assert(g.stored_rows == (changed ? 0 : saved[i]));
                    int r = g.stored_rows;
                    assert(g.current == (r >= 3 && r < max ? r : max));
                    for (int j = g.first; j <= max; ++j)
                        assert(g.choices[j - g.first] == (j == max ? 0 : j));
                }
            for (int cols = 4; cols <= 14; ++cols)
                for (int rows = 1; rows <= 10; ++rows)
                    assert(prefs_shrinks(shape, cols * 256 + rows) == (cols * rows < c * max));
        }
    struct prefs_grid missing = prefs_grid(0, 9, false);
    assert(!missing.last && !missing.current && missing.stored_rows == 9);
}

// Independent fixtures for all nineteen persisted slots, starting with reset.
static const int optics[][19] = {
    {2,72,65,50,16,28,3,2,22,0,9,4,4,45,50,0,63,0,0},
    {2,70,50,50,55,50,22,50,50,0,50,48,36,45,50,0,75,0,0},
    {3,95,18,88,92,84,48,88,72,82,86,88,62,12,82,45,63,0,0},
    {2,90,36,78,76,78,30,92,84,94,78,75,68,22,58,28,63,0,0},
    {3,94,4,56,82,70,44,98,64,92,88,72,54,8,62,38,61,0,0},
    {6,96,10,80,96,88,96,84,68,76,80,92,52,10,92,55,63,0,0},
    {4,46,62,52,18,24,4,34,28,0,24,26,38,68,64,0,75,0,1},
};

static void glass(void) {
    const int diffusion[] = {50, 20, 85, 45, 0};
    for (int recipe = -1; recipe < 6; ++recipe) {
        struct prefs_glass g = {.launcher = true};
        assert(prefs_edit(&g, PREFS_RECIPE, 0, recipe) == (recipe == -1));
        assert(g.enabled && !g.launcher && g.preset == recipe);
        assert(!memcmp(g.values, optics[recipe + 1], sizeof g.values));
        for (int style = 0; style < 5; ++style) {
            struct prefs_glass copy = g;
            assert(!prefs_edit(&copy, PREFS_GUIDE_STYLE, 0, 5));
            assert(copy.launcher && prefs_material(&copy).blurred[0] == PREFS_LAUNCHER_STYLE);
            prefs_edit(&copy, PREFS_GUIDE_STYLE, 0, style);
            assert(!copy.launcher && copy.values[0] == style + 2);
            if (style + 2 == g.values[0]) {
                assert(copy.preset == g.preset && !memcmp(copy.values, g.values, sizeof g.values));
            } else assert(copy.preset == -1 && copy.values[2] == diffusion[style]);
            copy = g;
            assert(!prefs_edit(&copy, PREFS_STYLE, 0, style));
            assert(copy.preset == -1 && copy.values[0] == style + 2 && copy.values[2] == diffusion[style]);
            for (int j = 1; j < 19; ++j)
                if (j != 2) assert(copy.values[j] == g.values[j]);
        }
        for (int key = 1; key <= 17; ++key)
            for (int value = 0; value <= 100; ++value) {
                struct prefs_glass copy = g;
                assert(!prefs_edit(&copy, PREFS_SLIDER, key, value));
                assert(copy.preset == -1);
                for (int j = 0; j < 19; ++j)
                    assert(copy.values[j] == (key == j ? value : g.values[j]));
            }
        for (int flags = 0; flags < 8; ++flags) {
            bool enabled = flags & 1, launcher = flags & 2, reduced = flags & 4;
            assert(!prefs_edit(&g, PREFS_REDUCE, 0, reduced));
            assert(!prefs_edit(&g, PREFS_LAUNCHER, 0, launcher));
            assert(!prefs_edit(&g, PREFS_ENABLE, 0, enabled));
            assert(g.preset == recipe && g.enabled == enabled && g.launcher == launcher);
            assert(g.values[18] == reduced && !memcmp(g.values, optics[recipe + 1], 18 * sizeof(int)));
            for (int intensity = -1; intensity <= 100; ++intensity) {
                struct prefs_glass copy = g;
                copy.values[1] = intensity;
                assert(!prefs_edit(&copy, PREFS_LOAD, 0, 0));
                struct prefs_material m = prefs_material(&copy);
                assert(m.launcher == (enabled && launcher));
                assert(m.controls == (m.launcher || (enabled && intensity != 0 && !reduced)));
                assert(m.rims == (enabled && (launcher || intensity > 0)));
                int expected[19];
                memcpy(expected, launcher ? optics[0] : copy.values, sizeof expected);
                if (launcher) expected[0] = 7, expected[1] = 100, expected[2] = 25;
                if (!enabled) expected[0] = 0;
                assert(!memcmp(m.blurred, expected, sizeof expected));
                if (enabled && launcher) {
                    assert(m.folder[0] == 7 && m.folder[2] == 0);
                } else if (enabled && recipe == -1 && intensity == optics[0][1]) {
                    assert(m.folder[4] > expected[4] && m.folder[2] < expected[2]);
                } else assert(!memcmp(m.folder, expected, sizeof expected));
                expected[2] = -1;
                assert(!memcmp(m.sharp, expected, sizeof expected));
            }
        }
    }
    struct prefs_glass g = {.preset = 3, .launcher = true};
    prefs_edit(&g, PREFS_SLIDER, -1, 4);
    prefs_edit(&g, PREFS_SLIDER, 18, 8);
    prefs_edit(&g, PREFS_STYLE, 0, -1);
    prefs_edit(&g, PREFS_STYLE, 0, 5);
    prefs_edit(&g, PREFS_RECIPE, 0, 6);
    assert(g.preset == 3 && g.launcher && !g.enabled);
    assert(!memcmp(g.values, (int[19]){0}, sizeof g.values));
}

static void panels(void) {
    static constexpr int keys[] = {2,17,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
    for (int bits = 0; bits < 64; ++bits) {
        bool lite = bits & 1, fine = bits & 2, pro = bits & 4;
        bool enabled = bits & 8, launcher = bits & 16, reduced = bits & 32;
        for (int i = -1; i < 6; ++i) {
            struct prefs_glass g = {.preset=i, .enabled=enabled, .launcher=launcher};
            g.values[0] = i + 2;
            g.values[18] = reduced;
            struct prefs_panel p = prefs_panel(&g, lite, fine, pro);
            assert(p.reset == !lite && p.enabled == (!lite && enabled));
            assert(p.launcher == (!lite && enabled && launcher));
            assert(p.style == i && p.reduced == reduced && p.first == i && p.second == i - 3);
            int n = !lite && enabled && !launcher && fine ? (pro ? 16 : 3) : 0;
            assert(p.count == n && !memcmp(keys, p.sliders, n * sizeof(int)));
        }
    }
    for (int first = 0; first <= 1; ++first) {
        struct prefs_card mode = prefs_card(false, first), style = prefs_card(true, first);
        assert(mode.sky[0] == (first ? 0xffbcdbff : 0xff354168) && mode.sky[2] == 0);
        assert(style.sky[0] == (first ? 0xff539ad6 : 0xffffb853));
        assert(style.sky[2] == (first ? 0xff83d2e1 : 0xff5637b1));
        assert(style.dock == (first ? 0x55ffffff : 0xb0d8dbe4));
        assert(style.stroke == (first ? 0xb0ffffffu : 0u));
        assert(style.colors[2] == 0xff2bc75d && style.colors[5] == 0xfff4bb3a);
        for (int i = 0; i < 4; ++i) {
            float *icon = style.icons + i * 5;
            assert(icon[0] == 2.2f + i * 5.35f && icon[2] == icon[0] + 3.5f);
            assert(icon[1] == .75f && icon[3] == 4.25f && icon[4] == .8f);
        }
    }
}

int main(void) {
    panels();
    appearance();
    layouts();
    grids();
    glass();
    puts("Settings schedules, themes, layout, grid choices and glass presets passed");
}
