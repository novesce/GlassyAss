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

struct shelf_effect shelf_touch(struct shelf_edge *edge, struct shelf_input in);
float shelf_rebound(struct shelf_edge *edge, int64_t elapsed_ns, bool attached);
void shelf_reset(struct shelf_edge *edge);

// Half-open row range to promote for one slide. The viewport is in stack pixels.
struct shelf_rows { int first, end; };
struct shelf_rows shelf_layers(int rows, int pitch, int budget, int top, int bottom);

struct shelf_search {
    float mode, body, hint_x;
    int width;
};
struct shelf_search shelf_search_frame(bool listing, float progress, float mode, float body,
                                       int initial, int span, int cancel, int hint, int inset, bool rtl);

#endif
