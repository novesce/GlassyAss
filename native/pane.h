// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "prefsmodel.h"

enum pane_flags {
    PANE_CELL = 1, PANE_FOLDER = 2, PANE_SOURCE = 4, PANE_NAV = 8, PANE_RIM = 16,
    PANE_FIXED = 32, PANE_PANEL = 64, PANE_SHADED = 128, PANE_FROST = 256, PANE_LIGHT = 512
};
// Resolved once at creation. Blur preference and available bitmaps remain live.
struct pane_style {
    int flags;
    uint32_t fill;
    float radius;
    int right, bottom;
    bool light;
};
struct pane_style pane_style(uint32_t color, uint32_t wallpaper, float radius, float depth,
                             bool rim, bool source, bool folder, bool nav, int scrim,
                             bool cell, int x, int y, int size);

// Coordinates in the source view. Wallpaper pixel dimensions are unused
// for live captures, which draw the view directly at the sample scale.
struct pane_view {
    int x, y, full_width, full_height, image_width, image_height;
    float radius;
};
// Immutable from submission until the result is posted. Keep the original
// optical settings as a prefix so the worker consumes the same packet.
struct pane_sample {
    int optics[PREFS_OPTICS];
    int width, height, pad;
    float scale, density, backing;
    int post_blur, alpha;
    uint32_t tint;
    int bitmap_width, bitmap_height, capture_fill;
    float tx, ty, sx, sy, lens_radius, output_x, output_y;
};
enum { PANE_WORDS = 38 };
static_assert(sizeof(struct pane_sample) == PANE_WORDS * sizeof(int32_t));
bool pane_prepare(struct pane_sample *p, int width, int height, float density,
                  unsigned flags, uint32_t fill, int minimum, struct pane_view view);

struct rim_sample {
    int columns, rows;
    float radius, density;
};
struct rim_sample pane_rim(int w, int h, float radius, float density, bool moving);

// The two static Aero gradients share a density-dependent stroke.
enum { AERO_STOPS = 10, AERO_STROKE = 3 };
struct aero_palette {
    int32_t sky[AERO_STOPS], pearl[AERO_STOPS], stroke[AERO_STROKE];
};
struct aero_palette pane_aero(float density);

// Painter policy returned beside the unchanged five-word style. Surface
// tints remain live. A zero tint index uses the worker's sampled color.
enum pane_paint {
    PANE_AERO_LIGHT=1, PANE_FIRST_FRAME=2, PANE_CACHEABLE=4, PANE_HOME_RIM=8,
    PANE_TINT_SHIFT=4
};
int pane_paint(const struct pane_style *style);
