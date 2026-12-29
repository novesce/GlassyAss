// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>
#include <stdbool.h>

// Four shared quadrants in reading order. Glyph corners index the same
// START/END, TOP/BOTTOM table in Java, leaving RTL resolution to Android.
enum { LIB_GLYPH_CORNER, LIB_PAD_START, LIB_PAD_TOP, LIB_PAD_BOTTOM,
       LIB_MINI_X, LIB_MINI_Y, LIB_MINI_ITEM, LIB_QUAD_WORDS };
enum { LIB_QUADS = 4 };

// Shared shelf geometry in pixels. Each dp term is independently rounded.
enum library_metric {
    LIB_PAD, LIB_EDGE, LIB_MINI_START, LIB_MINI_END, LIB_CAPTION, LIB_PITCH,
    LIB_TOP, LIB_FIELD_BOTTOM, LIB_SHADE, LIB_LIST_TOP, LIB_SHELF_TOP, LIB_BOTTOM,
    LIB_LIST_START, LIB_LIST_END, LIB_EMPTY_TOP, LIB_RESULT_SIZE, LIB_RESULT_HEIGHT,
    LIB_RESULT_INSET, LIB_RESULT_TEXT, LIB_CAPTION_TOP, LIB_HEADING_PAD, LIB_HEADING_HEIGHT,
    LIB_INSET, LIB_RULE, LIB_RAIL_PITCH, LIB_RAIL_ASCENT, LIB_RAIL_INSET, LIB_PULL,
    LIB_FIELD_START, LIB_FIELD_CLEAR, LIB_CLEAR_SIZE, LIB_EMPTY_SIZE, LIB_CATEGORY_BOTTOM,
    LIB_TITLE_START, LIB_TITLE_TOP, LIB_TITLE_BOTTOM, LIB_FIELD_HEIGHT, LIB_QUADRANTS,
    LIB_METRICS = LIB_QUADRANTS + LIB_QUADS * LIB_QUAD_WORDS
};
struct library_screen {
    float density;
    int width, top, bottom, left, right, cell_width, cell_height, icon, side, span, mini;
};
void library_text_metrics(int32_t out[LIB_METRICS], float density, float caption, float body, float field);
void library_metrics(struct library_screen s, int32_t out[LIB_METRICS]);

// Header and search states follow the construction-only quadrants.
enum { LIB_SCROLL_BOTTOM = LIB_METRICS, LIB_CANCEL_MAX, LIB_FIELD_COLOR, LIB_CARD_COLOR,
       LIB_BROWSE, LIB_QUERY = LIB_BROWSE + 5, LIB_PREVIEW_LTR = LIB_QUERY + 5,
       LIB_PREVIEW_RTL = LIB_PREVIEW_LTR + LIB_QUADS * 4, LIB_PROFILE = LIB_PREVIEW_RTL + LIB_QUADS * 4 };
void library_profile(struct library_screen s, bool legacy, bool night, int32_t out[LIB_PROFILE]);

// One record per group. Input is the member count in the first word.
// Output describes the row break, direct targets, expansion tile and the
// offset of each occupied quadrant in the shared measured-icon stream.
enum { LIB_ROW_START, LIB_DIRECT, LIB_MINIS, LIB_CELLS, LIB_OFFSETS,
       LIB_GROUP_WORDS = LIB_OFFSETS + LIB_QUADS };
int library_groups(int32_t *groups, int count, int columns);
// Borrow the measured rectangle stream until the first layout. Each group
// receives its first cell or LIB_END. Each cell links to the next and has
// a quadrant, then a direct glyph or a run of (x, y, app) previews.
void library_cells(int32_t *icons, int32_t *groups, int count, const int32_t *profile);

// Compact Java input/output. Each pair starts with a member count, then
// becomes (row break, first cell). Expanded offsets live on the C stack.
enum { LIB_PAIR = 2 };
int library_overview(int32_t *pairs, int count, int columns, int32_t *icons, const int32_t *profile);

// Overwrite measured label widths with unscaled baselines, after two
// horizontal origins. Return the intrinsic width including the gutter.
enum { LIB_RAIL_LTR, LIB_RAIL_RTL, LIB_BASELINES };
int library_rail(float *rail, int count, int pitch, int ascent, int gutter);
// Negative rejects the gesture. Otherwise the low word is the next haptic
// anchor and the high word requests selection of that anchor.
int64_t library_rail_action(int hit, int last);

enum { LIB_CLEAR_X, LIB_CLEAR_Y, LIB_RADIUS, LIB_STROKE, LIB_X0, LIB_Y0, LIB_X1, LIB_Y1,
       LIB_CLEAR_WORDS };
void library_clear(float *out, int width, int height, int size, int inset, bool rtl);

// Each measured cell contains up to four icons. The first word links the
// dirty cells, so a partial layout never visits unchanged or hidden cards.
enum { LIB_NEXT, LIB_COUNT, LIB_LEFT, LIB_CELL_TOP, LIB_WIDTH, LIB_HEIGHT, LIB_RECTS };
enum { LIB_READY = -2, LIB_CLIPPED = -3, LIB_END = -1 };
void library_icons(int32_t *data, int words, int first);
void library_bounds(int32_t *data, int words, int first);

struct library_category {
    int columns, width, height, edge, y, rows;
};
struct library_category library_category(float density, int columns, int root, int cell_width,
                                         int cell_height, int icon, int count);
// Header followed by one start per app row and an exclusive end sentinel.
enum { LIB_CATEGORY_HEADER = 6 };
void library_category_plan(int32_t *plan, struct library_category c, int count);
void library_captions(float *widths, int columns, int width, float density);
// Append the first distinct measured width and the inset for each integral
// width through saturation. Null output sizes the complete category plan.
int library_category_bindings(int32_t *plan, struct library_category c, int count, float density);
int library_category_top(int screen, int inset, int available, int height);

// Only nonempty runs cross to the UI. Each run is (first, end, layer).
struct shelf_update;
enum { LIB_BAND_HEADER = 5, LIB_BAND_WORDS = LIB_BAND_HEADER + 4 * 3 };
int library_layers(int32_t *out, const struct shelf_update *update);
// Once the construction stream is emitted the four quadrant descriptions
// are dead. Their slots hold the layer runs and up to seven rim offsets.
enum { LIB_BAND = LIB_QUADRANTS, LIB_RIMS = LIB_BAND + LIB_BAND_WORDS };
enum { LIB_LENS_X = LIB_MINI_START, LIB_LENS_Y = LIB_MINI_END,
       LIB_LENS_RIGHT = LIB_RIMS + 7, LIB_LENS_WIDTH, LIB_LENS_HEIGHT, LIB_LENS_GAP };
static_assert(LIB_LENS_GAP + 1 == LIB_METRICS);
void library_header(int32_t *profile, float density);

struct shelf_search;
enum { LIB_SEARCH_WORDS = 5 };
void library_search(float *out, const struct shelf_search *frame, float progress);

struct sections_rail;
void library_index(float *out, const struct sections_rail *rail, int pitch, int count);

// The first ten words are the direct buffer's Canvas frame. The inclusive
// top interval allows integer scroll hits without a JNI call. Invalidate it
// on any other change to the viewport, origins or Canvas mode.
enum { LIB_COLUMNS = 4 };
enum { LIB_FLOATS, LIB_INDICES, LIB_SLOTS, LIB_BOX_BYTES, LIB_MASK_BYTES, LIB_STORAGE };
struct library_viewport {
    float sx, sy, tx, ty;
    int32_t dx, dy, width, height;
    int32_t min_top, max_top;
    int32_t storage[LIB_STORAGE]; // Layout only, retained across paint frames.
    int32_t exposed; // First batch only. -1 if no visibility mask was applied.
    int64_t min_dx, max_dx, key;
    int32_t left[LIB_COLUMNS], columns, side;
    int32_t min_dy, max_dy;
    uint64_t retained;
};
struct library_sample {
    int width, height, bitmap_w, bitmap_h, left, top, x, y, clip_top, clip_bottom;
    float zoom, subpixel, shift;
};
// Only for a retained, single mesh batch. Nonnegative results reuse the
// selected index prefix. FULL means the complete array is already present.
enum { LIB_FULL = -1, LIB_DIRTY = -2, LIB_SELECT = -3, LIB_RESTORE = -4 };
int library_selection(int previous, int total, bool eligible);
int library_capacity(const int32_t *positions, int count, int side, int height);
int library_storage(struct library_viewport *v, const int32_t *positions, int count,
                    int side, int height, bool legacy, int capacity);
struct card_mesh;
int library_mesh_storage(struct library_viewport *v, const int32_t *positions, int count,
                         const struct card_mesh *mesh, int height, int capacity);
void library_columns(struct library_viewport *v, const int32_t *positions, int count, int side);
uint64_t library_frame(struct library_viewport *v, struct library_sample s, bool flat);
void library_retain(struct library_viewport *v, struct library_sample s, uint64_t batch,
                    int min_dy, int max_dy);
