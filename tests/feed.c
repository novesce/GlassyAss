// SPDX-License-Identifier: GPL-3.0-only
#include "feed.h"
#include <assert.h>
#include <stdio.h>

static void transitions(int cols, int clock, bool reduced) {
    struct feed f = {cols, clock, FEED_VIEW};
    unsigned show = feed_step(&f, FEED_SHOW, reduced);
    assert(show & FEED_RENDER);
    struct feed_metrics m = {48, 80, 45.01f, 160, 0};
    struct feed_plan p = feed_plan(f, FEED_SHOW, show, m);
    assert(p.bar == 48 && !p.duration && p.clock_max == 46);
    assert(p.fill == 0x33efefef && p.shade == 0xa00c0c0c);
    assert((p.flags & FEED_DISMISSIBLE) && !(p.flags & FEED_CONTROLS));
    assert(!!(p.flags & FEED_APPS) == !!cols && !!(p.flags & FEED_WIDE) == (cols == 4));
    assert(!!(p.flags & FEED_TIME) == clock && !!(p.flags & FEED_OFFER_CLOCK) == !clock);
    assert(!!(show & FEED_EMPTY) == (!cols && !clock));
    assert(!!(show & FEED_WRAP) == (cols == 4 && clock));
    assert(!feed_step(&f, FEED_BACK, reduced));
    assert(!feed_step(&f, FEED_PICK, reduced));
    unsigned edit = feed_step(&f, FEED_BEGIN, reduced);
    assert((edit & FEED_TOP) && !(edit & FEED_EMPTY) && f.mode == FEED_EDIT);
    assert(!!(edit & FEED_FADE_IN) == !reduced);
    m.night = 1;
    m.clock = 1;
    p = feed_plan(f, FEED_BEGIN, edit, m);
    assert(p.duration == (reduced ? 0 : 100) && p.bar == 80 && !p.clock_max);
    assert((p.flags & FEED_CONTROLS) && p.fill == 0x40868587);
    assert(!feed_step(&f, FEED_BEGIN, reduced));
    assert(feed_step(&f, FEED_PICK, reduced) == FEED_OPEN);
    assert(!feed_step(&f, FEED_PICK, reduced));
    assert(f.mode == FEED_PICKER);
    p = feed_plan(f, FEED_PICK, FEED_OPEN, m);
    assert(!(p.flags & FEED_DISMISSIBLE) && (p.flags & FEED_CONTROLS));
    unsigned cancel = feed_step(&f, FEED_BACK, reduced);
    assert((cancel & FEED_HIDE) && !(cancel & FEED_SAVE));
    assert(f.mode == FEED_EDIT && f.columns == cols && f.clock == clock);
    for (int event = FEED_TWO; event <= FEED_CLOCK; ++event) {
        assert(feed_step(&f, FEED_PICK, reduced) == FEED_OPEN);
        unsigned chosen = feed_step(&f, event, reduced);
        assert((chosen & FEED_HIDE) && (chosen & FEED_RENDER) && (chosen & FEED_SAVE));
        assert(f.mode == FEED_EDIT && f.columns == (event == FEED_TWO ? 2 : 4));
        assert(f.clock == (clock || event == FEED_CLOCK));
        assert(!!(chosen & FEED_WRAP) == (f.columns == 4 && f.clock));
    }
    assert(feed_step(&f, FEED_CLEAR_APPS, reduced) & FEED_SAVE);
    assert(!f.columns && f.clock);
    assert(!(feed_step(&f, FEED_CLEAR_CLOCK, reduced) & FEED_EMPTY));
    unsigned done = feed_step(&f, FEED_BACK, reduced);
    assert(f.mode == FEED_VIEW && (done & FEED_EMPTY) && !(done & FEED_SAVE));
    assert(!!(done & FEED_FADE_OUT) == !reduced);
    assert(feed_plan(f, FEED_BACK, done, m).duration == (reduced ? 0 : 100));
    feed_step(&f, FEED_BEGIN, reduced);
    feed_step(&f, FEED_PICK, reduced);
    assert(feed_step(&f, FEED_RESET, reduced) == (FEED_HIDE | FEED_TOP));
    assert(f.mode == FEED_VIEW && !feed_step(&f, FEED_CLOCK, reduced));
    p = feed_plan(f, FEED_RESET, FEED_HIDE | FEED_TOP, m);
    assert((p.flags & FEED_IMMEDIATE) && (p.flags & FEED_DISMISSIBLE) && !(p.flags & FEED_CONTROLS));
}

int main(void) {
    for (int i = 0; i <= 4; i += 2)
        for (int clock = 0; clock < 2; ++clock)
            for (int reduced = 0; reduced < 2; ++reduced)
                transitions(i, clock, reduced);
    struct feed bad = {.columns = -1};
    feed_step(&bad, FEED_SHOW, false);
    assert(bad.columns == 4);
    assert(feed_tiles(0, 8, nullptr, 0).clock_target == FEED_ALARMS);
    uint8_t apps[] = {FEED_OTHER, FEED_BLOCKED, FEED_OTHER, FEED_AVAILABLE, FEED_AVAILABLE};
    assert(feed_tiles(8, 4, apps, 1).clock_target == FEED_ALARMS);
    assert(feed_tiles(1, 4, apps, 3).clock_target == FEED_SEARCH);
    for (int cap = 4; cap <= 8; cap += 4)
        for (int n = 0; n <= 16; ++n) {
            struct feed_tiles t = feed_tiles(n, cap, apps, 5);
            assert(t.count == (n > cap ? cap : n) && t.clock_target == 3);
        }
    puts("Feed edit, picker, dismissal, row wrapping, suggestion limits and clock routing passed.");
}
