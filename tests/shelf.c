// SPDX-License-Identifier: GPL-3.0-only
#include "shelf.h"
#include "power.h"
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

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
    struct shelf_edge e = {};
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
    struct shelf_edge e = {};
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
    struct shelf_edge e = {};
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

static void handoffs(void) {
    for (int target = SHELF_GROUPS; target <= SHELF_LIST; ++target)
        for (int sign = -1; sign <= 1; sign += 2) {
            struct shelf_edge full = {.shift = 4.5f};
            down(&full, target);
            assert(move(&full, 100, true).actions == SHELF_TRACK);
            struct shelf_edge skipped = full;
            for (int i = 0; i < 150; ++i)
                assert(move(&full, 100 + sign * (i % 40), true).actions == SHELF_TRACK);
            assert(move(&full, 99.75f, true).actions == SHELF_TRACK);
            assert(move(&full, 99.75f, false).actions == SHELF_TRACK);
            float y = 99.75f + sign * 17.5f;
            struct shelf_effect a = move(&full, y, false);
            struct shelf_effect b = shelf_handoff(&skipped, 99.75f, y);
            assert(a.actions == b.actions && a.shift == b.shift && !b.preview);
            assert(move(&full, y + 1, false).shift == move(&skipped, y + 1, false).shift);
            assert(end(&full, SHELF_UP, 1, false) == end(&skipped, SHELF_UP, 1, false));
            assert(shelf_rebound(&full, 10000000, true) == shelf_rebound(&skipped, 10000000, true));
        }
}

static void bands(void) {
    int32_t plan[16 * 4];
    assert(!shelf_windows(plan, 63, 16, 13, 1, 7, 13));
    assert(!shelf_windows(plan, 64, 16, 13, 1, 7, 14));
    for (int h = 1; h <= 80; ++h)
        for (int extra = 0; extra <= 1; ++extra) {
            int cap = (h + 12) / 13 + extra;
            assert(shelf_windows(plan, 64, 16, 13, cap, 7, h) == 17 - cap);
            // Check the adjacent-row fast path even for flings and direction reversals.
            for (int old = 0; old <= 16 - cap; ++old)
                for (int y = -10; y <= 220; ++y) {
                    int *current = plan + 4 * old;
                    if (y >= current[2] && y <= current[3]) continue;
                    int next = old + (y > current[3] ? 1 : -1);
                    int *candidate = plan + 4 * next;
                    if (y >= candidate[2] && y <= candidate[3])
                        assert(canvas_first(16, 13, cap, y - 7, y - 7 + h, old) == next);
                }
            struct shelf_band b = shelf_canvas(16, 13, cap, 0, 7, h, 0);
            for (int step = 0; step <= 440; ++step) {
                int y = step < 220 ? step : 440 - step;
                int first = canvas_first(16, 13, cap, y - 7, y - 7 + h, b.rows.first);
                if (y < b.min_scroll || y > b.max_scroll)
                    b = shelf_canvas(16, 13, cap, y, 7, h, b.rows.first);
                assert(b.rows.first == first && b.rows.end == first + cap);
                int32_t *p = plan + first * 4;
                assert(p[0] == first && p[1] == b.rows.end);
                assert(p[2] == b.min_scroll && p[3] == b.max_scroll);
            }
        }
    assert(!shelf_canvas(5, 13, 0, 48, 7, 72, 2).rows.end);
    assert(shelf_canvas(5, 13, 8, 48, 7, 72, 2).rows.end == 5);
    assert(!shelf_slide(5, 13, CACHE_HOME | 2, 0, 0, 0, 4, 70, false).end);
    for (int i = -80; i <= 80; ++i) {
        int top = 50 - 7 - (int)floor(i * .25 + .5);
        struct shelf_rows a = shelf_layers(15, 13, 3, top + 4, top + 60);
        struct shelf_rows b = shelf_slide(15, 13, CACHE_HOME | 3, 50, 7, i * .25f, 4, 60, true);
        assert(a.first == b.first && a.end == b.end);
    }
}

static void exchanges(void) {
    int32_t table[4 * 23 + 1];
    for (int height = 1; height <= 107; height += 3)
        for (int cap = 0; cap <= 24; ++cap) {
            int words = shelf_transitions(nullptr, 0, 23, 11, cap, 19, height);
            if (!cap || cap >= 23 || cap * 11 < height) {
                assert(!words);
                continue;
            }
            assert(words == 4 * (24 - cap));
            table[words] = -81;
            assert(!shelf_transitions(table, words - 1, 23, 11, cap, 19, height));
            assert(shelf_transitions(table, words, 23, 11, cap, 19, height) == words);
            assert(table[words] == -81);
            for (int at = 0; at < words; at += 4) {
                struct shelf_rows old = {at / 4, at / 4 + cap};
                assert(table[at] == old.first && table[at + 1] == old.end - 1);
                for (int y = -25; y <= 290; y++) {
                    struct shelf_update u = shelf_update(23, 11, cap, y, 19, height, old);
                    int forward = y > table[at + 3];
                    if (!forward && y >= table[at + 2]) {
                        assert(u.band.rows.first == old.first);
                        continue;
                    }
                    int next = at + (forward ? 4 : -4);
                    assert(next >= 0 && next < words);
                    if (y < table[next + 2] || y > table[next + 3]) continue;
                    assert(next == 4 * u.band.rows.first);
                    int drop = table[at + 1 - forward], add = table[next + forward];
                    assert(drop == u.drop[!forward].first && u.drop[!forward].end == drop + 1);
                    assert(add == u.add[forward].first && u.add[forward].end == add + 1);
                }
            }
        }
}

static void updates(void) {
    // All overlap patterns, including a shrink in the middle of the old
    // band, jumps in either direction, trims, and changing the budget.
    for (int first = 0; first <= 10; ++first)
        for (int end = first; end <= 10; ++end)
            for (int limit = 0; limit <= 12; ++limit)
                for (int scroll = -10; scroll <= 150; ++scroll) {
                    struct shelf_rows old = {first, end};
                    struct shelf_update u = shelf_update(10, 13, limit, scroll, 7, 41, old);
                    struct shelf_band b = shelf_canvas(10, 13, limit, scroll, 7, 41, first);
                    assert(u.band.rows.first == b.rows.first && u.band.rows.end == b.rows.end);
                    assert(u.band.min_scroll == b.min_scroll && u.band.max_scroll == b.max_scroll);
                    for (int op = 0; op < 2; ++op) {
                        struct shelf_rows *runs = op ? u.add : u.drop;
                        int next = 0;
                        for (int j = 0; j < 2; ++j) {
                            assert(runs[j].first >= next && runs[j].end >= runs[j].first);
                            assert(runs[j].end <= 10);
                            next = runs[j].end;
                        }
                        for (int i = 0; i < 10; ++i) {
                            bool was = i >= first && i < end;
                            bool now = i >= b.rows.first && i < b.rows.end;
                            bool changed = (i >= runs[0].first && i < runs[0].end) ||
                                           (i >= runs[1].first && i < runs[1].end);
                            assert(changed == (op ? now && !was : was && !now));
                        }
                    }
                }
}

static void layers(void) {
    // Opening before layout, a deep dismissal, and the last partial row.
    struct shelf_rows r = shelf_layers(20, 100, 3, -50, 325);
    assert(r.first == 0 && r.end == 3);
    r = shelf_layers(20, 100, 3, 1180, 1450);
    assert(r.first == 12 && r.end == 15);
    r = shelf_layers(20, 100, 3, 1850, 2200);
    assert(r.first == 18 && r.end == 20);
    assert(!shelf_layers(20, 100, 0, 0, 800).end);
    assert(!shelf_layers(20, 0, 3, 0, 800).end);
    r = shelf_layers(INT_MAX, 1, INT_MAX, INT_MAX - 4, INT_MAX);
    assert(r.first == INT_MAX - 4 && r.end == INT_MAX);

    // Compare the constant-time selection with every possible window.
    for (int top = -30; top <= 120; top++)
        for (int bottom = top; bottom <= top + 90; bottom++)
            for (int budget = 1; budget <= 9; budget++) {
                r = shelf_layers(8, 13, budget, top, bottom);
                assert(0 <= r.first && r.first <= r.end && r.end <= 8 && r.end - r.first <= budget);
                int actual = 0, coverage[8] = {};
                for (int y = top; y < bottom; y++)
                    if (y >= 0 && y < 8 * 13) coverage[y / 13]++;
                for (int i = r.first; i < r.end; i++) {
                    assert(coverage[i] > 0);
                    actual += coverage[i];
                }
                for (int i = 0; i < 8; i++) {
                    int possible = 0;
                    for (int j = i; j < 8 && j < i + budget; j++) possible += coverage[j];
                    assert(possible <= actual);
                }
            }
}

static void search(void) {
    struct shelf_search f = shelf_search_frame(true, .5f, 0, .5f, 301, 301, 51, 100, 12, true);
    assert(f.width == 276 && f.hint_x == -56 && f.mode == .5f && f.body == .75f);
    f = shelf_search_frame(false, .5f, f.mode, f.body, f.width, 301, 51, 100, 12, false);
    assert(f.width == 288 && f.hint_x == 78 && f.mode == .25f && f.body == .375f);
    f = shelf_search_frame(false, 1, f.mode, f.body, f.width, 301, 51, 100, 12, false);
    assert(f.width == 301 && f.hint_x == 100 && f.mode == 0 && f.body == 0);
}

static void targeting(void) {
    struct shelf_hit h = {.bar_bottom = 70, .left = 11, .top = 80.5f, .right = 22, .bottom = 109};
    assert(shelf_target_at(h, 0, 69.9f) == SHELF_NONE);
    assert(shelf_target_at(h, 0, 70) == SHELF_GROUPS);
    h.body = true;
    assert(shelf_target_at(h, 0, 70) == SHELF_BLOCK);
    h.listing = h.rail = h.results = true;
    assert(shelf_target_at(h, 11, 80.5f) == SHELF_NONE);
    assert(shelf_target_at(h, 11, 80.4f) == SHELF_LIST);
    assert(shelf_target_at(h, 22, 80.5f) == SHELF_LIST);
    assert(shelf_target_at(h, 11, 109) == SHELF_LIST);
    h.results = false;
    assert(shelf_target_at(h, 11, 109) == SHELF_NONE);
    h.category = true;
    assert(shelf_target_at(h, 1, 1) == SHELF_BLOCK);
    h.panel = true;
    assert(shelf_target_at(h, 1, 1) == SHELF_NONE);
    assert(shelf_target_at(h, 11, 80.5f) == SHELF_LIST);
    h.closing = true;
    assert(shelf_target_at(h, 1, 1) == SHELF_BLOCK);
}

static void contacts(void) {
    struct shelf_contact c = {};
    for (int sign = -1; sign <= 1; sign += 2) {
        for (int lead = 0; lead <= 3; ++lead) {
            for (int d = -24; d <= 24; ++d) {
                struct shelf_adjustment r = shelf_contact_step(&c, SC_BEGIN, 5, 40, 100, 12, 60, true);
                assert(r.actions == (SC_ACTIVE | SC_FOLLOW));
                r = shelf_contact_step(&c, SC_SAMPLE, 5, 40 - sign * 4, 100, 12, 60, false);
                assert(!(r.actions & SC_SCROLL_TO));
                r = shelf_contact_step(&c, SC_SAMPLE, 5, 40 - sign * 10, 100, 12, 60, false);
                assert((r.actions & SC_SCROLL_TO) && r.value == 100 + sign * 3);
                // ScrollView might clamp any part of that three-pixel lead.
                int moved = sign * lead;
                r = shelf_contact_step(&c, SC_INTERCEPT, 5, 40 - d, 100 + moved, 12, 60, false);
                int expected = shelf_takeover(40, 40 - d, 12, 60);
                if (sign * expected >= 0 && abs(expected) < lead) expected = moved;
                assert(r.actions == (SC_END | (expected != moved ? SC_SCROLL_BY : 0)));
                assert(r.value == expected - moved);
                assert(!shelf_contact_step(&c, SC_FINISH, 0, 0, 0, 0, 0, false).actions);
            }
        }
    }
    shelf_contact_step(&c, SC_BEGIN, 5, 40, 100, 12, 60, true);
    struct shelf_adjustment r = shelf_contact_step(&c, SC_FINISH, 5, 30, 102, 12, 60, false);
    assert(r.actions == (SC_END | SC_SCROLL_TO) && r.value == 100);
    shelf_contact_step(&c, SC_BEGIN, 5, 40, 100, 12, 60, true);
    assert(shelf_contact_step(&c, SC_SCROLLED, 5, 30, 102, 12, 60, false).actions == SC_END);
    shelf_contact_step(&c, SC_BEGIN, 5, 40, 100, 12, 60, false);
    assert(shelf_contact_step(&c, SC_INTERCEPT, 5, 10, 104, 12, 60, false).actions == SC_END);
}

static void direct_samples(void) {
    int deferred = 0;
    for (int start = -511; start <= 511; start += 7) {
        for (int hz = 24; hz <= 240; hz += 6) {
            struct shelf_edge full = {.shift=start, .release_shift=start};
            struct shelf_edge direct = full, normal = full;
            struct shelf_sample a = {}, b = {};
            int64_t now = 0;
            do {
                const float before = direct.shift;
                const bool held = a.held;
                const int64_t last = a.time_ns;
                now += 1000000000 / hz;
                float reference = shelf_rebound(&full, now, true);
                assert(shelf_present(&normal,&b,now,true,false) == reference);
                float value = shelf_present(&direct,&a,now,true,true);
                assert(value == direct.shift);
                assert(direct.release_shift == full.release_shift);
                if (a.held) {
                    ++deferred;
                    assert(!held && last && now - last <= 26000000);
                    assert(value == before && value != 0 && reference != 0);
                    assert(fabsf(value - reference) < .375f);
                    assert(floorf(value + .5f) == floorf(reference + .5f));
                } else assert(value == reference);
            } while (full.shift);
            assert(!a.held && !direct.shift && !direct.release_shift);
        }
    }
    assert(deferred > 0);
    struct shelf_edge interrupted = {.shift=1.1f, .release_shift=32};
    struct shelf_sample sample = {.time_ns=1};
    assert(!shelf_present(&interrupted, &sample, 5000000, false, true));
    assert(!interrupted.shift && !interrupted.release_shift);
}

int main(void) {
    direct_samples();
    targeting();
    contacts();
    for (int d = -512; d <= 512; d++) {
        for (int slop = 0; slop <= 48; ++slop) {
            int excess = abs(d) - slop;
            if (excess < 0) excess = 0;
            if (excess > 300) excess = 300;
            assert(shelf_takeover(240, 240 - d, slop, 300) == (d < 0 ? -excess : excess));
        }
    }
    assert(shelf_takeover(INT_MIN, INT_MAX, INT_MAX, 320) == -320);
    assert(shelf_takeover(INT_MAX, INT_MIN, 0, 320) == 320);
    assert(!shelf_takeover(5, 0, -1, 10) && !shelf_takeover(5, 0, 1, 0));
    for (int64_t second = 1; second <= INT32_MAX; second *= 2) {
        for (uint32_t ms = 0; ms < 1000; ++ms) {
            assert(shelf_uptime_ms(second, ms * 1000000) == second * 1000 + ms);
            assert(shelf_uptime_ms(second, ms * 1000000 + 999999) == second * 1000 + ms);
        }
    }
    assert(!shelf_clock_delay(0, 10) && !shelf_clock_delay(10, -1));
    assert(!shelf_clock_delay(100, 99) && !shelf_clock_delay(100, INT64_MAX));
    for (int ms = 0; ms <= 100; ++ms)
        assert(shelf_clock_delay(100, 100 + ms) == (ms < 64 ? 64 - ms : 0));
    // Either the event or the clock may arrive first. Both must be fresh
    // when dispatched, even if their timestamps are close to each other.
    assert(shelf_clock_overlap(88, 99, 100));
    assert(shelf_clock_overlap(99, 88, 100));
    assert(shelf_clock_overlap(5, 5, 5));
    assert(!shelf_clock_overlap(87, 100, 100));
    assert(!shelf_clock_overlap(100, 87, 100));
    assert(!shelf_clock_overlap(1, 2, 100));
    assert(!shelf_clock_overlap(0, 1, 2));
    assert(!shelf_clock_overlap(1, 0, 2));
    assert(!shelf_clock_overlap(1, 1, -1));
    assert(!shelf_clock_overlap(3, 1, 2));
    assert(!shelf_clock_overlap(1, 3, 2));
    assert(!shelf_clock_overlap(INT64_MIN, INT64_MAX, INT64_MAX));
    assert(shelf_clock_overlap(INT64_MAX - 12, INT64_MAX, INT64_MAX));
    assert(shelf_follow(0, 5, 8, 12) == 2);
    assert(shelf_follow(-3, -8, -12, 12) == -3);
    assert(!shelf_follow(0, 0, 10, 12));   // isolated jump
    assert(!shelf_follow(0, 8, 7, 12));    // returning to the press
    assert(!shelf_follow(0, -6, 9, 12));   // direction change
    assert(!shelf_follow(5, 6, 10, 12));   // diagonal
    assert(!shelf_follow(0, 6, 13, 12));   // belongs to ScrollView
    assert(!shelf_follow(0, 1, 2, 3));
    assert(!shelf_follow(INT_MIN, INT_MIN, INT_MIN, INT_MAX));
    for (int slop = 4; slop <= 64; ++slop)
        for (int y = 0; y <= slop; ++y)
            for (int last = -slop; last <= slop; ++last) {
                int step = shelf_follow(0, last, y, slop);
                assert(step == -shelf_follow(0, -last, -y, slop));
                assert(step >= 0 && step <= slop / 4);
                if (step) assert(y > slop / 2 && last >= slop / 4 && last <= y);
            }
    arbitration();
    preview();
    list_and_cancel();
    handoffs();
    bands();
    exchanges();
    updates();
    layers();
    search();
    puts("shelf tests passed");
    return 0;
}
