// SPDX-License-Identifier: GPL-3.0-only
#include "setting_plan.h"
#include "prefsmodel.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void navigation(void) {
    for (int page = -1; page <= SET_TEXT_SIZE + 1; ++page)
        for (int flags = 0; flags < 4; ++flags) {
            bool themed = flags & 1, profile = flags & 2;
            bool fallback = page < 0 || page > SET_TEXT_SIZE ||
                (page == SET_GRID && !profile);
            assert(setting_restore(page, themed, profile) == (fallback ? SET_ROOT : page));
        }
    struct setting_tab a = setting_tab(true, 713, 44), b = setting_tab(false, 713, 44);
    assert(a.scroll == 713 && a.ltr == -1 && a.rtl == 1);
    assert(b.scroll == 44 && b.ltr == 1 && b.rtl == -1);
    for (int i = 8; i <= 80; ++i) {
        float d = i / 16.f;
        for (int f = 0; f <= 1; ++f) {
            struct setting_page_plan p = setting_page_plan(SET_ROOT, d, true, f, 713, 44);
            assert(p.root && !p.back_to_animations && !p.pin && p.saved == (f ? 44 : 713));
            assert(p.nav_height == roundf(56 * d) + 2 * roundf(4 * d));
            assert(p.nav_stroke == fmaxf(1, roundf(.5f * d)) && p.title_inset == roundf(16 * d));
            assert(p.top == roundf(44 * d) && p.bottom == roundf(96 * d));
            for (int page = SET_TRANSITION; page <= SET_ANIMATION_TRANSITION; ++page) {
                p = setting_page_plan(page, d, f, false, 1, 2);
                assert(!p.root && p.pin == f && p.back_to_animations == (page == SET_ANIMATION_TRANSITION));
                assert(p.top == roundf(8 * d) && p.bottom == roundf(36 * d));
                assert(p.preview_width == roundf(120 * d));
                assert(p.preview_height == roundf(120 * 200.f / 112 * d));
                assert(p.preview_top == roundf((f ? 24 : 16) * d));
                assert(p.preview_bottom == roundf((f ? 16 : 24) * d));
            }
        }
    }
}

static void controls(void) {
    for (int flags = 0; flags < 16; ++flags) {
        bool style = flags & 1, dark = flags & 2, first = flags & 4, left = flags & 8;
        struct setting_menu m = setting_menu(style, 2.625f);
        assert(m.change_icon && m.calculator_second);
        assert(m.hero_bitmap == 128 && m.icon_bitmap == 89);
        assert(m.hero_height == 210 && m.icon_height == 152 && m.text_height == 126);
        assert(m.hero_edge == 147 && m.icon_edge == 89);
        for (int mode = PREFS_INITIAL; mode <= PREFS_AUTO + 1; ++mode) {
            struct setting_picker p = setting_picker(style, dark, first, mode, 2.625f);
            struct setting_choice c = p.cards[!left];
            assert(c.start == (left ? 84 : 53) && c.end == (left ? 53 : 84));
            assert(c.dark == (style ? dark : !left) && c.selected == (left == first));
            assert(c.mode == (left ? PREFS_LIGHT : PREFS_DARK));
            assert(p.scheduled == (mode == PREFS_AUTO));
            assert(p.system == (mode == PREFS_SYSTEM));
        }
    }
    for (int total = 0; total <= 12; ++total)
        for (int visible = 0; visible <= total; ++visible) {
            struct setting_bulk b = setting_bulk(visible, total);
            assert(b.hide == (visible > 0) && b.show == (visible < total));
            assert(b.hide_alpha == (visible ? 1 : .45f));
            assert(b.show_alpha == (visible == total ? .45f : 1));
        }
}

static void size_editor(void) {
    for (int percent = 0; percent <= 200; ++percent) {
        struct setting_size drag = setting_text_size(percent, 100, true, true, true, false);
        assert(!drag.commit && drag.percent == (percent < 80 ? 80 : percent > 115 ? 115 : percent));
        assert(setting_text_size(percent, 100, true, false, false, true).commit == (percent != 100));
        assert(setting_text_size(percent, 100, true, true, false, false).commit == (percent != 100));
        assert(!setting_text_size(percent, 100, false, true, false, true).commit);
        assert(!setting_text_size(percent, drag.percent, true, false, false, true).commit);
    }
    for (int i = 0; i <= 40; ++i) {
        int percent = 80 + i;
        struct setting_size drag = setting_size(i, 100, true, true, true, false);
        assert(drag.percent == percent && !drag.commit);
        assert(!setting_size(i, 100, true, false, false, false).commit);
        assert(!setting_size(i, 100, false, true, false, false).commit);
        assert(!setting_size(i, 100, false, false, false, true).commit);
        assert(setting_size(i, 100, true, true, false, false).commit == (percent != 100));
        assert(setting_size(i, 100, true, false, false, true).commit == (percent != 100));
        // Cancellation resets the progress before stop, even after a long drag.
        assert(!setting_size(i, percent, true, false, false, true).commit);
    }
}

static void cards(void) {
    for (int w = 0; w <= 4096; ++w) {
        int h = w * 200 / 112;
        struct setting_card style = setting_card(w, -1, true);
        assert(style.height == h && style.tile_height == h - w / 4);
        assert(style.unit == w / 24.f && style.dock_y == h - 6 * (w / 24.f));
        assert(setting_card(w, -1, false).tile_height == h);
        assert(setting_card(w, h + 1, true).tile_height == h + 1 - w / 4);
    }
    int32_t colors[63] = {1, 2, 3, 4, 5, 6, 7, 8, 9};
    setting_swatches(colors, 62);
    for (int i = 0; i < 62; ++i) assert(colors[i] == 1 + i % 9);
    assert(!colors[62]);
}

static void projection(void) {
    float rects[69 * 5 + 1];
    for (int w = 1; w <= 2048; w += 7) {
        int h = 2049 - w;
        for (int i = 0; i <= 69 * 5; ++i) rects[i] = (i - 12) / 319.f;
        setting_project(rects, 69 * 5, w, h);
        for (int i = 0; i < 69 * 5; ++i)
            assert(rects[i] == (i - 12) / 319.f * (i % 5 == 1 || i % 5 == 3 ? h : w));
        assert(rects[69 * 5] == (69 * 5 - 12) / 319.f);
    }
}

static void rows(void) {
    for (int bits = 0; bits < 16; ++bits) {
        bool home = bits & 1, themed = bits & 2, seen = bits & 4, ready = bits & 8;
        struct setting_row menu[SET_ENTRIES];
        int n = setting_rows(menu, home, themed, seen, ready ? 6 : -2);
        assert(n == 22 + !home && menu[SET_LABELS - home].action == SET_LABELS);
        int groups = 0, hero = 0, badges = 0, updates = 0;
        for (int i = 0; i < n; ++i) {
            struct setting_row r = menu[i];
            assert(!i || menu[i-1].action < r.action);
            assert(r.action != SET_PROMPT || (!home && !i));
            assert(r.action == i + home);
            if (r.group) assert(r.group == ++groups);
            assert(groups == (r.action < SET_CUSTOMIZE ? 0 : r.action < SET_FIND ? 1 :
                              r.action < SET_RELEASES ? 2 : 3));
            if (r.flags & SET_HERO) { assert(r.action == SET_PROMPT || r.action == SET_GUIDE); ++hero; }
            if (r.flags & SET_BADGE) { assert(r.action == SET_HOME_STYLE); ++badges; }
            if (r.flags & SET_READY) { assert(r.action == SET_RELEASES); ++updates; }
        }
        assert(groups == 3 && hero == 1 + !home && badges == !seen && updates == ready);
    }
    for (int saved = -1; saved <= 6; ++saved)
        for (int tap = 0; tap <= 5; ++tap)
            for (int i = 7; i <= 80; ++i) {
                float d = i / 16.f;
                struct setting_effects p = setting_effects(saved, tap, d);
                int value = tap ? tap : saved;
                assert(p.selected == (value >= 1 && value <= 5 ? value - 1 : -1));
                assert(p.changed == (tap && tap != saved));
                assert(p.start == floor(16*d+.5) && p.end == floor(40*d+.5));
                assert(p.vertical == floor(17*d+.5) && p.check_inset == floor(32*d+.5));
                assert(p.stroke == floor(1.75f*d+.5) && p.first == floor(d+.5));
                assert(p.joint == floor(6*d+.5) && p.last == floor(15*d+.5));
            }
}

int main(void) {
    rows();
    projection();
    navigation();
    controls();
    size_editor();
    cards();
    puts("Settings navigation, menus, appearance, icon edits and picker cards passed");
}
