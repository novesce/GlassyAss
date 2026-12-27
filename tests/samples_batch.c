// SPDX-License-Identifier: GPL-3.0-only
#include "preview.h"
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

int main(void) {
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
    puts("Swatch geometry, transition order and guide bindings passed");
}
