// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "home.h"

// Each second has stepped hour/minute, sweeping hour/minute and seconds.
// The round widget, bitmap widget and adaptive icon use different pairs.
enum { DIAL_ANGLES = 5, DIAL_MINUTE = 60 * DIAL_ANGLES, DIAL_DATE = 3 + 31 };
void dial_minute(int hour, int minute, float out[DIAL_MINUTE]);
void dial_date(float weekday, float day, float month, int offset, int today, float out[DIAL_DATE]);

struct dial_layout {
    float spacing, weight, baseline, caption_width, widget_width, folder_unit;
    float scale, width, height, small_width, small_height, control_width, control_height;
    float shelf_width, shelf_height, backdrop_width, backdrop_height;
};
struct dial_layout dial_layout(int width, int height, float density, int pitch, int icon, int label,
                               bool themed);

// Keep the whole padded source rectangle for each pane in a single
// texture. Splitting a filtered draw at a half-pixel edge changes coverage.
// Use the same inset as pane_plan, rounded outward for downscaled bakes.
enum { PANE_INSET_DP = 5 };
static inline unsigned dial_glass_top(const struct grid *g, unsigned height) {
    float y = g->search.y < g->dock.y ? g->search.y : g->dock.y;
    y -= PANE_INSET_DP * g->scale;
    if (!(y > 0 && y <= g->height)) return 0;
    return (unsigned)(y * (height / g->height));
}

struct dial_view {
    int width, height, glass_width, glass_height;
    float density, baseline, folder_unit, search_width, search_baseline;
    int roundness, seed;
    int64_t elapsed;
    bool retained, launcher;
    const unsigned char *folders;
    int item_count;
};

// One parallel row per home command. Keep the original scene in screen space
// for launch and badge hit tests, even when recording a page in local space.
struct dial_row {
    float visible, moving, pose[3], cx, cy, caption_x, caption_y;
    union {
        struct {
            float x, y, size, radius, columns[3], rows[3], spot_x, spot_y, tile;
        } app;
        struct {
            float width, height, dp_width, dp_height, pivot_x, pivot_y, rotation, rotation_y, scale, alpha;
            float corner, stroke, radius, hand_width, hour_y, minute_y, second_width, tail_y, tip_y;
            float minute_inset, second_inset;
        } widget;
        struct {
            float radius, crop[4], target[4], border, inner, small;
            float alpha, stroke, x, y, lens, x0, y0, x1, y1, text_x, text_y;
        } pane;
        struct {
            float left, top, right, bottom, radius, stroke;
        } drop;
        struct {
            float radius, alpha;
        } dot;
    };
};
enum { DIAL_WORDS = 32 };
_Static_assert(sizeof(struct dial_row) == DIAL_WORDS * sizeof(float), "Surface plan stride");

bool dial_frame(const struct dial_view *view, const struct command *scene, int count,
                struct dial_row *rows);
