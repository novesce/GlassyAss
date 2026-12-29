// SPDX-License-Identifier: GPL-3.0-only
#include "widgets.h"
#include "look.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void widget_edits(void) {
    // Previously the whole center of a narrow tile belonged to its left grip.
    for (int size = 20; size <= 100; size += 4) {
        float edge = size * .5f;
        assert(widget_grip(0, 0, size, size, 22) == WIDGET_MOVE);
        assert(widget_grip(-edge, 0, size, size, 22) == WIDGET_LEFT);
        assert(widget_grip(edge, 0, size, size, 22) == WIDGET_RIGHT);
        assert(widget_grip(0, -edge, size, size, 22) == WIDGET_TOP);
        assert(widget_grip(0, edge, size, size, 22) == WIDGET_BOTTOM);
        assert(widget_grip(-edge, -edge, size, size, 22) == WIDGET_TOP_LEFT);
        assert(widget_grip(edge, -edge, size, size, 22) == WIDGET_TOP_RIGHT);
        assert(widget_grip(-edge, edge, size, size, 22) == WIDGET_BOTTOM_LEFT);
        assert(widget_grip(edge, edge, size, size, 22) == WIDGET_BOTTOM_RIGHT);
        assert(widget_grip(edge / 2, edge / 2, size, size, 22) == WIDGET_MOVE);
        assert(widget_grip(edge + 24, 0, size, size, 22) == WIDGET_MOVE);
    }
    struct grid g = {.cols = 4, .rows = 4, .capacity = 16, .cell_w = 64, .cell_h = 72,
                     .widgets = BOTH_WIDGETS};
    struct widget_cells start = {1, 1, 2, 2};
    struct widget_cells r = widget_drag(&g, start, WIDGET_MOVE, -32, 36);
    assert(r.col == 0 && r.row == 2 && r.w == 2 && r.h == 2);
    r = widget_drag(&g, start, WIDGET_MOVE, 31, -35);
    assert(r.col == 1 && r.row == 1);
    // Snap the two axes independently, with the far corner fixed.
    constexpr int corners[2][2] = {{WIDGET_TOP_LEFT, WIDGET_TOP_RIGHT},
                                   {WIDGET_BOTTOM_LEFT, WIDGET_BOTTOM_RIGHT}};
    for (int y = -1; y <= 1; y += 2)
        for (int x = -1; x <= 1; x += 2) {
            int handle = corners[y > 0][x > 0];
            r = widget_drag(&g, start, handle, x * 32, y * 35);
            assert(r.w == 3 && r.h == 2 && r.col == (x > 0) && r.row == 1);
            r = widget_drag(&g, start, handle, x * 32, y * 36);
            assert(r.w == 3 && r.h == 3 && r.col == (x > 0) && r.row == (y > 0));
            r = widget_drag(&g, start, handle, -x * 500, -y * 500);
            assert(r.w == 1 && r.h == 1 && r.col == 1 + (x < 0) && r.row == 1 + (y < 0));
        }
    // Growing to 4x4 would otherwise cause the fitter to shorten the
    // untouched dimension or move the edge opposite the user's finger.
    start = (struct widget_cells){1, 0, 3, 4};
    r = widget_drag(&g, start, WIDGET_LEFT, -64, 0);
    assert(r.col == 1 && r.w == 3 && r.h == 4);
    r = widget_drag(&g, start, WIDGET_TOP_LEFT, -64, 0);
    assert(r.col == 1 && r.w == 3 && r.h == 4);
    r = widget_drag(&g, start, WIDGET_TOP_LEFT, -64, 72);
    assert(r.col == 0 && r.row == 1 && r.w == 4 && r.h == 3);
    start = (struct widget_cells){0, 1, 4, 3};
    r = widget_drag(&g, start, WIDGET_TOP, 0, -72);
    assert(r.row == 1 && r.h == 3 && r.w == 4);
    // Exercise one-row windows and both visibility budgets as well as 4x4.
    for (g.rows = 1; g.rows <= 4; ++g.rows)
        for (g.widgets = LEFT_WIDGET; g.widgets <= BOTH_WIDGETS; ++g.widgets) {
            g.capacity = g.rows * g.cols;
            int budget = g.capacity - 1 - (g.widgets == BOTH_WIDGETS);
            for (int h = 1; h <= g.rows; ++h)
                for (int w = 1; w <= g.cols && w * h <= budget; ++w)
                    for (int handle = WIDGET_MOVE; handle <= WIDGET_BOTTOM_RIGHT; ++handle)
                        for (int delta = -500; delta <= 500; delta += 50) {
                            start = (struct widget_cells){g.cols - w, g.rows - h, w, h};
                            r = widget_drag(&g, start, handle, delta, delta);
                            assert(r.col >= 0 && r.row >= 0 && r.w > 0 && r.h > 0);
                            assert(r.col + r.w <= g.cols && r.row + r.h <= g.rows && r.w * r.h <= budget);
                            if (handle == WIDGET_MOVE) assert(r.w == w && r.h == h);
                            if (handle == WIDGET_LEFT || handle == WIDGET_RIGHT) {
                                assert(r.row == start.row && r.h == h);
                                assert(handle == WIDGET_LEFT ? r.col + r.w == g.cols : r.col == start.col);
                            }
                            if (handle == WIDGET_TOP || handle == WIDGET_BOTTOM) {
                                assert(r.col == start.col && r.w == w);
                                assert(handle == WIDGET_TOP ? r.row + r.h == g.rows : r.row == start.row);
                            }
                            if (handle >= WIDGET_TOP_LEFT) {
                                bool left = handle == WIDGET_TOP_LEFT || handle == WIDGET_BOTTOM_LEFT;
                                bool top = handle == WIDGET_TOP_LEFT || handle == WIDGET_TOP_RIGHT;
                                assert(left ? r.col + r.w == g.cols : r.col == start.col);
                                assert(top ? r.row + r.h == g.rows : r.row == start.row);
                            }
                        }
        }
}

static void requests(void) {
    const int ids[] = {-3, -2, -1, 0, 1, INT32_MAX};
    for (int mask = 0; mask <= 3; mask++)
        for (int saved = 0; saved <= 3; saved++)
            for (int a = 0; a < 6; a++)
                for (int b = 0; b < 6; b++) {
                    uint32_t left = saved & 1 ? 0xff010203 : 0;
                    uint32_t right = saved & 2 ? 0x03020201 : 0;
                    struct widget_request r = widget_requests(mask, left, right, ids[a], ids[b]);
                    uint32_t initial[2] = {left, right}, out[2];
                    if (!(saved & mask)) {
                        if (!left && (a == 1 || a >= 4)) initial[0] = 0x02020000;
                        if (!right && (b == 1 || b >= 4)) initial[1] = 0x02020002;
                    }
                    assert(r.priority == 0);
                    assert(!widget_save(mask, initial, r.cells, out));
                    assert(initial[0] == out[0] && initial[1] == out[1]);
                    r.cells[1].row++;
                    assert(widget_save(mask, initial, r.cells, out) == (unsigned)mask);
                }
    assert(widget_replace(0, -2, -2, 4, 3, 3) == 0);
    assert(widget_replace(1, -2, -1, 4, 3, 1) ==
           (WIDGET_WRITE_MASK | WIDGET_CLEAR_CELLS | WIDGET_DELETE_PHOTO));
    assert(widget_replace(1, 23, -1, 4, 0, 0) == (WIDGET_CLEAR_CELLS | WIDGET_RELEASE_ID));
    assert(widget_replace(1, 23, -1, 23, 3, 3) == 0);
    assert(widget_replace(0, 23, -2, -1, 1, 1) == WIDGET_RELEASE_ID);
}

static void editor(void) {
    struct widget_editor e;
    uint32_t initial[2];
    struct widget_cells hidden[2] = {};
    assert(widget_begin(&e, hidden, 1, initial));
    assert(!initial[0] && !initial[1] && e.preview.priority == -1);
    assert(e.preview.cells[1].col == 2 && e.preview.cells[1].h == 2);
    struct widget_cells fit[2] = {{0, 0, 2, 2}, {2, 0, 2, 2}};
    struct grid g = {.cols = 4, .rows = 4, .capacity = 16, .widgets = BOTH_WIDGETS,
                     .cell_w = 64, .cell_h = 72};
    struct widget_view v = {10, 20, 64, 72, 40, 1};
    assert(widget_change(&e, fit, WIDGET_CAPTURE, 0, nullptr, 0, 0));
    assert(!widget_begin(&e, fit, 0, initial));
    assert(initial[0] == 0x02020000 && initial[1] == 0x02020002);
    struct widget_frame f = widget_bounds(v, fit[0]);
    assert(f.left == 16 && f.right == 132 && f.top == 26 && f.bottom == 158);
    assert(widget_select(&e, fit, v, 132, 55) < 0); // exclusive right between grips
    assert(widget_select(&e, fit, v, 132, 26) == 0 && e.handle == WIDGET_TOP_RIGHT);
    assert(widget_select(&e, fit, v, 16, 26) == 0 && e.handle == WIDGET_TOP_LEFT);
    assert(widget_select(&e, fit, v, 145, 92) == 0 && e.handle == WIDGET_RIGHT);
    assert(widget_select(&e, fit, v, 202, 92) == 1 && e.handle == WIDGET_MOVE);
    assert(!widget_change(&e, fit, WIDGET_TRACK, 0, &g, 171, 92));
    assert(widget_change(&e, fit, WIDGET_TRACK, 0, &g, 138, 92));
    assert(e.preview.priority == -1 && e.preview.cells[1].col == 1);
    struct widget_cells displaced[2] = {{0, 0, 1, 2}, {1, 0, 2, 2}};
    assert(widget_change(&e, displaced, WIDGET_CANCEL, 0, &g, 0, 0));
    assert(!e.preview.priority && e.preview.cells[1].col == 2 && e.preview.cells[0].w == 2);
    assert(widget_select(&e, fit, v, 202, 92) == 1);
    assert(widget_change(&e, fit, WIDGET_DRAG, 0, &g, -64, 0));
    assert(widget_select(&e, displaced, v, 138, 92) == 1);
    assert(widget_change(&e, displaced, WIDGET_DRAG, 0, &g, 64, 0));
    // Moving away must restore the full neighbor, not its fitted width.
    assert(e.preview.cells[0].w == 2 && e.preview.cells[1].col == 2);
    assert(widget_change(&e, fit, WIDGET_DRAG, 0, &g, 0, 0));
    assert(e.preview.cells[0].w == 2 && e.preview.cells[1].col == 1);
    assert(widget_change(&e, displaced, WIDGET_SWAP, 0, &g, 0, 0));
    assert(e.preview.cells[0].col == 1 && e.preview.cells[1].w == 1);
    assert(widget_change(&e, fit, WIDGET_RESIZE, 2, &g, 0, 0));
    assert(e.preview.cells[1].w == 4 && e.preview.cells[1].h == 2);
    assert(!widget_change(&e, fit, WIDGET_RESIZE, 4, &g, 0, 0));

    // A corner drag can displace the neighbor. Cancel restores both slots,
    // even after a second finger lifts or an invalid sample arrives.
    widget_begin(&e, fit, 0, initial);
    assert(widget_input(&e, fit, &g, v, WI_DOWN, 7, 0, 132, 158) == WI_IDLE);
    assert(e.pointer == 7 && e.handle == WIDGET_BOTTOM_RIGHT);
    assert(widget_input(&e, fit, &g, v, WI_MOVE, 0, 0, 196, 230) == WI_LAYOUT);
    struct widget_cells expanded[2] = {{0, 0, 3, 3}, {3, 0, 1, 2}};
    assert(widget_input(&e, expanded, &g, v, WI_POINTER_UP, 0, 1, 132, 158) == WI_IDLE);
    assert(widget_input(&e, expanded, &g, v, WI_MOVE, 0, 0, NAN, 158) == WI_IDLE);
    assert(e.pointer == 7 && e.preview.cells[0].w == 3 && e.preview.cells[0].h == 3);
    assert(widget_input(&e, expanded, &g, v, WI_CANCEL, 0, 0, 0, 0) == WI_LAYOUT);
    assert(e.pointer == -1 && e.preview.cells[0].w == 2 && e.preview.cells[0].h == 2);
    assert(e.preview.cells[1].col == 2 && e.preview.cells[1].w == 2);

    // A 22dp grip can cover the center of an adjacent 1x1 tile.
    struct widget_cells tiny[2] = {{2, 3, 1, 1}, {3, 3, 1, 1}};
    v = (struct widget_view){0, 0, 24, 24, 16, 1};
    widget_begin(&e, tiny, 0, initial);
    assert(widget_select(&e, tiny, v, 84, 84) == 1 && e.handle == WIDGET_MOVE);
    assert(widget_select(&e, tiny, v, 60, 84) == 0 && e.handle == WIDGET_MOVE);

    // Shrinking after a preset hit the grid boundary must not jump back
    // to the pre-expansion position or overwrite the displaced request.
    widget_begin(&e, tiny, 1, initial);
    assert(!widget_change(&e, tiny, WIDGET_RESIZE, 3, &g, 0, 0));
    assert(widget_change(&e, tiny, WIDGET_RESIZE, 2, &g, 0, 0));
    assert(e.preview.cells[1].col == 0 && e.preview.cells[1].row == 2);
    struct widget_cells wide[2] = {{2, 1, 1, 1}, {0, 2, 4, 2}};
    assert(!widget_change(&e, wide, WIDGET_RESIZE, 2, &g, 0, 0));
    assert(widget_change(&e, wide, WIDGET_RESIZE, 0, &g, 0, 0));
    assert(e.preview.cells[1].col == 0 && e.preview.cells[1].row == 2);
    assert(e.preview.cells[0].col == 2 && e.preview.cells[0].row == 3);

    v = (struct widget_view){-13, 9, 10, 6, 5, 3};
    f = widget_bounds(v, (struct widget_cells){0, 0, 1, 1});
    assert(f.top == 10.5f && f.bottom == 13.5f && f.left == -11.5f);
    assert(widget_select(&e, hidden, v, -13, 9) == -1);
}

static void toolbar(void) {
    struct widget_view v = {74, 20, 64, 72, 40, 1};
    struct widget_toolbar t = widget_toolbar(v, 4, 4, 3, 404, 425, 10, 10, 0);
    assert(t.side == 1 && t.width == 56 && !t.hint && t.swap);
    t = widget_toolbar(v, 4, 4, 1, 403, 425, 10, 10, 0);
    assert(t.side == -1 && !t.swap);
    t = widget_toolbar(v, 4, 4, 3, 404, 426, 10, 10, 0);
    assert(t.side == 0 && t.width == 364 && t.hint);
    for (int dpi = 120; dpi <= 640; ++dpi) {
        v.density = dpi / 160.f;
        t = widget_toolbar(v, 4, 4, 3, 1000, 1200, 0, 0, 0);
        assert(t.pad_x == floor((double)(6 * v.density) + .5));
        assert(t.pad_y == floor((double)(4 * v.density) + .5));
        assert(t.hint_height == floor((double)(20 * v.density) + .5));
        assert(t.button_height == floor((double)(39 * v.density) + .5));
        assert(t.margin == floor((double)(2 * v.density) + .5));
    }
    for (int cols = 4; cols <= GRID_MAX_COLS; ++cols)
        for (int rows = 1; rows <= GRID_MAX_ROWS; ++rows)
            for (int mask = 0; mask < 4; ++mask) {
                t = widget_toolbar(v, cols, rows, mask, 1000, 1200, 0, 0, 0);
                int reserve = (mask & 1) + (mask >> 1);
                for (int i = 0; i < WIDGET_PRESETS; i++) {
                    int x = t.sizes[i].cols, y = t.sizes[i].rows;
                    assert(t.sizes[i].enabled == (x <= cols && y <= rows && x*y + reserve <= cols*rows));
                }
            }
}

static void picker_changes(void) {
    // Cross both signed high bits, then shrink and clear the query.
    uint16_t labels[70 * 3], query[] = {'a', 0xd83d, 0xde00};
    int lengths[] = {0, 1, 2, 3, 2, 1, 0};
    for (int n = 1; n <= 70; ++n) {
        int32_t index[70 + 6] = {};
        uint8_t last[70], visible[70];
        int units = 0, previous = 0;
        for (int i = 0; i < n; ++i) {
            last[i] = 1;
            for (int j = 0; j < i % 4; ++j) labels[units++] = query[j];
            index[i] = units;
        }
        for (int k = 0; k < 7; ++k) {
            int len = lengths[k];
            int matches = widget_filter(labels, units, index, n, query, len, visible);
            assert(widget_filter_changes(labels, units, index, n, query, len, len > previous) == matches);
            for (int i = 0; i < n; ++i) {
                uint32_t bit = 1u << (i % 32);
                int32_t *mask = index + n + 2 * (i / 32);
                assert(!!(mask[0] & bit) == !visible[i]);
                assert(!!(mask[1] & bit) == (visible[i] != last[i]));
                last[i] = visible[i];
            }
            previous = len;
        }
    }
}

static void picker(void) {
    int32_t pairs[] = {0, 0, 1, 2, 3, 1, 2, 0, 1, 0, 1, 5};
    assert(widget_providers(pairs, 6) == 3);
    assert(pairs[0] == 2 && pairs[1] == 4 && pairs[2] == 5);
    assert(!widget_providers(nullptr, 0));
    uint16_t text[] = {'a','b','c',0,'d',0xd83d,0xde00,'a','b'};
    int ends[] = {2, 2, 7, 9};
    uint8_t visible[4];
    assert(widget_filter(text, 9, ends, 4, nullptr, 0, visible) == 4);
    assert(widget_filter(text, 9, ends, 4, text, 2, visible) == 2);
    assert(visible[0] && !visible[1] && !visible[2] && visible[3]);
    assert(!widget_filter(text, 9, ends, 4, text + 1, 2, visible));
    assert(widget_filter(text, 9, ends, 4, text + 3, 4, visible) == 1 && visible[2]);
    ends[1] = 1;
    assert(widget_filter(text, 9, ends, 4, text, 1, visible) == -1);
    float m[9];
    // Image point (2,3) before normalization of the transformed bounds.
    int expected[][2] = {{-2,3}, {-2,-3}, {2,-3}, {3,2}, {-3,2}, {-3,-2}, {3,-2}};
    assert(!widget_orientation(1, m) && !widget_orientation(9, m));
    for (int i = 0; i < 7; ++i) {
        assert(widget_orientation(i + 2, m));
        assert(m[0]*2 + m[1]*3 == expected[i][0] && m[3]*2 + m[4]*3 == expected[i][1]);
        assert(!m[2] && !m[5] && !m[6] && !m[7] && m[8] == 1);
    }
}

static void host_inventory(void) {
    int owned[] = {-2, -1, 0, 100, 200, 300, 400};
    assert(widget_inventory(owned, 7, 200, 100, 400) == BOTH_WIDGETS);
    for (int i = 0; i < 7; ++i) assert(owned[i] == (i == 5 ? 300 : 0));
    assert(widget_inventory(owned, 7, 300, 300, -1) == BOTH_WIDGETS && !owned[5]);
    assert(widget_inventory(nullptr, 0, 100, 200, 300) == 0);
    for (int i = 0; i < 2; ++i) {
        int bit = 1 << i;
        assert(widget_restore(i, -2, false, false, 0) == WIDGET_LOAD_PHOTO);
        assert(widget_restore(i, -2, true, true, 0) == WIDGET_KEEP);
        assert(widget_restore(i, -1, false, false, 0) == WIDGET_KEEP);
        assert(widget_restore(i, 15, false, false, bit) == WIDGET_LOAD_PROVIDER);
        assert(widget_restore(i, 15, true, false, bit) == WIDGET_KEEP);
        assert(widget_restore(i, 15, true, true, bit) == WIDGET_RETRY);
        assert(widget_restore(i, 15, true, true, 3 ^ bit) == WIDGET_MISSING);
        assert(widget_menu(i, 0, -1, false, false, 0) == (WIDGET_EMPTY | WIDGET_RESTORE));
        assert(widget_menu(i, bit, -1, false, false, 0) == WIDGET_EDIT);
        assert(widget_menu(i, 0, -2, true, false, 0) ==
               (WIDGET_CHANGE_PHOTO | WIDGET_SHOW | WIDGET_RESTORE));
        assert(widget_menu(i, bit, 3, false, true, 1) == (WIDGET_EDIT | WIDGET_RESTORE));
        assert(widget_editable(i, 1, bit) && !widget_editable(i, 0, bit));
        assert(!widget_editable(i, 1, 3 ^ bit));
    }
    assert(!widget_editable(-1, 2, 3) && !widget_editable(2, 2, 7));
}

static void activity_results(void) {
    for (int ok = 0; ok <= 1; ++ok) {
        assert(widget_result(273, ok, 271, 0, 99) == WIDGET_UNHANDLED);
        assert(widget_result(274, ok, 271, 0, 99) == WIDGET_CONSUME);
        assert(widget_result(285, ok, 0, -1, -1) == (ok ? WIDGET_FIRST_PHOTO : WIDGET_CONSUME));
        assert(widget_result(286, ok, 0, -1, -1) == (ok ? WIDGET_SECOND_PHOTO : WIDGET_CONSUME));
        for (int code = 271; code <= 272; ++code) {
            assert(widget_result(code, ok, code, 1, 99) == (ok ? WIDGET_VERIFY : WIDGET_ABANDON));
            assert(widget_result(code, ok, code, 2, 99) == WIDGET_CONSUME);
            assert(widget_result(code, ok, code, -1, 99) == WIDGET_CONSUME);
            assert(widget_result(code, ok, code, 0, 0) == WIDGET_CONSUME);
            assert(widget_result(code, ok, 543 - code, 0, 99) == WIDGET_CONSUME);
        }
    }
    assert(widget_binding(271, false, 99, 99, true, 5, 33) == WIDGET_REJECT);
    assert(widget_binding(271, true, 99, 98, false, 0, 28) == WIDGET_REJECT);
    for (int features = 0; features < 8; features++) {
        assert(!widget_pickable(2, features));
        assert(widget_pickable(3, features) == !(features & 2));
        unsigned menu = widget_menu(0, 1, 8, true, true, features);
        assert(!!(menu & WIDGET_CONFIGURE) == !!(features & 1));
        for (int sdk = 26; sdk <= 36; ++sdk) {
            bool skip = sdk >= 31 && (features & 5) == 5;
            assert(widget_binding(271, true, 7, 7, true, features, sdk) ==
                   (skip ? WIDGET_ATTACH : WIDGET_PROMPT));
            assert(widget_binding(271, true, 7, 7, false, features, sdk) == WIDGET_ATTACH);
            assert(widget_binding(272, true, 7, 7, true, features, sdk) == WIDGET_ATTACH);
        }
    }
    for (int restore = 0; restore <= 1; ++restore)
        for (int ready = 0; ready <= 1; ++ready) {
            assert(widget_photo_finish(restore, false, true, ready) == PHOTO_DISCARD);
            assert(widget_photo_finish(restore, true, false, ready) == PHOTO_DISCARD);
            enum widget_photo_action expected = restore ? (ready ? PHOTO_DISPLAY : PHOTO_PLACEHOLDER)
                                                        : (ready ? PHOTO_COMMIT : PHOTO_LOAD_ERROR);
            assert(widget_photo_finish(restore, true, true, ready) == expected);
        }
}

static void decoration(void) {
    struct widget_style s = widget_style(LK_ORIGINAL, 50, 3, 2.5f);
    assert(!s.frame && !s.padding && !s.inset && s.curve == 1);
    s = widget_style(LK_BARE, 50, 3, 2.5f);
    assert(!s.frame && !s.padding && !s.inset && s.curve == .5f);
    s = widget_style(LK_GLASS, 75, 3, 2.5f);
    assert(s.frame && s.padding == 8 && s.inset == 3 && s.curve == .75f);
    struct widget_size size = widget_content(5, 100, s.inset);
    assert(size.width == 1 && size.height == 94);
    struct widget_view v = {10, 20, 64, 72, 40, 1.25f};
    float out[WIDGET_OUTLINE];
    widget_outline(v, (struct widget_cells){0, 0, 2, 2}, out);
    assert(out[0] == 16 && out[1] == 26 && out[2] == 132 && out[3] == 158);
    assert(out[4] == 74 && out[5] == 92 && out[6] == 3 && out[7] == 23);
    assert(out[8] == 10 && out[9] == 8);
}

static void hosted_frames(void) {
    struct widget_host host = {};
    struct widget_slot_sample slots[] = {{10, 2, 3, -.5f, 10}, {42, 34, 0, 80, 25}};
    float plan[64] = {};
    for (int i = 0; i < 2; ++i) {
        float *p = plan + slots[i].at;
        p[0] = 105;
        p[1] = 201;
        p[2] = 5;
        p[3] = 101;
        p[8] = p[9] = 1;
    }
    assert(widget_frames(&host, plan, 64, slots, 3, 0) == 0xffff);
    assert(host.content[0].width == 1 && host.content[0].height == 95);
    assert(host.content[1].width == 5 && host.content[1].height == 101);
    assert(!widget_frames(&host, plan, 64, slots, 3, 3));
    const unsigned fields[] = {WH_SIZE, WH_SIZE, WH_SIZE, WH_SIZE, WH_PIVOT,
        WH_PIVOT, WH_ROTATION, WH_TILT, WH_SCALE, WH_ALPHA};
    for (int i = 0; i < 2; ++i) {
        for (int k = 0; k < 10; ++k) {
            plan[slots[i].at + k] += .25f;
            assert(widget_frames(&host, plan, 64, slots, 3, 3) == fields[k] << (8 * i));
            assert(!widget_frames(&host, plan, 64, slots, 3, 3));
        }
        for (int k = 0; k < 3; ++k) {
            plan[slots[i].pose + k] = -.125f;
            assert(widget_frames(&host, plan, 64, slots, 3, 3) == (unsigned)WH_POSE << (8 * i));
            plan[slots[i].pose + k] = 0;
            assert(widget_frames(&host, plan, 64, slots, 3, 3) == (unsigned)WH_POSE << (8 * i));
        }
    }
    slots[0].x += .25f;
    slots[1].y -= .75f;
    slots[1].inset = 1;
    assert(widget_frames(&host, plan, 64, slots, 3, 3) == (WH_POSITION | ((WH_POSITION | WH_SIZE) << 8)));
    assert(host.content[1].width == 3 && host.content[1].height == 99);
    // Replacement or re-entry must replay even an identical pose.
    assert(widget_frames(&host, plan, 64, slots, 3, 2) == WH_ALL);
    assert(widget_frames(&host, plan, 64, slots, 2, 0) == WH_ALL << 8);
    slots[0].at = -1;
    slots[1].pose = 62;
    assert(!widget_frames(&host, plan, 64, slots, 3, 0));
}

static void tile_rendering(void) {
    float a[TILE_FLOATS];
    int32_t paint[TILE_WORDS];
    constexpr uint32_t gradients[] = {0xff9a334c, 0xff393254, 0xff186744, 0xff2671c2};
    widget_tile(176, 188, 2, 100, 4, a);
    assert(a[TILE_X] == 88 && a[TILE_RADIUS] == 88 && a[TILE_ELLIPSIS] == a[TILE_BODY] + 1);
    for (int id = WIDGET_TODAY; id >= WIDGET_WEATHER; --id) {
        widget_tile_paint(id, LK_ORIGINAL, false, 0, a, paint);
        assert((uint32_t)paint[TILE_START] == gradients[WIDGET_TODAY-id]);
        assert((uint32_t)paint[TILE_END] == 0xff161b2b && paint[TILE_INK] == -1);
        assert(paint[TILE_COUNT] == 3 && paint[TILE_BOLD] == 1);
    }
    widget_tile_paint(WIDGET_ZONE, LK_MATTE, false, 0, a, paint);
    assert(!paint[TILE_START] && !paint[TILE_END] && (uint32_t)paint[TILE_INK] == 0xff17171a);
    widget_tile_paint(WIDGET_ZONE, LK_GLASS, true, 0, a, paint);
    assert(paint[TILE_INK] == -1);
    widget_tile_paint(WIDGET_ZONE, LK_ORIGINAL, true, 0xff123457, a, paint);
    assert((uint32_t)paint[TILE_INK] == 0xff123457);

    // Use the actual resized font metrics. Subsequent narrow values must
    // recover their original size without requiring a new layout.
    float base = a[TILE_BASE_SIZE];
    a[TILE_MEASURED] = 2 * a[TILE_BODY];
    assert(widget_tile_fit(a));
    assert(fabsf(a[TILE_SIZE + 1] - base * .5f) < .0001f);
    for (int i = 0; i < TILE_LINES; ++i) {
        a[TILE_METRICS + 2*i] = -10 - 2*i;
        a[TILE_METRICS + 2*i + 1] = 2;
    }
    assert(!widget_tile_fit(a));
    for (int i = 0; i < TILE_LINES; ++i)
        assert(a[TILE_BASELINE + i] == a[TILE_CENTER + i] + (4 + i));
    a[TILE_MEASURED] = a[TILE_BODY];
    assert(widget_tile_fit(a) && a[TILE_SIZE + 1] == base);
    assert(!widget_tile_fit(a));
    widget_tile(176, 187, 2, 100, 1, a);
    widget_tile_paint(WIDGET_TODAY, LK_ORIGINAL, true, 0, a, paint);
    assert(paint[TILE_COUNT] == 2 && a[TILE_RADIUS] == 0 && !a[TILE_MEASURED]);
}

static void setup_plans(void) {
    const int ids[] = {-1,-2,-10,-11,-12,-13,98,0};
    const int zoom[] = {80,100,118,140}, pad[] = {-1,0,4,8,12,16};
    int32_t plans[2 * WS_WORDS] = {};
    LookValues look = {[LK_FRAME]=7};
    for (int n=0; n<8192; ++n) {
        int i = n & 1, id = ids[(n>>1)&7], shape = (n>>4)%7;
        int mode = n%13, inset = (n>>7)%21 - 2;
        bool active = n&64, fit = n&32, locked = n&128;
        float d = .875f + (n%24)*.125f;
        int a = LK_OFFSET + (LK_LEFT+i)*LK_STRIDE;
        look[LK_OFFSET] = mode;
        look[LK_CURVE+LK_OFFSET] = 63;
        look[a] = n&16 ? -1 : mode;
        look[a+LK_CURVE] = 82;
        int32_t *p = plans+i*WS_WORDS, other[WS_WORDS];
        memcpy(other,plans+(1-i)*WS_WORDS,sizeof other);
        int size = n%5 == 4 ? 77 : zoom[n%4];
        int inputs[] = {id,active,shape,inset,size,locked,fit};
        memcpy(p,inputs,sizeof inputs);
        widget_setup(look,d,1u<<i,plans);
        assert(!memcmp(other,plans+(1-i)*WS_WORDS,sizeof other));
        bool frame = mode!=LK_ORIGINAL && mode!=LK_BARE;
        int flags = frame | (shape!=1 ? 2 : 0) | (active && locked ? 4 : 0) |
            (active && id==-2 && fit ? 8 : 0) | (id==-11 ? 16 : 0) | (id==-13 ? 32 : 0) |
            (id<=-10 && id>=-13 ? 64 : 0) | (active && id==-2 ? 128 : 0) | (active ? 256 : 0);
        float curve = mode==LK_ORIGINAL ? 1 : (n&16 ? 63 : 82)*.01f;
        if (shape) curve = shape==1 ? 0 : shape==2 ? .09f/.19f : shape==3 ? .27f/.19f : .5f/.19f;
        int dp = inset<0 ? (frame ? 7 : 0) : inset>16 ? 16 : inset;
        assert(p[0]==flags && !memcmp(&curve,p+1,sizeof curve));
        assert(p[2]==dp && p[3]==(int)floor(dp*d+.5));
        assert(p[4]==(size==77 ? 0 : n%4) && !memcmp(p+5,zoom,sizeof zoom));
        assert(p[9]==(shape>4 ? 0 : shape));
        for(int k=0;k<5;k++) assert(p[10+k]==k);
        int selected=0;
        for(int k=0;k<6;k++) if (pad[k]==inset) selected=k;
        assert(p[15]==selected && !memcmp(p+16,pad,sizeof pad));
        struct widget_size s = widget_bind_content(85,13,mode,7,inset);
        assert(s.width==85-2*dp && s.height==(dp>=6 ? 1 : 13-2*dp));
    }
    assert(!widget_bind_content(0,1,0,0,0).width);
    for (unsigned n=0; n<4096; ++n) {
        int left=ids[n&7], right=ids[(n>>3)&7];
        int plan=widget_restore_plan(left,right,(n>>6)&3,(n>>8)&3,(n>>10)&3);
        for (int i=0;i<2;++i) for(int safe=0;safe<2;++safe) {
            int id=i ? right : left;
            bool attached=n&(64<<i), failed=n&(256<<i);
            int expected=id<=-10 && id>=-13 ? (attached ? 6 : 5) :
                (int)widget_restore(i,id,attached,failed,safe ? 3 : (n>>10)&3);
            assert(((plan>>(8*i+4*safe))&15)==expected);
        }
    }
}

static void grips(void) {
    for (int n=0; n<1024; ++n) {
        struct widget_view v={-15,73,1+n%131,1+n%113,n%64,1+(n%12)*.25f};
        struct widget_cells cells={2,1,n%5,1+n%4};
        float b[WIDGET_OUTLINE], p[WIDGET_GRIPS];
        widget_outline(v,cells,b);
        widget_grips(v,cells,p);
        float side=fminf(b[2]-b[0],b[3]-b[1]);
        if (side<=0) { assert(p[4]<0); continue; }
        float scale=fminf(1,side/(5*b[8]));
        assert(!memcmp(p,b,4*sizeof(float)) && p[4]==b[6]);
        assert(p[5]==fminf(b[7],1.5f*b[8]*scale) && p[6]==b[8]*scale && p[7]==b[9]*scale);
        int at=8;
        for (int y=0;y<3;++y) for (int x=0;x<3;++x) {
            if (x==1 && y==1) continue;
            assert(p[at++]==b[x==1 ? 4 : x]);
            assert(p[at++]==b[y==1 ? 5 : y+1]);
        }
        assert(at==WIDGET_GRIPS);
    }
}

static void boards(void) {
    int32_t values[]={6,31,31,1385}, p[BOARD_WORDS+1];
    for(int w=50;w<=980;w+=57) for(int h=45;h<=870;h+=61)
    for(int kind=WIDGET_WORLD;kind>=WIDGET_LAST;--kind) {
        p[BOARD_WORDS]=42;
        int n=widget_board(kind,w,h,1.75f,140,8,values,p);
        assert(n>0 && n<=BOARD_WORDS && n%BOARD_STRIDE==0 && p[BOARD_WORDS]==42);
        int actions=0, today=0;
        for(int i=0;i<n;i+=BOARD_STRIDE) {
            assert(p[i]>=BW_TEXT && p[i]<=BW_PILL);
            assert(p[i+1]>=0 && p[i+1]<40);
            assert(p[i+2]>=0 && p[i+2]<=w && p[i+3]>=0 && p[i+3]<=h);
            actions+=p[i]==BW_ACTION;
            today+=p[i]==BW_DISK;
        }
        if(kind==WIDGET_WORLD) assert(actions==4 && today>=8);
        if(kind==WIDGET_WEEK) assert(n==(1+7+7+1)*BOARD_STRIDE);
        if(kind==WIDGET_WEEK || kind==WIDGET_CALENDAR) assert(today==1);
    }
    assert(widget_board(WIDGET_APPS,310,160,1,100,20,values,p)==8*BOARD_STRIDE);
    assert(widget_board(WIDGET_APPS,160,160,1,100,20,values,p)==4*BOARD_STRIDE);
    assert(widget_board(WIDGET_APPS,160,160,1,100,0,values,p)==BOARD_STRIDE);
}
int main(void) {
    boards();
    setup_plans();
    grips();
    tile_rendering();
    for (int id=WIDGET_LAST;id<=WIDGET_TODAY;id++) {
        auto initial=widget_requests(3,0,0,id,id);
        assert(initial.cells[0].w==2 && initial.cells[1].col==2);
        assert(widget_restore(0,id,false,false,0)==WIDGET_KEEP);
        assert(widget_commit((int[4]){id,id,0,0},0,-1,3,WV_REMOVE)&WIDGET_CLEAR_CELLS);
    }
    for (int w=1;w<1100;w+=23) for (int h=1;h<1200;h+=53) for (int shape=-1;shape<6;shape++) {
        float a[TILE_FLOATS];
        widget_tile(w,h,2,140,shape,a);
        assert(a[1]<a[2] && a[2]<a[3] && a[3]<h);
        assert(a[7]>0 && a[7]<=w && a[8]>=0 && a[8]<=fminf(w,h)*.5f);
        if(w<176 || h<188) assert(a[6]==0);
    }
    hosted_frames();
    host_inventory();
    activity_results();
    decoration();
    requests();
    editor();
    toolbar();
    picker();
    picker_changes();
    struct photo_size landscape = widget_photo_size(4032, 3024), portrait = widget_photo_size(3024, 4032);
    assert(landscape.width == 1280 && landscape.height == 960 && landscape.sample == 4);
    assert(portrait.width == 960 && portrait.height == 1280 && portrait.sample == 4);
    assert(widget_photo_size(0, 200).sample == 0 && widget_photo_size(-1, -1).width == 0);
    assert(widget_photo_size(200, 17).width == 200 && widget_photo_size(200, 17).height == 17);
    assert(widget_photo_size(1280, 1280).sample == 1 && widget_photo_size(1281, 1280).sample == 2);
    assert(widget_photo_size(1, INT32_MAX).width == 1);
    assert(widget_photo_size(INT32_MAX, INT32_MAX).height == 1280);
    widget_edits();
    float dial[DIAL_FLOATS], month[MONTH_FLOATS], pose[3];
    for (int icon = 0; icon < 2; ++icon) {
        clock_dial(icon, dial);
        for (int i = 0; i < 240; i += 4) {
            float r = hypotf(dial[i], dial[i + 1]);
            float length = r - hypotf(dial[i + 2], dial[i + 3]);
            assert(fabsf(length - (icon ? (i < 48 ? .06f : .038f) : .07f)) < 1e-5f);
            assert(r >= .442f && r <= .951f);
        }
        assert(fabsf(dial[244] - (icon ? .28f : .73f)) < .001f);
        assert(fabsf(dial[244] + dial[263]) < .001f);
    }
    for (int offset = 0; offset < 7; ++offset) {
        for (int days = 28; days <= 31; ++days) {
            assert(month_layout(offset, days, 82, 25, 23, month));
            float radius = month[MONTH_FLOATS - 1];
            assert(radius > 0 && radius <= 30);
            for (int i = 0; i < days; ++i) {
                int at = 14 + i * 2;
                assert(month[at] == month[2 * ((offset + i) % 7)]);
                assert(month[at + 1] > month[1] && month[at + 1] < 457);
                if (i >= 7)
                    assert(month[at + 1] - month[at - 13] >= 2 * radius);
            }
        }
    }
    assert(!month_layout(7, 31, 82, 25, 23, month));
    assert(!month_layout(3, 32, 82, 25, 23, month));
    for (int i = -3; i < 150; ++i) {
        edit_pose(i, i < 0, -1, pose);
        assert(pose[0] == 0 && pose[1] == 0 && pose[2] == 0);
        edit_pose(i, i < 0, 0, pose);
        assert(pose[0] == 0 && pose[1] == (i < 0 ? 1.f : 1.2f) && pose[2] == (i < 0 ? -.4f : -1.5f));
        edit_pose(i, i < 0, INT64_MAX, pose);
        assert(fabsf(pose[0]) <= 1.2f && fabsf(pose[1]) <= 1.2f && fabsf(pose[2]) <= 1.5f);
    }
    puts("Widget placement, editing, picker, photo orientation, dials, month and edit motion passed.");
}
