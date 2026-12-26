// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>
#include <stdbool.h>

// Shared shelf geometry in pixels. Each dp term is independently rounded.
enum library_metric {
    LIB_PAD, LIB_EDGE, LIB_MINI_START, LIB_MINI_END, LIB_CAPTION, LIB_PITCH,
    LIB_TOP, LIB_FIELD_BOTTOM, LIB_SHADE, LIB_LIST_TOP, LIB_SHELF_TOP, LIB_BOTTOM,
    LIB_LIST_START, LIB_LIST_END, LIB_EMPTY_TOP, LIB_RESULT_SIZE, LIB_RESULT_HEIGHT,
    LIB_RESULT_INSET, LIB_RESULT_TEXT, LIB_CAPTION_TOP, LIB_HEADING_PAD, LIB_HEADING_HEIGHT,
    LIB_INSET, LIB_RULE, LIB_RAIL_PITCH, LIB_RAIL_ASCENT, LIB_RAIL_INSET, LIB_PULL, LIB_METRICS
};
struct library_screen {
    float density;
    int width, top, bottom, left, right, cell_width, cell_height, icon, side, span, mini;
};
void library_metrics(struct library_screen s, int32_t out[LIB_METRICS]);

struct library_category {
    int columns, width, height, edge, y, rows;
};
struct library_category library_category(float density, int columns, int root, int cell_width,
                                         int cell_height, int icon, int count);
void library_captions(float *widths, int columns, int width, float density);
int library_category_top(int screen, int inset, int available, int height);

// The first eight words are the direct buffer's Java-readable frame.
// Each layout invalidates retained batches and recomputes the common
// horizontal interval where all columns intersect the viewport.
struct library_viewport {
    float sx, sy, tx, ty;
    int32_t dx, dy, width, height;
    int64_t min_dx, max_dx, key;
};
struct library_sample {
    int width, height, bitmap_w, bitmap_h, left, top, x, y, clip_top, clip_bottom;
    float zoom, subpixel, shift;
};
int library_capacity(const int32_t *positions, int count, int side, int height);
void library_columns(struct library_viewport *v, const int32_t *positions, int count, int side);
bool library_frame(struct library_viewport *v, struct library_sample s,
                   int min_dy, int max_dy, bool flat, uint64_t retained);
