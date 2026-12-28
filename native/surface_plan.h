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

// Measured centers in the 64px Android font. The prepared run draws all
// digits under one transform. The icon also includes 60 second-hand lines.
enum { DIAL_CENTERS = 12 * 2, DIAL_ICON_END = DIAL_DIGITS + 4 * DIGIT_STRIDE,
       DIAL_RENDER_FLOATS = DIAL_ICON_END + 60 * 4 };
static_assert((int)DIAL_RENDER_FLOATS >= (int)DIAL_PLAN_FLOATS);
int surface_dial_render(bool icon, const float centers[DIAL_CENTERS], float out[DIAL_RENDER_FLOATS]);

// Weekday headings followed by day numbers. Keep ARGB out of float words.
enum { MONTH_CELLS = 7 + 31, MONTH_STRIDE = 3 };
struct surface_month {
    float cells[MONTH_CELLS * MONTH_STRIDE]; // center X/Y, highlight radius (zero for plain text)
    int32_t colors[MONTH_CELLS];
};
int surface_month(int offset, int days, float header, int width, int height,
                  const float date[DIAL_DATE], int32_t ink, int32_t weekend, int32_t today,
                  struct surface_month *out);

// Reuse the icon clock array during date changes. Input is dial_date,
// output is {x, y, signed Look key} per cell followed by today's radius.
enum { CALENDAR_RADIUS = MONTH_CELLS * MONTH_STRIDE, CALENDAR_WORDS = CALENDAR_RADIUS + 1 };
static_assert((int)CALENDAR_WORDS <= (int)DIAL_ICON);
int surface_calendar(int offset, int days, float header, int width, int height,
                     const float date[DIAL_DATE], float data[CALENDAR_WORDS]);

// Exclusive source bounds plus the centered destination. Source pixels are
// exact in a float across the entire supported 1..4096 range.
enum { ICON_CROP_WORDS = 8 };
bool surface_icon(struct icon_fit box, int edge, float out[ICON_CROP_WORDS]);

// The last draw row overlays the focus path (19..28) with folder replay
// after presentation. Binding the material sets the two persistent words.
enum { CANVAS_FOCUS = 19, CANVAS_PAGES = 29, CANVAS_HEIGHT = 30, CANVAS_SPLIT = 31 };
enum { CANVAS_ROTATE = GRID_RUN + 1, CANVAS_FLIP, CANVAS_SCALE };
// Only pane opcodes use these two page-transform bits for texture selection.
enum { CANVAS_WALL = DRAW_ROTATE, CANVAS_LOWER = DRAW_FLIP };

// After framePlan and before Android draws, lower the parallel rows in place.
// Preserve touch, hosted-view and app geometry. Dot and drop primitives
// reuse their unused caption fields for sequential reads from Android.
// Word 1 links drawable rows by absolute word offset (-1 ends the chain).
// The reserved draw row holds frame timing, wallpaper edges and clock angles.
struct surface_view {
    int width, height, shade;
    float density;
    bool editing;
};
int surface_batch(struct dial_buffer *frame, int result, struct surface_view view,
                  const float angles[DIAL_ANGLES]);
// Signed motion count for Android, or INT32_MIN on invalid input.
int surface_present(struct dial_buffer *frame, int result, struct surface_view view, int second, int time);
int surface_folder(struct dial_buffer *frame, int count, struct surface_backdrop view,
                   const float angles[DIAL_ANGLES]);

// Layout is captured by the worker. Keep one immutable snapshot per resize.
enum { SURFACE_LAYOUT = 21, SURFACE_PROFILE = 37 };
void surface_layout(int width, int height, float density, bool themed,
                    const int32_t profile[SURFACE_PROFILE], float out[SURFACE_LAYOUT]);

// Extra results on resize only. The worker reuses the four caption words
// for the decoded photo's cover rectangle after Android has measured labels.
enum { SCENE_FONT = SURFACE_LAYOUT, SCENE_FACE, SCENE_STYLE, SCENE_FLAGS, SCENE_APP_LABEL, SCENE_LAYOUT };
enum { TABLET_MOTION = 1, KEEP_SCENE = 2, REUSE_SKY = 4, COLD_SCENE = 8 };
struct scene_options {
    bool themed, labels, lite, tiny, refresh, baking, optics;
    int palette, wallpaper_type, wallpaper_width, wallpaper_height;
};
void surface_scene(float density, const int32_t profile[SURFACE_PROFILE], const int32_t *look,
                   struct scene_options options, float out[SCENE_LAYOUT]);
void surface_cover(int width, int height, int source_width, int source_height, float out[4]);
