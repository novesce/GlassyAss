// SPDX-License-Identifier: GPL-3.0-only
#include "widgets.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void widget_edits(void) {
    // Previously the whole center of a narrow tile belonged to its left grip.
    for (int size = 20; size <= 100; size += 4) {
        float edge = size * .5f;
        assert(widget_grip(0, 0, size, size, 22) == WIDGET_MOVE);
        assert(widget_grip(-edge, 0, size, size, 22) == WIDGET_LEFT);
        assert(widget_grip(edge, 0, size, size, 22) == WIDGET_RIGHT);
        assert(widget_grip(0, -edge, size, size, 22) == WIDGET_TOP);
        assert(widget_grip(0, edge, size, size, 22) == WIDGET_BOTTOM);
        assert(widget_grip(edge + 24, 0, size, size, 22) == WIDGET_MOVE);
    }
    struct grid g = {.cols = 4, .rows = 4, .capacity = 16, .cell_w = 64, .cell_h = 72,
                     .widgets = BOTH_WIDGETS};
    struct widget_cells start = {1, 1, 2, 2};
    struct widget_cells r = widget_drag(&g, start, WIDGET_MOVE, -32, 36);
    assert(r.col == 0 && r.row == 2 && r.w == 2 && r.h == 2);
    r = widget_drag(&g, start, WIDGET_MOVE, 31, -35);
    assert(r.col == 1 && r.row == 1);
    // Growing to 4x4 would otherwise cause the fitter to shorten the
    // untouched dimension or move the edge opposite the user's finger.
    start = (struct widget_cells){1, 0, 3, 4};
    r = widget_drag(&g, start, WIDGET_LEFT, -64, 0);
    assert(r.col == 1 && r.w == 3 && r.h == 4);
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
                    for (int handle = WIDGET_MOVE; handle <= WIDGET_BOTTOM; ++handle)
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
    assert(widget_select(&e, fit, v, 132, 26) < 0); // exclusive right
    assert(widget_select(&e, fit, v, 16, 26) == 0);
    assert(widget_select(&e, fit, v, 145, 92) == 0 && e.handle == WIDGET_RIGHT);
    assert(widget_select(&e, fit, v, 202, 92) == 1 && e.handle == WIDGET_MOVE);
    assert(!widget_change(&e, fit, WIDGET_DRAG, 0, &g, -31, 0));
    assert(widget_change(&e, fit, WIDGET_DRAG, 0, &g, -64, 0));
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

static void picker(void) {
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

int main(void) {
    requests();
    editor();
    toolbar();
    picker();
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
