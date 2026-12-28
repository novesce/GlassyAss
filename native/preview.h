// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "home.h"

enum { PREVIEW_WORDS = 5, PREVIEW_TILES = 6 * 10 + 2, PREVIEW_FRAME = 14 };
int preview_tiles(float *out, int width, int height, int columns, int widgets);
void preview_frame(float *out, int width, int height, int effect, float progress);

// LookPreview replays this small display list with Android Paint and Canvas.
// Each entry has a verb, ARGB, optional string/bitmap index and five floats.
// Four icons with captions are the longest scene. Keep colors out of floats
// (opaque colors can be NaN payloads) and never quantize the coordinates.
enum preview_verb {
    PV_CIRCLE, PV_MARKS, PV_LINE, PV_TEXT, PV_BOX, PV_ICON, PV_LABEL
};
enum preview_text {
    PV_TWELVE, PV_TIME, PV_DAYS, PV_16, PV_17, PV_18, PV_CLOCK, PV_CALENDAR,
    PV_SETTINGS, PV_APPEARANCE, PV_EDIT, PV_SEARCH
};
enum { PV_MAX = 8, PV_ATTRS = 3, PV_COORDS = 5, PV_CHIP = 7 };
struct preview_scene {
    int32_t wash, shadow, bold, filter;
    int32_t attrs[PV_MAX][PV_ATTRS];
    float sky_top, margin, right, bottom, inner_w, inner_h, radius, blur;
    float coords[PV_MAX][PV_COORDS];
};
struct preview_sample {
    int width, height, sky_width, sky_height, area, key;
    float density;
    bool lite;
};
struct preview_theme { int32_t panel, card, ink; };
// Swatches share the first seven geometry fields with the main preview.
void preview_chip(float *out, int width, int height, int sky_width, int sky_height, float density);
bool preview_settings(int area, int key);
int preview_look(struct preview_scene *out, struct preview_sample sample,
                 const int32_t *look, const int32_t *defaults, struct preview_theme theme);

// Lower a foreground scene in place. Shapes and text have independent
// Paint state. Each list starts from unknown colors and stroke width.
enum {
    PV_VERB = 7, PV_SET_INK = 8, PV_SET_WIDTH = 16, PV_SET_SIZE = 32,
    PV_META = 4, PV_BASE = 8, PV_MATRIX = 20
};
void preview_paint(struct preview_scene *scene, int count, int icon_mode, int32_t tint);

// Two sets of seven View properties. The first callback must also restore
// inactive properties (including explicit top-left pivots) after a replay.
// One 32-bit list of one-based property IDs per page, first page low.
uint64_t preview_actions(const float *before, const float *after);
unsigned preview_changes(const float *before, const float *after);

// Low nibble first, one-based indices into the unchanged transform buffer.
uint64_t preview_updates(unsigned changes);

// Two two-bit sources in saturation, brightness order. Android still owns
// HSV conversion, including its rounding near hue sector boundaries.
enum preview_ramp_source { PV_KEEP, PV_CONVERT, PV_SAMPLE, PV_SATURATION };
unsigned preview_ramps(const float before[3], const float hsv[3], bool slider);

// Width/height pairs are indexed by the same sample IDs as Coating.Samples.
enum { PV_CHIPS = 32 };
void preview_chips(float *out, const int32_t *sizes, int count, int sky_width, int sky_height,
                   float density);
