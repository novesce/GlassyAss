// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <stdbool.h>
#include <stdint.h>

enum indicator_event {
    INDICATOR_FRAME, // Also use for changes in paging or editing.
    INDICATOR_DOWN,
    INDICATOR_MOVE,
    INDICATOR_UP,
    INDICATOR_CANCEL
};

struct indicator_input {
    int64_t now_ns;
    float x, y, w, h; // Measured Search rectangle in Home coordinates.
    float density;
    int pages;        // Workspace children only.
    float page;       // Fractional scroll position, zero based.
    bool paging;      // From capture through the end of the snap.
    bool editing;     // Includes multi-select.
    bool reduced;
    enum indicator_event event;
    float touch_x, touch_y, slop;
};

struct indicator_dot {
    float cx, cy, diameter, alpha;
    int page;
};

struct indicator_frame {
    float search_alpha, dots_alpha; // Glass stays opaque relative to the dock.
    float dots_left, dots_width;    // Clip circles here, using y and h from input.
    struct indicator_dot dots[5];   // Each alpha includes dots_alpha.
    int count;
    bool animating;
    int wait_ms; // Next delayed update, or zero if none.
    bool consumed, search, holding_dots;
    int target; // Absolute page request, or -1. Check on frames too.
};

// Zero initialize once per Home instance. Retain across frames and touches.
struct indicator {
    int64_t fade_ns, hide_ns, repeat_ns;
    float from;
    bool toward_dots, paging, editing;
    int press, direction, interval_ms, last_target;
};

struct indicator_frame indicator_update(struct indicator *state, struct indicator_input in);

// LockPanel sections share four immutable corner profiles. The low two
// bits select a profile, including a singleton rounded at both ends.
enum {
    LOCK_FIRST = 1, LOCK_LAST = 2, LOCK_HEADER = 4, LOCK_RECOMMENDED = 8,
    LOCK_HEADER_GAP = 16, LOCK_OVERLAY_WORDS = 15,
    LOCK_MARKS = 10, LOCK_COMMAND = 6, LOCK_MARK_WORDS = 384
};
void lock_rows(int8_t *rows, int count, int split, bool picker);
void lock_overlay(int32_t *v, float density, bool rtl, int w, int h);
int lock_marks(float *commands);
void lock_thumb(float progress, double *bounds);
