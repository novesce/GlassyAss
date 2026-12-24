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

int main(void) {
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
    puts("Widget photos, dragging, resize grips, clock faces, calendar alignment and edit animation passed.");
}
