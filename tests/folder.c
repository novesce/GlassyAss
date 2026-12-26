// SPDX-License-Identifier: GPL-3.0-only
#include "folder.h"
#include "home.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static struct folder_grid grid(int count) {
    return folder_grid(count, false, 400, 400, 100, 100, 8, 56, 64, 12, 9);
}

static void layout(void) {
    struct folder_screen screen = {1.5f, 900, 1000, 120, 40, 160, 80, 150, 150,
                                   499, 599, false, false};
    struct folder_layout l = folder_layout(10, screen);
    assert(l.grid.columns == 3 && l.grid.pages == 2 && l.pitch == 14 && l.panel_bottom == 8);
    screen.width_dp = 600;
    l = folder_layout(10, screen);
    assert(l.grid.columns == 4 && l.grid.width == 584 && l.panel_bottom == 15);
    screen.hinge = true;
    screen.smallest_dp = 599;
    assert(folder_layout(10, screen).grid.columns == 4);
    screen.smallest_dp = 600;
    assert(folder_layout(10, screen).grid.columns == 3);
    screen.hinge = false;
    screen.landscape = true;
    assert(folder_layout(10, screen).grid.columns == 3);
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

static void positioning(void) {
    struct folder_grid g = grid(9);
    assert(folder_icon_side(&g, 64, 4, 22) == 64);
    assert(folder_icon_side(&g, 96, 4, 22) == 78);
    g.width = 117;
    assert(folder_icon_side(&g, 96, 4, 22) == 29);
    g.width = 1;
    assert(folder_icon_side(&g, 96, 4, 22) == 1);

    struct folder_position p = folder_position(801, 30, 740, 50, 320, 36);
    assert(p.title == 90 && p.panel == 210 && p.exit == 530);
    p = folder_position(801, 30, 440, 50, 320, 36);
    assert(p.title == 27 && p.panel == 84 && p.exit == 404);
    p = folder_position(320, 18, 302, 50, 320, 36);
    assert(p.title == 0 && p.panel == 50 && p.exit == 370);
}

static void viewports(void) {
    struct folder_grid g = grid(90);
    for (int width = 1; width <= 320; ++width) {
        g.width = width;
        for (int x = 0; x <= 10 * width; ++x) {
            struct folder_view v = folder_view(&g, x);
            int page = (x + (width - 1) / 2) / width;
            int dot = x / width + (x % width > .9f * width);
            assert(v.page == (page < 10 ? page : 9));
            assert(v.selected == (dot < 10 ? dot : 9));
            assert(v.first == (v.page ? v.page - 1 : 0));
            assert(v.limit == (v.page < 9 ? v.page + 2 : 10));
        }
    }
    g.dots = 3;
    struct folder_view v = folder_view(&g, 5 * 320 + 288);
    assert(v.page == 6 && v.selected == 5 && v.first_dot == 5);
    assert(folder_view(&g, 5 * 320 + 289).selected == 6);
    assert(folder_view(&g, -1).page == 0);
    assert(folder_snap(&g, -1, 0, -1).pixel == 0);
    assert(folder_snap(&g, 12, 0, -1).pixel == 2880);
    assert(folder_snap(&g, 0, -1, -1).duration == 270);
    assert(folder_snap(&g, 9, 2880, -1).duration == 750);
    assert(folder_snap(&g, 9, 2881, -1).duration == 270);
    assert(folder_snap(&g, 3, 2881, 420).duration == 420);
    g = grid(0);
    v = folder_view(&g, 100);
    assert(!v.first && v.limit == 1 && !v.page && !v.selected);
}

static void animation(void) {
    struct folder_panel panel = {
        .width = 300, .height = 240, .grid_top = 16,
        .home_x = 10, .home_y = 30, .panel_x = 60, .panel_y = 70,
        .left = 4, .top = 12, .source_width = 60, .source_height = 60,
        .translation_x = 7.5f, .translation_y = -5, .unit = 1
    };
    struct folder_tile tiles[FOLDER_MINIS] = {
        [0] = {8, 0, 10, 4, 48, 48},
        [4] = {8, 60, 10, 4, 48, 48}, // Second row, first column on a wide page.
        [8] = {8, 120, 10, 4, 48, 48}
    };
    struct folder_animation a = folder_animation(panel, tiles);
    assert(a.panel.x == -38.5f && a.panel.y == -33);
    assert(a.panel.sx == .2f && a.panel.sy == .25f && a.radius == 75);
    assert(fabsf(a.tiles[0].x - 20.5f) < .0001f && fabsf(a.tiles[0].y - 6) < .0001f);
    assert(fabsf(a.tiles[4].x - 108) < .0001f && fabsf(a.tiles[4].y - 16) < .0001f);
    assert(fabsf(a.tiles[8].x - 195.5f) < .0001f && fabsf(a.tiles[8].y - 26) < .0001f);
    assert(fabsf(a.tiles[8].sx * a.panel.sx * 48 - 16) < .0001f);
    assert(fabsf(a.tiles[8].sy * a.panel.sy * 48 - 16) < .0001f);
    assert(a.tiles[3].sx == 0 && a.tiles[3].sy == 0);
    assert(folder_radius(75, 30, .5f, true, 0) == 52.5f);
    assert(folder_radius(75, 30, .5f, true, 1) == 30);
    assert(folder_radius(75, 30, .5f, false, .5f) == 63.75f);
    assert(folder_radius(75, 30, .5f, false, 1) == 75);
}

static void sampling(void) {
    struct folder_drag d = {.grid = grid(91)};
    d.grid.dots = 3;
    struct folder_bounds b = {
        .box_left = 10, .box_top = 20, .panel_left = 5, .panel_top = 80,
        .panel_height = 340, .title_top = 30, .grid_top = 16,
        .dots_top = 320, .dots_bottom = 332, .dot_left = 144, .pitch = 9, .first_dot = 4,
        .exit_left = 5, .exit_top = 420, .exit_right = 321, .exit_bottom = 456
    };
    folder_start(&d, 91, 5, 45);
    struct folder_hit h = folder_sample(&d, FOLDER_MOVE, 15, 50, &b);
    assert(h.inside && h.x == 0 && h.y == -66 && h.dot == -1);
    assert(!folder_sample(&d, FOLDER_MOVE, 15, 49, &b).inside);
    assert(!folder_sample(&d, FOLDER_MOVE, 331, 50, &b).inside);
    assert(folder_sample(&d, FOLDER_MOVE, 158.99f, 420, &b).dot == -1);
    assert(folder_sample(&d, FOLDER_MOVE, 159, 420, &b).dot == 4);
    assert(folder_sample(&d, FOLDER_MOVE, 167.99f, 420, &b).dot == 4);
    assert(folder_sample(&d, FOLDER_MOVE, 168, 420, &b).dot == 5);
    assert(folder_sample(&d, FOLDER_MOVE, 186, 420, &b).dot == -1);
    assert(folder_sample(&d, FOLDER_MOVE, 170, 432, &b).dot == -1);
    assert(folder_sample(&d, FOLDER_MOVE, 177, 420, &b).dot == 6);
    b.first_dot++;
    assert(folder_sample(&d, FOLDER_ALARM, 0, 0, &b).dot == 7);
    b.pitch = 0;
    assert(folder_sample(&d, FOLDER_ALARM, 0, 0, &b).dot == -1);
    assert(!folder_sample(&d, FOLDER_MOVE, 15, 440, &b).strip);
    assert(!folder_sample(&d, FOLDER_DROP, 15, 476, &b).strip);
    h = folder_sample(&d, FOLDER_DROP, 15, 440, &b);
    assert(!h.inside && h.strip);
    struct folder_effect r = folder_step(&d, FOLDER_DROP, h);
    assert((r.actions & FOLDER_COMMIT) && r.rank == -1);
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
    int32_t sizes[FOLDER_WORDS / 2] = {};
    sizes[18] = 99;
    sizes[19] = 101;
    sizes[20] = 100;
    folder_preview(&g, 1, 0, 0, 17, true, true, sizes, out);
    assert(out[2] == 0 && out[38] == 1);
    assert(out[36] == 2 * 99 - 316 && out[37] == 202 && out[39] == -1);
    assert(out[40] == -100);
    folder_preview(&g, 1, 0, 17, -1, false, false, sizes, out);
    assert(out[2] == 1 && out[36] == 0 && out[37] == 0);
    g = folder_grid(48, true, 500, 500, 100, 100, 8, 56, 64, 12, 9);
    assert(folder_moves(&g, 1, 47, 47, 0, true, false, out) == FOLDER_WORDS);
}

static void window_transitions(void) {
    struct folder_window w = {.current = true, .attached = true, .measured = true,
                              .source = true, .transparent = true};
    int opening = folder_window_step(0, FW_SHOW, w);
    assert(opening == (FW_OPEN | FW_ANIMATE | FW_RESET));
    w.editing = true;
    assert(folder_window_step(opening, FW_BACK, w) == FW_RENAME);
    w.editing = false;
    w.dragging = true;
    assert(!folder_window_step(opening, FW_BACK, w));
    w.transparent = false;
    w.settling = true;
    int leaving = folder_window_step(opening, FW_LEAVE, w);
    assert(leaving == (FW_COLLAPSED | FW_CLOSE | FW_ANIMATE | FW_SNAP));
    w.dragging = false;
    int restore = folder_window_step(leaving, FW_CANCEL, w);
    assert(restore == (FW_RESET_STRIP | FW_OPEN | FW_ANIMATE));
    assert(!folder_window_step(restore, FW_ANIMATION_END, w));
    int hidden = folder_window_step(leaving, FW_ANIMATION_END, w);
    assert(hidden == (FW_HIDE | FW_COLLAPSED));
    w.transparent = true;
    assert(folder_window_step(hidden, FW_CANCEL, w) == (restore | FW_RESET));
    assert(folder_window_step(hidden, FW_RELEASE, w) == FW_RESET_STRIP);
    w.finishing = true;
    assert(folder_window_step(hidden, FW_CANCEL, w) == FW_RESET_STRIP);
    w.finishing = false;
    int closing = folder_window_step(opening, FW_BACK, w);
    assert(closing == (FW_CLOSING | FW_CLOSE | FW_ANIMATE | FW_SNAP));
    assert(folder_window_step(closing, FW_SHOW, w) == FW_CLOSING);
    assert(folder_window_step(closing, FW_BACK, w) == FW_CLOSING);
    assert(folder_window_step(closing, FW_ANIMATION_END, w) == (FW_CLOSING | FW_DISMISS));
    w.current = false;
    assert(folder_window_step(closing, FW_ANIMATION_END, w) == FW_CLOSING);
    assert(!folder_window_step(0, FW_BACK, w));
    w.current = true;
    w.reduced = true;
    assert(folder_window_step(0, FW_BACK, w) == (FW_CLOSING | FW_CLOSE | FW_DISMISS));
    assert(folder_window_step(leaving, FW_CANCEL, w) == (FW_RESET_STRIP | FW_OPEN));
    w.reduced = false;
    w.measured = false;
    assert(folder_window_step(0, FW_SHOW, w) == FW_OPEN);
    w.attached = false;
    assert(!folder_window_step(0, FW_SHOW, w));
    assert(folder_window_step(leaving, FW_CANCEL, w) == FW_RESET_STRIP);
}

static void edits(void) {
    for (int slot = 0; slot < 8; ++slot)
        for (int pins = 0; pins <= 10; ++pins)
            for (int size = 1; size <= 5; ++size) {
                struct folder_edit e = folder_member_edit(slot, 8, pins, size, size - 1, -1, false, 0, 0);
                assert(e.kind == (size == 1 ? FE_REPLACE : size == 2 ? FE_SPLIT : FE_EXTRACT));
                int after = pins > 8 ? 8 : pins;
                assert(e.position == (size == 1 ? slot : after > slot ? after : slot + 1));
            }
    assert(folder_member_edit(-1, 3, 2, 2, -1, 1, true, 9, 320).kind == FE_DISMISS);
    assert(folder_member_edit(0, 3, 2, 2, 1, 0, true, 9, 320).kind == FE_DISMISS);
    assert(folder_member_edit(0, 3, 2, 2, 1, 2, false, 9, 320).kind == FE_IGNORE);
    assert(folder_member_edit(0, 3, 2, 2, -1, 1, false, 9, 320).kind == FE_IGNORE);
    for (int i = 0; i < 50; ++i) {
        struct folder_edit e = folder_member_edit(1, 3, 1, 50, 3, i, false, 9, 320);
        assert(e.kind == (i == 3 ? FE_MENU : FE_REORDER));
        assert(e.position == i / 9 * 320);
    }
    assert(folder_saved_pins(PIN, 4, 6, 7, 1) == 5);
    assert(folder_saved_pins(UNPIN, 4, 6, 2, -1) == 3);
    assert(folder_saved_pins(SWAP, 4, 6, 3, 6) == 6);
    assert(folder_saved_pins(SWAP, 4, 6, 3, 5) == 4);
    assert(folder_saved_pins(APPEND, 4, 6, 4, -1) == 4);
    assert(folder_saved_pins(APPEND, 4, 6, 6, -1) == 6);
}

int main(void) {
    window_transitions();
    edits();
    layout();
    positioning();
    viewports();
    animation();
    sampling();
    hover();
    paging();
    exit_drag();
    placements();
    puts("folder tests passed");
    return 0;
}
