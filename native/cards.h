// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>

enum { CARD_GRID = 12, CARD_FLOATS = 2 * (CARD_GRID + 1) * (CARD_GRID + 1),
       CARD_INDICES = 6 * CARD_GRID * CARD_GRID, CARD_BATCH = 16 };

struct card_mesh {
    float xy[CARD_FLOATS], uv[CARD_FLOATS];
    int32_t local[CARD_BATCH * 2];
    int side, valid;
};
struct card_draw {
    int count, next, first_dirty, end_dirty;
};

// Card origins are in row order, including right-to-left layouts.
struct card_draw cards_visible(struct card_mesh *m, const int32_t *origins, int count, int start,
                               int dx, int dy, int width, int height);
void cards_translate(float *restrict dst, const float *restrict tile, const int32_t *origins, int count);
void cards_faces(int16_t *faces);
