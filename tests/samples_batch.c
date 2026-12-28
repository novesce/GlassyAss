// SPDX-License-Identifier: GPL-3.0-only
#include "preview.h"
#include "look.h"
#include "setting_plan.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void swatches(void) {
    for (int i = 0; i < 4096; ++i) {
        int w = 1 + i, b = 1 + i % 257, sw = i % 677, sh = 3000 - i % 2999;
        float d = (80 + i % 881) / 160.f, m = 4 * d;
        float expected[] = {sw ? b - fmaxf(b, (float)w * sh / sw) : 0, m,
                            w - m, b - m, w - 2*m, b - 2*m, b * .2f};
        float out[PV_CHIP + 1] = {[PV_CHIP] = -77};
        preview_chip(out, w, b, sw, sh, d);
        assert(!memcmp(expected, out, sizeof expected) && out[PV_CHIP] == -77);
    }
}

static void actions(void) {
    float before[PREVIEW_FRAME] = {}, after[PREVIEW_FRAME];
    for (unsigned mask = 0; mask < (1u << PREVIEW_FRAME); ++mask) {
        for (int i = 0; i < PREVIEW_FRAME; ++i)
            after[i] = mask & (1u << i) ? (i & 1 ? NAN : i + 1.f) : -0.f;
        uint64_t packed = preview_actions(before, after);
        uint64_t original = preview_updates(preview_changes(before, after));
        for (int page = 0; page < 2; ++page, packed >>= 32) {
            for (uint32_t list = packed; list; list >>= 4) {
                assert((list & 15) && (list & 15) <= 7);
                assert((original & 15) == page * 7 + (list & 15));
                original >>= 4;
            }
        }
        assert(!original);
    }
}

static void guide(void) {
    int32_t layout[SET_WELCOME_LAYOUT];
    setting_guide_layout(layout, 720, 572, 2, 100);
    assert(layout[0] == 640 && layout[1] == 572 && layout[2] == 262 && layout[3] == 524);
    assert(layout[4] == 20 && layout[5] == 40 && layout[6] == 92 && layout[7] == 40 && layout[8] == 256);
    setting_guide_layout(layout, 1280, 0, 2, 155);
    assert(layout[0] == 960 && layout[1] == 264 && layout[4] == 40 && layout[8] == 136);
    struct setting_guide_page pages[SET_GUIDE_PAGES];
    int32_t out[SET_GUIDE_PAGES * SET_GUIDE_BOUND];
    for (int home = 0; home <= 1; ++home) {
        setting_guide(pages, home, 71, 82);
        setting_guide_bindings(out, pages);
        static_assert(SET_GUIDE_PAGES == 6);
        for (int i = 0; i < SET_GUIDE_PAGES; ++i) {
            const int32_t *r = out + SET_GUIDE_BOUND*i;
            const bool last = i == SET_GUIDE_PAGES - 1;
            assert(r[0] == (i ? (i-1)*SET_GUIDE_BOUND : -1));
            assert(r[1] == (last ? -1 : (i+1)*SET_GUIDE_BOUND));
            assert(r[2] == (i == 1 ? 71 : i == 2 ? 82 : i == 4 ? SET_GUIDE_GLASS : 0));
            assert(r[3] == (i == 3 ? 0 : 8) && r[4] == i+1);
            for (int j = 0; j < SET_GUIDE_PAGES; ++j)
                assert(r[5+j] == (i == j ? (int32_t)0xff3080ea : (int32_t)0xffc5c5cc));
            assert(r[SET_GUIDE_WORDS] == i && r[SET_GUIDE_WORDS+1] == (home && last));
            assert(r[SET_GUIDE_WORDS+2] == (i == 3 || (last && !home) ? 0 : 8));
            assert(r[SET_GUIDE_WORDS+3] == (last ? 4 : 0));
        }
    }
}

// Replay the painter flags against the original unoptimized commands.
// Alternating fallback icons must never change the caption paint. Dates
// and interleaved app names should each need just one size measurement.
static void paint(void) {
    int32_t v[LK_OFFSET] = {[LK_SIZE] = 110, [LK_FONT] = 107, [LK_SHADOW] = 2};
    int32_t defaults[LK_DIAL - LK_INK];
    for (int k = 0; k < LK_DIAL - LK_INK; ++k) defaults[k] = 0xff102030u + k;
    struct preview_theme theme = {0xff010203, 0xff040506, 0xffabcdef};
    struct preview_sample s = {853, 371, 307, 640, LK_ALL, -1, 2.625f, false};
    for (int flags = 0; flags < 64; ++flags) {
        v[LK_WEIGHT] = flags & 1 ? 2 : 1;
        v[LK_LABELS] = !!(flags & 2);
        v[LK_SECONDS] = !!(flags & 4);
        v[LK_DIAL] = flags % 3;
        s.lite = flags & 8;
        int mode = (flags >> 4) % 3;
        int32_t tint = flags & 1 ? 0x01234567 : 0;
        for (s.area = LK_ALL; s.area <= LK_RIGHT; ++s.area)
            for (s.key = -1; s.key < LK_OFFSET; ++s.key) {
                struct preview_scene scene = {};
                int count = preview_look(&scene, s, v, defaults, theme);
                struct preview_scene before = scene;
                preview_paint(&scene, count, mode, tint);
                bool apps = before.attrs[0][0] == PV_ICON, captions = apps && v[LK_LABELS];
                int32_t filter = !apps || !mode ? 0 : mode == 1 ? 1 : (int32_t)(0xff000000u | tint);
                assert(scene.filter == filter && scene.bold == (!captions || v[LK_WEIGHT] == 2));
                assert(scene.blur == (captions ? 2*s.density : 0));
                assert(!memcmp(scene.coords, before.coords, sizeof scene.coords));
                int32_t ink[2] = {};
                float stroke = -1, size = -1;
                int changes = 0, widths = 0, colors = 0;
                for (int i = 0; i < count; ++i) {
                    const int32_t *cmd = before.attrs[i];
                    int op = scene.attrs[i][0], verb = op & PV_VERB;
                    bool text = verb == PV_TEXT || verb == PV_LABEL;
                    assert(verb == cmd[0] && scene.attrs[i][1] == cmd[1] && scene.attrs[i][2] == cmd[2]);
                    if (op & PV_SET_INK) { ink[text] = cmd[1]; ++colors; }
                    if (op & PV_SET_SIZE) { size = scene.coords[i][2]; ++changes; }
                    if (op & PV_SET_WIDTH) { stroke = scene.coords[i][4]; ++widths; }
                    if (verb == PV_ICON) ink[0] = cmd[2] & 1 ? -1 : cmd[1];
                    else assert(ink[text] == cmd[1]);
                    if (text) assert(size == scene.coords[i][2]);
                    if (verb == PV_LINE) assert(stroke == scene.coords[i][4]);
                }
                if (apps) assert(changes == captions && colors == captions);
                if (s.area == LK_RIGHT) assert(changes == 3);
                if (s.area == LK_LEFT && v[LK_DIAL] != 2)
                    assert(widths == 1 + (v[LK_SECONDS] && !s.lite));
            }
    }
}

int main(void) {
    paint();
    for (int i = 0; i < 21; i++) {
        assert(setting_language(i));
        assert(setting_locale(setting_language(i)) == i);
    }
    assert(!setting_language(21) && !setting_language(-1));
    assert(setting_locale("in_ID") == setting_locale("id-ID"));
    assert(setting_locale("fr-CA") == 2 && setting_locale("AR") == 10);
    assert(setting_locale("km-KH") == 17 && setting_locale("tl-PH") == 15 && setting_locale("fra") == 0);
    swatches();
    actions();
    guide();
    puts("Swatch geometry, paint batches, transition order and guide bindings passed");
}
