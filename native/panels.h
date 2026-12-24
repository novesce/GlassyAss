// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stdint.h>

// Home and each adjacent surface use opening-positive coordinates.
// Panel release speeds are in pixels per millisecond, not pager dp/s.
enum { PANEL_NONE, PANEL_LIBRARY, PANEL_SEARCH, PANEL_ZERO };
struct panel_motion {
    int kind;
    float velocity, last, position, origin, span, slop;
    int64_t time;
};
struct panel_release {
    float projected;
    bool open, fast;
    int duration;
};
int panel_pick(float dx, float dy, int slop, bool first, bool last, int current, float progress);
float panel_span(int kind, int width, int height, int library_inset, int cell);
float panel_move(struct panel_motion *, float dx, float dy, int64_t ms);
struct panel_release panel_end(const struct panel_motion *);
