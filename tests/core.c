// SPDX-License-Identifier: GPL-3.0-only
#include "home.h"
#include "glass/software_glass.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int64_t ns(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}
static void icon_bounds(void) {
    enum { side = 128, stride = 4 * side + 16 };
    uint8_t src[side][stride] = {};
    assert(!icon_fit(nullptr, 0, side).fill);
    struct icon_fit b = icon_fit(&src[0][0], stride, side);
    assert(!b.fill && b.right == 0);
    // No secondary matte on full-bleed, padded, or pre-rounded artwork.
    for (int pad = 0; pad <= 16; pad += 8) {
        memset(src, 0, sizeof src);
        for (int y = pad; y < side - pad; y++)
            for (int x = pad; x < side - pad; x++)
                src[y][x * 4 + 3] = 255;
        b = icon_fit(&src[0][0], stride, side);
        assert(b.fill && b.left == pad && b.right == side - pad && b.top == pad && b.bottom == side - pad);
    }
    for (int r = 21; r <= 48; r += 27) {
        for (int y = 0; y < side; y++)
            for (int x = 0; x < side; x++) {
                float dx = fmaxf(0, fabsf(x - 63.5f) - 48 + r);
                float dy = fmaxf(0, fabsf(y - 63.5f) - 48 + r);
                src[y][x * 4 + 3] = dx * dx + dy * dy <= r * r ? 255 : 0;
            }
        b = icon_fit(&src[0][0], stride, side);
        assert(b.fill == (r == 21));
    }
    // Narrow and disconnected marks must keep all their visible content.
    memset(src, 0, sizeof src);
    for (int y = 10; y < 100; y++)
        for (int x = 50; x < 74; x++)
            src[y][4 * x + 3] = 255;
    src[2][3] = 255;
    b = icon_fit(&src[0][0], stride, side);
    assert(!b.fill && !b.left && b.top == 2 && b.bottom == 100 && b.right == 74);
    // Probe real-world odd widths and arbitrarily sparse alpha.
    uint32_t seed = 3;
    for (int n = 1; n <= side; n++) {
        for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++) {
                seed = seed * 1664525u + 1013904223u;
                src[y][4 * x + 3] = seed >> 24;
            }
        b = icon_fit(&src[0][0], stride, n);
        assert(b.left >= 0 && b.top >= 0 && b.right <= n && b.bottom <= n);
        if (b.fill)
            assert(b.right - b.left == b.bottom - b.top && b.right > b.left);
    }
}
static void layouts(void) {
    struct grid g = grid_make(1080, 2340, 450 / 160.f, 111, 42, 4, true, 100);
    struct library_grid lib = library_grid(1080, g.icon, g.scale);
    assert(lib.cols == 2 && lib.side == 432 && lib.gap == 54 && lib.span == 918);
    assert(lib.mini == 66 && lib.icon == 165);
    for (int cols = 1; cols <= 4; ++cols) for (int pct = 70; pct <= 120; pct += 5) {
        struct library_grid custom = library_custom(1080, g.icon, g.scale, cols, pct);
        assert(custom.cols == cols && custom.span <= 1080);
        assert(custom.icon > 0 && custom.icon <= custom.side / 2 - 17);
        assert(custom.mini > 0 && custom.mini < custom.icon);
    }
    assert(library_return(0) == 1.f && library_return(-1) == 1.f);
    assert(fabsf(library_return(1.f / sqrtf(200.f)) - 2.f / expf(1.f)) < 1e-6f);
    assert(library_return(.5f) < .01f && library_return(.1f) > library_return(.2f));
    assert(library_pull(.495f) == 0 && fabsf(library_pull(.75f) - .51f) < .00001f && library_pull(1) == 1);
    assert(g.icon == 165 && g.label == 30 && g.cell_w == 251 && g.cell_h == 251);
    assert(g.clock.x == 81 && g.clock.y == 210 && g.clock.w == 416 && g.clock.h == 416);
    assert(g.month.x == 583 && g.month.w == 416 && g.month.y == 210);
    assert(g.dock.x == 38 && g.dock.y == 2009 && g.dock.h == 251 && g.dock.w == 1004);
    assert(g.search.y == 1895 && g.search.h == 68 && g.search.w == 173);
    assert(g.first == 16 && g.dock_count == 4);
    struct home reference = {};
    struct command cmds[MAX_COMMANDS];
    home_resize(&reference, g, 140, false);
    int count = render(&reference, cmds, 1000);
    int matched = 0;
    for (int i = 0; i < count; i++)
        if (cmds[i].kind == ICON) {
            int slot = cmds[i].slot;
            assert(cmds[i].x == 81 + 251 * (slot % 4));
            assert(cmds[i].y == (slot < 4 ? 2052 : 712 + ((slot - 4) / 4) * 251));
            assert(cmds[i].w == 165 && cmds[i].h == 165);
            matched++;
        }
    assert(matched == 20);
    // A removed widget returns exactly four cells to page zero. Both
    // command positions and hit tests must still agree across wider grids.
    for (int cols = 4; cols <= 6; ++cols)
        for (unsigned mask = 0; mask <= BOTH_WIDGETS; ++mask) {
            struct grid one = grid_make(1080, 2340, 450 / 160.f, 111, 42, cols, true, 100);
            grid_widgets(&one, mask);
            struct home h = {};
            home_resize(&h, one, one.dock_count + one.first + 1, false);
            assert(h.pages == 2);
            int n = render(&h, cmds, 1000), apps = 0;
            unsigned visible = 0;
            for (int i = 0; i < n; ++i) {
                struct command q = cmds[i];
                if (q.kind == CLOCK)
                    visible |= LEFT_WIDGET;
                else if (q.kind == MONTH)
                    visible |= RIGHT_WIDGET;
                else if (q.kind == ICON)
                    apps++;
                else
                    continue;
                assert(hit(&h, q.x + q.w * .5f, q.y + q.h * .5f) == q.slot);
            }
            assert(visible == mask && apps == one.first + one.dock_count);
            int occupied = mask == BOTH_WIDGETS ? 8 : mask ? 4 : 0;
            assert(one.first == one.capacity - occupied);
        }
    // The supplied later page has no widgets and six complete rows.
    home_resize(&reference, g, 140, true);
    input(&reference, LOCATE, 44, 0, 4000);
    assert(reference.page == 2);
    count = render(&reference, cmds, 5000);
    int grid_count = 0, dock_count = 0;
    for (int i = 0; i < count; i++) {
        assert(cmds[i].kind != MONTH && cmds[i].kind != CLOCK);
        if (cmds[i].kind != ICON)
            continue;
        int slot = cmds[i].slot;
        assert(cmds[i].x == 81 + 251 * (slot % 4));
        assert(cmds[i].w == 165 && cmds[i].h == 165);
        if (slot < 4) {
            dock_count++;
            assert(cmds[i].y == 2052);
        } else {
            assert(slot == 44 + grid_count++);
            assert(cmds[i].y == 210 + ((slot - 44) / 4) * 251);
        }
    }
    assert(grid_count == 24 && dock_count == 4);
    input(&reference, LOCATE, 2, 0, 6000);
    assert(reference.page == 2);
    input(&reference, LOCATE, 140, 0, 7000);
    assert(reference.page == 2);
    input(&reference, LOCATE, 19, 0, 8000);
    assert(reference.page == 0);
    input(&reference, LOCATE, 20, 0, 9000);
    assert(reference.page == 1);
    struct grid aosp = grid_make(1080, 2340, 450 / 160.f, 68, 68, 0, true, 100);
    assert(aosp.clock.y == 167 && aosp.dock.y == 1983 && aosp.search.y == 1869);
    struct grid tablet = grid_make(1600, 2560, 450 / 160.f, 68, 68, 0, true, 100);
    assert(tablet.cols == 5 && tablet.dock_count == 5 && tablet.icon == 160);
    assert(tablet.cell_w == 314 && tablet.first == tablet.capacity - 8);
    struct grid dense = grid_make(1080, 2340, 450 / 160.f, 68, 68, 6, true, 100);
    assert(dense.label >= 24 && dense.icon + 1.8f * dense.label <= dense.cell_h);
    struct grid bare = grid_profile(
        1080, 2340, 450 / 160.f,
        (struct display){.top = 68, .bottom = 68, .columns = 6, .hide_labels = true}, true, 100);
    assert(bare.label == 0 && bare.icon == 163);
    struct grid wide = grid_make(1800, 935, 450 / 160.f, 68, 68, 0, true, 100);
    assert(wide.cols > 6 && wide.dock_count == 6);
    struct grid fold = grid_profile(
        1768, 2208, 2.5f,
        (struct display){
            .tablet = true, .folded_out = true, .top = 70, .bottom = 45, .left = 10, .right = 15},
        true, 100);
    assert(fold.rows == 6 && fold.duo && fold.vertical && fold.side >= 1768/2 && fold.dock.x + fold.dock.w <= 1768 - 15);
    static const int sizes[][3] = {{320, 540, 160},   {720, 1600, 320},  {1080, 2340, 450},
                                   {1440, 3200, 540}, {2560, 1440, 320}, {800, 480, 240},
                                   {1800, 1920, 480}, {2048, 2732, 320}, {1125, 2436, 480}};
    for (unsigned j = 0; j < sizeof sizes / sizeof *sizes; j++)
        for (int columns = 0; columns <= 6; columns = columns ? columns + 1 : 4)
            for (int w = 0; w <= 1; w++)
                for (int pct = 80; pct <= 120; pct += 10) {
                    float d = sizes[j][2] / 160.f;
                    struct grid grid =
                        grid_make(sizes[j][0], sizes[j][1], d, 36 * d, 24 * d, columns, w, pct);
                    assert(grid.label >= 1 && grid.icon + grid.label * 1.4f < grid.cell_h);
                    struct home s = {};
                    home_resize(&s, grid, 1200, false);
                    struct command c[MAX_COMMANDS];
                    assert(grid.dock.y + grid.dock.h <= grid.height - 24 * d &&
                           (grid.vertical || grid.search.y + grid.search.h <= grid.dock.y));
                    for (int p = 0; p < s.pages; p += 1 + s.pages / 4) {
                        s.page = s.goal = p;
                        int n = render(&s, c, 1000000);
                        assert(n < MAX_COMMANDS - 1);
                        for (int a = 0; a < n; a++) {
                            struct command q = c[a];
                            assert(q.x >= 0 && q.w >= 1 && q.x + q.w <= grid.width + 1);
                            assert(q.y >= 0 && q.y + q.h <= grid.height);
                            if (q.kind == ICON && q.slot >= grid.dock_count)
                                assert(q.y + q.h + 1.4 * grid.label < grid.search.y);
                            if ((q.kind == ICON && q.slot >= grid.dock_count) || q.kind == MONTH ||
                                q.kind == CLOCK) {
                                assert(hit(&s, q.x + q.w / 2, q.y + q.h + grid.label * 1.32f) == q.slot);
                                assert(hit(&s, q.x + q.w / 2, q.y + 1) == q.slot);
                            }
                            if (q.kind == ICON || q.kind == MONTH || q.kind == CLOCK || q.kind == SEARCH)
                                assert(hit(&s, q.x + q.w / 2, q.y + q.h / 2) == q.slot);
                        }
                    }
                }
}
static void check_widget_grid(struct grid g) {
    assert(g.first >= 1 && g.first <= g.capacity);
    int pad = ((int)g.cell_w - (int)g.icon) / 2;
    int top = grid_origin_y(&g);
    assert(top + pad == g.top);
    int expected[GRID_MAX_COLS * GRID_MAX_ROWS] = {};
    for (int i = 0; i < 2; ++i) {
        struct widget_cells r = g.slots[i];
        if (!(g.widgets & (1u << i))) {
            assert(!r.w && !r.h);
            continue;
        }
        assert(r.w > 0 && r.col >= 0 && r.col + r.w <= g.cols);
        assert(r.h > 0 && r.row >= 0 && r.row + r.h <= g.rows);
        struct rect box = i ? g.month : g.clock;
        assert(box.x == g.side + r.col * g.cell_w + pad && box.y == g.top + r.row * g.cell_h);
        assert(box.w == r.w * g.cell_w - 2 * pad && box.h == r.h * g.cell_h - 2 * pad);
        assert(box.y + box.h + ceilf(1.45f * g.label) <= g.search.y);
        for (int y = r.row; y < r.row + r.h; ++y)
            for (int x = r.col; x < r.col + r.w; ++x) {
                int k = y * g.cols + x;
                assert(!expected[k]);
                expected[k] = i ? OPEN_MONTH : OPEN_CLOCK;
            }
    }
    struct home s = {};
    int next = g.dock_count + g.first;
    home_resize(&s, g, next + g.capacity, true);
    assert(s.pages == 2);
    struct command scene[MAX_COMMANDS];
    for (int page = 0; page < 2; ++page) {
        int slot = page ? next : g.dock_count;
        input(&s, LOCATE, slot, 0, 1);
        assert(s.page == page);
        for (int k = 0; k < g.capacity; ++k) {
            float x = g.side + (k % g.cols + .5f) * g.cell_w;
            float y = top + (k / g.cols + .5f) * g.cell_h;
            int id = !page && expected[k] ? expected[k] : slot++;
            assert(hit(&s, x, y) == id);
        }
        assert(slot == (page ? s.count : next));
        int n = render(&s, scene, 2), apps = 0;
        unsigned widgets = 0;
        for (int i = 0; i < n; ++i) {
            struct command c = scene[i];
            if (c.kind == ICON) ++apps;
            else if (c.kind == CLOCK) widgets |= LEFT_WIDGET;
            else if (c.kind == MONTH) widgets |= RIGHT_WIDGET;
            else continue;
            float x = c.x + c.w * .5f;
            assert(hit(&s, x, c.y + c.h * .5f) == c.slot);
            if (c.slot < 0 || c.slot >= g.dock_count)
                assert(hit(&s, x, c.y + c.h - 1 + 1.4f * g.label) == c.slot);
        }
        assert(apps == g.dock_count + (page ? g.capacity : g.first));
        assert(widgets == (page ? 0 : g.widgets));
    }
}

// The hole shown during a drag must agree with the committed destination.
// Exercise both orientations, including centered rows with odd cell widths.
static void dock_moves(struct grid g) {
    for (int count = 2; count <= g.dock_count; ++count) {
        struct home base = {.dock_limit = count + 1};
        home_resize(&base, g, 20, true);
        struct command items[MAX_COMMANDS];
        int n = render(&base, items, 1);
        float x[GRID_MAX_ROWS], y[GRID_MAX_ROWS];
        int pins = 0;
        for (int k = 0; k < n; ++k) {
            struct command q = items[k];
            if (q.kind != ICON || q.slot >= count) continue;
            assert(q.slot == pins && pins < GRID_MAX_ROWS);
            x[pins] = q.x + q.w * .5f;
            y[pins] = q.y + q.h * .5f;
            assert(hit(&base, x[pins], y[pins]) == pins);
            ++pins;
        }
        assert(pins == count);
        for (int a = 0; a < count; ++a) for (int b = 0; b < count; ++b) {
            if (a == b) continue;
            struct home h = base;
            input(&h, START_EDIT, 0, 0, 2);
            input(&h, DOWN, x[a], y[a], 3);
            assert(input(&h, MOVE, x[b], y[b], 30000003) == PICKUP);
            n = render(&h, items, 40000003);
            int seen = 0;
            for (int k = 0; k < n; ++k) {
                struct command q = items[k];
                if (q.kind != DROP && (q.kind != ICON || q.flags || q.slot >= count)) continue;
                int pos = hit(&base, q.x + q.w * .5f, q.y + q.h * .5f);
                int expected = seen;
                if (a < b && seen >= a && seen < b) ++expected;
                if (a > b && seen > b && seen <= a) --expected;
                assert(pos == seen && q.kind == (seen == b ? DROP : ICON) && q.slot == expected);
                ++seen;
            }
            assert(seen == count);
            assert(input(&h, UP, x[b], y[b], 50000003) == REORDER && h.src == a && h.dst == b);
        }
    }
}

static void widget_layouts(void) {
    struct grid g = grid_make(1080, 2340, 2.8125f, 111, 42, 4, true, 100);
    assert(grid_origin_y(&g) == 167 && g.side == 38);
    g.requested[0] = (struct widget_cells){1, 1, 1, 3};
    g.requested[1] = (struct widget_cells){2, 2, 2, 1};
    grid_rows(&g, 4, 100);
    for (unsigned mask = 0; mask <= BOTH_WIDGETS; ++mask) {
        grid_widgets(&g, mask);
        assert(g.first == 16 - (mask & LEFT_WIDGET ? 3 : 0) - (mask & RIGHT_WIDGET ? 2 : 0));
        check_widget_grid(g);
    }
    assert(g.clock.x == 332 && g.clock.y == g.top + 251 && g.clock.w == 165 && g.clock.h == 667);
    assert(g.month.x == 583 && g.month.y == g.top + 502 && g.month.w == 416 && g.month.h == 165);

    // Drag across the tall gap to an app, the dock, a widget and a vacancy.
    struct home s = {};
    float x = g.side + .5f * g.cell_w, y = grid_origin_y(&g) + 1.5f * g.cell_h;
    float dest_x = x + 2 * g.cell_w;
    const struct { float x, y; int action, slot; } drops[] = {
        {dest_x, y, MERGE, 9},
        {x, g.dock.y + g.dock.h / 2, SWAP, 0},
        {dest_x, y + g.cell_h, NONE, OPEN_MONTH},
        {dest_x, y + 2 * g.cell_h, APPEND, NONE},
    };
    for (int i = 0; i < 4; ++i) {
        home_resize(&s, g, 10, true);
        input(&s, DOWN, x, y, 1);
        assert(input(&s, LONG_PRESS, x, y, 400000001) == EDIT && s.src == 8);
        assert(input(&s, MOVE, drops[i].x, drops[i].y, 500000001) == PICKUP);
        assert(input(&s, UP, drops[i].x, drops[i].y, 600000001) == drops[i].action);
        assert(s.dst == drops[i].slot);
    }
    input(&s, DOWN, g.month.x, g.month.y, 700000001);
    assert(input(&s, LONG_PRESS, g.month.x, g.month.y, 1200000001) == WIDGET_MENU && s.src == 1);

    // A full first page and a populated second page. Grab above or below
    // the icon center: only the finger crossing the dock can swap a pin.
    for (int enter = 0; enter <= 1; ++enter) {
        home_resize(&s, g, g.dock_count + g.first + g.capacity, true);
        assert(s.pages == 2);
        float grab = y + (enter ? 60 : -60), drop = g.dock.y + (enter ? 10 : -10);
        input(&s, DOWN, x, grab, 1);
        assert(input(&s, LONG_PRESS, x, grab, 400000001) == EDIT && s.src == 8);
        assert(input(&s, MOVE, x, drop, 500000001) == PICKUP);
        assert(s.over == (enter ? 0 : NONE));
        assert(input(&s, UP, x, drop, 1300000001) == (enter ? SWAP : NONE));
        assert(s.src == 8 && s.dst == (enter ? 0 : NONE));
    }

    // Edit mode picks a pin up immediately. Empty dock cells must never
    // hit a page app, even when that app has the same flat list index.
    for (int pins = 0; pins <= 4; ++pins) {
        struct home dock = {.dock_limit = pins + 1};
        home_resize(&dock, g, 10, true);
        assert(dock.dock_capacity == 4 && dock.g.dock_count == pins);
        float dx = g.dock.x + .5f * g.cell_w, dy = g.dock.y + .5f * g.cell_h;
        int pad = (4 - pins) * (int)g.cell_w / 2;
        for (int px = 0; px < g.dock.w; ++px) {
            int slot = px < pad ? NONE : (px - pad) / (int)g.cell_w;
            assert(hit(&dock, g.dock.x + px, dy) == (slot < pins ? slot : NONE));
        }
        struct command preview[MAX_COMMANDS];
        int n = render(&dock, preview, 1), visible = 0;
        for (int i = 0; i < n; i++) {
            struct command a = preview[i];
            if (a.kind == ICON && a.slot < pins) {
                assert(a.slot == visible++);
                assert(hit(&dock, a.x + a.w / 2, a.y + a.h / 2) == a.slot);
            }
        }
        assert(visible == pins);
        if (pins < 4) {
            for (int insert = 0; insert <= pins; ++insert) {
                struct home h = dock;
                if (insert == 0) input(&h, START_EDIT, 0, 0, 0);
                input(&h, DOWN, x, y, 1);
                if (insert != 0) assert(input(&h, LONG_PRESS, x, y, 400000001) == EDIT);
                float end = dx + (3 - pins) * (int)g.cell_w / 2 + insert * g.cell_w;
                assert(input(&h, MOVE, end, dy, 500000001) == PICKUP);
                assert(h.over == PIN);
                n = render(&h, preview, 510000001);
                int gaps = 0, kept = 0;
                for (int i = 0; i < n; ++i) {
                    struct command a = preview[i];
                    if (a.kind == DROP) {
                        assert(a.slot == insert && fabsf(a.x + a.w / 2 - end) <= 1);
                        ++gaps;
                    } else if (a.kind == ICON && a.slot < pins) {
                        assert(a.slot == kept++);
                        float want = end + (a.slot + (a.slot >= insert) - insert) * g.cell_w;
                        assert(fabsf(a.x + a.w / 2 - want) <= 1);
                    }
                }
                assert(gaps == 1 && kept == pins);
                struct home cancelled = h;
                assert(input(&cancelled, CANCEL, end, dy, 600000001) == NONE);
                assert(cancelled.g.dock_count == pins);
                assert(input(&h, UP, end, dy, 600000001) == PIN && h.dst == insert);
            }
        }
        if (pins == 4) {
            input(&dock, START_EDIT, 0, 0, 1);
            input(&dock, DOWN, dx, dy, 2);
            assert(input(&dock, MOVE, dx + g.cell_w, dy, 30000002) == PICKUP);
            assert(input(&dock, UP, dx + g.cell_w, dy, 50000002) == REORDER && dock.dst == 1);
            input(&dock, DOWN, dx, dy, 60000002);
            assert(input(&dock, MOVE, dest_x, y + 2 * g.cell_h, 80000002) == PICKUP);
            assert(input(&dock, UP, dest_x, y + 2 * g.cell_h, 100000002) == UNPIN);
        }
    }

    // Both custom requests collide. The edit hint pins the second one.
    g.requested[0] = (struct widget_cells){0, 1, 4, 1};
    g.requested[1] = (struct widget_cells){1, 1, 1, 1};
    for (int right = 0; right <= 1; ++right) {
        g.prefer_right = right;
        grid_widgets(&g, BOTH_WIDGETS);
        assert(g.slots[right].row == 1 && g.slots[1 - right].row != 1);
        assert(g.slots[0].w == 4 && g.slots[1].w == 1 && g.first == 11);
        assert(g.requested[0].row == 1 && g.requested[1].row == 1);
        check_widget_grid(g);
    }
    g.requested[0] = (struct widget_cells){0, 0, 4, 3};
    g.requested[1] = (struct widget_cells){1, 3, 3, 1};
    grid_widgets(&g, BOTH_WIDGETS);
    assert(g.first == 1 && g.slots[1].col == 1 && g.slots[0].h == 3);
    check_widget_grid(g);
    g.requested[1].w = 4;
    grid_widgets(&g, BOTH_WIDGETS);
    check_widget_grid(g);

    // Odd excess around the icon leaves a 1x1 widget one pixel taller.
    struct grid odd = grid_make(1084, 2340, 2.8125f, 111, 42, 4, false, 100);
    grid_rows(&odd, 4, 100);
    int original_top = odd.top;
    odd.requested[1] = (struct widget_cells){0, 3, 4, 1};
    grid_widgets(&odd, RIGHT_WIDGET);
    assert(odd.month.h == odd.icon + 1 && odd.top == original_top - 1);
    check_widget_grid(odd);
    grid_widgets(&odd, 0);
    assert(odd.top == original_top);

    // A vertical RTL dock changes the cell origin, never the slot order.
    struct display d = {.top = 54, .bottom = 32, .left = 21, .right = 9, .rtl = true};
    struct grid rail = grid_profile(1800, 940, 2, d, false, 100);
    assert(rail.vertical && rail.side > rail.dock.x + rail.dock.w);
    dock_moves(g);
    dock_moves(rail);
    struct home side = {.dock_limit = 2};
    home_resize(&side, rail, 50, true);
    float rx = rail.dock.x + .5f * rail.cell_w, ry = rail.dock.y + rail.dock.h - .5f * rail.cell_h;
    assert(hit(&side, rx, ry) == NONE);
    assert(hit(&side, rx, rail.dock.y + rail.dock.h / 2) == 0);
    float px = rail.side + .5f * rail.cell_w, py = grid_origin_y(&rail) + .5f * rail.cell_h;
    assert(hit(&side, px, py) == 1);
    input(&side, DOWN, px, py, 1);
    assert(input(&side, LONG_PRESS, px, py, 400000001) == EDIT);
    assert(input(&side, MOVE, rx, ry, 500000001) == PICKUP && !side.edge);
    assert(input(&side, UP, rx, ry, 1200000001) == PIN && side.dst == 1);
    home_resize(&side, g, 50, true);
    assert(side.g.dock_count == 1 && side.dock_capacity == 4);
    rail.requested[0] = (struct widget_cells){0, 5, 4, 1};
    rail.requested[1] = (struct widget_cells){INT32_MAX, INT32_MIN, INT32_MAX, INT32_MAX};
    grid_widgets(&rail, BOTH_WIDGETS);
    assert(rail.slots[0].row == 3 && rail.requested[0].row == 5);
    check_widget_grid(rail);
    struct grid short_grid = grid_profile(480, 490, 2, d, true, 100);
    assert(short_grid.rows < 3 && !short_grid.widgets);
    short_grid.requested[0] = short_grid.requested[1] = (struct widget_cells){1, 0, 1, 1};
    grid_widgets(&short_grid, BOTH_WIDGETS);
    assert(short_grid.first == short_grid.capacity - 2);
    check_widget_grid(short_grid);
}

static void placement(void) {
    assert(workspace_slot(0, 4, 4) == 4 && workspace_slot(7, 4, 4) == 11);
    assert(workspace_slot(12, 5, 5) == 5 && workspace_slot(3, 5, 5) == 6);
    assert(workspace_slot(0, 6, 6) == 6 && workspace_slot(19, 6, 6) == 14);
    // Role resolution gives the selected browser a better priority than alternatives.
    int apps[] = {5400, 203, 200, 1100, 100, 300, 0, 400, 5500};
    int expected[] = {6, 4, 2, 5, 7, 0, 1, 8, 3};
    int out[1024];
    workspace_order(apps, 9, out);
    assert(!memcmp(out, expected, sizeof expected));
    workspace_order(nullptr, 0, nullptr);
    // Missing browser and store, duplicates, ordinary apps and large inventories.
    unsigned seed = 314159;
    int choices[1024], again[1024];
    for (int n = 1; n <= 1024; n++) {
        seed = 1664525u * seed + 1013904223u;
        choices[n - 1] = seed % 5000;
        bool seen[1024] = {false};
        memset(out, 0xff, sizeof out);
        workspace_order(choices, n, out);
        workspace_order(choices, n, again);
        for (int j = 0; j < n; j++) {
            assert(out[j] >= 0 && out[j] < n && !seen[out[j]] && again[j] == out[j]);
            seen[out[j]] = true;
        }
    }
    assert(google_rank("com.google.android.gm") == 1);
    assert(google_rank("com.google.android.apps.maps") == 7);
    assert(google_rank("com.google.android.dialer") == -1);
    assert(calculate(3, 4, '+') == 7 && calculate(6, 2, '/') == 3 && isnan(calculate(3, 0, '/')));
}
// One-shot lighting reuses the blur destination in bands. The cached
// compositor retains every level, so it can check the entire image across
// band boundaries, including uncovered spans and overlapping panes.
static void glass_bands(void) {
    enum { w = 451, h = 373, n = w * h };
    uint32_t *src = malloc(n * sizeof *src), *actual = malloc(n * sizeof *actual);
    uint32_t *expected = malloc(n * sizeof *expected);
    assert(src && actual && expected);
    for (unsigned i = 0; i < n; ++i)
        src[i] = 0xff000000u | ((i * 2654435761u ^ (i >> 3)) & 0xffffffu);
    struct glass_optics o = {.refraction = 3, .dispersion = .7f, .fresnel = 1.4f,
                             .saturation = 1.1f, .outer_catch = .6f, .shadow = .4f};
    struct lens lenses[] = {
        {225.5f, 184.25f, 215, 172, 61, 155, 1, .93f},
        {223, 103.5f, 217, 33, 33, 27, .9f, 1},
    };
    struct software_glass *cache = nullptr;
    for (unsigned look = 1; look <= 6; ++look) {
        struct glass_material m = glass_material(look, 73, 92, 2);
        o.magnify = look == 3 ? .11f : 0;
        // Alternate deep refraction with a sparse dock and no diffusion.
        lenses[0].opacity = look == 4 ? 0 : .93f;
        if (look == 5) m.softness = m.dock_softness = 0;
        memset(actual, 0xad, n * sizeof *actual);
        assert(glass_bake(actual, src, w, h, &m, &o, lenses, 2));
        assert(glass_prepare(&cache, src, w, h, 1, &m, &o, lenses, 2));
        glass_span(cache, expected, nullptr, src, 0, n, false);
        assert(!memcmp(actual, expected, n * sizeof *actual));
    }
    glass_free(cache);
    free(expected);
    free(actual);
    free(src);
}
static void glass_tiles(void) {
    glass_bands();
    enum { w = 193, h = 85 };
    uint32_t *src = malloc(w * h * 4), *dst = malloc(w * h * 4);
    assert(src && dst);
    for (int i = 0; i < w * h; i++)
        src[i] = 0xff000000u | (i * 6765049u & 0xffffffu);
    int style[19] = {2, 72, 58, 50, 25, 46, 13, 40, 46, 12, 43, 36, 30, 45, 50, 0, 63, 0, 0};
    assert(!paint_lens(src, dst, w, h, 60, 25, .2, 1, style));
    assert(paint_lens(src, dst, w, h, 5, 25, .2, 1, style));
    assert(memcmp(src, dst, w * h * 4));
    memcpy(dst, src, w * h * 4);
    assert(panel_blur(dst, w, h));
    for (int y = 0; y < h; y += 7)
        for (int x = 0; x < w; x += 6)
            for (unsigned shift = 0; shift < 24; shift += 8) {
                int sum = 0;
                for (int dy = -30; dy <= 30; dy++) {
                    int sy = y + dy < 0 ? 0 : y + dy >= h ? h - 1 : y + dy;
                    int line = 0;
                    for (int dx = -30; dx <= 30; dx++) {
                        int sx = x + dx < 0 ? 0 : x + dx >= w ? w - 1 : x + dx;
                        line += ((src[sy * w + sx] >> shift) & 255) * (31 - abs(dx));
                    }
                    sum += line / 961 * (31 - abs(dy));
                }
                assert((int)((dst[y * w + x] >> shift) & 255) == sum / 961);
            }
    assert(panel_blur(dst, 1, 1));
    free(src);
    free(dst);
}
static void panels(void) {
    glass_tiles();
    int S = 23;
    assert(panel_pick(0, -1050, S, 1, 1, 0, 0) == PANEL_NONE);
    assert(panel_pick(-22, 22, S, 1, 1, 0, 0) == PANEL_NONE);
    assert(panel_pick(-23, 23, S, 1, 1, 0, 0) == PANEL_LIBRARY);
    assert(panel_pick(23, 23, S, 1, 1, 0, 0) == PANEL_SEARCH);
    assert(panel_pick(23, 22, S, 1, 1, 0, 0) == PANEL_ZERO);
    assert(panel_pick(-910, 0, S, 1, 0, 0, 0) == PANEL_NONE);
    assert(panel_pick(910, 0, S, 0, 1, 0, 0) == PANEL_NONE);
    assert(panel_pick(0, 350, S, 0, 0, 0, 0) == PANEL_SEARCH);
    assert(panel_pick(0, -350, S, 0, 0, PANEL_SEARCH, 1) == PANEL_SEARCH);
    assert(panel_pick(0, 350, S, 0, 0, PANEL_SEARCH, 1) == PANEL_NONE);
    assert(panel_pick(900, 0, S, 0, 1, PANEL_LIBRARY, 1) == PANEL_LIBRARY);
    assert(panel_span(PANEL_LIBRARY, 1080, 2340, 54, 251) == 1026);
    assert(panel_span(PANEL_ZERO, 1080, 2340, 54, 251) == 1042);
    float height = panel_span(PANEL_SEARCH, 1080, 2340, 54, 251);
    assert(height == 468);
    struct panel_motion drag = {.kind = PANEL_SEARCH, .span = height, .slop = S};
    assert(panel_move(&drag, 0, S + 234, 999999) == .5f);
    assert(!panel_end(&drag).open && panel_end(&drag).duration == 300);
    panel_move(&drag, 0, S + 235, 1000099);
    assert(panel_end(&drag).open && panel_end(&drag).duration == 298);
    drag.velocity = -1;
    assert(panel_end(&drag).open);
    drag.velocity = -1.01f;
    assert(!panel_end(&drag).open);
    drag.position = .25f;
    drag.velocity = 1.1f;
    struct panel_release r = panel_end(&drag);
    assert(r.open && !r.fast && r.duration == 450 && fabsf(r.projected - (.25f + 17.6f / 468)) < .00001f);
    drag.velocity = 10.1f;
    assert(panel_end(&drag).fast);
    struct panel_motion back = {.kind = PANEL_LIBRARY, .span = 1000, .origin = 1, .slop = -23};
    assert(panel_move(&back, 523, 0, 9999999) == .5f);
    assert(panel_end(&back).open && panel_end(&back).duration == 300);
    panel_move(&back, 522, 0, 10000000);
    panel_move(&back, 500, 0, 10000010);
    assert(fabsf(back.velocity - (1 + 10.f / 25.915494f * 1.2f)) < 1e-5f);
    assert(panel_end(&back).open);

    // A closing timeline truncates elapsed time from the open end.
    struct panel_motion close = {.kind = PANEL_ZERO, .origin = 1, .span = 1000, .slop = -23};
    assert(panel_move(&close, -523.25f, 0, 1000000) == .5f);
    assert(!panel_end(&close).open);
    // Samples below slop contribute to a short fling. Lift adds no sample.
    struct panel_motion quick = {.kind = PANEL_SEARCH, .span = height, .slop = S};
    assert(panel_move(&quick, 0, 13, 1000000) == 0);
    panel_move(&quick, 0, 33, 1000010);
    assert(quick.velocity == 2 && panel_end(&quick).open);
    // Re-grab at 70 percent and fling back before crossing halfway.
    struct panel_motion reverse = {.kind = PANEL_LIBRARY, .span = 1000};
    assert(panel_move(&reverse, -700, 0, 0) == .7f);
    panel_move(&reverse, -700, 0, 1000000);
    panel_move(&reverse, -660, 0, 1000010);
    r = panel_end(&reverse);
    assert(!r.open && r.duration == 396 && fabsf(r.projected - .596f) < 1e-6f);
    reverse.position = 1;
    reverse.velocity = -.5f;
    r = panel_end(&reverse);
    assert(r.open && !r.duration && r.projected == 1);
}
static void interruptions(struct home s) {
    struct command c[MAX_COMMANDS];
    // t1c.k rejects only the out-of-bounds sample, and Workspace.i
    // recalculates the angle on each move until the pager captures.
    input(&s, DOWN, 810, 1300, 0);
    input(&s, MOVE, 790, 1180, 10000000);
    input(&s, MOVE, -540, -1, 20000000);
    assert(home_edges(&s) == 1);
    input(&s, MOVE, 480, 1180, 30000000);
    assert(home_edges(&s) == -1 && s.raw == 0);
    input(&s, MOVE, 200, 1180, 40000000);
    assert(s.raw == 280);
    input(&s, UP, 200, 1180, 50000000);
    assert(s.goal == 1 && s.duration == 750);
    render(&s, c, 50000000); // start the page indicator transition
    render(&s, c, 720000000);
    assert(s.page == 1 && s.duration == 750);
    assert(!animating(&s) && wait_ms(&s, 720000000) == 80);
    assert(wait_ms(&s, 799999999) == 1);
    render(&s, c, 800000000);
    assert(s.page == 1 && !s.duration);
    assert(wait_ms(&s, 800000000) == 1999);

    s.effect = 3;
    input(&s, PAGE, 1, 0, 900000000);
    render(&s, c, 1700000000);
    assert(s.page == 2);
    input(&s, DOWN, 860, 1300, 1800000000);
    input(&s, MOVE, 760, 1300, 1810000000);
    input(&s, MOVE, 260, 1300, 1820000000);
    input(&s, UP, 260, 1300, 1830000000);
    assert(s.duration == 270 && s.raw == 2616);
    int n = render(&s, c, 1850000000);
    for (int i = 0; i < n; i++)
        assert(c[i].kind != PAGE_START);
    int raw = s.raw;
    assert(raw > 2116 + 100);
    input(&s, DOWN, 400, 1300, 1850000000);
    input(&s, MOVE, 410, 1300, 1860000000);
    int bounced = 2116 + page_pixel(raw - 10 - 2116, 1080, 1);
    assert(s.raw == raw - 10 && s.page == bounced / 1058.f);
    input(&s, CANCEL, 0, 0, 1870000000);
    assert(s.duration == 270 && s.goal == 2);
}
static void page_motion(struct home phone) {
    struct command c[MAX_COMMANDS];
    // A fractional start time, high refresh rates and skipped frames must
    // all describe the same path. The end of a snap only needs one wake.
    const int hz[] = {30, 60, 90, 120, 144, 240};
    for (unsigned j = 0; j < sizeof hz / sizeof *hz; ++j) {
        struct home motion = phone;
        int64_t start = INT64_C(1840000000999950);
        input(&motion, PAGE, 1, 0, start);
        int draws = 0, last = 0;
        for (int i = 0; i <= hz[j]; i++) {
            int64_t now = start + (int64_t)i * 1000000000 / hz[j];
            render(&motion, c, now);
            double t = 13.5 * (double)(now - start) / 750000000;
            int pixel = (int)lround(1058 * (1. - (1.+t)*exp(-t)));
            assert(abs(motion.raw - pixel) <= 1 && motion.raw >= last);
            last = motion.raw;
            ++draws;
            if (!animating(&motion)) {
                assert(last == 1058 && wait_ms(&motion, now) > 0);
                break;
            }
        }
        assert(draws < .65 * hz[j]);
        render(&motion, c, start + 750000000);
        assert(!motion.duration && !animating(&motion));
    }
    // Reversing a snap keeps the incoming velocity for the next frame.
    struct home moving=phone;
    input(&moving,PAGE,1,0,0);
    render(&moving,c,50000000);
    int caught=moving.raw;
    input(&moving,PAGE,-1,0,50000000);
    assert(moving.goal==0 && moving.raw==caught && moving.page_velocity>0);
    render(&moving,c,51000000);
    assert(moving.raw>caught);
    render(&moving,c,800000000);
    assert(moving.raw==0 && !moving.duration);
    // 23px margins, a 24px gap. The swipe threshold uses the measured
    // child, whereas fling timing uses the viewport and remaining pixels.
    assert(phone.g.pager.width == 1034 && phone.g.pager.stride == 1058);
    assert(page_effect(4, 1).scale == 1 && page_effect(4, -1).alpha == 1);
    assert(page_effect(5, 1.1f).alpha == 0);
    for (int distance = 413; distance <= 414; ++distance) {
        struct home s = phone;
        input(&s, DOWN, 900, 800, 0);
        input(&s, MOVE, 800, 800, 10000000);
        input(&s, MOVE, 900 - distance, 800, 20000000);
        input(&s, UP, 900 - distance, 800, 30000000);
        assert(s.goal == (distance == 414) && s.duration == 750);
    }
    input(&phone, DOWN, 1000, 800, 0);
    input(&phone, MOVE, 900, 800, 10000000);
    input(&phone, MOVE, 382, 800, 20000000);
    phone.velocity = -5000;
    input(&phone, UP, 382, 800, 30000000);
    assert(phone.duration == 432 && phone.goal == 1);
    render(&phone, c, 246000000);
    assert(phone.raw == lround(1058 + (-540 * 7.75 + 5000 * .216) * exp(-6.75)));
    // A left cutout shifts the child center 20px to the right. The
    // nearest-page boundary is 529px even with the shorter 1018px stride.
    struct display cutout = {.left = 40, .top = 111, .bottom = 42};
    struct grid inset = grid_profile(1080, 2340, 2.8125f, cutout, true, 100);
    assert(inset.pager.stride == 1018);
    for (int offset = 529; offset <= 530; ++offset) {
        struct home s = {};
        home_resize(&s, inset, 100, false);
        input(&s, DOWN, 1000, 800, 0);
        input(&s, MOVE, 900, 800, 10000000);
        input(&s, MOVE, 900 - offset, 800, 20000000);
        input(&s, CANCEL, 0, 0, 30000000);
        assert(s.goal == (offset > 529) && home_edges(&s) == (offset <= 529));
    }
    struct home tablet = {};
    struct display display = {.tablet = true, .folded_out = true, .large_tablet = true};
    struct grid g = grid_profile(1800, 2000, 2, display, false, 100);
    home_resize(&tablet, g, 100, false);
    assert(g.pager.stride == 1816);
    input(&tablet, PAGE, 1, 0, 0);
    render(&tablet, c, 375000000);
    assert(tablet.raw == lround(1816 * (1 - 7.75 * exp(-6.75))));
    tablet.duration = 0;
    tablet.page = .5f;
    for (int effect = 1; effect <= 5; ++effect) {
        tablet.effect = effect;
        int n = render(&tablet, c, 400000000);
        int starts = 0;
        for (int j = 0; j < n; ++j)
            if (c[j].kind == PAGE_START) {
                ++starts;
                assert(c[j].alpha == (effect == 5 ? .25f : effect == 4 ? .375f : .5f));
            }
        assert(starts == 2);
    }
}
static void actions(void) {
    panels();
    struct home s = {};
    struct command c[MAX_COMMANDS];
    struct grid g = grid_make(1080, 2340, 450 / 160.f, 111, 42, 4, true, 100);
    home_resize(&s, g, 54, false);
    assert(s.pages == 3);
    interruptions(s);
    page_motion(s);
    assert(!page_capture(45, 0, 45) && page_capture(46, 0, 45));
    assert(!page_capture(110, 110, 45) && page_capture(200, 200, 45));
    assert(!page_capture(300, 600, 45));
    assert(page_pixel(-500, 1000, 2) == -56 && page_pixel(2000, 1000, 2) == 1062);
    assert(page_release(1, 3, 1000, 1400, -400, 400, 0, 2, 32, false).target == 1);
    assert(page_release(1, 3, 1000, 1400, -401, 401, 0, 2, 32, false).target == 2);
    assert(page_release(1, 3, 1000, 1032, -32, 32, -4000, 2, 32, false).target == 1);
    assert(page_release(1, 3, 1000, 1032, -32, 33, -1000, 2, 32, false).target == 1);
    assert(page_release(1, 3, 1000, 1032, -32, 33, -1001, 2, 32, false).target == 2);
    assert(page_release(1, 3, 1000, 1330, -330, 800, 2000, 2, 32, false).target == 0);
    assert(page_release(1, 3, 1000, 1331, -331, 800, 2000, 2, 32, false).target == 1);
    assert(page_release(1, 3, 1000, 1500, -500, 500, -5000, 2, 32, false).ms == 400);
    assert(page_release(1, 3, 1000, 1500, -500, 500, -5000, 2, 32, true).ms == 250);
    assert(page_release(0, 3, 1000, -160, 160, 160, 0, 2, 32, false).ms == 270);
    for (int offset = 529; offset <= 530; offset++) {
        struct home cancel = s;
        input(&cancel, DOWN, 1010, 1300, 1);
        input(&cancel, MOVE, 900, 1300, 100000001);
        input(&cancel, MOVE, 900 - offset, 1300, 200000001);
        input(&cancel, CANCEL, 0, 0, 240000001);
        assert(cancel.duration == 750 && cancel.goal == (offset > 529));
    }
    struct home second = s;
    input(&second, DOWN, 164, 810, 1);
    input(&second, POINTER_CHANGE, 420, 810, 10000001);
    assert(input(&second, UP, 420, 810, 20000001) == NONE);
    input(&second, DOWN, 850, 810, 30000001);
    input(&second, MOVE, 660, 810, 40000001);
    input(&second, MOVE, 600, 810, 50000001);
    int before = second.raw;
    assert(before > 0);
    input(&second, POINTER_CHANGE, 220, 810, 60000001);
    assert(second.raw == before && second.velocity == 0);
    input(&second, MOVE, 212, 810, 70000001);
    assert(second.raw == before + 8);
    struct home preview = s;
    input(&preview, DOWN, 164, 810, 1);
    assert(input(&preview, LONG_PRESS, 164, 810, 300000001) == EDIT);
    assert(home_edges(&preview) == -1);
    input(&preview, MOVE, 184, 810, 330000001);
    input(&preview, MOVE, 164, 810, 345000001);
    assert(preview.travel == 40);
    assert(input(&preview, UP, 164, 810, 350000001) == CONTEXT);
    input(&preview, DOWN, 164, 810, 400000001);
    input(&preview, LONG_PRESS, 164, 810, 700000001);
    assert(input(&preview, MOVE, 177, 810, 1700000002) == PICKUP);
    assert(input(&preview, CANCEL, 177, 810, 1800000002) == NONE);
    assert(home_edges(&preview) == 1);
    struct home edge = s;
    edge.effect = 3;
    input(&edge, DOWN, 164, 810, 0);
    input(&edge, LONG_PRESS, 164, 810, 600000000);
    input(&edge, MOVE, 1060, 810, 700000000);
    assert(wait_ms(&edge, 701000000) == 499);
    render(&edge, c, 1199999999);
    assert(edge.goal == 0);
    render(&edge, c, 1200000000);
    assert(edge.goal == 1);
    int moving = render(&edge, c, 1575000000);
    assert(edge.raw == lround(1058 * (1 - 7.75 * exp(-6.75))) && edge.page == edge.raw / 1058.f);
    assert(c[0].kind == PAGE_START && c[0].flags == 3);
    assert(c[moving - 1].kind == ICON && c[moving - 1].flags == 1);
    for (int effect = 1; effect <= 5; effect++) {
        struct home check = s;
        check.effect = effect;
        check.page = .5f;
        check.step = 100;
        int n = render(&check, c, 100);
        int starts = 0, ends = 0;
        for (int j = 0; j < n; j++) {
            if (c[j].kind == PAGE_START) {
                starts++;
                assert(c[j].flags == effect);
                float offset = c[j].slot ? 529 : -529;
                if (effect == 2) {
                    assert(c[j].x == offset + 23 && c[j].y == 167);
                    assert(c[j].h == (c[j].slot ? -10 : 10));
                } else {
                    assert(c[j].x == offset + 540 && c[j].y == 1232.5f);
                }
                if (effect == 3)
                    assert(c[j].h == (c[j].slot ? -20 : 20));
                if (effect == 4)
                    assert(c[j].w == .75f && c[j].alpha == .75f);
                if (effect == 5)
                    assert(c[j].alpha == .5f);
            }
            if (c[j].kind == PAGE_END)
                ends++;
            if (c[j].kind == DOCK)
                assert(starts == ends);
        }
        assert(starts == (effect == 1 ? 0 : 2) && starts == ends);
        check.reduced = true;
        n = render(&check, c, 100);
        for (int j = 0; j < n; j++)
            assert(c[j].kind != PAGE_START);
    }
    struct home probe = {};
    home_resize(&probe, g, 10, false);
    input(&probe, DOWN, 120, 330, 100);
    assert(input(&probe, LONG_PRESS, 120, 330, 600000100) == WIDGET_MENU && probe.src == 0);
    input(&probe, DOWN, 955, 160, 700000000);
    input(&probe, MOVE, 955, 461, 800000000);
    assert(input(&probe, UP, 955, 600, 900000000) == NONE);
    input(&probe, DOWN, 160, 791, 1000000000);
    assert(input(&probe, LONG_PRESS, 160, 791, 1600000000) == EDIT);
    input(&probe, MOVE, 920, 1560, 1700000000);
    assert(input(&probe, UP, 920, 1560, 1850000000) == APPEND);
    assert(hit(&s, 164, 818) == 4 && hit(&s, 415, 810) == 5);
    assert(hit(&s, 450, 500) == OPEN_CLOCK && hit(&s, 801, 550) == OPEN_MONTH);
    int64_t start = 2000000000;
    for (int i = 0; i < 2; i++) {
        input(&s, DOWN, 164, 810, start);
        assert(input(&s, LONG_PRESS, 164, 810, start + 520000000) == EDIT);
        int x = i ? 415 : 522;
        input(&s, MOVE, x, 810, start + 550000000);
        assert(!animating(&s));
        assert(input(&s, UP, x, 810, start + 660000000) == (i ? MERGE : SWAP));
        assert(s.src == 4 && s.dst == 5);
        start += 2000000000;
    }
    for (int i = 0; i < 3; i++) {
        input(&s, DOWN, 164, 810, start);
        assert(input(&s, LONG_PRESS, 164, 810, start + 520000000) == EDIT);
        input(&s, MOVE, 773, 810, start + 550000000);
        assert(wait_ms(&s, start + 550000000) == 650);
        assert(wait_ms(&s, start + 1199999999) == 1);
        render(&s, c, start + 1200000000);
        assert(wait_ms(&s, start + 1200000000) == 0);
        if (i == 0)
            assert(input(&s, UP, 773, 810, start + 1200000000) == REORDER && s.src == 4 && s.dst == 6);
        if (i == 1)
            assert(input(&s, CANCEL, 773, 810, start + 1200000000) == NONE);
        if (i == 2) {
            input(&s, MOVE, 665, 810, start + 1200000000);
            assert(wait_ms(&s, start + 1200000000) == 0);
            assert(input(&s, UP, 665, 810, start + 1250000000) == MERGE);
        }
        start += 2000000000;
    }
    input(&s, DOWN, 800, 1250, start);
    input(&s, MOVE, 346, 1250, start + 160000000);
    input(&s, UP, 200, 1250, start + 220000000);
    assert(s.goal == 1 && animating(&s));
    for (int i = 0; i < 120; i++)
        render(&s, c, start + 220000000 + 8333333 * i);
    assert(!animating(&s) && s.page == 1);
    input(&s, DOWN, 360, 1150, start + 1400000000);
    input(&s, MOVE, 360, 600, start + 1490000000);
    assert(input(&s, UP, 360, 580, start + 1500000000) == NONE);
    home_resize(&s, g, 1200, true);
    input(&s, HOME, 0, 0, start + 1510000000);
    assert(s.page == 0);
    input(&s, PAGE, 1, 0, start + 1520000000);
    assert(s.page == 1 && !animating(&s));
    home_resize(&s, g, 0, false);
    assert(s.pages == 1 && s.page == 0);
}
static int compare(const void *a, const void *b) {
    int64_t x = *(const int64_t *)a, y = *(const int64_t *)b;
    return (x > y) - (x < y);
}
static void measure(void) {
    struct home s = {};
    struct command c[MAX_COMMANDS];
    struct grid g = grid_make(1080, 2340, 2.8125f, 111, 42, 4, true, 100);
    home_resize(&s, g, 10000, false);
    enum { samples = 10000 };
    int64_t timings[samples], now = ns();
    for (int i = 0; i < samples; i++) {
        if (i % 100 == 0)
            input(&s, PAGE, i % 200 ? 1 : -1, 0, now);
        int64_t mark = ns();
        int n = render(&s, c, now);
        timings[i] = ns() - mark;
        assert(n < MAX_COMMANDS - 1);
        now += 8333333;
    }
    qsort(timings, samples, sizeof(*timings), compare);
    printf("C scene only, 10000 apps, p50 %lld ns p99 %lld ns\n", (long long)timings[5000],
           (long long)timings[9900]);
    int w = 747, h = 1619;
    g = grid_make(w, h, 1.95, 77, 29, 4, true, 100);
    uint32_t *bg = calloc(w * h, 4), *fg = calloc(w * h, 4), *second = calloc(w * h, 4);
    assert(bg && fg && second);
    // All SIMD tails, including rows too narrow for a single vector.
    // COMPARE_GLASS checks each vector against the scalar paint.
    for (int width = 1; width <= 17; width++) {
        int count = width * 31;
        second[count] = 0;
        paint_art(second, width, 31, 4);
        assert(second[count] == 0);
        for (int i = 0; i < count; i++) assert((second[i] >> 24) == 255);
    }
    now = ns();
    paint_art(bg, w, h, 4);
    double wallpaper = (ns() - now) * 1e-6;
    int p[] = {2, 72, 58, 50, 25, 46, 13, 40, 46, 12, 43, 36, 30, 45, 50, 0, 63, 0, 0};
    now = ns();
    assert(paint_glass(&g, bg, fg, p, true));
    printf("Host %dx%d wallpaper %.2f ms, one CPU glass bake %.2f ms\n", w, h, wallpaper,
           (ns() - now) * 1e-6);
    assert(memcmp(bg, fg, w * h * 4));
    uint32_t *parallel = malloc(w * h * 4);
    assert(parallel);
    now = ns();
    assert(paint_scene(&g, parallel, second, 4, p));
    printf("Combined wallpaper and glass %.2f ms\n", (ns() - now) * 1e-6);
    assert(!memcmp(parallel, bg, w * h * 4) && !memcmp(second, fg, w * h * 4));
    for (int theme = 0; theme < 4; theme++) {
        struct grid test = grid_make(451, 655, 1.4, 0, 0, 4, false, 100);
        paint_art(second, 451, 655, theme);
        int off[19] = {};
        assert(!paint_scene(&test, parallel, nullptr, theme, off));
        assert(!memcmp(second, parallel, 451 * 655 * 4));
    }
    free(parallel);
    assert(paint_glass(&g, bg, second, p, true) && !memcmp(fg, second, w * h * 4));
    for (int i = 3; i <= 6; i++) {
        p[0] = i;
        assert(paint_glass(&g, bg, second, p, true) && memcmp(fg, second, w * h * 4));
    }
    p[0] = 0;
    assert(!paint_glass(&g, bg, second, p, true));
    free(bg);
    free(fg);
    free(second);
}
static void grid_adjustments(void) {
    struct grid base = grid_make(1080, 2340, 2.75f, 110, 70, 4, true, 100);
    assert(base.rows > 4);
    for (int pct = 0; pct <= 100; pct += 25) {
        struct grid g = base;
        grid_rows(&g, 4, pct);
        assert(g.rows == 4 && g.capacity == 16 && g.first == 8);
        assert(g.top >= base.top && (pct == 0 || g.top > base.top));
        assert(g.dock.y == base.dock.y && g.search.y == base.search.y);
        assert(g.clock.y == g.top && g.month.y == g.top);
        assert(g.pager.top + g.pager.height == base.pager.top + base.pager.height);
        struct home s = {};
        struct command c[MAX_COMMANDS];
        home_resize(&s, g, 54, false);
        int n = render(&s, c, 1), visible = 0;
        for (int i = 0; i < n; ++i) {
            if (c[i].kind != ICON) continue;
            int id = c[i].slot;
            assert(hit(&s, c[i].x + c[i].w / 2, c[i].y + c[i].h / 2) == id);
            if (id >= g.dock_count) {
                assert(c[i].y >= g.top && c[i].y + c[i].h <= g.bottom);
                ++visible;
            }
        }
        assert(visible == g.first);
    }
}

static void book_workspace(void) {
    for (int rtl=0;rtl<2;rtl++) for(int w=320;w<=1300;w+=40) {
        struct display screen={.tablet=w>=600,.folded_out=true,.rtl=rtl,.top=32,.bottom=44};
        struct grid g=grid_profile(w,790,1,screen,true,100);
        assert(g.vertical && !g.tray && g.dock_count==4 && g.rows==6 && g.cols==4);
        int tray[TRAY_WORDS];
        grid_tray(&g,4,3,tray);
        assert(!tray[TRAY_PITCH] && !!g.duo==(w>=580));
        if(g.duo) {
            int x=tray[TODAY_X],end=x+tray[TODAY_WIDTH];
            assert(x>=0 && end<=w && (rtl ? x>=w/2 : end<=w/2));
            assert((rtl ? g.side+4*g.cell_w<=w/2 : g.side>=w/2));
            assert(tray[TODAY_HEIGHT]>0);
        }
        struct home s={};
        home_resize(&s,g,109,true);
        int n=0;
        for(int p=0;p<s.pages;p++) {
            s.page=s.goal=p; s.raw=p*g.pager.stride;
            struct command cmd[MAX_COMMANDS];
            int len=render(&s,cmd,0);
            for(int j=0;j<len;j++) if (cmd[j].kind==ICON) {
                struct command r=cmd[j];
                assert(r.x>=0 && r.x+r.w<=w && r.y>=32 && r.y+r.h<=790-44);
                assert(hit(&s,r.x+r.w/2,r.y+r.h/2)==r.slot);
                if(r.slot>=4) assert(r.slot==4+n++);
            }
        }
        assert(n==105);
        int anchor=home_anchor(&s);
        assert(anchor>0 && anchor<109);
        struct home recreated={};
        struct grid next=grid_profile(g.duo?360:820,790,1,screen,true,100);
        home_resize(&recreated,next,109,true);
        home_restore(&recreated,anchor);
        assert(home_anchor(&recreated)==anchor);
        home_resize(&recreated,g,109,true);
        assert(recreated.goal==s.goal && recreated.raw==s.raw);
    }
}

static void tablet_workspace(void) {
    for (int rtl=0; rtl<2; ++rtl) for (int w=600; w<=1500; w+=50)
    for (int h=600; h<=1300; h+=100) {
        struct display screen={.tablet=true,.rtl=rtl,.top=32,.bottom=50,.left=8,.right=12};
        struct grid g=grid_profile(w,h,1,screen,true,100);
        assert(g.tray && !g.vertical && g.dock_count>=6 && g.dock_count<=10);
        assert(g.clock.w==g.month.w && g.clock.h==g.month.h);
        assert(g.clock.w==g.clock.h && g.clock.x+g.clock.w<=g.month.x);
        for(int pins=0;pins<=g.dock_count;pins++) {
            struct home s={.dock_limit=pins+1};
            home_resize(&s,g,64,false);
            int tray[TRAY_WORDS];
            grid_tray(&s.g,pins,3,tray);
            struct rect r=s.g.dock;
            assert(tray[TRAY_APPS]<=3 && tray[TRAY_RTL]==rtl);
            assert(r.x>=screen.left && r.x+r.w<=w-screen.right && r.y+r.h<=h-screen.bottom);
            assert(r.w==(pins+1+tray[TRAY_APPS])*r.h);
            assert(r.y>s.g.search.y+s.g.search.h);
            assert(hit(&s,tray[0]+((rtl?0:tray[TRAY_APPS])+.5f)*r.h,r.y+r.h*.5f)==OPEN_LIBRARY);
            struct command c[MAX_COMMANDS];
            int n=render(&s,c,0);
            for(int k=0;k<n;k++) if(c[k].kind==ICON && c[k].slot<pins) {
                assert(c[k].x>=r.x && c[k].x+c[k].w<=r.x+r.w);
                assert(hit(&s,c[k].x+c[k].w*.5f,c[k].y+c[k].h*.5f)==c[k].slot);
            }
        }
    }
}
static void accessible_workspace(void) {
    int32_t nodes[HOME_NODE_WORDS];
    struct home empty = {};
    assert(!home_nodes(&empty, 0, nodes));
    for (int kind = 0; kind < 3; ++kind) for (int rtl = 0; rtl < 2; ++rtl) {
        struct display screen = {.tablet=kind!=0,.folded_out=kind==2,.rtl=rtl,.top=32,.bottom=44};
        struct grid g = grid_profile(kind ? 860 : 360,790,1,screen,true,100);
        struct home s = {.dock_limit=4};
        home_resize(&s,g,119,true);
        grid_tray(&s.g,s.g.dock_count,2,nullptr);
        int apps = 0;
        for (int page = 0; page < s.pages; ++page) {
            s.page = s.goal = page;
            int n = home_nodes(&s,RIGHT_WIDGET,nodes);
            assert(nodes[0] == page && nodes[1] == s.pages);
            assert(n <= HOME_NODE_WORDS && (n-2)%HOME_NODE_FIELDS == 0);
            int pins = 0, search = 0, clock = 0;
            for (int i = 2; i < n; i += HOME_NODE_FIELDS) {
                int id = nodes[i], left = nodes[i+1], top = nodes[i+2];
                int right = nodes[i+3], bottom = nodes[i+4];
                assert(left < right && top < bottom);
                assert(hit(&s,(left+right)*.5f,(top+bottom)*.5f) == id);
                if (id == OPEN_SEARCH) ++search;
                else if (id == OPEN_CLOCK) ++clock;
                else if (id >= 0 && id < s.g.dock_count) ++pins;
                else assert(id == s.g.dock_count + apps++);
            }
            assert(search == 1 && pins == 3 && clock == !page);
        }
        assert(apps == s.count-s.g.dock_count);
    }
}
int main(void) {
    accessible_workspace();
    tablet_workspace();
    book_workspace();
    widget_layouts();
    grid_adjustments();
    icon_bounds();
    layouts();
    placement();
    actions();
    measure();
    puts("Icon fitting, first-run placement, layout, gestures, paging, glass and cache tests passed.");
    return 0;
}
