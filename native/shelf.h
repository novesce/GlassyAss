// SPDX-License-Identifier: GPL-3.0-only
#ifndef GLASSYASS_SHELF_H
#define GLASSYASS_SHELF_H

#include <stdbool.h>
#include <stdint.h>

// Values match MotionEvent.getActionMasked(). Other actions pass through
// unless the remainder of a stream has already been consumed.
enum shelf_event {
    SHELF_DOWN = 0, SHELF_UP = 1, SHELF_MOVE = 2, SHELF_CANCEL = 3, SHELF_POINTER_DOWN = 5
};
enum shelf_target { SHELF_NONE, SHELF_BLOCK, SHELF_GROUPS, SHELF_LIST };
enum shelf_action {
    SHELF_TRACK = -1, // Dispatch to child and use this y for its next scroll query.
    SHELF_PASS = 0, SHELF_CONSUME = 1, SHELF_CANCEL_CHILD = 2, SHELF_TRANSLATE = 4,
    SHELF_PREVIEW = 8, SHELF_RELEASE = 16, SHELF_SPRING = 32, SHELF_OPEN = 64
};

// First member of the EdgeFrame direct buffer. DOWN and MOVE only need this prefix.
struct shelf_edge {
    enum shelf_target target;
    float down_x, anchor, shift, release_shift;
    int direction;
    bool scrolled;
};
struct shelf_input {
    int action;
    enum shelf_target target; // Only sampled on DOWN.
    float x, y;
    bool can_scroll, reduced;
    int slop, pull_distance;
    float opacity;
};
struct shelf_effect {
    int actions;
    float shift, preview;
};

// CLOCK_MONOTONIC supplies normalized subsecond nanoseconds. Scale only
// that 32-bit field so ARMv7 needs no 64-bit division runtime helper.
static inline int64_t shelf_uptime_ms(int64_t seconds, uint32_t nanos) {
    return seconds * 1000 + nanos / 1000000u;
}

// Bound coalescing by time since the input, never by time since the
// callback. A late dispatch or a new press cannot prolong a pending tick.
static inline int shelf_clock_delay(int64_t down_ms, int64_t now_ms) {
    constexpr int window_ms = 64;
    if (down_ms <= 0 || now_ms < down_ms || now_ms - down_ms >= window_ms) return 0;
    return window_ms - (int)(now_ms - down_ms);
}

// The clock won the race with DOWN. Only bypass touch batching for a
// fresh press dispatched immediately after that software frame. Traced
// clock-to-dispatch overlaps fit in 12 ms. Unsigned ages reject future
// timestamps too, without overflow or taking an absolute difference.
static inline bool shelf_clock_overlap(int64_t tick_ms, int64_t down_ms, int64_t now_ms) {
    constexpr uint64_t max_age = 12;
    return tick_ms > 0 && down_ms > 0 && now_ms > 0 &&
           (uint64_t)now_ms - (uint64_t)tick_ms <= max_age &&
           (uint64_t)now_ms - (uint64_t)down_ms <= max_age;
}

// Follow a consistent vertical movement gently while Android still
// owns the tap decision. Never predict beyond the finger. The shelf
// rolls this displacement back on a tap, reversal or cancellation.
static inline int shelf_follow(int dx, int previous, int dy, int slop) {
    if (slop < 4 || dy < -slop || dy > slop) return 0;
    int distance = dy < 0 ? -dy : dy;
    int excess = distance - slop / 2;
    if (excess <= 0 || dx < -(distance / 3) || dx > distance / 3) return 0;
    int minimum = slop / 4;
    if (dy > 0 ? (previous < minimum || previous > dy)
               : (previous > -minimum || previous < dy)) return 0;
    int move = excess < minimum ? excess : minimum;
    return dy < 0 ? -move : move;
}

// On interception Android cancels the child and rebases its drag origin.
// Consume just the excess once.
static inline int shelf_takeover(int down, int current, int slop, int height) {
    if (height <= 0 || slop < 0) return 0;
    int64_t delta = (int64_t)down - current;
    if (delta > slop) {
        delta -= slop;
        return delta < height ? (int)delta : height;
    }
    if (delta < -slop) {
        delta += slop;
        return delta > -height ? (int)delta : -height;
    }
    return 0;
}

struct shelf_effect shelf_touch(struct shelf_edge *edge, struct shelf_input in);
struct shelf_effect shelf_handoff(struct shelf_edge *edge, float anchor, float y);
float shelf_rebound(struct shelf_edge *edge, int64_t elapsed_ns, bool attached);
// The elastic return is sampled from Linux CLOCK_MONOTONIC. Preserve
// every drag, release, endpoint and catch. On direct software windows only,
// one subpixel sample may reuse the preceding display position.
struct shelf_sample {
    int64_t time_ns;
    bool held;
};
float shelf_present(struct shelf_edge *edge, struct shelf_sample *sample,
                    int64_t elapsed_ns, bool attached, bool direct);
void shelf_reset(struct shelf_edge *edge);

// Half-open row range to promote for one slide. The viewport is in stack pixels.
struct shelf_rows { int first, end; };
struct shelf_rows shelf_layers(int rows, int pitch, int budget, int top, int bottom);

struct shelf_band {
    struct shelf_rows rows;
    int min_scroll, max_scroll;
};
int shelf_windows(int32_t *out, int words, int count, int pitch, int capacity, int padding, int height);
// For a feasible cache publish the actual row to release on each side
// followed by the inclusive scroll interval. A null table sizes the plan.
enum { SHELF_HEAD, SHELF_TAIL, SHELF_MIN, SHELF_MAX, SHELF_WINDOW_WORDS };
int shelf_transitions(int32_t *out, int words, int count, int pitch, int capacity, int padding, int height);
struct shelf_band shelf_canvas(int count, int pitch, int limit, int scroll, int padding,
                               int height, int previous);
// Retire the old layers before allocating replacements. Each difference
// consists of at most two disjoint runs, even if the budget also changes.
struct shelf_update {
    struct shelf_band band;
    struct shelf_rows drop[2], add[2];
};
struct shelf_update shelf_update(int count, int pitch, int limit, int scroll, int padding,
                                 int height, struct shelf_rows old);
struct shelf_rows shelf_slide(int count, int pitch, int layers, int scroll, int padding,
                              float shift, int covered, int height, bool visible);

struct shelf_search {
    float mode, body, hint_x;
    int width;
};
struct shelf_search shelf_search_frame(bool listing, float progress, float mode, float body,
                                       int initial, int span, int cancel, int hint, int inset, bool rtl);

// Only a new DOWN needs view geometry. The category can be translated by
// an unfinished spring. The alphabet's occupied height excludes its gutter.
struct shelf_hit {
    bool closing, category, panel, listing, body, results, rail;
    int bar_bottom;
    float left, top, right, bottom;
};
enum shelf_target shelf_target_at(struct shelf_hit hit, float x, float y);

// DOWN returns the scroll owner, or a negative result for a blocked stream.
enum shelf_owner { SO_BLOCK = -1, SO_NONE, SO_GRID, SO_LIST };
int shelf_begin(struct shelf_edge *edge, struct shelf_hit hit, float x, float y);

// Nonpositive decisions dispatch to the child. Positive decisions consume
// the event. The low byte selects a single ordered group of view operations.
enum shelf_decision {
    SD_TRACK = -1, SD_PASS, SD_CONSUME, SD_DRAG, SD_CATCH, SD_RESET, SD_CANCEL_RESET,
    SD_SPRING, SD_CANCEL_SPRING, SD_PREVIEW = 256, SD_OPEN = 512
};
int shelf_decide(int actions);
enum { SHELF_PULL_WORDS = 4 };
int shelf_drag(struct shelf_edge *edge, struct shelf_input in, bool tracking, float anchor,
               float out[SHELF_PULL_WORDS]);

// ScrollView's provisional contact ends independently of edge pulling.
// A real scroll commits the current position. A tap rolls back a preview.
enum shelf_contact_event { SC_BEGIN, SC_SAMPLE, SC_INTERCEPT, SC_FINISH, SC_SCROLLED };
enum shelf_contact_action {
    SC_ACTIVE = 1, SC_FOLLOW = 2, SC_END = 4, SC_SCROLL_TO = 8, SC_SCROLL_BY = 16
};
struct shelf_contact {
    int x, y, scroll, previous;
    bool active, following;
};
struct shelf_adjustment { int actions, value; };
struct shelf_adjustment shelf_contact_step(struct shelf_contact *contact,
    enum shelf_contact_event event, int x, int y, int scroll, int slop, int height, bool follow);

// Terminal events also settle ScrollView's provisional contact. The high
// word holds the signed decision above one byte of contact flags. The low
// word retains the full rollback pixel position.
int64_t shelf_dispatch(struct shelf_edge *edge, struct shelf_contact *contact,
    struct shelf_input in, bool tracking, float anchor, int scroll, float out[SHELF_PULL_WORDS]);
enum shelf_owner shelf_begin_region(struct shelf_edge *edge, struct shelf_hit hit,
    float x, float y, float origin);

#endif
