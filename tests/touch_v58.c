// SPDX-License-Identifier: GPL-3.0-only
#include "folder.h"
#include "home.h"
#include "panels.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// Compare the populated flat prefix with the original row hierarchy,
// including grids narrower than the horizontal padding.
static void pages(struct folder_layout l) {
    struct folder_grid g = l.grid;
    int old[FL_CAPACITY], flat[FF_WORDS];
    folder_open_plan(&l, 1, false, 0, old);
    folder_open_plan(&l, 1, false, 0, flat);
    int n = folder_bind_grid(&g, old);
    assert(folder_flat_grid(&l, flat) == FL_GRID + FF_SLOT * g.size);
    assert(flat[FL_POSE_WORDS] == old[FL_POSE_WORDS]);
    assert(flat[FL_POSE_WORDS] >= FF_TRANSFORMS);
    int input[FA_MEASUREMENTS], offsets[2 * FOLDER_MINIS];
    int pos = FL_GRID, at = FL_GRID, top = 0, slot = 0, side = 53;
    while (old[pos] >= 0) {
        int h = old[pos++], left = g.pad;
        while (old[pos] >= 0) {
            int w = old[pos++];
            assert(flat[at++] == w && flat[at++] == h);
            assert(flat[at++] == left && flat[at++] == top);
            assert(flat[at++] == old[pos++] && flat[at++] == old[pos++]);
            if (slot < FOLDER_MINIS) {
                int x = (w - side) / 2, y = (h - side - 23) / 2;
                int tile[] = {left, top, x, y, side, side};
                memcpy(input + 6 * slot, tile, sizeof tile);
                offsets[2 * slot] = x;
                offsets[2 * slot + 1] = y;
            } else input[FA_WIDTHS + slot - FOLDER_MINIS] = side;
            left += w;
            ++slot;
        }
        ++pos;
        top += h;
    }
    assert(pos + 1 == n && slot == g.size);
    struct folder_panel panel = {g.width, g.height, 11, 0, 13, 22, 8,
                                 54.3f, 60, 49, 50, -.37f, 1.2f, .93f};
    for (int count = 0; count <= g.size; ++count) {
        // Opening from zero, interrupted reopen, closing.
        for (int mode = 0; mode < 3; ++mode) {
            bool open = mode != 2, reset = mode == 0;
            float raw[FA_CAPACITY], ui[FA_UI_WORDS], poses[FF_TRANSFORMS];
            int words = folder_motion_plan(panel, input, count, open, raw);
            int end = folder_playback(raw, folder_pack_motion(raw, words), reset, ui);
            int limit = folder_flat_motion(&g, panel, offsets, count, side, open, poses);
            assert(limit <= FF_TRANSFORMS);
            assert(!memcmp(ui, poses, FA_UI_TILES * sizeof(float)));
            int p = FA_UI_TILES, t = FA_UI_TILES;
            for (int i = 0; i < count && i < FOLDER_MINIS; ++i, t += 4) {
                assert((int)ui[p++] == i);
                if (reset) {
                    assert(!memcmp(ui + p, poses + t, 4 * sizeof(float)));
                    p += 4;
                }
                assert(!memcmp(ui + p, poses + (open ? FA_UI_TARGET : t), 4 * sizeof(float)));
                p += 4;
            }
            assert(t == limit && ui[p++] == -1);
            for (int i = FOLDER_MINIS; i < count; ++i) assert(ui[p++] == i);
            assert(ui[p++] == -1 && p == end);
        }
    }
    for (int flags = 0; flags < 32; ++flags) {
        int a[FG_WORDS], b[FG_WORDS];
        int target = flags % (g.size * 2) - 1;
        int m = folder_gap_plan(&g, 1, 0, g.size, target, flags&1, flags&2, flags>>2, a);
        int k = folder_gap(&g, 1, 0, g.size, target, flags&1, flags&2, flags>>2, b);
        k = folder_pack_gap(b, k);
        assert(k <= flat[FL_GAP_WORDS]);
        int p = 0;
        for (int i = 0; i < k; i += 3) {
            int cmd = b[i], delay = (cmd >> 7) - 2;
            assert(a[p++] == (cmd & 63) && a[p++] == ((cmd >> 6) & 1));
            assert(a[p++] == delay);
            if (delay != FG_KEEP) assert(a[p++] == b[i+1] && a[p++] == b[i+2]);
        }
        assert(p == m);
    }
}

static void release(void) {
    struct folder_grid g = {.width = 401, .pages = 4};
    for (int flags = 0; flags < 16; ++flags) {
        bool cancel = flags & 1, tracked = flags & 2, tablet = flags & 4;
        for (int pixel = -150; pixel < 1500; pixel += 49) {
            struct swipe s;
            swipe_begin(&s, 1, pixel, 9, 50, 0, flags & 8);
            swipe_move(&s, 66, 20, false);
            swipe_move(&s, 101.5f, 40, false);
            for (int speed = -2000; speed <= 2000; speed += 100) {
                struct release r = {1, 270};
                if (cancel) r = (struct release){2, -1};
                else if (tracked) {
                    struct swipe_distance d = swipe_distance(&s, 105);
                    r = page_release(1, 4, 401, s.raw, d.dx, d.travel, speed, 2, 9, tablet);
                }
                struct folder_snap expected = folder_snap(&g, r.target, pixel, r.ms);
                struct folder_snap got = folder_release(&s, 401, 4, 2, pixel, cancel,
                    tracked, 105, speed, 2, tablet);
                assert(got.pixel == expected.pixel && got.duration == expected.duration);
            }
        }
    }
}

int main(void) {
    release();
    for (int w = 21; w < 520; w += 7)
        for (int h = 100; h < 450; h += 37)
            for (int wide = 0; wide <= 1; ++wide)
                pages(folder_layout(100, (struct folder_screen){.density = 1, .width = w,
                    .height = h, .cell_w = 111, .cell_h = 77, .smallest_dp = wide * 600}));
    puts("touch_v58 passed");
}
