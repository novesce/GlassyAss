// SPDX-License-Identifier: GPL-3.0-only
#include "folder.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static float as_float(int32_t bits) {
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static int dp(float n, float density) {
    return (int)floor((double)(n * density) + .5);
}

static void layout_and_pages(float density, bool dark, int members, bool wide) {
    static_assert(FL_WORDS == 42 && FP_INSERT == 19 && FP_STRIDE == 4);
    struct folder_screen screen = {
        .density = density, .width = 733, .height = 981, .cell_w = 211, .cell_h = 193,
        .width_dp = wide ? 600 : 599
    };
    struct folder_layout l = folder_layout(members, screen);
    struct folder_grid g = l.grid;
    int32_t layout[FL_WORDS], plan[FP_WORDS];
    folder_open_plan(&l, density, dark, g.pages - 1, layout);
    assert(layout[FL_DOTS] == (g.pages > 1 ? g.dots : 0));
    assert((uint32_t)layout[FL_PANEL_COLOR] == (dark ? 0xa73a3a41 : 0xcdf8f8fc));
    assert((uint32_t)layout[FL_LABEL_SHADOW] == (dark ? 0xc8000000 : 0xdcffffff));
    assert((uint32_t)layout[FL_DOT_COLOR] == (dark ? 0xffffffff : 0xff000000));
    assert(layout[FL_STRIP_WIDTH] == g.width * g.pages);
    assert(layout[FL_INITIAL] == (g.pages - 1) * g.width);
    assert(layout[FL_GAP_WORDS] == (g.pages < 3 ? g.pages : 3) * g.size * FG_STRIDE);
    assert(layout[FL_POSE_WORDS] == g.size * (3 + FB_STRIDE));
    assert(as_float(layout[FL_SWIPE_LEFT]) == -g.width / 2.f);
    assert(as_float(layout[FL_SWIPE_RIGHT]) == 1.5f * g.width);
    assert(layout[FL_TITLE_X] == dp(12, density) && layout[FL_TITLE_Y] == dp(4, density));
    int stroke = dp(.7f, density);
    assert(layout[FL_PANEL_STROKE] == (stroke ? stroke : 1));
    assert(layout[FL_PANEL_TOP] == dp(16, density) && layout[FL_EXIT_HEIGHT] == dp(36, density));
    assert(as_float(layout[FL_SHADOW_RADIUS]) == density * 1.6f);
    assert(as_float(layout[FL_SHADOW_DY]) == density * .45f);
    assert(layout[FL_TITLE_BLUR] == dp(5, density) && layout[FL_TITLE_DY] == dp(1, density));
    assert(layout[FL_FOOTER_HEIGHT] == dp(12, density) && layout[FL_FOOTER_MARGIN] == dp(5, density));
    for (int page = 0; page < g.pages; ++page) {
        int pixel = page * g.width;
        int n = folder_pages(&g, pixel, -1, -1, -1, members, 78, density, plan);
        assert(plan[FP_CHILD] == page - plan[FP_FIRST]);
        assert(plan[FP_PIXEL] == pixel && plan[FP_NUMBER] == page + 1);
        assert(plan[FP_RANK] == page * g.size);
        for (int index = 0; index < members; ++index) {
            int slot = index - plan[FP_RANK];
            assert((slot >= 0 && slot < g.size) == (index / g.size == page));
        }
        for (int i = FP_INSERT; i < n; i += FP_STRIDE) {
            assert(plan[i + 3] == plan[i + 2] - plan[i + 1]);
            assert(plan[i + 3] >= 0 && plan[i + 3] <= g.size);
        }
    }
    // A membership change may leave the old last page empty before dismissal.
    int words = folder_pages(&g, (g.pages - 1) * g.width, -1, -1, -1, 0, 78, density, plan);
    for (int i = FP_INSERT; i < words; i += FP_STRIDE)
        assert(plan[i + 3] == 0);
}

static void animation(int count, bool open, unsigned visible) {
    static_assert(FA_PANEL_TARGET == 51 && FA_COMMANDS == 52 && FA_CAPACITY == 100);
    struct folder_panel panel = {311, 459, 19, 0, 29, 77, 180, 21.5f, 9, 50, 53, -1.5f, 2, .9f};
    int32_t input[FA_MEASUREMENTS];
    memset(input, 0x55, sizeof input); // A shorter page must ignore stale measurements.
    struct folder_tile tiles[FOLDER_MINIS] = {};
    int n = 0;
    for (int i = 0; i < count; ++i) {
        int width = (visible & (1u << i)) ? 53 : 0;
        if (i < FOLDER_MINIS) {
            struct folder_tile t = {i % 4 * 74, i / 4 * 97, 10, 12, width, i == 3 ? 0 : 51};
            tiles[i] = t;
            input[n++] = t.column_left;
            input[n++] = t.row_top;
            input[n++] = t.left;
            input[n++] = t.top;
            input[n++] = t.width;
            input[n++] = t.height;
        } else input[n++] = width;
    }
    float out[FA_CAPACITY], baseline[FA_WORDS];
    struct folder_animation a = folder_animation(panel, tiles);
    folder_motion(&a, open, baseline);
    int words = folder_motion_plan(panel, input, count, open, out);
    assert(!memcmp(out, baseline, sizeof baseline));
    assert(out[FA_PANEL_TARGET] == (open ? 47 : 0));
    int at = FA_COMMANDS;
    for (int i = 0; i < count; ++i) {
        if (!(visible & (1u << i))) continue;
        int offset = 5 + i * 4;
        assert(out[at++] == i);
        assert(out[at++] == (i >= 9 ? -1 : offset));
        assert(out[at++] == (i >= 9 ? -1 : open ? 47 : offset));
    }
    assert(at == words);
}

int main(void) {
    for (int d = 1; d <= 16; ++d)
        for (int members = 0; members <= 81; ++members)
            for (int wide = 0; wide <= 1; ++wide)
                layout_and_pages(d * .25f, members % 2, members, wide);
    for (int count = 0; count <= 16; ++count)
        for (int open = 0; open <= 1; ++open) {
            animation(count, open, 0);
            animation(count, open, 0xffff);
            animation(count, open, 0xa55a);
        }
    puts("folder plan tests passed");
}
