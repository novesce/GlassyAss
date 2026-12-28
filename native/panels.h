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

// One host per view. The workspace supplies its live motion and dimensions
// on touch, but the mounted panel keeps its original span until removal.
struct panel_sample {
    float x, y;
    int64_t ms;
};
struct panel_animation {
    float start, slope, fraction, offset;
    bool open, running;
    int duration;
};
struct panel_host {
    // Each eligible controller sees the stream until one takes ownership.
    struct panel_motion detectors[PANEL_ZERO + 1];
    struct panel_sample last;
    int edges, slop, kind;
    float x0, y0, span, progress;
    bool captured, return_open, resumed;
    struct panel_animation animation;
};
struct panel_surface {
    struct panel_motion *motion;
    int edges, width, height, inset, cell;
};
// Input and response codes shared with PanelHost.
enum panel_event { PANEL_DOWN, PANEL_SWITCH, PANEL_MOVE, PANEL_UP, PANEL_DIRECT,
                   PANEL_FRAME, PANEL_REST, PANEL_RESET, PANEL_CANCEL };
enum panel_action { PANEL_PASS, PANEL_BLOCK, PANEL_RESUME, PANEL_CAPTURE, PANEL_DRAW, PANEL_SETTLE,
                    PANEL_CONTROL, PANEL_SHORTCUT_UP, PANEL_SHORTCUT_DOWN, PANEL_WIDGET };
// Before a panel owns the pointer, a vertical gesture can belong
// exclusively to the touched RemoteViews child.
bool panel_widget_drag(float dx, float dy, int slop);
struct panel_input {
    enum panel_event event;
    float x, y;
    int64_t ms;
    int slop, target;
    bool veto, reduced;
};
struct panel_frame {
    float panel_x, panel_y, home_x, scale, home_alpha;
};
enum panel_action panel_step(struct panel_host *, struct panel_surface, struct panel_input);
struct panel_frame panel_transform(int kind, float span, float value, bool reduced);

// Folder pages track raw pixels separately from the rubber-banded display.
struct swipe {
    int start, raw, slop;
    float x0, y0, last, residue, travel;
    bool active;
};
struct swipe_distance {
    float dx, travel;
};
void swipe_begin(struct swipe *, int page, int scroll, int slop, float x, float y, bool settling);
void swipe_move(struct swipe *, float x, float y, bool right_only);
struct swipe_distance swipe_distance(const struct swipe *, float x);
