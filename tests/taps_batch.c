// SPDX-License-Identifier: GPL-3.0-only
#include "library.h"
#include "shelf.h"
#include "sections.h"
#include <assert.h>
#include <stdio.h>

// Compare the ordered UI operations to the original Android bit tests.
static void check(int plan, int flags) {
    if (flags <= 0) {
        assert(plan == flags);
        return;
    }
    int op = plan & 255;
    assert((op > 1 && (op & 1)) == !!(flags & 2));
    assert((op >= 3) == !!(flags & (2 | 16)));
    assert((op > 1 && op < 6) == !!(flags & 4));
    assert((op >= 6) == !!(flags & 32));
    assert(!!(plan & 512) == !!(flags & 64));
    assert((plan >= 256) == !!(flags & 8));
}

static void pulls(void) {
    for (int target = 0; target <= 3; ++target)
    for (int tracked = 0; tracked <= 1; ++tracked)
    for (int dy = -210; dy <= 210; ++dy)
    for (int end = 1; end <= 5; end += 2)
    for (int reduced = 0; reduced <= 1; ++reduced) {
        struct shelf_hit hit = {.closing = target == 1, .listing = target == 3,
            .results = true, .bar_bottom = target == 0 ? 21 : 20};
        struct shelf_edge ref = {}, e = {};
        int owner = shelf_begin(&e, hit, 10, 20);
        assert(owner == ((int[]){0, -1, 1, 2})[target]);
        shelf_touch(&ref, (struct shelf_input){.target = target, .x = 10, .y = 20});
        struct shelf_input in = {.action = SHELF_MOVE, .x = 10, .y = 50,
            .can_scroll = tracked, .slop = 8, .pull_distance = 100};
        float out[4];
        if (tracked) {
            check(shelf_drag(&e, in, false, 20, out), shelf_touch(&ref, in).actions);
            if (target < 2) continue;
            in.y = 20;
            shelf_touch(&ref, in);
        }
        in.y = 20 + dy;
        in.can_scroll = false;
        struct shelf_effect r = shelf_touch(&ref, in);
        check(shelf_drag(&e, in, tracked, 20, out), r.actions);
        if (r.actions > 0 && (r.actions & 4)) assert(out[0] == r.shift);
        if (r.actions > 0 && (r.actions & 8)) {
            assert(out[1] == r.preview && out[2] == (r.preview > 0 ? 0 : 8));
            assert(out[3] == 1 - r.preview);
        }
        in.action = end;
        in.reduced = reduced;
        in.opacity = r.preview;
        check(shelf_decide(shelf_touch(&e, in).actions), shelf_touch(&ref, in).actions);
    }
}

int main(void) {
    pulls();
    int32_t layout[LIB_PROFILE];
    library_profile((struct library_screen){.density = 2}, false, false, layout);
    for (int q = 0; q < 2; ++q) {
        int state = q ? 74 : 69;
        assert(layout[state] == (q ? 0 : 8));
        assert(layout[state + 1] == (q ? 64 : 24));
        assert(layout[state + 2] == (q ? 8 : 0));
        assert(layout[state + 3] == (q ? 4 : 0));
        assert(layout[state + 4] == (q ? 0 : 4));
    }
    for (int last = -1; last < 8; ++last)
    for (int action = 0; action <= 5; ++action)
    for (int y = -3; y <= 110; ++y) {
        int hit = sections_touch(action, y, 12.75f, 8, last, 12, 14);
        int64_t p = library_rail_action(hit, last);
        assert((p < 0) == (hit == -1));
        if (p < 0) continue;
        assert((int)p == (hit >= 0 ? hit : hit == -3 ? -1 : last));
        assert((p >> 32) == (hit >= 0));
    }
    puts("Shelf gesture and rail plans passed");
}
