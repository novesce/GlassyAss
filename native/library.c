// SPDX-License-Identifier: GPL-3.0-only
#include "library.h"
#include "cards.h"
#include "gnu23.h"
#include "launcher_math.h"
#include <stddef.h>

void library_metrics(struct library_screen s, int32_t out[LIB_METRICS]) {
    float d = s.density;
    int pad = ga_dp(12, d) / 2, edge = s.side / 2;
    int pitch = gnu_max(1, (edge - 3 * pad) / 2);
    out[LIB_PAD] = pad;
    out[LIB_EDGE] = edge;
    out[LIB_MINI_START] = pad + (pitch - s.mini) / 2;
    out[LIB_MINI_END] = out[LIB_MINI_START] + pitch;
    out[LIB_CAPTION] = ga_dp(37, d);
    out[LIB_PITCH] = s.side + out[LIB_CAPTION];

    int top = gnu_max(0, ga_dp(48, d) - s.top);
    out[LIB_TOP] = top;
    out[LIB_FIELD_HEIGHT] = ga_dp(44, d);
    out[LIB_FIELD_BOTTOM] = top + out[LIB_FIELD_HEIGHT];
    out[LIB_SHADE] = out[LIB_FIELD_BOTTOM] + ga_dp(120, d) - ga_dp(92, d);
    out[LIB_LIST_TOP] = top + ga_dp(100, d) - ga_dp(48, d);
    out[LIB_SHELF_TOP] = out[LIB_LIST_TOP] + ga_dp(16, d);
    out[LIB_BOTTOM] = ga_dp(26, d) + s.bottom;
    int margin = gnu_max(0, (s.width - s.left - s.right - s.span) / 2);
    // Preserve the original asymmetric relative insets and truncation.
    out[LIB_LIST_START] = gnu_max(0, margin - (int)(.8f * ((s.cell_width - s.icon) / 2)));
    out[LIB_LIST_END] = gnu_max(0, margin - (int)(.8f * ((s.cell_height - s.icon) / 2)));
    out[LIB_EMPTY_TOP] = out[LIB_LIST_TOP] + ga_dp(40, d);
    int result_pitch = (int)(s.cell_width * .8f);
    out[LIB_RESULT_SIZE] = (int)(s.icon * .8f);
    out[LIB_RESULT_HEIGHT] = gnu_max(ga_dp(48, d), result_pitch);
    out[LIB_RESULT_INSET] = (result_pitch - out[LIB_RESULT_SIZE]) / 2;
    out[LIB_INSET] = ga_dp(12, d);
    out[LIB_RESULT_TEXT] = result_pitch + out[LIB_INSET];
    out[LIB_CAPTION_TOP] = ga_dp(3, d);
    out[LIB_HEADING_PAD] = ga_dp(6, d);
    out[LIB_HEADING_HEIGHT] = ga_dp(34.5f, d);
    out[LIB_RULE] = gnu_max(1, ga_dp(.5f, d));
    out[LIB_RAIL_PITCH] = ga_dp(13.5f, d);
    out[LIB_RAIL_ASCENT] = out[LIB_RAIL_PITCH] - ga_dp(2, d);
    out[LIB_RAIL_INSET] = ga_dp(.7f, d);
    out[LIB_PULL] = ga_dp(100, d);
    out[LIB_FIELD_START] = ga_dp(38, d);
    out[LIB_FIELD_CLEAR] = ga_dp(32, d);
    out[LIB_CLEAR_SIZE] = ga_dp(16, d);
    out[LIB_EMPTY_SIZE] = ga_dp(54, d);
    out[LIB_CATEGORY_BOTTOM] = ga_dp(74, d);
    out[LIB_TITLE_START] = ga_dp(14, d);
    out[LIB_TITLE_TOP] = ga_dp(48, d);
    out[LIB_TITLE_BOTTOM] = ga_dp(24, d);
}

void library_groups(int32_t *groups, int count, int columns) {
    columns = gnu_max(1, columns);
    int remaining = 0;
    for (int i = 0; i < count; ++i, groups += LIB_GROUP_WORDS) {
        int n = gnu_max(0, groups[0]);
        groups[LIB_ROW_START] = !remaining;
        if (!remaining) remaining = columns;
        --remaining;
        // A fourth app still launches directly. Only larger groups spend
        // the fourth quadrant on a preview of apps 4 through 7.
        groups[LIB_DIRECT] = n <= 4 ? n : 3;
        groups[LIB_MINIS] = n <= 4 ? 0 : gnu_min(4, n - 3);
    }
}

void library_icons(int32_t *data, int words, int first) {
    while (first >= 0 && words >= LIB_RECTS && first <= words - LIB_RECTS) {
        int32_t *cell = data + first;
        int next = cell[LIB_NEXT], count = cell[LIB_COUNT];
        if (next < LIB_END || count < 1 || count > 4 || words - first - LIB_RECTS < 4 * count)
            return;
        bool clipped = false;
        for (int i = 0; i < count; ++i) {
            int32_t *r = cell + LIB_RECTS + 4 * i;
            clipped |= r[0] < 0 || r[1] < 0 || r[2] > cell[LIB_WIDTH] || r[3] > cell[LIB_HEIGHT];
            // Java adds view coordinates as ints before converting to float.
            r[0] += (uint32_t)cell[LIB_LEFT];
            r[1] += (uint32_t)cell[LIB_CELL_TOP];
            r[2] += (uint32_t)cell[LIB_LEFT];
            r[3] += (uint32_t)cell[LIB_CELL_TOP];
        }
        // A partial miniature needs Android's clip for the entire cell.
        cell[LIB_NEXT] = clipped ? LIB_CLIPPED : LIB_READY;
        first = next;
    }
}

struct library_category library_category(float density, int columns, int root, int cell_width,
                                         int cell_height, int icon, int count) {
    columns = gnu_max(1, columns);
    int width = gnu_min(root, cell_width * columns);
    int height = gnu_max(ga_dp(48, density), cell_height);
    int caption = ga_dp(18, density);
    int size = gnu_min(icon, width / columns);
    int edge = gnu_min(size, gnu_max(1, height - caption));
    int y = gnu_clamp(height - edge - caption, 0, (height - edge) / 2);
    int rows = 1 + (count > 0 ? 1 + (count - 1) / columns : 0);
    return (struct library_category){columns, width, height, edge, y, rows};
}

void library_captions(float *widths, int columns, int width, float density) {
    if (columns <= 0) return;
    int cell = width / columns, low = ga_dp(1, density), high = ga_dp(5, density);
    for (int x = 0; x < columns; ++x) {
        // Only a narrow band below the cell width needs integer conversion.
        float measured = widths[x];
        int spare = measured >= cell ? 0 : cell - (int)ceilf(measured);
        widths[x] = gnu_clamp(spare / 2 - 1, low, high);
    }
}

int library_category_top(int screen, int inset, int available, int height) {
    int center = screen / 2 - inset;
    return gnu_max(0, gnu_min(available - height, center - height / 2));
}

// A fractional pull expands the clip by one pixel. For any integer dy,
// the visible row origins therefore span at most height + side - 1 pixels.
// Count a whole row even when the panel slides part of it offscreen.
int library_capacity(const int32_t *positions, int count, int side, int height) {
    if (count <= 0) return 0;
    if (height <= 0 || side <= 0) return gnu_min(count, CARD_BATCH);
    int first = 0, max = 0;
    for (int i = 0; i < count; ++i) {
        int64_t top = positions[2 * i + 1];
        while (top - positions[2 * first + 1] >= (int64_t)height + side) ++first;
        max = gnu_max(max, i - first + 1);
        if (max == CARD_BATCH) break;
    }
    return max;
}

void library_columns(struct library_viewport *v, const int32_t *positions, int count, int side) {
    *v = (struct library_viewport){.min_dx = INT64_MIN, .max_dx = INT64_MAX,
                                   .side = side, .min_top = 1};
    for (int i = 0; i < count; ++i) {
        int left = positions[i * 2];
        v->min_dx = gnu_max(v->min_dx, 1LL - side - left);
        v->max_dx = gnu_min(v->max_dx, -1LL - left);
        if (v->columns < 0) continue;
        int j = 0;
        while (j < v->columns && v->left[j] != left) ++j;
        if (j == v->columns) {
            if (j == LIB_COLUMNS) v->columns = -1;
            else v->left[v->columns++] = left;
        }
    }
}

// During a slide even a partly exposed shelf can keep its exact vertices,
// UVs and indices while the same columns intersect the clip. Match the two
// strict edge tests in cards.c. Irregular layouts still have a safe key.
static int64_t column_key(const struct library_viewport *v, int dx, int width) {
    if (dx >= v->min_dx && (int64_t)dx - width <= v->max_dx) return INT64_MIN;
    if (v->columns < 0) return dx;
    int mask = 0;
    for (int i = 0; i < v->columns; ++i) {
        int64_t x = (int64_t)v->left[i] + dx;
        if (x < width && x + v->side > 0) mask |= 1 << i;
    }
    return mask;
}

uint64_t library_frame(struct library_viewport *v, struct library_sample s, bool flat) {
    static_assert(offsetof(struct library_viewport, dx) == 16);
    static_assert(offsetof(struct library_viewport, height) == 28);
    static_assert(offsetof(struct library_viewport, min_top) == 32);
    static_assert(offsetof(struct library_viewport, max_top) == 36);
    // Preserve fractional registration even if the mesh batch is reusable.
    v->sx = s.width / (s.zoom * s.bitmap_w);
    v->sy = s.height / (s.zoom * s.bitmap_h);
    v->tx = -(float)s.left - (s.x + s.subpixel) / s.zoom;
    v->ty = -(float)s.top - s.shift - s.y / s.zoom;
    int dx = s.zoom == 1 ? s.x + s.left + (int)ceilf(s.subpixel) : s.left;
    int dy = s.top + (int)ceilf(s.shift) - s.clip_top;
    int w = s.width + (s.subpixel != 0);
    int h = s.clip_bottom - s.clip_top + (s.shift != truncf(s.shift));
    int64_t key = column_key(v, dx, w);
    bool reuse = v->retained && flat == ((v->retained >> 16) == 0) && key == v->key &&
        (v->columns >= 0 || w == v->width) && h == v->height &&
        dy >= v->min_dy && dy <= v->max_dy;
    v->key = key;
    v->dx = dx;
    v->dy = dy;
    v->width = w;
    v->height = h;
    // The projection of the dy interval into scroll coordinates can
    // change even on a hit (e.g. returning to unit zoom).
    library_retain(v, s, reuse ? v->retained : 0, v->min_dy, v->max_dy);
    return v->retained;
}

void library_retain(struct library_viewport *v, struct library_sample s, uint64_t batch,
                    int min_dy, int max_dy) {
    // A continuation will overwrite the same arrays. Its tail must never
    // become the cached first batch. Empty/failed draws also force a retry.
    v->retained = batch >> 32 ? 0 : batch;
    v->min_dy = min_dy;
    v->max_dy = max_dy;
    v->min_top = 1;
    v->max_top = 0;
    if (!v->retained || s.zoom != 1 || s.shift != 0) return;
    v->min_top = gnu_clamp((int64_t)min_dy + s.clip_top, INT32_MIN, INT32_MAX);
    v->max_top = gnu_clamp((int64_t)max_dy + s.clip_top, INT32_MIN, INT32_MAX);
}
