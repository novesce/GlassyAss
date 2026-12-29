// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>

enum { CARD_GRID = 12, CARD_ROW = CARD_GRID + 1, CARD_FLOATS = 2 * CARD_ROW * CARD_ROW,
       CARD_INDICES = 6 * CARD_GRID * CARD_GRID, CARD_BATCH = 16 };

struct card_part {
    uint8_t first, bands;
    uint16_t line;
};
// One shared perimeter, independent of the clipped rows of the optics grid.
// Each sample pairs the opaque inner edge with its transparent neighbour.
enum { CARD_EDGE = 256 };
struct card_edge {
    float radius;
    int count, indices, capacity;
    float xy[4 * CARD_EDGE], uv[4 * CARD_EDGE];
    int16_t triangles[9 * CARD_EDGE];
};
struct card_mesh {
    // Software coverage validation list, slot + 1, zero terminated unless full.
    // First 16 bytes of the direct buffer, read without another JNI call.
    uint8_t verify[CARD_BATCH];
    int valid;
    int32_t local[CARD_BATCH * 2];
    struct card_edge edge;
    float xy[CARD_FLOATS], uv[CARD_FLOATS];
    int16_t triangles[CARD_INDICES];
    int enter[CARD_GRID], leave[CARD_GRID];
    struct card_part part[CARD_BATCH];
    int32_t slot[CARD_BATCH];
    int side;
    int enter_x[CARD_GRID], leave_x[CARD_GRID];
    uint32_t clipped[CARD_BATCH]; // Two triangle bits per offscreen column.
    bool reduced; // The published prefix can have holes even without icon coverage.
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

// One bit per mesh triangle, in unscrolled card coordinates. A set bit
// certifies that the entire triangle lies behind opaque foreground pixels.
struct card_cover { uint32_t row[CARD_GRID]; };
bool cards_cover(struct card_cover *out, const struct card_mesh *mesh, const int32_t box[4],
                 const uint32_t *pixels, int width, int height, int stride);
int cards_exposed(int16_t *restrict dst, int capacity, struct card_mesh *mesh,
                  const struct card_cover *covers, int count);
// After cards_visible and on retained horizontal moves, update the per-slot
// clip for masked draws. True means the index selection needs refreshing.
bool cards_clip(struct card_mesh *m, int dx, int width);
// Select into the active Canvas array. Null coverage restores all indices.
int cards_select(int16_t *dst, int capacity, struct card_mesh *m,
                 const struct card_cover *covers, int count);
