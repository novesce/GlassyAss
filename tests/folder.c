// SPDX-License-Identifier: GPL-3.0-only
#include "folder.h"
#include <assert.h>
#include <stdio.h>

static struct folder_grid grid(int count) {
    return folder_grid(count, false, 400, 400, 100, 100, 8, 56, 64, 12, 9);
}

static void layout(void) {
    struct folder_grid g = grid(0);
    assert(g.pages == 1 && g.size == 9 && g.width == 316 && g.height == 300);
    assert(grid(9).pages == 1 && grid(10).pages == 2);
    g = folder_grid(101, true, 70, 100, 100, 100, 8, 56, 64, 12, 9);
    assert(g.rows == 1 && g.size == 4 && g.pages == 26 && g.dots == 8);
    assert(folder_first_dot(&g, 0) == 0);
    assert(folder_first_dot(&g, 12) == 8);
    assert(folder_first_dot(&g, 25) == 18);
    g = folder_grid(0, false, -80, -1, 0, 0, 8, 56, 64, 12, 9);
    assert(g.height == 64 && g.width == 1 && g.rows == 1 && g.dots == 1);
}

static void hover(void) {
    struct folder_drag d = {.grid = grid(11)};
    struct folder_hit h = {120, 130, -1, true, false};
    folder_start(&d, 11, 0, 0);
    assert(folder_step(&d, FOLDER_MOVE, h).delay == 250);
    assert(!folder_step(&d, FOLDER_MOVE, h).actions);
    struct folder_effect r = folder_step(&d, FOLDER_DROP, h);
    assert(r.actions & FOLDER_ACCEPT);
    assert(!(r.actions & FOLDER_COMMIT)); // Dwell incomplete.
    folder_start(&d, 11, 0, 0);
    folder_step(&d, FOLDER_MOVE, h);
    r = folder_step(&d, FOLDER_ALARM, h);
    assert(r.actions == FOLDER_PREVIEW && r.rank == 4);
    h.x = 220;
    r = folder_step(&d, FOLDER_DROP, h);
    assert((r.actions & FOLDER_COMMIT) && r.rank == 4);
    folder_start(&d, 11, 0, 0);
    h.dot = 1;
    assert(folder_step(&d, FOLDER_DROP, h).rank == 10);
    folder_start(&d, 11, 0, 0);
    h = (struct folder_hit){8, -50, -1, true, false};
    r = folder_step(&d, FOLDER_DROP, h);
    assert((r.actions & FOLDER_COMMIT) && r.rank == 0); // Open menu.
}

static void paging(void) {
    struct folder_drag d = {.grid = grid(11)};
    folder_start(&d, 11, 0, 2);
    struct folder_hit h = {271, 5, -1, true, false};
    assert(!(folder_step(&d, FOLDER_MOVE, h).actions & FOLDER_HINT));
    h.x++;
    struct folder_effect r = folder_step(&d, FOLDER_MOVE, h);
    assert((r.actions & FOLDER_HINT) && r.delay == 500 && r.pixel == 22);
    assert(!folder_step(&d, FOLDER_MOVE, h).actions);
    h.x--;
    r = folder_step(&d, FOLDER_MOVE, h);
    assert((r.actions & FOLDER_SCROLL) && !r.delay && r.pixel == 0);
    h.x++;
    folder_step(&d, FOLDER_MOVE, h);
    r = folder_step(&d, FOLDER_ALARM, h);
    assert(r.delay == 900 && r.pixel == 316 && d.page == 1);
    assert(!folder_step(&d, FOLDER_MOVE, h).actions);
    assert(folder_step(&d, FOLDER_ALARM, h).delay == 250);
    assert(folder_step(&d, FOLDER_DROP, h).rank == 10);
    folder_start(&d, 11, 1, 9);
    h.x = 44;
    assert(folder_step(&d, FOLDER_MOVE, h).pixel == 294);
    r = folder_step(&d, FOLDER_END, h);
    assert((r.actions & FOLDER_SCROLL) && r.pixel == 316);
    assert(!folder_step(&d, FOLDER_ALARM, h).actions);
}

static void exit_drag(void) {
    struct folder_drag d = {.grid = grid(2)};
    struct folder_hit h = {0, 0, -1, false, false};
    for (int strip = 0; strip <= 1; ++strip) {
        folder_start(&d, 2, 0, 0);
        h.strip = strip;
        assert(folder_step(&d, FOLDER_EXIT, h).delay == 400);
        assert(!folder_step(&d, FOLDER_MOVE, h).actions);
        struct folder_effect r = folder_step(&d, FOLDER_DROP, h);
        assert(!!(r.actions & FOLDER_ACCEPT) == strip);
        assert(!!(r.actions & FOLDER_COMMIT) == strip);
        if (strip) assert(r.rank == -1);
    }
    h.strip = false;
    folder_start(&d, 2, 0, 0);
    folder_step(&d, FOLDER_EXIT, h);
    h.inside = true;
    struct folder_effect r = folder_step(&d, FOLDER_MOVE, h);
    assert((r.actions & FOLDER_RESET_TIMER) && !r.delay);
    assert(!folder_step(&d, FOLDER_ALARM, h).actions);
    for (int cancel = 0; cancel < 2; ++cancel) {
        folder_start(&d, 2, 0, 0);
        folder_step(&d, FOLDER_EXIT, h);
        assert(folder_step(&d, FOLDER_ALARM, h).actions == FOLDER_COLLAPSE);
        r = folder_step(&d, cancel ? FOLDER_END : FOLDER_DROP, h);
        assert(!!(r.actions & FOLDER_COMMIT) == !cancel);
        if (!cancel) assert(r.rank == -1);
    }
}

static void placements(void) {
    int32_t out[FOLDER_WORDS];
    struct folder_grid g = grid(27);
    for (int from = 0; from < 27; ++from) {
        for (int to = 0; to < 27; ++to) {
            int n = folder_moves(&g, 1, from, from, to, false, false, out);
            assert(n == 27 * 4);
            int next = 0;
            for (int i = 0; i < 27; ++i) {
                if (i == from) continue;
                if (next == to) ++next;
                int32_t *p = out + i * 4;
                assert(i + p[0] + p[1] * 3 + p[2] * 9 == next);
                assert(p[3] == -1);
                ++next;
            }
        }
    }
    folder_moves(&g, 1, 0, 0, 17, true, false, out);
    assert(out[36] == -1 && out[37] == 0 && out[38] == 0 && out[39] == 0);
    assert(out[12 * 4 + 3] == 57);
    assert(out[18 * 4 + 3] == -2);
    folder_moves(&g, 1, 0, 0, 17, true, true, out);
    assert(out[38] == -1 && out[39] == -1);
    g = folder_grid(48, true, 500, 500, 100, 100, 8, 56, 64, 12, 9);
    assert(folder_moves(&g, 1, 47, 47, 0, true, false, out) == FOLDER_WORDS);
}

int main(void) {
    layout();
    hover();
    paging();
    exit_drag();
    placements();
    puts("folder tests passed");
    return 0;
}
