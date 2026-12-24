// SPDX-License-Identifier: GPL-3.0-only
#include "shelf.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static struct shelf_effect touch(struct shelf_edge *e, int action, int target,
                                 float x, float y, bool scroll, float opacity, bool reduced) {
    return shelf_touch(e, (struct shelf_input){action, target, x, y, scroll, reduced, 8, 100, opacity});
}

static void down(struct shelf_edge *e, int target) {
    assert(touch(e, SHELF_DOWN, target, 0, 10, false, 0, false).actions == SHELF_TRACK);
}

static struct shelf_effect move(struct shelf_edge *e, float y, bool scroll) {
    return touch(e, SHELF_MOVE, 0, 0, y, scroll, 0, false);
}

static int end(struct shelf_edge *e, int action, float opacity, bool reduced) {
    return touch(e, action, 0, 0, 0, false, opacity, reduced).actions;
}

static void arbitration(void) {
    struct shelf_edge e = {0};
    assert(touch(&e, SHELF_DOWN, SHELF_BLOCK, 0, 0, false, 0, false).actions == SHELF_CONSUME);
    assert(move(&e, 150, false).actions == SHELF_CONSUME);
    assert(end(&e, SHELF_UP, 1, false) == SHELF_CONSUME);
    assert(touch(&e, SHELF_DOWN, SHELF_NONE, 0, 0, false, 0, false).actions == SHELF_PASS);
    assert(move(&e, 150, false).actions == SHELF_PASS);
    down(&e, SHELF_GROUPS);
    assert(move(&e, 18, false).actions == SHELF_PASS);
    assert(touch(&e, SHELF_MOVE, 0, 40, 50, false, 0, false).actions == SHELF_PASS);
    assert(end(&e, SHELF_UP, 0, false) == SHELF_PASS);

    down(&e, SHELF_GROUPS);
    assert(move(&e, 100, true).actions == SHELF_TRACK);
    assert(move(&e, 100, false).actions == SHELF_TRACK);
    struct shelf_effect r = move(&e, 102, false);
    assert(r.shift == 1 && r.actions == (SHELF_CONSUME | SHELF_CANCEL_CHILD | SHELF_TRANSLATE));
    r = move(&e, 300, false);
    assert(r.shift == 100 && !(r.actions & (SHELF_PREVIEW | SHELF_CANCEL_CHILD)));
    assert(!(end(&e, SHELF_UP, 1, false) & SHELF_OPEN));
}

static void preview(void) {
    struct shelf_edge e = {0};
    down(&e, SHELF_GROUPS);
    struct shelf_effect r = move(&e, 117, false);
    assert(r.shift == 49.5f && r.preview == 0 && (r.actions & SHELF_PREVIEW));
    r = move(&e, 168, false);
    assert(r.shift == 75 && fabsf(r.preview - .51f) < 1e-6f);
    r = move(&e, 8, true);
    assert(!r.shift && !r.preview && !(r.actions & SHELF_CANCEL_CHILD));
    assert(move(&e, 220, false).preview == 1);
    int flags = end(&e, SHELF_UP, 1, false);
    assert((flags & SHELF_OPEN) && (flags & SHELF_SPRING) && !(flags & SHELF_CANCEL_CHILD));
    assert(shelf_rebound(&e, 0, true) == 101);
    float shifted = shelf_rebound(&e, 100000000, true);
    assert(shifted > 58 && shifted < 60);
    down(&e, SHELF_GROUPS);
    assert(move(&e, 20, false).shift == shifted + 1);
    assert(!(end(&e, SHELF_UP, 0, false) & SHELF_OPEN));
    assert(shelf_rebound(&e, 1000000000, true) == 0);

    down(&e, SHELF_GROUPS);
    move(&e, 200, false);
    flags = end(&e, SHELF_UP, 1, true);
    assert((flags & SHELF_OPEN) && !(flags & SHELF_SPRING) && e.shift == 0);
    down(&e, SHELF_GROUPS);
    move(&e, 200, false);
    flags = end(&e, SHELF_CANCEL, 1, false);
    assert(!(flags & SHELF_OPEN) && (flags & SHELF_PREVIEW));
    assert(shelf_rebound(&e, 0, false) == 0);
}

static void list_and_cancel(void) {
    struct shelf_edge e = {0};
    down(&e, SHELF_LIST);
    struct shelf_effect r = move(&e, 200, false);
    assert(r.shift == 91 && !(r.actions & SHELF_PREVIEW));
    assert(!(end(&e, SHELF_UP, 1, false) & (SHELF_OPEN | SHELF_PREVIEW)));
    shelf_reset(&e);
    assert(!e.shift && !shelf_rebound(&e, 0, true));
    down(&e, SHELF_LIST);
    r = move(&e, -40, false);
    assert(r.shift == -21 && (r.actions & SHELF_CANCEL_CHILD));
    assert(move(&e, 15, true).shift == 0);
    assert(move(&e, -40, false).shift == -21);
    int flags = end(&e, SHELF_POINTER_DOWN, 1, false);
    assert(!(flags & SHELF_CANCEL_CHILD) && (flags & SHELF_SPRING));
    assert(shelf_rebound(&e, 20000000, true) < 0);
    assert(move(&e, 150, false).actions == SHELF_CONSUME);
    shelf_reset(&e);
    assert(end(&e, SHELF_UP, 1, false) == SHELF_CONSUME);
    down(&e, SHELF_GROUPS);
    flags = end(&e, SHELF_POINTER_DOWN, 1, false);
    assert((flags & SHELF_CANCEL_CHILD) && !(flags & SHELF_OPEN));
    down(&e, SHELF_LIST);
    assert(move(&e, 18.5f, false).shift == .25f);
    assert(!(end(&e, SHELF_UP, 0, false) & SHELF_SPRING));
    down(&e, SHELF_LIST);
    assert(move(&e, 19, false).shift == .5f);
    assert(end(&e, SHELF_UP, 0, false) & SHELF_SPRING);
}

static void search(void) {
    struct shelf_search f = shelf_search_frame(true, .5f, 0, .5f, 301, 301, 51, 100, 12, true);
    assert(f.width == 276 && f.hint_x == -56 && f.mode == .5f && f.body == .75f);
    f = shelf_search_frame(false, .5f, f.mode, f.body, f.width, 301, 51, 100, 12, false);
    assert(f.width == 288 && f.hint_x == 78 && f.mode == .25f && f.body == .375f);
    f = shelf_search_frame(false, 1, f.mode, f.body, f.width, 301, 51, 100, 12, false);
    assert(f.width == 301 && f.hint_x == 100 && f.mode == 0 && f.body == 0);
}

int main(void) {
    arbitration();
    preview();
    list_and_cancel();
    search();
    puts("shelf tests passed");
    return 0;
}
