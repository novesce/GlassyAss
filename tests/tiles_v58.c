// SPDX-License-Identifier: GPL-3.0-only
#include "widgets.h"
#include "feed.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// Replay the former Java event dispatch using the original native primitives.
static int reference(struct widget_editor *e, int *pointer, const struct widget_cells fitted[2],
                     const struct grid *g, struct widget_view v, int action, int arg,
                     int changed, float x, float y) {
    if (action < 0) {
        if (*pointer >= 0) return -1;
        return widget_change(e, fitted, action == -2 ? WIDGET_SWAP : WIDGET_RESIZE,
                             arg, g, 0, 0) ? 2 + e->selected : -1;
    }
    if (action == 0) {
        int old = e->selected;
        int slot = widget_select(e, fitted, v, x, y);
        if (slot < 0) return -1;
        *pointer = arg;
        return old == slot ? -1 : slot;
    }
    if (*pointer < 0) return -1;
    if (action == 3 || arg < 0) {
        *pointer = -1;
        return widget_change(e, fitted, WIDGET_CANCEL, 0, g, 0, 0) ? 2 + e->selected : -1;
    }
    bool up = action == 1 || (action == 6 && arg == changed);
    bool layout = (action == 2 || up) && widget_change(e, fitted, WIDGET_TRACK, 0, g, x, y);
    if (up) *pointer = -1;
    return layout ? 2 + e->selected : -1;
}

static void gestures(void) {
    const struct grid g = {.cols=4, .rows=4, .capacity=16, .cell_w=64, .cell_h=72, .widgets=3};
    const struct widget_view v = {10, 20, 64, 72, 40, 1};
    const struct widget_cells fit[][2] = {
        {{0,0,2,2}, {2,0,2,2}}, {{0,0,1,2}, {1,0,2,2}}
    };
    const struct { int act, arg, index, x, y, fit; } samples[] = {
        {0,7,0,-30,-40,0}, {2,0,0,144,65,0}, {0,7,0,202,92,0},
        {5,0,1,202,92,0}, {6,0,1,190,92,0}, {-2,0,0,0,0,0},
        {2,0,0,138,92,0}, {-1,3,0,0,0,1}, {3,0,0,0,0,1},
        {0,9,0,202,92,0}, {2,1,0,138,92,0}, {2,-1,0,0,0,1},
        {0,8,0,202,92,0}, {6,1,1,138,92,0}, {2,0,0,0,0,1},
        {0,4,0,75,92,1}, {1,0,0,130,192,1}, {-2,0,0,0,0,0}, {-1,2,0,0,0,0}
    };
    for (int slot = 0; slot < 2; ++slot) {
        struct widget_editor a, b;
        uint32_t initial[2];
        widget_begin(&a, fit[0], slot, initial);
        b = a;
        int pointer = -1;
        for (size_t i = 0; i < sizeof samples / sizeof *samples; ++i) {
            auto t = samples[i];
            int expect = reference(&a, &pointer, fit[t.fit], &g, v, t.act, t.arg, t.index, t.x, t.y);
            assert(widget_input(&b, fit[t.fit], &g, v, t.act, t.arg, t.index, t.x, t.y) == expect);
            assert(pointer == b.pointer && a.selected == b.selected);
            assert(!memcmp(&a.preview, &b.preview, sizeof a.preview));
            if (t.act == 3 || t.arg < 0) {
                assert(b.preview.cells[0].w == 2 && b.preview.cells[1].col == 2);
                assert(b.preview.priority == -slot);
            }
        }
    }
}

static void placement(void) {
    for (int i = 0; i < 2; ++i)
    for (int old = -2; old <= 2; ++old)
    for (int id = -2; id <= 2; ++id)
    for (int other = -2; other <= 2; ++other)
    for (unsigned mask = 0; mask < 4; ++mask)
    for (int op = -1; op <= 1; ++op) {
        int slots[] = {other, other, INT32_MAX, INT32_MAX};
        slots[i] = old;
        unsigned bit = 1u << i;
        unsigned next = op == 1 ? mask | bit : op == -1 ? mask & ~bit : mask;
        unsigned flags = widget_replace(i, old, id, other, mask, next);
        assert(widget_commit(slots, i, id, mask, op) == (flags | next << 4));
        assert(slots[i] == id && slots[1-i] == other);
        assert(slots[2+i] == INT32_MIN && slots[3-i] == INT32_MAX);
    }
}

static void clocks(void) {
    for (int code = 0; code < 729; ++code) {
        uint8_t apps[6];
        int available = -1, k = code;
        bool found = false;
        for (int i = 0; i < 6; ++i, k /= 3) {
            apps[i] = k % 3;
            found |= apps[i] != 0;
            if (apps[i] == 2 && available < 0) available = i;
        }
        struct feed_tiles old = feed_tiles(10, 4, apps, 6);
        struct feed_tiles now = feed_targets(10, 4, found, available);
        assert(old.clock_target == now.clock_target && now.count == 4);
        assert(now.clock_target == (available >= 0 ? available : found ? -2 : -1));
    }
}

int main(void) {
    struct widget_cells cells[2] = {};
    struct widget_view view = {};
    for (int bad = -1; bad <= 2; bad += 3) {
        struct widget_editor e = {.selected = bad};
        assert(widget_select(&e, cells, view, 0, 0) == -1);
        assert(widget_input(&e, cells, nullptr, view, WI_DOWN, 1, 0, 0, 0) == WI_IDLE);
        assert(!widget_change(&e, cells, WIDGET_CAPTURE, 0, nullptr, 0, 0));
    }
    gestures();
    placement();
    clocks();
    puts("Widget pointer, rollback, slot commit and clock selection parity passed.");
}
