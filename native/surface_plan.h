// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "dialplan.h"
#include "widgets.h"

// Folder backdrop replay. The header holds scale X/Y, whether to draw the
// glass plane and the four wallpaper edges. Each entry references the
// original pair of frame rows by index: kind, index, translation or side.
enum {
    REPLAY_HEADER = 7, REPLAY_STRIDE = 3,
    REPLAY_FLOATS = REPLAY_HEADER + (MAX_COMMANDS - 1) * REPLAY_STRIDE
};
struct surface_backdrop {
    int width, height, backdrop_width, backdrop_height;
    float sky_left, sky_extra;
    bool glass;
    int items;
    unsigned hosted;
};
// Returns the used float count, or zero on invalid input.
int surface_replay(const struct dial_buffer *frame, int count, struct surface_backdrop view,
                   float out[REPLAY_FLOATS]);

// Two drawLines batches, major and minor stroke widths, digit size at
// unit scale, then {number, center X, center Y} for each visible numeral.
enum {
    DIAL_MARKS = 60 * 4, DIAL_DIGITS = DIAL_MARKS + 3, DIGIT_STRIDE = 3,
    DIAL_PLAN_FLOATS = DIAL_DIGITS + 12 * DIGIT_STRIDE
};
int surface_dial(bool icon, float out[DIAL_PLAN_FLOATS]);

// Weekday headings followed by day numbers. Keep ARGB out of float words.
enum { MONTH_CELLS = 7 + 31, MONTH_STRIDE = 3 };
struct surface_month {
    float cells[MONTH_CELLS * MONTH_STRIDE]; // center X/Y, highlight radius (zero for plain text)
    int32_t colors[MONTH_CELLS];
};
int surface_month(int offset, int days, float header, int width, int height,
                  const float date[DIAL_DATE], int32_t ink, int32_t weekend, int32_t today,
                  struct surface_month *out);

// Exclusive source bounds plus the centered destination. Source pixels are
// exact in a float across the entire supported 1..4096 range.
enum { ICON_CROP_WORDS = 8 };
bool surface_icon(struct icon_fit box, int edge, float out[ICON_CROP_WORDS]);

// After framePlan and before Android draws, lower the parallel rows in place.
// The touch stream, pose, label, hosted-view fields and app origins stay put.
// Word 1 links drawable rows by absolute word offset (-1 ends the chain).
// The reserved draw row holds frame timing, wallpaper edges and clock angles.
struct surface_view {
    int width, height, shade;
    float density;
    bool editing;
};
int surface_batch(struct dial_buffer *frame, int result, struct surface_view view,
                  const float angles[DIAL_ANGLES]);
int surface_folder(struct dial_buffer *frame, int count, struct surface_backdrop view,
                   const float angles[DIAL_ANGLES]);

// Layout is captured by the worker. Keep one immutable snapshot per resize.
enum { SURFACE_LAYOUT = 21, SURFACE_PROFILE = 37 };
void surface_layout(int width, int height, float density, bool themed,
                    const int32_t profile[SURFACE_PROFILE], float out[SURFACE_LAYOUT]);
