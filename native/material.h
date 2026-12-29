// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "look.h"

// Size-independent material display list. The Java Canvas adapter only maps
// these values into platform shader and paint objects. No borrowed JNI pointers.
enum {
    MAT_MODE, MAT_TINT, MAT_END, MAT_ALPHA, MAT_ANGLE, MAT_PATTERN, MAT_PHOTO,
    MAT_PIGMENT, MAT_DEPTH, MAT_EDGE, MAT_BORDER_ALPHA, MAT_PIXELS,
    MAT_FILL_COUNT, MAT_FILL, MAT_GLOSS=MAT_FILL+5, MAT_GLOSS_ALPHA=MAT_GLOSS+4,
    MAT_BEVEL, MAT_BEVEL_ALPHA, MAT_FLAGS=MAT_BEVEL_ALPHA+3,
    MAT_OPS, MAT_OPS_TEXTURED, MAT_COUNT
};
enum { MAT_X, MAT_Y, MAT_SCALE, MAT_CURVE, MAT_STROKE, MAT_LINE, MAT_STEP, MAT_STOP, MAT_FLOATS };
enum { MAT_HIGHLIGHT=1, MAT_RAISED=2, MAT_BORDER=4 };
// Replay in low-nibble order. Native compilation decides which layers to
// emit for each material, including the missing imported-tile fallback.
enum coating_op {
    COAT_FILL=1, COAT_LINES, COAT_PATTERN, COAT_GLOSS, COAT_BEVEL, COAT_RIM
};
typedef struct { int32_t color[MAT_COUNT]; float dim[MAT_FLOATS]; } Material;
bool material_compile(const int32_t *restrict p,float density,Material *restrict plan);

// Lower the ordered commands to Canvas layer masks, in place, before publication.
// MAT_PHOTO holds a local image id or the generated tile's repeat period.
// MAT_FLAGS packs the ramp end, optional clay stops and line cache slot.
enum { MAT_CLAY_STOPS = 256, MAT_LINE_SLOT = 9 };
// Canvas flags alongside bits 1..6 for the active layers. A single fill
// or outline has a stable Paint between resizes. Other stacks only need
// to restore FILL on the next pass if a stroke ended this one.
enum { MAT_STATIC_PAINT=1, MAT_RESTORE_FILL=128, MAT_FILTER=256 };
void material_filter(float out[static 20], int mode, uint32_t tint);
void material_canvas(int32_t plan[static MAT_COUNT]);

// Appended to a live gradient's dimensions on a size change. The corner
// radius can animate independently, so it isn't part of the shader cache.
enum {
    MAT_X0, MAT_Y0, MAT_X1, MAT_Y1, MAT_BEVEL_WIDTH, MAT_INSETS,
    MAT_GEOMETRY = MAT_INSETS + 3 * 3 // pad, right, bottom for each bevel
};
int material_dimensions(const int32_t plan[static MAT_COUNT]);
void material_geometry(float out[static MAT_GEOMETRY], int mode, float w, float h,
                       float x, float y, float step);

// One contiguous page of swatches. Gallery records only need the header,
// All and Dock. Surface variants are derived from one complete draft.
enum {
    MAT_GALLERY = LK_PRESETS + 8, MAT_PREFIX = LK_OFFSET + 2 * LK_STRIDE,
    MAT_FINISHES = LK_CLAY + 1, MAT_SAMPLES = MAT_FINISHES + LK_IMAGE,
    MAT_SAMPLE_WORDS = MAT_COUNT + 1 // trailing wallpaper wash
};
void material_samples(const int32_t *src, unsigned area, int count, float density, int32_t sky,
                      int32_t *colors, float *dims);

// Fixed-size theme plan, recomputed when the wallpaper or settings change.
enum { HOME_DOCK, HOME_PILL, HOME_FOLDER, HOME_CELL, HOME_FLAT, HOME_FROST,
       HOME_RIM, HOME_INK, HOME_COLORS };
void home_colors(int32_t out[static HOME_COLORS], bool night, bool light_photo, unsigned fill, bool system_lens);

// Resolve text, shadows and fixed pane coats at layout / glass publication.
// The geometry in dialplan.c changes on a swipe. The paints here do not.
enum {
    INK_CAPTION, INK_SEARCH, INK_DOT, INK_SHADOW, INK_RADIUS, INK_OFFSET,
    INK_DOCK, INK_PILL, INK_ACCENT, INK_COUNT
};
struct home_theme {
    bool night, light, lens, launcher, reduced;
    int render_mode, palette, fill, accent;
    float density;
};
void home_ink(int32_t out[static INK_COUNT], const int32_t base[static HOME_COLORS],
              const int32_t look[static LK_COUNT], struct home_theme theme);
