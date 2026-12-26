// SPDX-License-Identifier: GPL-3.0-only
#include "folder.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void grid(void) {
    for (int columns = 3; columns <= 4; ++columns) for (int rows = 1; rows <= columns; ++rows) {
        struct folder_screen s = {.density = 1, .width = 401, .height = rows * 56 + 123,
            .cell_w = 101, .cell_h = 95, .smallest_dp = columns == 4 ? 600 : 300};
        struct folder_layout l = folder_layout(99, s);
        struct folder_grid g = l.grid;
        int32_t layout[FL_CAPACITY];
        folder_open_plan(&l, 1, false, 0, layout);
        int words = folder_bind_grid(&g, layout);
        assert(words <= FL_CAPACITY && g.columns == columns && g.rows == rows);
        for (int count = 1; count <= g.size; ++count) {
            float draw[FD_WORDS] = {}, old[16 * FB_STRIDE];
            folder_edit_grid(&g, count, 49, old);
            assert(folder_draw_plan(&g, count, 49, 0, draw) <= layout[FL_POSE_WORDS]);
            int at = FL_GRID, i = 0;
            for (int y = 0; y < rows; ++y) {
                assert(layout[at++] == l.heights[y]);
                for (int x = 0; x < columns; ++x, ++i) {
                    assert(layout[at++] == l.widths[x]);
                    assert(layout[at++] == FD_POSES + i * 3);
                    int pivot = layout[at++];
                    if (i >= count) continue;
                    float *b = old + i * 6;
                    float expected[] = {b[2], b[3], b[5], b[4]};
                    assert(!memcmp(draw + pivot, b, 2 * sizeof(float)));
                    assert(!memcmp(draw + FD_BADGE, expected, sizeof expected));
                }
                assert(layout[at++] == -1);
            }
            assert(layout[at] == -1 && at + 1 == words);
            for (int t = -1; t <= 210; ++t) {
                assert(folder_draw_plan(nullptr, count, 49, t, draw) == 2 + 3 * count);
                int alpha = folder_badge_alpha(t);
                assert(draw[0] == (alpha >> 8) && draw[1] == (alpha & 255));
            }
        }
    }
}

static void motion(void) {
    struct folder_panel panel = {457, 601, 33, 0, 2, 34, 65, 12.5f, 43, 70, 67, -7, 3, .92f};
    for (int mask = 0; mask < 4; ++mask) for (int count = 0; count <= 16; ++count) {
        for (int k = 0; k < 20; ++k) {
            int32_t sizes[FA_MEASUREMENTS];
            for (int i = 0; i < FA_MEASUREMENTS; ++i) sizes[i] = (i + k) % 19;
            float raw[FA_CAPACITY], ui[FA_UI_WORDS];
            int n = folder_motion_plan(panel, sizes, count, mask & 1, raw);
            int words = folder_playback(raw, folder_pack_motion(raw, n), mask & 2, ui);
            assert(words <= FA_UI_WORDS && ui[0] == raw[FA_RADIUS]);
            assert(!memcmp(ui + 1, raw + FA_ALPHA, 6 * sizeof(float)));
            assert(!memcmp(ui + 7, raw, 4 * sizeof(float)));
            assert(!memcmp(ui + 11, raw + (int)raw[FA_PANEL_TARGET], 4 * sizeof(float)));
            int at = FA_UI_TILES;
            for (int i = 0; i < count && i < 9; ++i) {
                if (!sizes[6 * i + 4]) continue;
                assert(ui[at++] == i);
                if (mask & 2) {
                    assert(!memcmp(ui + at, raw + 5 + 4 * i, 4 * sizeof(float)));
                    at += 4;
                }
                assert(!memcmp(ui + at, raw + (mask & 1 ? 47 : 5 + 4 * i), 4 * sizeof(float)));
                at += 4;
            }
            assert(ui[at++] == -1);
            for (int i = 9; i < count; ++i)
                if (sizes[54 + i - 9]) assert(ui[at++] == i);
            assert(ui[at] == -1 && words == at + 1);
        }
    }
}

static void gesture(void) {
    struct folder_grid g = {4, 4, 16, 3, 811, 637, 5, 3};
    for (int mask = 0; mask < 32; ++mask) {
        struct folder_cell c = {91, 110, 8, mask&1, mask&2, mask&4, mask&8, mask&16, 11, 30, 60};
        for (int action = 0; action <= 6; ++action) for (int x = -25; x < 150; ++x) {
            int touch = folder_touch(c, action, x, 30);
            int expected = touch & 2 ? (touch & 4 ? 5 : touch & 1 ? 3 : 4) :
                touch & 8 ? 1 : touch & 16 ? 2 : 0;
            assert(folder_touch_plan(c, action, x, 30) == expected);
        }
        for (int t = -1; t < 48; ++t) {
            int32_t old[FG_WORDS], ui[FG_WORDS];
            int n = folder_gap(&g, 1, 31, 15, t, mask&1, mask&2, mask>>2, old);
            int words = folder_gap_plan(&g, 1, 31, 15, t, mask&1, mask&2, mask>>2, ui);
            int at = 0;
            for (int i = 0; i < n; i += 5) {
                assert(ui[at++] == old[i]);
                assert(ui[at++] == old[i+3]);
                assert(ui[at++] == old[i+4]);
                if (old[i+4] != -2) {
                    assert(ui[at++] == old[i+1]);
                    assert(ui[at++] == old[i+2]);
                }
            }
            assert(at == words);
        }
    }
}

int main(void) {
    grid();
    motion();
    gesture();
    for (int m = 0; m < 4096; ++m) for (int e = 0; e <= FW_ANIMATION_END; ++e) {
        struct folder_window w = {m&1,m&2,m&4,m&8,m&16,m&32,m&64,m&128,m&256,m&512};
        int32_t p[FW_PLAN], u[FW_UI_WORDS];
        folder_transition(m >> 10, e, w, p);
        folder_window_plan(m >> 10, e, w, u);
        assert(u[0] == p[0] && u[1] == (p[0] & 1));
        assert(u[2] == (p[1] == 4 ? 1 : p[1] == 1024 ? 2 : p[1] == 2 ? 3 : 0));
        assert((u[3] == 1 || u[3] == 2) == (p[2] >= 0));
        assert((u[3] == 2) == (p[3] >= 0) && (u[3] == 2) == (p[4] >= 0));
        assert((u[3] == 3) == (p[7] == 1) && (u[3] == 4) == (p[7] == 0));
        assert(!memcmp(u + 4, p + 2, 5 * sizeof(int)));
        assert(u[9] == p[8] && (!u[8] || u[3] == 4));
    }
    puts("Folder grid, badge, transform, touch, drag and dialog batches passed");
}
