// SPDX-License-Identifier: GPL-3.0-only
#include "folder.h"
#include "home.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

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

static void cell_sizes(void) {
    // Compare against LinearLayout's remaining weight after every child.
    for (int wide = 0; wide <= 1; ++wide)
        for (int w = 1; w < 850; ++w) {
            struct folder_screen screen = {
                .density = 1.5f, .width = w, .height = 1000 - w, .left = 7, .right = 13,
                .cell_w = 200, .cell_h = 199, .width_dp = wide ? 600 : 599
            };
            struct folder_layout l = folder_layout(99, screen);
            assert(l.label_inset == 2 && l.label_top == 8 && l.dot_side == 9 && l.panel_radius == 45);
            for (int axis = 0; axis < 2; ++axis) {
                int count = axis ? l.grid.rows : l.grid.columns;
                int pixels = axis ? l.grid.height : l.grid.width - 2 * l.grid.pad;
                int *sizes = axis ? l.heights : l.widths;
                float weight = count;
                for (int i = 0; i < count; ++i) {
                    int share = (int)(pixels / weight--);
                    assert(sizes[i] == (share < 0 ? 0 : share));
                    pixels -= share;
                }
                assert(!pixels);
                for (int i = count; i < 4; ++i) assert(!sizes[i]);
            }
        }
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

static void page_plans(void) {
    int32_t a[FP_WORDS];
    // Apply the actual strip edits to every previous window, including long
    // jumps, refresh from empty, and a partial last page.
    for (int wide = 0; wide <= 1; ++wide)
        for (int members = 0; members <= 143; members += 11) {
            struct folder_grid g = folder_grid(members, wide, 500, 420, 100, 100, 8, 56, 64, 12, 9);
            if (g.dots > 3) g.dots = 3;
            for (int old = -1; old < g.pages; ++old)
                for (int page = 0; page < g.pages; ++page) {
                    struct folder_view v = folder_view(&g, g.width * page);
                    int start = old < 0 || g.pages == 1 ? -1 : folder_first_dot(&g, old);
                    int n = folder_pages(&g, g.width * page, old, start, old, members, 96, 1.5f, a);
                    assert(a[FP_PAGE] == page && a[FP_FIRST] == v.first && a[FP_LIMIT] == v.limit);
                    assert(a[FP_REBUILD] == (g.pages > 1 && start != v.first_dot));
                    assert(a[FP_LIGHT] == (g.pages > 1 && old != page ? page - v.first_dot : -1));
                    assert(a[FP_CLEAR] == (old >= 0 && old != page && !a[FP_REBUILD] ? old - start : -1));
                    if (old == page) {
                        assert(n == FP_DOT_WORDS);
                        continue;
                    }
                    assert(n >= FP_INSERT && n <= FP_WORDS);
                    assert(a[FP_SIDE] == folder_icon_side(&g, 96, 6, 33));
                    int stacks[3], count = 0;
                    if (old >= 0) {
                        struct folder_view prior = folder_view(&g, old * g.width);
                        for (int i = prior.first + a[FP_FRONT]; i < prior.limit - a[FP_BACK]; ++i)
                            stacks[count++] = i;
                    }
                    for (int i = FP_INSERT; i < n; i += FP_STRIDE) {
                        int child = a[i], rank = a[i + 1], limit = a[i + 2];
                        assert(child >= 0 && child <= count && count < 3);
                        assert(rank == (child + v.first) * g.size);
                        assert(limit == (rank + g.size > members ? members : rank + g.size));
                        for (int j = count; j > child; --j) stacks[j] = stacks[j - 1];
                        stacks[child] = rank / g.size;
                        ++count;
                    }
                    assert(count == v.limit - v.first);
                    assert(a[FP_LEFT] + count * g.width + a[FP_RIGHT] == g.pages * g.width);
                    for (int i = 0; i < count; ++i)
                        assert(a[FP_LEFT] + i * g.width == stacks[i] * g.width);
                }
        }
    struct folder_grid g = grid(90);
    g.dots = 1;
    for (int w = 1; w <= 320; ++w) {
        g.width = w;
        for (int x = 0; x < 3 * w; ++x) {
            folder_pages(&g, x, -1, -1, -1, 90, 48, 1, a);
            assert(a[FP_LOW] <= x && x <= a[FP_HIGH]);
            struct folder_view lo = folder_view(&g, a[FP_LOW]), hi = folder_view(&g, a[FP_HIGH]);
            assert(lo.page == hi.page && lo.selected == hi.selected);
            assert(a[FP_LIGHT] == (lo.page == lo.selected ? 0 : -1));
        }
    }
}

static void frame_samples(void) {
    for (int open = 0; open <= 1; ++open)
        for (int i = 0; i <= 255; i += 5)
            for (int j = 0; j <= 350; ++j) {
                float initial = i / 255.f, fraction = j / 350.f;
                float t = initial + (open - initial) * fraction;
                struct folder_frame f = folder_frame(83.75f, 51, initial, open, fraction);
                assert(f.radius == 83.75f + (51 - 83.75f) * t);
                assert(f.alpha == (int)floor((double)(255 * t) + .5));
                float x = 2027 + (-89 - 2027) * fraction;
                assert(folder_scroll(2027, -89, fraction) == (int)floor((double)x + .5));
            }
    assert(folder_scroll(-1, 0, .5f) == 0);
    assert(folder_scroll(-1, 0, nextafterf(.5f, 0)) == 0); // float subtraction rounds to -.5
    struct folder_rect title = {5, 10, 105, 40}, panel = {5, 50, 105, 250};
    assert(!folder_close_tap(5, 10, true, title, panel));
    assert(folder_close_tap(105, 10, false, title, panel));
    assert(folder_close_tap(5, 40, false, title, panel));
    assert(!folder_close_tap(5, 50, false, title, panel));
    assert(folder_close_tap(5, 50, true, title, panel));
    assert(folder_close_tap(5, 250, false, title, panel));
    assert(folder_badge_y(10, 100) == 23 && folder_badge_y(25.5f, 100) == 25.5f);
    assert(folder_badge(33.5f, 23, 10, 4, 100));
    assert(!folder_badge(nextafterf(33.5f, INFINITY), 23, 10, 4, 100));
    assert(folder_badge(10, 50, 10, 26.5f, 100));
    assert(!folder_badge(10, 50.01f, 10, 26.5f, 100));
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
    static_assert(FA_PANEL == 0 && FA_RADIUS == 4 && FA_TILE == 5 && FA_TRANSFORMS == 41);
    float motion[FA_WORDS];
    for (int open = 0; open <= 1; ++open) {
        folder_motion(&a, open, motion);
        assert(motion[FA_RADIUS] == 75 && motion[FA_ALPHA] == open);
        assert(motion[FA_DELAY] == 30 && motion[FA_DURATION] == 350);
        assert(motion[FA_POP_START] == 680 && motion[FA_POP_STEP] == 150 && motion[FA_POP_DURATION] == 400);
        assert(motion[FA_EXPANDED] == 0 && motion[FA_EXPANDED + 1] == 0);
        assert(motion[FA_EXPANDED + 2] == 1 && motion[FA_EXPANDED + 3] == 1);
        assert(motion[FA_PANEL] == a.panel.x && motion[FA_PANEL + 1] == a.panel.y);
        assert(motion[FA_PANEL + 2] == a.panel.sx && motion[FA_PANEL + 3] == a.panel.sy);
        for (int i = 0; i < FOLDER_MINIS; ++i) {
            const float *t = motion + FA_TILE + i * 4;
            assert(t[0] == a.tiles[i].x && t[1] == a.tiles[i].y);
            assert(t[2] == a.tiles[i].sx && t[3] == a.tiles[i].sy);
        }
    }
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

static void fixed_pages(void) {
    // Reference the measured-cell APIs for odd shares, partial pages,
    // edge windows and pages inserted before their first layout pass.
    int32_t sizes[FOLDER_WORDS / 2], full[FOLDER_WORDS], plan[FG_WORDS], edit[16 * 3];
    float old[16 * FB_STRIDE], fixed[16 * FB_STRIDE];
    for (int wide = 0; wide <= 1; ++wide)
        for (int height = 160; height <= 400; height += 53) {
            struct folder_layout l = folder_layout(53, (struct folder_screen){
                .density = 1, .width = 309, .height = height, .cell_w = 100, .cell_h = 100,
                .width_dp = wide ? 600 : 400});
            struct folder_grid g = l.grid;
            for (int i = 0; i < g.size; ++i) {
                edit[3*i] = l.widths[i % g.columns];
                edit[3*i+1] = l.heights[i / g.columns];
                edit[3*i+2] = 43;
                folder_edit_layout(i + 1, edit, old);
                folder_edit_grid(&g, i + 1, 43, fixed);
                assert(!memcmp(old, fixed, (i + 1) * FB_STRIDE * sizeof(float)));
            }
            for (int page = 0; page < g.pages; ++page)
                for (int flags = 0; flags < 32; ++flags) {
                    int origin = 22, gap = 25, laid = flags >> 2;
                    for (int i = 0; i < 3 * g.size; ++i) {
                        bool ready = laid & (1 << (i / g.size));
                        sizes[2*i] = ready ? l.widths[i % g.columns] : 0;
                        sizes[2*i+1] = ready ? l.heights[i % g.size / g.columns] : 0;
                    }
                    for (int target = -1; target < 53; target += 3) {
                        int n = folder_preview(&g, page, origin, gap, target, flags & 1, flags & 2,
                                               sizes, full);
                        int words = folder_gap(&g, page, origin, gap, target, flags & 1, flags & 2,
                                               laid, plan);
                        int next = 0;
                        for (int i = 0; i < n / FOLDER_STRIDE; ++i) {
                            int rank = (page ? page - 1 : 0) * g.size + i;
                            if (full[i*4 + 3] == -2 && rank != origin) continue;
                            assert(next < words && plan[next] == i);
                            assert(!memcmp(plan + next + 1, full + i*4, 4 * sizeof(int32_t)));
                            next += FG_STRIDE;
                        }
                        assert(next == words);
                    }
                }
        }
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

static void cell_input(void) {
    struct folder_cell c = {.width = 90, .height = 100, .slop = 8,
        .left = 15, .top = 3, .icon = 60};
    assert(folder_touch(c, FC_DOWN, 15, 14) == FC_ARM);
    assert(!folder_touch(c, FC_MOVE, -8, -8));
    assert(!folder_touch(c, FC_MOVE, 97.999f, 107.999f));
    assert(folder_touch(c, FC_MOVE, -8.001f, 0) == FC_STOP);
    assert(folder_touch(c, FC_MOVE, 98, 0) == FC_STOP);
    assert(folder_touch(c, FC_MOVE, 0, 108) == FC_STOP);
    assert(folder_touch(c, FC_UP, 0, 0) == FC_STOP);
    assert(folder_touch(c, FC_CANCEL, 0, 0) == FC_STOP);
    assert(folder_touch(c, 5, 0, 0) == FC_STOP); // Another pointer.
    c.editing = true;
    assert(folder_touch(c, FC_DOWN, 15, 14) == (FC_CAPTURE | FC_CONSUME));
    c.captured = true;
    assert(folder_touch(c, FC_MOVE, 500, 500) == (FC_CAPTURE | FC_CONSUME));
    assert(folder_touch(c, FC_UP, 500, 500) == FC_CONSUME);
    assert(folder_touch(c, FC_CANCEL, 15, 14) == FC_CONSUME);
    assert(folder_touch(c, FC_UP, 15, 14) == (FC_CONSUME | FC_REMOVE));
    c.top = 80; // Opening tile translated between DOWN and UP.
    assert(folder_touch(c, FC_UP, 15, 14) == FC_CONSUME);
    for (int state = 0; state < 16; ++state) {
        c.editing = state & 1;
        c.renaming = state & 2;
        c.dragging = state & 4;
        c.closing = state & 8;
        assert(folder_touch(c, FC_UP, 15, 80) == (FC_CONSUME | (state == 1 ? FC_REMOVE : 0)));
        assert(folder_touch(c, FC_DOWN, 15, 80) == (state == 1 ? FC_CAPTURE | FC_CONSUME : FC_ARM));
    }
    for (int state = 0; state < 512; ++state) {
        struct folder_input in = {state & 1, state & 2, state & 4, state & 8, state & 16,
                                  state & 32, state & 64, state & 128, state & 256};
        bool blocked = in.dragging || in.closing || in.renaming || !in.current;
        assert(folder_input(FC_LAUNCH, in) ==
               (blocked || (in.editable && in.editing) ? FC_IGNORE : FC_OPEN));
        assert(folder_input(FC_HOLD, in) ==
               (blocked || !in.attached ? FC_IGNORE : in.editable ? FC_DRAG : FC_MENU));
        assert(folder_input(FC_TIMEOUT, in) ==
               (!in.attached || !in.focused || in.paging || in.dragging || in.closing
                ? FC_IGNORE : FC_LONG_CLICK));
    }
}

static void edit_badges(void) {
    int32_t sizes[16 * 3] = {};
    float poses[16 * FB_STRIDE] = {};
    for (int i = 0; i < 16; ++i) {
        sizes[i * 3 + 2] = i * 11;
        sizes[i * 3] = 100 + i;
        sizes[i * 3 + 1] = 2 * i + 1;
    }
    folder_edit_layout(16, sizes, poses);
    for (int ms = -1; ms < 300; ++ms) {
        float alpha = ms < 0 ? 1 : fmaxf(0, fminf(1, (ms - 50) / 150.f));
        int packed = folder_badge_alpha(ms);
        assert((packed >> 8) == (int)(alpha * 243));
        assert((packed & 255) == (int)(alpha * 255));
        for (int i = 0; i < 16; ++i) {
            float *p = poses + i * FB_STRIDE;
            float w = i * 11;
            assert(p[FB_PIVOT_X] == 50 + i * .5f);
            assert(p[FB_PIVOT_Y] == i + .5f && p[FB_MIN_Y] == .23f * w);
            assert(p[FB_RADIUS] == w * .2f && p[FB_HALF] == w * .2f * .45f);
            assert(p[FB_STROKE] == w * .03f);
        }
    }
}

static void controls(void) {
    int32_t bar[EB_WORDS];
    for (int flags = 0; flags < 32; ++flags) {
        bool dark = flags & 1, launcher = flags & 2;
        struct folder_screen s = {
            .density = 1.25f, .left = 5, .right = 7, .height = 720, .width = 1111,
            .landscape = flags & 4, .hinge = flags & 8, .smallest_dp = flags & 16 ? 600 : 499
        };
        edit_bar_plan(s, 1080, 2240, dark, launcher, bar);
        bool tablet = s.smallest_dp >= 500;
        bool compact = tablet || s.landscape;
        int base = (int)(720 * (compact ? .10f : .153f));
        assert(bar[EB_WIDTH] == (int)(base * (tablet ? 1.1f : 1.2f)));
        assert(bar[EB_HEIGHT] == (int)(base * (tablet ? .4f : .5f)));
        assert(bar[EB_LEFT] == 5 + (compact ? 25 : 35));
        assert(bar[EB_RIGHT] == 7 + (compact ? 25 : 35));
        assert(bar[EB_PAD_X] == 13 && bar[EB_PAD_Y] == 4 && bar[EB_STROKE] == 1);
        assert((uint32_t)bar[EB_FILL] == (dark ? launcher ? 0xbf27272c : 0xbf535356 : 0xb8ffffff));
        assert(bar[EB_MENU_WIDTH] == 268 && bar[EB_GAP] == 10 && bar[EB_MARGIN] == 3);
        s.width = 0;
        s.width_dp = 600;
        edit_bar_plan(s, 1080, 2240, dark, launcher, bar);
        assert(bar[EB_WIDTH] == 118 && bar[EB_HEIGHT] == 43);
    }
}

static void shortcut_menus(void) {
    struct folder_screen s = {.width = 861, .height = 1200, .left = 11, .top = 23,
                              .right = 30, .bottom = 40, .density = 1.5f};
    for (int flags = 0; flags < 8; ++flags) {
        bool folder = flags & 1, modern = flags & 2, dark = flags & 4;
        int32_t a[SM_WORDS] = {1, 2, 3, 4};
        shortcut_menu_plan(s, dark, modern, folder, a);
        assert(a[0] == 1 && a[1] == 2 && a[2] == 3 && a[3] == 4);
        assert(a[SM_LEFT] == 11 && a[SM_RIGHT] == 831 && a[SM_LIMIT] == 1137);
        assert(a[SM_TOP] == 23 && a[SM_BOTTOM] == 1160);
        assert(a[SM_COUNT] == (folder ? 4 : 5));
        const int app[] = {SM_APP_INFO, SM_RENAME_APP, SM_EDIT_HOME, SM_MORE, SM_REMOVE_APP};
        const int group[] = {SM_RENAME_FOLDER, SM_EDIT_HOME, SM_MORE, SM_REMOVE_FOLDER};
        for (int i = 0; i < a[SM_COUNT]; ++i) {
            const int32_t *row = a + SM_ROWS + i * SM_ROW_WORDS;
            const int glyphs[] = {MG_INFO, MG_RENAME, MG_EDIT, MG_MORE, MG_REMOVE};
            assert(row[0] == glyphs[i + folder] && row[1] == (folder ? group[i] : app[i]));
            uint32_t ink = row[0] == MG_REMOVE ? (dark ? 0xffff6961 : 0xffc62521)
                                                : (dark ? 0xffffffff : 0xff161618);
            assert((uint32_t)row[2] == ink);
        }
        assert(a[SM_LTR_LEFT] == modern && a[SM_ICON_INSET] == 27);
        assert(a[SM_WIDTH] == (modern ? 321 : 309) && a[SM_ROW] == 66);
        assert(a[SM_START] == (modern ? 54 : 18) && a[SM_END] == (modern ? 12 : 54));
        assert(a[SM_MARGIN_X] == (modern ? 12 : 0) && a[SM_MARGIN_Y] == 0);
        assert(a[SM_ELEVATION] == (modern ? 0 : 14));
    }
    s.width = s.height = 0;
    int32_t a[SM_WORDS];
    shortcut_menu_plan(s, false, false, false, a);
    assert(a[SM_WIDTH] == 1 && a[SM_LIMIT] == 1);
    assert(shortcut_transition(.2f, true, false) == 280);
    assert(shortcut_transition(.2f, false, false) == 280);
    assert(shortcut_transition(.2f, true, true) == SM_SHOW);
    assert(shortcut_transition(.2f, false, true) == SM_DETACH);
    assert(shortcut_transition(0, false, false) == SM_DETACH);
    assert(shortcut_transition(1, true, false) == SM_SHOW);
    for (int i = 0; i <= 280; ++i)
        for (int j = 0; j <= 280; j += 7)
            for (int target = 0; target <= 1; ++target) {
                float start = j / 280.f, f = i / 280.f;
                float p = f * (target - start) + start;
                int x = i % 2 ? 57 : 353, y = i % 3 ? 293 : 0;
                struct shortcut_frame frame = shortcut_frame(401, 293, x, y, start, target, f);
                assert(frame.alpha == p && frame.clip.left == (int)(x * (1 - p)));
                assert(frame.clip.top == (int)(y * (1 - p)));
                assert(frame.clip.right == (int)(x + (401 - x) * p));
                assert(frame.clip.bottom == (int)(y + (293 - y) * p));
            }
}

static void glyphs(void) {
    float data[MG_WORDS];
    menu_glyphs(data);
    int counts[] = {3, 4, 4, 2, 3, 3, 4, 4};
    for (int icon = 0; icon < MG_COUNT; ++icon) {
        float *g = data + icon * MG_STRIDE;
        assert(g[MG_COUNT_OPS] == counts[icon]);
        assert(g[MG_ROTATION] == (icon == MG_RENAME ? 45 : 0));
        assert(g[MG_STROKE] == (icon == MG_MORE ? 0 : icon < MG_WIDGET ? 1.45f : 1.5f));
        for (int i = 0; i < counts[icon]; ++i) {
            float *op = g + MG_FIRST + i * MG_STEP;
            assert(op[0] >= MG_RECT && op[0] <= MG_POINT);
            if (icon == MG_EDIT || icon == MG_GRID) {
                bool edit = icon == MG_EDIT;
                assert(op[0] == MG_RECT && op[5] == (edit ? 1.5f : 2));
                assert(op[1] == (edit ? -8 + i / 2 * 10 : 2 + i % 2 * 9));
                assert(op[2] == (edit ? -8 + i % 2 * 10 : 2 + i / 2 * 9));
                assert(op[3] - op[1] == (edit ? 6 : 7) && op[4] - op[2] == (edit ? 6 : 7));
            }
            if (icon == MG_MORE)
                assert(op[0] == MG_CIRCLE && op[1] == (i - 1) * 6 && op[3] == 1.5f);
        }
    }
}

int main(void) {
    glyphs();
    shortcut_menus();
    controls();
    cell_input();
    edit_badges();
    cell_sizes();
    window_transitions();
    edits();
    layout();
    positioning();
    viewports();
    page_plans();
    frame_samples();
    animation();
    sampling();
    hover();
    paging();
    exit_drag();
    placements();
    fixed_pages();
    puts("folder tests passed");
    return 0;
}
