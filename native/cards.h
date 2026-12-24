// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>

enum { CARD_GRID = 12, CARD_ROW = CARD_GRID + 1, CARD_FLOATS = 2 * CARD_ROW * CARD_ROW,
       CARD_INDICES = 6 * CARD_GRID * CARD_GRID, CARD_BATCH = 16 };

struct card_part {
    uint8_t first, bands;
    uint16_t line;
};
struct card_mesh {
    float xy[CARD_FLOATS], uv[CARD_FLOATS];
    int16_t triangles[CARD_INDICES];
    int enter[CARD_GRID], leave[CARD_GRID];
    struct card_part part[CARD_BATCH];
    int32_t local[CARD_BATCH * 2];
    int side, valid;
};
struct card_draw {
    int count, next, first_dirty, end_dirty;
    int floats, indices, face_start;
    int min_dy, max_dy; // inclusive, for unchanged origins and viewport
};

// Card origins are in row order, including right-to-left layouts.
void cards_prepare(struct card_mesh *m);
struct card_draw cards_visible(struct card_mesh *m, const int32_t *origins, int count, int start,
                               int dx, int dy, int width, int height);
struct card_draw cards_rects(struct card_mesh *m, const int32_t *origins, int count, int start,
                             int dx, int dy, int width, int height);
void cards_translate(float *restrict dst, const float *restrict tile, const struct card_mesh *m,
                     struct card_draw b);
void cards_faces(int16_t *restrict dst, const struct card_mesh *m, struct card_draw b);
