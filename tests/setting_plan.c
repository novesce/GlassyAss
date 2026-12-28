// SPDX-License-Identifier: GPL-3.0-only
#include "gnu23.h"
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

static void welcome_swipes(void) {
    struct setting_guide_page pages[SET_GUIDE_PAGES];
    int32_t guide[SET_GUIDE_PAGES * SET_GUIDE_BOUND];
    setting_guide(pages, false, 1, 2);
    setting_guide_bindings(guide, pages);
    for (int page = 0; page < SET_GUIDE_PAGES; ++page) {
        const int32_t *row = guide + page * SET_GUIDE_BOUND;
        for (int rtl = 0; rtl <= 1; ++rtl)
            for (int sign = -1; sign <= 1; sign += 2)
                for (int i = 8; i <= 80; ++i) {
                    float d = i / 16.f, threshold = roundf(42 * d);
                    float x = 300 + sign * threshold;
                    int target = row[(sign < 0) != rtl];
                    // At the ends -1 still cancels the child, unlike a tap or a diagonal.
                    assert(setting_guide_swipe(300, 10, x, 10, d, rtl, row[0], row[1]) == target);
                    assert(setting_guide_swipe(300, 10, x - sign * .25f, 10, d, rtl,
                                               row[0], row[1]) == SET_GUIDE_PASS);
                    assert(setting_guide_swipe(300, 10, x, 10 - threshold, d, rtl,
                                               row[0], row[1]) == SET_GUIDE_PASS);
                    assert(setting_guide_swipe(300, 10, x, 10 + threshold - .25f, d, rtl,
                                               row[0], row[1]) == target);
                }
    }
}

static void welcome_preview(void) {
    int32_t actual[SET_WELCOME_LAYOUT], expected[SET_WELCOME_LAYOUT];
    for (int glass = 0; glass <= 1; ++glass)
        for (int i = 0; i <= 2048; ++i) {
            int w = 2048 - i, h = i, box = 610, hero = 285;
            float density = 1 + (i % 49) / 16.f;
            setting_guide_layout(expected, w, h - box + hero, density, 103);
            if (glass) expected[1] = expected[8];
            float scale = setting_guide_preview(actual, w, h, box, hero, w, h, density, 103, glass);
            for (int j = 0; j < SET_WELCOME_LAYOUT; ++j) assert(actual[j] == expected[j]);
            assert(scale == fminf(w ? (float)expected[0] / w : INFINITY,
                                  h ? (float)expected[1] / h : INFINITY));
        }
}

static void welcome_slides(void) {
    // Values from the original Android layout, before each independent Math.round.
    static const struct { int field, units; } dimensions[] = {
        {GUIDE_TOP, 14}, {GUIDE_BOTTOM, 16}, {GUIDE_DOT_SIZE, 7}, {GUIDE_DOT_MARGIN, 4},
        {GUIDE_DOT_RADIUS, 4}, {GUIDE_RAIL_HEIGHT, 12}, {GUIDE_TITLE_GAP, 14}, {GUIDE_NOTE_GAP, 8},
        {GUIDE_HERO_GAP, 18}, {GUIDE_HERO_RADIUS, 24}, {GUIDE_PHONE_RADIUS, 15}, {GUIDE_PHONE_STROKE, 3},
        {GUIDE_CARD_GAP, 14}, {GUIDE_CARD_PADDING, 8}, {GUIDE_CARD_RADIUS, 18}, {GUIDE_HINT_GAP, 12},
        {GUIDE_STRIP_HEIGHT, 76}, {GUIDE_THUMB_INSET, 4}, {GUIDE_THUMB_RADIUS, 12}, {GUIDE_THUMB_STROKE, 3},
        {GUIDE_VALUE_HEIGHT, 28}, {GUIDE_SLIDER_HEIGHT, 46}, {GUIDE_FOOTER_GAP, 6},
        {GUIDE_BUTTON_GAP, 10}, {GUIDE_BUTTON_RADIUS, 24}
    };
    struct setting_guide_page pages[SET_GUIDE_PAGES];
    int32_t guide[SET_GUIDE_PAGES * SET_GUIDE_BOUND], slide[GUIDE_SLIDE_WORDS + 1] = {};
    for (int flags = 0; flags < 8; ++flags) {
        bool home = flags & 1, lite = flags & 2, labels = flags & 4;
        setting_guide(pages, home, GUIDE_WALLPAPER, GUIDE_ICON_SIZE);
        setting_guide_bindings(guide, pages);
        const int bodies[] = {GUIDE_ARRANGE, GUIDE_WALLPAPER, GUIDE_ICON_SIZE, GUIDE_CONTROL_CENTER,
                              GUIDE_GLASS, home ? GUIDE_HOME_TIPS : GUIDE_HOME_SETUP};
        const int primary[] = {GUIDE_CONTINUE, GUIDE_SET_WALLPAPER, GUIDE_CONTINUE, GUIDE_SETUP_CONTROLS,
                               GUIDE_CONTINUE, home ? GUIDE_DONE : GUIDE_SET_DEFAULT};
        const int secondary[] = {GUIDE_SKIP_SETUP, GUIDE_SKIP, GUIDE_SKIP, GUIDE_CONTINUE, GUIDE_SKIP,
                                 home ? GUIDE_NONE : GUIDE_NOT_NOW};
        for (int page = 0; page < SET_GUIDE_PAGES; ++page) {
            const int32_t *row = guide + page * SET_GUIDE_BOUND;
            for (int i = 8; i <= 80; ++i) {
                float d = i / 16.f;
                int32_t initial[SET_WELCOME_LAYOUT];
                float expected = setting_guide_preview(initial, 978, 0, 0, 0, 1080, 2400, d, 97, false);
                float scale = setting_guide_slide(slide, row, 978, 1080, 2400, d, 97, lite, labels);
                assert(scale == expected && slide[GUIDE_SLIDE_WORDS] == 0);
                for (int j = 0; j < SET_WELCOME_LAYOUT; ++j) assert(slide[j] == initial[j]);
                // Resizing the preview must keep all presentation and click bindings intact.
                setting_guide_preview(slide, 711, 950, 730, 420, 720, 1080, d, 97, page == 4);
                assert(slide[GUIDE_BODY] == bodies[page]);
                assert(slide[GUIDE_NOTE] == (page == 4 && lite ? 7 : page == 5 && home ? 6 : page));
                assert(slide[GUIDE_LABEL_VISIBILITY] == (labels ? 0 : 8));
                assert(slide[GUIDE_TITLE_SP] == 24 && slide[GUIDE_NOTE_SP] == 16 && slide[GUIDE_HINT_SP] == 15);
                assert(slide[GUIDE_LABEL_SP] == 13 && slide[GUIDE_VALUE_SP] == 16 && slide[GUIDE_BUTTON_SP] == 16);
                assert(slide[GUIDE_HERO_FILL] == (int32_t)0xffe4e4eb && slide[GUIDE_PHONE_FILL] == (int32_t)0xff1b1b20);
                assert(slide[GUIDE_RIPPLE] == 0x30000000);
                for (unsigned j = 0; j < gnu_countof(dimensions); ++j)
                    assert(slide[dimensions[j].field] == roundf(dimensions[j].units * d));
                const int32_t *a = slide + GUIDE_FIRST_BUTTON, *b = slide + GUIDE_SECOND_BUTTON;
                assert(a[0] == primary[page] && b[0] == secondary[page]);
                assert(a[1] == -1 && a[2] == (int32_t)0xff3080ea);
                assert(b[1] == (int32_t)0xff141418 && b[2] == (int32_t)0xffe4e4ea);
            }
        }
    }
}

static void contents(void) {
    int32_t data[SET_CONTENT_WORDS + 1];
    struct setting_state s = {.density = 2.25f, .light = 427, .night = 1199};
    assert(!setting_contents(data, -1, s) && !setting_contents(data, SET_TEXT_SIZE + 1, s));
    for (int bits = 0; bits < 256; ++bits) {
        s.home = bits & 1;
        s.lite = bits & 2;
        s.widgets = bits & 4;
        s.official = bits & 8;
        s.history = bits & 16;
        s.has_results = bits & 32;
        s.seen = bits & 64;
        s.ready = bits & 128;
        s.mode = bits % 5 - 1;
        for (int page = SET_ROOT; page <= SET_TEXT_SIZE; ++page) {
            for (int i = 0; i <= SET_CONTENT_WORDS; ++i) data[i] = -77;
            int end = setting_contents(data, page, s);
            assert(end > data[1] && end <= SET_CONTENT_WORDS && data[end] == -77);
            assert(data[1] == SET_BODY + (page == SET_ROOT ? 6 * SET_ROW_WORDS : 0));
            if (page == SET_ROOT) assert(end == data[1] + (28 - s.home) * SET_ROW_WORDS);
            if (page == SET_GENERAL) {
                assert(data[SET_BODY + SET_ROW_WORDS + 2] == ST_NAV);
                assert(data[SET_BODY + 2 * SET_ROW_WORDS + 2] == ST_ROTATE);
            }
            if (page == SET_UPDATES && s.official) assert(data[SET_BODY + SET_ROW_WORDS + 2] == ST_UPDATE);
            for (int i = data[1]; i < end; i += SET_ROW_WORDS) {
                assert(data[i] >= SC_SECTION && data[i] <= SC_MOTION_GROUP);
                assert(data[i+1] >= 0 && data[i+1] % 3 == 0);
                if (data[i] == SC_LINK) assert(data[i+2] > 0 && data[i+2] <= SA_INSTALL);
                if (data[i] == SC_TOGGLE) assert(data[i+2] >= ST_PREF && data[i+2] <= ST_WIDGETS);
            }
        }
    }
}

int main(void) {
    contents();
    welcome_slides();
    welcome_swipes();
    welcome_preview();
    rows();
    projection();
    navigation();
    controls();
    size_editor();
    cards();
    puts("Settings navigation, menus, appearance, icon edits and picker cards passed");
}
