// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "look.h"

// Size-independent material display list. The Java Canvas adapter only maps
// these values into platform shader and paint objects. No borrowed JNI pointers.
enum {
    MAT_MODE, MAT_TINT, MAT_END, MAT_ALPHA, MAT_ANGLE, MAT_PATTERN, MAT_PHOTO,
    MAT_PIGMENT, MAT_DEPTH, MAT_EDGE, MAT_BORDER_ALPHA, MAT_PIXELS,
    MAT_FILL_COUNT, MAT_FILL, MAT_GLOSS=MAT_FILL+5, MAT_GLOSS_ALPHA=MAT_GLOSS+4,
    MAT_BEVEL, MAT_BEVEL_ALPHA, MAT_FLAGS=MAT_BEVEL_ALPHA+3, MAT_COUNT
};
enum { MAT_X, MAT_Y, MAT_SCALE, MAT_CURVE, MAT_STROKE, MAT_LINE, MAT_STEP, MAT_STOP, MAT_FLOATS };
enum { MAT_HIGHLIGHT=1, MAT_RAISED=2, MAT_BORDER=4 };
typedef struct { int32_t color[MAT_COUNT]; float dim[MAT_FLOATS]; } Material;
bool material_compile(const int32_t *restrict p,float density,Material *restrict plan);

// Fixed-size theme plan, recomputed when the wallpaper or settings change.
enum { HOME_DOCK, HOME_PILL, HOME_FOLDER, HOME_CELL, HOME_FLAT, HOME_FROST,
       HOME_RIM, HOME_INK, HOME_COLORS };
void home_colors(int32_t out[static HOME_COLORS], bool night, bool light_photo, unsigned fill);
