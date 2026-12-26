// SPDX-License-Identifier: GPL-3.0-only
#include "find.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static struct find_input sample(int event, float x, float y) {
    return (struct find_input){.event = event, .pointer = 3, .slop = 8, .x = x, .y = y, .focused = true};
}

static void down(struct find_pull *p) {
    assert(find_touch(p, sample(FIND_DOWN, 20, 100)) == FIND_KEEP);
    assert(p->tracking && !p->dragging && !p->hidden && p->pull == 0);
}

static void threshold(void) {
    struct find_pull p = {};
    assert(find_touch(&p, sample(FIND_MOVE, 20, 150)) == FIND_KEEP);
    down(&p);
    assert(find_touch(&p, sample(FIND_MOVE, 20, 108)) == FIND_KEEP);
    assert(!p.dragging && p.pull == 8);
    assert(find_touch(&p, sample(FIND_MOVE, 36, 116)) == FIND_KEEP); // Axis tie.
    assert(!p.dragging);
    assert(find_touch(&p, sample(FIND_MOVE, 22, 115.75f)) == FIND_KEEP);
    assert(p.dragging && p.pull == 15.75f);
    assert(find_touch(&p, sample(FIND_MOVE, 90, 116)) == FIND_SHOW);
    assert(!p.tracking);
    assert(find_touch(&p, sample(FIND_MOVE, 20, 160)) == FIND_KEEP);

    // Losing window focus suppresses IME calls, not movement history.
    down(&p);
    struct find_input in = sample(FIND_MOVE, 20, 124);
    in.focused = false;
    assert(find_touch(&p, in) == FIND_KEEP && p.pull == 24);
    assert(find_touch(&p, sample(FIND_MOVE, 20, 119)) == FIND_SHOW);
}

static void scrolling(void) {
    struct find_pull p = {};
    down(&p);
    struct find_input in = sample(FIND_MOVE, 20, 90);
    assert(find_touch(&p, in) == FIND_KEEP); // Empty, non-scrollable list.
    in.has_text = true;
    assert(find_touch(&p, in) == FIND_HIDE);
    assert(find_touch(&p, in) == FIND_KEEP);
    down(&p);
    in.has_text = false;
    in.can_down = true;
    assert(find_touch(&p, in) == FIND_HIDE);

    down(&p);
    in = sample(FIND_MOVE, 20, 115);
    assert(find_touch(&p, in) == FIND_KEEP && p.pull == 15);
    in.can_up = true;
    in.y = 200;
    assert(find_touch(&p, in) == FIND_HIDE && p.pull == 0);
    in.y = 260;
    assert(find_touch(&p, in) == FIND_KEEP && p.pull == 0);
    // Only the distance past the top counts. A reversal spends that pull.
    in.can_up = false;
    in.y = 275;
    assert(find_touch(&p, in) == FIND_KEEP && p.pull == 15);
    in.y = 250;
    assert(find_touch(&p, in) == FIND_KEEP && p.pull == 0);
    in.y = 266;
    assert(find_touch(&p, in) == FIND_SHOW);
}

static void interruption(void) {
    struct find_pull p = {};
    struct find_input other = sample(FIND_MOVE, 20, 200);
    other.pointer = 4;
    down(&p);
    assert(find_touch(&p, other) == FIND_KEEP && p.last_y == 100);
    assert(find_touch(&p, sample(FIND_MOVE, 20, 116)) == FIND_SHOW);
    int stops[] = {FIND_POINTER_DOWN, FIND_UP, FIND_CANCEL};
    for (int i = 0; i < 3; ++i) {
        down(&p);
        assert(find_touch(&p, sample(FIND_MOVE, 20, 115)) == FIND_KEEP);
        assert(find_touch(&p, sample(stops[i], 20, 116)) == FIND_KEEP);
        assert(find_touch(&p, sample(FIND_MOVE, 20, 140)) == FIND_KEEP && !p.tracking);
    }
}

static void layout(void) {
    assert(find_focus(0, 184, 242) == 0);
    assert(find_focus(426, 184, 242) == 0);
    assert(find_focus(220, 184, 242) == 195);
    assert(find_focus(300, 184, 242) == 155);
    struct find_grid g = find_grid(6, 0, 0, 800, 400, false, 1.1875f);
    assert(g.columns == 4 && g.pitch == 102 && g.icon == 67 && g.cell_top == 17);
    assert(g.top == 12 && g.gap == 9 && g.label_width == 159);
    g = find_grid(0, 50, 56, 800, 400, true, 2);
    assert(g.columns == 1 && g.cell_top == -3 && g.top == 40 && g.label_width == 1);

    g = find_grid(4, 220, 128, 1081, 2250, false, 2);
    struct find_bounds b = {.surface_width = 1081, .left = 21, .right = 12, .surface_bottom = 60};
    struct find_margins m = find_margins(&g, b);
    assert(m.list == 68 && m.field == 84);
    b.padding_bottom = 60;
    b.inset_bottom = 300;
    m = find_margins(&g, b);
    assert(m.list == 68 && m.field == 72);
    b.padding_bottom = 600;
    assert(find_margins(&g, b).field == 70);
    b.width = 800;
    m = find_margins(&g, b);
    assert(m.list == 0 && m.field == 16);
    assert(find_hit(&g, 400, 84, 199.99f) == 291);
    assert(find_hit(&g, 400, 84, 200) == -1);
    assert(find_hit(&g, 0, 84, 0) == -1);
}

static void history(void) {
    struct find_grid g = find_grid(4, 100, 56, 400, 800, false, 1);
    struct find_history h = {};
    assert(find_chip(&h, &g, 200) == 0);
    assert(find_chip(&h, &g, 188) == 12 && h.used == 400);
    assert(find_chip(&h, &g, 110) == 0 && h.rows == 2);
    assert(find_chip(&h, &g, 130) == 12);
    assert(find_chip(&h, &g, 137) == -1);
    int widths[] = {200, 188, 110, 130, 137, 20};
    assert(find_chips(&g, widths, 6) == 4);
    assert(widths[0] == 0 && widths[1] == 12 && widths[2] == 0 && widths[3] == 12);
    assert(find_chips(&g, nullptr, 0) == 0);
}

static void arrivals(void) {
    struct find_display display = {};
    int ids[] = {70, 0, 9, 1, 19, 25, 10, 11};
    assert(find_changes(&display, ids, 3) == 15); // title and first three
    assert(find_changes(&display, ids, 8) == 0x1f0); // show more
    assert(find_changes(&display, ids, 9) == -1);
    assert(find_changes(&display, (int[]){11, 9, 70}, 3) == 0);
    assert(find_changes(&display, ids, 3) == 4); // only index 0 returns
    assert(find_changes(&display, nullptr, 0) == 0);
    assert(find_changes(&display, ids, 8) == 0x1ff);

    struct find_arrival a = find_arrival(0, 0);
    assert(a.delay_ms == 0 && a.alpha == 0 && a.translation == -50);
    a = find_arrival(4, .05f);
    assert(a.delay_ms == 200 && a.alpha == 0 && a.translation > -50);
    a = find_arrival(5, .5f);
    assert(a.delay_ms == 0 && fabsf(a.alpha - .9107143f) < 1e-6f && a.translation == -3.125f);
    a = find_arrival(6, .75f);
    assert(a.delay_ms == 50 && a.alpha == 1 && a.translation == .390625f);
    a = find_arrival(8, 1);
    assert(a.delay_ms == 150 && a.alpha == 1 && a.translation == 0);
}

int main(void) {
    threshold();
    scrolling();
    interruption();
    layout();
    history();
    arrivals();
    puts("find tests passed");
    return 0;
}
