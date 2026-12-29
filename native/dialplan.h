// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "home.h"
#include <stddef.h>
#include <stdint.h>

// Shared by measurement and drawing. Each metric rounds independently.
enum { SEARCH_LENS_DP = 10, SEARCH_GAP_DP = 4, SEARCH_INSET_DP = 9 };

// Each second has stepped hour/minute, sweeping hour/minute and seconds.
// The round widget, bitmap widget and adaptive icon use different pairs.
enum { DIAL_ANGLES = 5, DIAL_MINUTE = 60 * DIAL_ANGLES, DIAL_DATE = 3 + 31 };
// The adaptive icon uses one stepped hour, 60 minute sweeps and 60 seconds.
// The widget receives the minute of the 12-hour cycle as a scalar instead.
enum { DIAL_SWEEP = 1 + 60, DIAL_ICON = DIAL_SWEEP + 60, DIAL_ORIGINS = 4 };
// Only the stepped hour and minute sweep cross JNI. On date changes append
// the two text origins, measured at their fitted sizes by Android.
int dial_live(int hour, int minute, const float *centers, float out[DIAL_SWEEP + DIAL_ORIGINS]);
enum { BADGE_DELAY = 50, BADGE_DURATION = 150 };
int dial_badge(int64_t elapsed);
int dial_icon_minute(int hour, int minute, float out[DIAL_ICON]);
void dial_tick(int time, int second, float out[DIAL_ANGLES]);
void dial_minute(int hour, int minute, float out[DIAL_MINUTE]);
void dial_date(float weekday, float day, float month, int offset, int today, float out[DIAL_DATE]);

struct dial_layout {
    float spacing, weight, baseline, caption_width, widget_width, folder_unit;
    float scale, width, height, small_width, small_height, control_width, control_height;
    float shelf_width, shelf_height, backdrop_width, backdrop_height;
};
struct dial_layout dial_layout(int width, int height, float density, int pitch, int icon, int label,
                               bool themed);

// Keep the whole padded source rectangle for each pane in a single
// texture. Splitting a filtered draw at a half-pixel edge changes coverage.
// Use the same inset as pane_plan, rounded outward for downscaled bakes.
enum { PANE_INSET_DP = 5 };
static inline unsigned dial_glass_top(const struct grid *g, unsigned height) {
    float y = g->search.y < g->dock.y ? g->search.y : g->dock.y;
    y -= PANE_INSET_DP * g->scale;
    if (!(y > 0 && y <= g->height)) return 0;
    return (unsigned)(y * (height / g->height));
}

// Surface supplies the live Android resources once per frame. All layer
// selection and transforms are then resolved alongside the geometry.
enum canvas_input {
    HAS_LEFT = 1, HAS_RIGHT = 2, TITLE_LEFT = 4, TITLE_RIGHT = 8,
    EDIT_BADGES = 16, REDUCE_TINT = 32, HAS_ACCENT = 64, PAN_SKY = 128,
    LIVE_SECONDS = 256, MODE_SHIFT = 9, MODE_MASK = 7,
    SHOW_LABELS = 4096, DIGITAL_DIAL = 8192, BITMAP_DIAL = 16384, BARE_DIAL = 32768,
    FOLDER_LENS = 65536, REPLACE_DOCK = 131072, REPLACE_PILL = 262144, DOCK_SHIFT = 19
};
unsigned dial_style(const int32_t *look, bool themed, bool labels, bool lite);
// First word of each direct row. The low nibble selects the drawing
// primitive. All bits are exactly representable by a binary32 value.
// Reuse the visible word so the draw list needs no second allocation.
enum draw_op {
    DRAW_NONE = 0, DRAW_KIND = 15, DRAW_BADGE = 16, DRAW_FOCUS = 32,
    DRAW_HOSTED = 64, DRAW_TITLE = 128, DRAW_SECONDS = 256,
    DRAW_FAST = 512, DRAW_AERO = 1024, DRAW_FROST = 2048,
    DRAW_LENS = 4096, DRAW_LAUNCHER = 8192, DRAW_CLIP = 16384,
    DRAW_FLAT = 32768, DRAW_ACCENT = 65536, DRAW_SEARCH = 131072,
    DRAW_ROTATE = 262144, DRAW_FLIP = 524288, DRAW_SCALE = 1048576,
    DRAW_DRAG = 2097152, DRAW_GROUP = 4194304, DRAW_MOVE = 8388608,
    // Kind-specific bits share the 24-bit opcode with pane layers.
    DRAW_FOLDER_GLASS = DRAW_LENS, DRAW_DIMMED = DRAW_FLAT, DRAW_DIGITAL = DRAW_FAST,
    DRAW_FACE = DRAW_AERO, DRAW_BARE = DRAW_FROST, DRAW_COATING_ONLY = DRAW_HOSTED
};
static_assert((int)GRID_RUN <= (int)DRAW_KIND, "canvas opcode overflow");

// Two adjacent pages at most. Android commits one native-order 16-bit
// tag per display list after recording, independent of the replay links.
enum { PAGE_NODE = 13, PAGE_HIT, PAGE_STATIC_TAG, PAGE_CLOCK_TAG };
// GRID_RUN has no edit pose. Reserve two of its words for lazy replay.
enum { PAGE_PREPARED = 2, PAGE_UNIT = 3 };

struct dial_view {
    int width, height, glass_width, glass_height;
    float density, baseline, folder_unit, search_width, search_baseline;
    int roundness, seed;
    int64_t elapsed;
    bool retained, launcher;
    const unsigned char *folders;
    int item_count, focus; // focus is the one-based slot, zero while inactive
    unsigned controls;
    // Optional committed RenderNode tags. Without them, emit all rows.
    const float *page_tags;
    int second;
};

// One parallel row per home command. Keep the original scene in screen space
// for launch and badge hit tests, even when recording a page in local space.
enum { DIAL_WORDS = 32 };
struct dial_row {
    union {
        float words[DIAL_WORDS];
        struct {
            float op, moving, pose[3], cx, cy, caption_x, caption_y;
            union {
                struct { float alpha; } page;
                struct {
                    float x, y, size, radius, columns[3], rows[3], spot_x, spot_y, tile, opacity;
                } app;
                struct {
                    float width, height, dp_width, dp_height, pivot_x, pivot_y, rotation, rotation_y, scale, alpha;
                    float corner, stroke, radius, hand_width, hour_y, minute_y, second_width, tail_y, tip_y;
                    float minute_inset, second_inset, left, top;
                } widget;
                struct {
                    float radius, crop[4], target[4], border, inner, small;
                    float alpha, stroke, x, y, lens, x0, y0, x1, y1, text_x, text_y;
                } pane;
                struct {
                    float left, top, right, bottom, radius, stroke;
                } drop;
                struct {
                    float radius, alpha;
                } dot;
            };
        };
    };
};
static_assert(sizeof(struct dial_row) == DIAL_WORDS * sizeof(float), "Surface plan stride");

// Android owns the allocation. One aligned window contains both the
// on-screen touch scene and its matching drawing commands. Never retain
// an address after JNI returns. Row 191 is reserved for frame metadata.
struct dial_buffer {
    alignas(64) struct command scene[MAX_COMMANDS];
    alignas(64) struct dial_row draw[MAX_COMMANDS];
};
static_assert(offsetof(struct dial_buffer, draw) == 192 * 32);
static_assert(sizeof(struct dial_buffer) == 192 * (32 + 128));
static inline int dial_padding(const void *base) {
    return (-(uintptr_t)base) & (alignof(struct dial_buffer) - 1);
}

void dial_page(float *row, const float *tags, unsigned page, int second);
float dial_replay_app(const struct command *c, float offset, float unit, struct dial_row *out);
bool dial_frame(const struct dial_view *view, const struct command *scene, int count,
                struct dial_row *rows);
