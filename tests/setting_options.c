// SPDX-License-Identifier: GPL-3.0-only
#include "settings_ui.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void grids(void) {
    int32_t tabs[PREFS_TABS] = {}, out[UI_GRID_WORDS];
    for (int rows = 0; rows <= 12; ++rows)
        for (int saved = 0; saved <= 13; ++saved)
            for (int action = PREFS_OPEN_GRID; action <= PREFS_COLUMN; ++action) {
                prefs_grid_tabs(tabs, ((5 << 8) | rows) << 16, saved, action);
                for (int cols = 0; cols <= 7; ++cols) {
                    int count = settings_grid_options(out, tabs, cols);
                    assert(count == 4 + tabs[3] - tabs[2] + 1);
                    for (int i = 0; i < 4; ++i) {
                        assert(out[3*i] == tabs[5+i]);
                        assert(out[3*i+1] == (cols == tabs[5+i]));
                        assert(out[3*i+2] == (i == 0));
                    }
                    int selected = 0;
                    for (int i = 4; i < count; ++i) {
                        int row = tabs[2] + i - 4;
                        assert(out[3*i] == (row == tabs[3] ? 0 : row));
                        assert(out[3*i+1] == (row == tabs[4]));
                        assert(out[3*i+2] == row);
                        selected += out[3*i+1];
                    }
                    assert(selected == 1);
                }
            }
    tabs[2] = -1;
    assert(!settings_grid_options(out, tabs, 0));
    tabs[2] = 0;
    tabs[3] = PREFS_ROWS;
    assert(!settings_grid_options(out, tabs, 0));
}

static void shortcuts(void) {
    for (int n = 0; n <= 6; ++n)
        for (int mask = 0; mask < (1 << (2*n)); ++mask) {
            int8_t states[6];
            int visible = 0;
            for (int i = 0; i < n; ++i) {
                states[i] = (mask >> (2*i)) & 3;
                visible += !(states[i] & 1);
            }
            struct setting_bulk b = settings_shortcuts(states, n);
            assert(b.hide == (visible > 0) && b.show == (visible < n));
            assert(b.hide_alpha == (b.hide ? 1.f : .45f));
            assert(b.show_alpha == (b.show ? 1.f : .45f));
            for (int i = 0; i < n; ++i) {
                int snapshot = mask >> (2*i);
                bool checked = snapshot & 2, show = !(snapshot & 1);
                assert(states[i] == (checked == show ? 0 : show ? 1 : -1));
            }
        }
}

static void sizes(void) {
    for (int bits = 0; bits < 2048; ++bits) {
        bool user = bits & 1, tracking = bits & 2, release = bits & 4, live = bits & 8;
        int icon = bits & 16 ? 105 : 100, font = bits & 32 ? 90 : 100;
        int width = bits & 64 ? 47 : 48, height = bits & 128 ? 49 : 48;
        bool hidden = bits & 256;
        int old_icon = bits & 512 ? icon : 0, old_font = bits & 1024 ? font : 0;
        int flags = settings_preview_flags(
            setting_size(icon - 80, 100, live, user, tracking, release),
            setting_text_size(font, 100, live, user, tracking, release),
            48, width, height, hidden, old_icon, old_font);
        bool save = live && (release || (user && !tracking));
        assert(!!(flags & 1) == (width != 48 || height != 48));
        assert(!!(flags & 2) == hidden);
        assert(!!(flags & 4) == (icon != old_icon));
        assert(!!(flags & 8) == (font != old_font));
        assert(!!(flags & 16) == (save && icon != 100));
        assert(!!(flags & 32) == (save && font != 100));
    }
}

static void drawing(void) {
    // Original View dimensions, before Math.round. In particular the
    // 24dp extra preview height is not twice the rounded 12dp inset.
    static constexpr int units[] = {
        16, 48, 8, 60, 26, 35, 22, 2, 16, 14, 72, 40, 4, 52, 44, 56, 8, 24, 18, 1,
        72, 64, 32, 24, 8, 12, 7, 4, 56, 32, 14, 6, 3, 24, 18, 24, 58, 4, 60, 12, 16
    };
    static constexpr float expected[] = {
        2.5f, 3, -7, -4, 0, 3, 7,
        4, 5.4f, -1.6f, -9.5f, 1.6f, -6, 1, 45,
        -8, -4, 0, -9, 8, -4, 0, 1,
        2, -8, 0, 0, 5, 8, 0, -8, 4, 0, 9, 8, 4,
        1.6f, 12, 12, 11, 2, 7, 12, 11, 16, 17, 8,
        1, 0, 23, 5, 2, .2f
    };
    static_assert(gnu_countof(expected) == UI_ART_WORDS && gnu_countof(units) == UI_GRID_START);
    static_assert(UI_METRICS == 50 && UI_ART_WORDS == 53);
    int32_t px[UI_METRICS];
    float art[UI_ART_WORDS];
    int32_t sizes[] = {0, 0, 99, 49, 320, 55, 719, 90, 1440, 115};
    float checks[SET_EFFECT_COUNT * UI_CHECK_ROW];
    for (int dpi = 80; dpi <= 960; ++dpi) {
        float d = dpi / 160.f;
        settings_drawing(px, art, d);
        for (int i = 0; i < UI_GRID_START; ++i)
            assert(px[i] == (int)floor((double)(units[i] * d) + .5));
        assert(px[UI_GEAR_TEETH] == 8);
        assert(px[UI_SCHEDULE_PAD] == roundf(13*d) && px[UI_TIME_PAD] == roundf(9*d));
        assert(px[UI_ENTER_X] == roundf(44*d) && px[UI_ENTER_Y] == roundf(18*d));
        assert((uint32_t)px[UI_GRID_START] == 0xff282e4b);
        assert((uint32_t)px[UI_GRID_END] == 0xff161927);
        assert((uint32_t)px[UI_GRID_INK] == 0xf2ffffff && px[UI_WALL_SHADE] == 0x49000000);
        assert(!memcmp(art, expected, sizeof art));
        settings_checks(checks, sizes, d);
        for (int row = 0; row < SET_EFFECT_COUNT; ++row) {
            for (int rtl = 0; rtl <= 1; ++rtl) {
                float x = rtl ? roundf(16*d) : sizes[2*row] - roundf(32*d);
                float y = sizes[2*row+1] * .5f;
                float joint = roundf(6*d);
                float points[] = {x + roundf(d), y, x + joint, y + joint, x + roundf(15*d), y - joint};
                assert(!memcmp(checks + UI_CHECK_ROW * row + rtl * UI_CHECK_POINTS, points, sizeof points));
            }
        }
    }
}

int main(void) {
    grids();
    shortcuts();
    sizes();
    drawing();
    puts("Settings options passed");
}
