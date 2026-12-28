// SPDX-License-Identifier: GPL-3.0-only
#include "preview_welcome.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void picker(void) {
    char copy[W_COPY_BYTES];
    assert(preview_welcome_copy(copy, sizeof copy));
    size_t n = strlen(copy);
    assert(!preview_welcome_copy(copy, n));
    assert(preview_welcome_copy(copy, n + 1));
    int fields = 0;
    for (size_t i = 0; i < n; ++i) fields += copy[i] == '\n';
    assert(fields == WC_COUNT + 2 * 21);
    static constexpr int dp[] = {18, 6, 16, 18, 24, 12, 14, 51, 8, 12, 12, 4, 48};
    static_assert(W_BODY_BASE == 28 && W_BODY_WORDS == 13 && W_WORDS == 119);
    for (int dpi = 80; dpi <= 960; ++dpi) {
        float d = dpi / 160.f;
        int32_t plan[W_WORDS + 1] = {[W_WORDS] = 777};
        preview_welcome_plan(plan, d, dpi & 1);
        assert(plan[W_WORDS] == 777);
        for (unsigned i = 0; i < gnu_countof(dp); ++i)
            assert(plan[W_TITLE_TOP + i] == (int)floor((double)(dp[i] * d) + .5));
        assert(plan[W_LANGUAGE_ACTION] == (dpi & 1 ? WC_SAVE : WC_CONTINUE));
        assert(plan[W_BAKE_WIDTH] == 144 && plan[W_BAKE_HEIGHT] == 288);
        assert(plan[W_TITLE_SP] == 24 && plan[W_NOTE_SP] == 16 && plan[W_ROW_SP] == 17);
        assert(plan[W_BUTTON_SP] == 16 && plan[W_SCROLL_LIFT] == roundf(48*d));
    }
}

static void slides(void) {
    int32_t plan[W_WORDS], guide[SET_GUIDE_PAGES * SET_GUIDE_BOUND], slide[GUIDE_SLIDE_WORDS];
    struct setting_guide_page pages[SET_GUIDE_PAGES];
    preview_welcome_plan(plan, 2, false);
    for (int home = 0; home <= 1; ++home) {
        setting_guide(pages, home, GUIDE_WALLPAPER, GUIDE_ICON_SIZE);
        setting_guide_bindings(guide, pages);
        const int scene[] = {W_PHONE, W_WALLPAPER, W_SIZE, W_CONTROLS, W_GLASS, W_PHONE};
        const int form[] = {W_ARRANGE, W_NONE, W_NONE, W_EDGE_HINT, W_NONE, W_TIPS};
        const int primary[] = {W_SAVE_ARRANGE, W_SAVE_WALLPAPER, W_SAVE_SIZE, W_SETUP,
                               W_SAVE_GLASS, home ? W_CLOSE : W_DEFAULT};
        const int secondary[] = {W_CLOSE, W_NEXT, W_NEXT, W_NEXT, W_NEXT, home ? W_NO_ACTION : W_CLOSE};
        for (int page = 0; page < SET_GUIDE_PAGES; ++page) {
            setting_guide_slide(slide, guide + page * SET_GUIDE_BOUND, 690, 720, 1440, 2, 100, false, true);
            int32_t *row = plan + W_BODY_BASE + slide[GUIDE_BODY] * W_BODY_WORDS;
            assert(row[0] == scene[page] && row[1] == form[page]);
            assert(row[W_HANDLERS + slide[GUIDE_FIRST_BUTTON]] == primary[page]);
            assert(row[W_HANDLERS + slide[GUIDE_SECOND_BUTTON]] == secondary[page]);
            if (page == 5) {
                assert(row[2] == (home ? WC_LIBRARY : WC_CHOOSER));
                assert(row[3] == (home ? WC_SEARCH : WC_CONFIRM));
            }
        }
    }
}

static void slider(void) {
    int32_t sizes[W_SIZE_WORDS + 1] = {[W_SIZE_WORDS] = 777};
    for (int flags = 0; flags < 4; ++flags)
        for (int pitch = 24; pitch < 460; pitch += 17)
            for (int font = 60; font < 135; font += 3) {
                bool compact = flags & 1, labels = flags & 2;
                float density = pitch / 92.f;
                int edge = 5 * pitch;
                preview_welcome_sizes(sizes, edge, pitch, density, compact, font, labels);
                assert(sizes[0] == font && sizes[1] == (labels ? 1 : -1) && sizes[W_SIZE_WORDS] == 777);
                for (int i = 0; i <= 40; ++i) {
                    int32_t *row = sizes + 2 + 4*i;
                    assert(row[0] == 80 + i);
                    for (int fixed = 0; fixed <= 1; ++fixed) {
                        struct cell_metrics m = cell_metrics(edge, pitch, density, compact, 80+i, fixed, !labels);
                        float label = m.label * (gnu_clamp(font, 80, 115) / 100.f);
                        assert(row[1] == m.icon && !memcmp(&label, row + 2 + fixed, sizeof label));
                    }
                }
            }
}

int main(void) {
    picker();
    slides();
    slider();
    puts("Welcome language metrics, body bindings, actions and slider samples passed");
}
