// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stdint.h>

// Pairs of exclusive UTF-16 offsets delimit each folded filename and folder.
// Returns matching row indices in the prefix of ends, in provider order.
int gallery_match(const uint16_t *text, int units, int *ends, int rows,
                  const uint16_t *query, int length);

// Exact target size for ImageDecoder (false if unnecessary), or power of two
// sample factor in result[0] for BitmapFactory.
bool gallery_decode(int width, int height, int edge, bool legacy, int result[2]);

enum gallery_event {
    PHOTO_RESET, PHOTO_DOWN, PHOTO_CANCEL, PHOTO_UP, PHOTO_PAN, PHOTO_SCALE, PHOTO_TOGGLE, PHOTO_DRAW
};
enum { PHOTO_FACTOR, PHOTO_X, PHOTO_Y, PHOTO_DOWN_X, PHOTO_DOWN_Y, PHOTO_SWIPE,
       PHOTO_LEFT, PHOTO_TOP, PHOTO_RIGHT, PHOTO_BOTTOM, PHOTO_STATE };
// Returns swipe direction (-1, 0, +1). On DRAW, a and b are bitmap dimensions.
// Pan is clamped only at draw time so multiple deltas in a frame accumulate.
int gallery_event(float *state, int event, float a, float b, float value, int width, int height);
