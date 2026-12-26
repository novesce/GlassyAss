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
    LIB_INSET, LIB_RULE, LIB_RAIL_PITCH, LIB_RAIL_ASCENT, LIB_RAIL_INSET, LIB_PULL,
    LIB_FIELD_START, LIB_FIELD_CLEAR, LIB_CLEAR_SIZE, LIB_EMPTY_SIZE, LIB_CATEGORY_BOTTOM,
    LIB_TITLE_START, LIB_TITLE_TOP, LIB_TITLE_BOTTOM, LIB_FIELD_HEIGHT, LIB_METRICS
};
struct library_screen {
    float density;
    int width, top, bottom, left, right, cell_width, cell_height, icon, side, span, mini;
};
void library_metrics(struct library_screen s, int32_t out[LIB_METRICS]);

// One record per group. Input is the member count in the first word.
// Output describes the row break, direct launch targets and expansion tile.
enum { LIB_ROW_START, LIB_DIRECT, LIB_MINIS, LIB_GROUP_WORDS };
void library_groups(int32_t *groups, int count, int columns);

// Each measured cell contains up to four icons. The first word links the
// dirty cells, so a partial layout never visits unchanged or hidden cards.
enum { LIB_NEXT, LIB_COUNT, LIB_LEFT, LIB_CELL_TOP, LIB_WIDTH, LIB_HEIGHT, LIB_RECTS };
enum { LIB_READY = -2, LIB_CLIPPED = -3, LIB_END = -1 };
void library_icons(int32_t *data, int words, int first);

struct library_category {
    int columns, width, height, edge, y, rows;
};
struct library_category library_category(float density, int columns, int root, int cell_width,
                                         int cell_height, int icon, int count);
void library_captions(float *widths, int columns, int width, float density);
int library_category_top(int screen, int inset, int available, int height);

// The first ten words are the direct buffer's Canvas frame. The inclusive
// top interval allows integer scroll hits without a JNI call. Invalidate it
// on any other change to the viewport, origins or Canvas mode.
enum { LIB_COLUMNS = 4 };
struct library_viewport {
    float sx, sy, tx, ty;
    int32_t dx, dy, width, height;
    int32_t min_top, max_top;
    int64_t min_dx, max_dx, key;
    int32_t left[LIB_COLUMNS], columns, side;
    int32_t min_dy, max_dy;
    uint64_t retained;
};
struct library_sample {
    int width, height, bitmap_w, bitmap_h, left, top, x, y, clip_top, clip_bottom;
    float zoom, subpixel, shift;
};
int library_capacity(const int32_t *positions, int count, int side, int height);
void library_columns(struct library_viewport *v, const int32_t *positions, int count, int side);
uint64_t library_frame(struct library_viewport *v, struct library_sample s, bool flat);
void library_retain(struct library_viewport *v, struct library_sample s, uint64_t batch,
                    int min_dy, int max_dy);
