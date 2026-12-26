// SPDX-License-Identifier: GPL-3.0-only
#ifndef GLASSYASS_FOLDER_H
#define GLASSYASS_FOLDER_H

#include <stdbool.h>
#include <stdint.h>

struct folder_grid {
    int columns, rows, size, pages, width, height, pad, dots;
};

struct folder_grid folder_grid(int count, bool wide, int room, int available,
                               int cell_w, int cell_h, int pad, int min_row,
                               int min_height, int dot_margin, int pitch);
struct folder_screen {
    float density;
    int width, height, left, top, right, bottom, cell_w, cell_h;
    int smallest_dp, width_dp;
    bool landscape, hinge;
};
struct folder_layout {
    struct folder_grid grid;
    int pitch, panel_bottom;
};
struct folder_layout folder_layout(int count, struct folder_screen s);
int folder_first_dot(const struct folder_grid *grid, int page);
int folder_icon_side(const struct folder_grid *grid, int icon, int gutter, int label);

struct folder_position {
    int title, panel, exit;
};
struct folder_position folder_position(int root, int top, int height, int title, int panel, int exit);

struct folder_view {
    int page, first, limit, first_dot, selected;
};
struct folder_view folder_view(const struct folder_grid *grid, int pixel);
// Stable pixel interval, dot changes and (on a page change only) a bounded
// strip edit. Each insertion is {child index, first rank, member limit}.
enum {
    FP_LOW, FP_HIGH, FP_PAGE, FP_FIRST, FP_LIMIT, FP_DOT_START, FP_SELECTED,
    FP_CLEAR, FP_LIGHT, FP_REBUILD, FP_DOT_WORDS,
    FP_FRONT = FP_DOT_WORDS, FP_BACK, FP_LEFT, FP_RIGHT, FP_SIDE, FP_INSERT,
    FP_STRIDE = 3, FP_WORDS = FP_INSERT + 3 * FP_STRIDE
};
int folder_pages(const struct folder_grid *g, int pixel, int previous, int dot_start,
                 int selected, int members, int icon, float density, int32_t out[FP_WORDS]);

struct folder_frame { float radius; int alpha; };
struct folder_frame folder_frame(float small, float large, float initial, bool open, float fraction);
int folder_scroll(float start, float end, float fraction);
struct folder_rect { int left, top, right, bottom; };
bool folder_close_tap(float x, float y, bool editing, struct folder_rect title, struct folder_rect panel);
bool folder_badge(float x, float y, float left, float top, int width);
float folder_badge_y(float top, int width);

struct folder_snap {
    int pixel, duration;
};
// A negative duration requests the cancel animation, including edge recovery.
struct folder_snap folder_snap(const struct folder_grid *grid, int page, int shown, int duration);

enum { FOLDER_MINIS = 9 };
struct folder_tile {
    int column_left, row_top, left, top, width, height;
};
struct folder_panel {
    int width, height, grid_top;
    int home_x, home_y, panel_x, panel_y;
    float left, top, source_width, source_height, translation_x, translation_y, unit;
};
struct folder_transform {
    float x, y, sx, sy;
};
struct folder_animation {
    struct folder_transform panel, tiles[FOLDER_MINIS];
    float radius;
};
struct folder_animation folder_animation(struct folder_panel panel,
                                         const struct folder_tile tiles[FOLDER_MINIS]);
float folder_radius(float small, float large, float initial, bool open, float fraction);

enum folder_event { FOLDER_START, FOLDER_MOVE, FOLDER_EXIT, FOLDER_ALARM, FOLDER_DROP, FOLDER_END };
enum folder_action {
    FOLDER_RESET_TIMER = 1, FOLDER_SCROLL = 2, FOLDER_HINT = 4, FOLDER_PREVIEW = 8,
    FOLDER_COLLAPSE = 16, FOLDER_ACCEPT = 32, FOLDER_COMMIT = 64
};
struct folder_effect {
    int actions, delay, pixel, rank;
};
struct folder_hit {
    float x, y; // Relative to the grid, including its horizontal padding.
    int dot;
    bool inside, strip;
};
struct folder_bounds {
    int box_left, box_top, panel_left, panel_top, panel_height, title_top, grid_top;
    int dots_top, dots_bottom, dot_left, pitch, first_dot;
    int exit_left, exit_top, exit_right, exit_bottom;
};
struct folder_drag {
    struct folder_grid grid;
    int count, page, origin, gap, hover, direction;
    float x, y; // Last pointer relative to the panel, retained for dwell alarms.
    enum { FD_IDLE, FD_TRACK, FD_EDGE, FD_SETTLE, FD_OUTSIDE, FD_CLOSED } phase;
};

void folder_start(struct folder_drag *d, int count, int page, int origin);
struct folder_hit folder_sample(struct folder_drag *d, enum folder_event event,
                                float x, float y, const struct folder_bounds *bounds);
struct folder_effect folder_step(struct folder_drag *d, enum folder_event event,
                                 struct folder_hit hit);

// Four words per cell on the current and adjacent pages.
enum { FOLDER_STRIDE = 4, FOLDER_WORDS = 3 * 16 * FOLDER_STRIDE };
int folder_moves(const struct folder_grid *grid, int current, int origin, int gap,
                 int target, bool animate, bool reduced, int32_t out[FOLDER_WORDS]);
// Resolve logical offsets against each measured cell, including weight rounding.
int folder_preview(const struct folder_grid *grid, int current, int origin, int gap,
                   int target, bool animate, bool reduced, const int32_t sizes[FOLDER_WORDS / 2],
                   int32_t out[FOLDER_WORDS]);

// Dialog lifecycle. Only the low two bits persist across events. The rest
// describe a single UI dispatch, including interrupted drag-out animations.
enum folder_window_event {
    FW_SHOW, FW_BACK, FW_LEAVE, FW_CANCEL, FW_RELEASE, FW_ANIMATION_END
};
enum folder_window_effect {
    FW_CLOSING = 1, FW_COLLAPSED = 2, FW_RENAME = 4, FW_OPEN = 8, FW_CLOSE = 16,
    FW_ANIMATE = 32, FW_RESET = 64, FW_SNAP = 128, FW_DISMISS = 256, FW_HIDE = 512,
    FW_RESET_STRIP = 1024
};
struct folder_window {
    bool current, attached, finishing, editing, dragging;
    bool measured, source, reduced, transparent, settling;
};
int folder_window_step(int state, enum folder_window_event event, struct folder_window window);

enum folder_edit_kind {
    FE_IGNORE, FE_DISMISS, FE_MENU, FE_REORDER, FE_REPLACE, FE_SPLIT, FE_EXTRACT
};
struct folder_edit { int kind, position; };
// A negative target extracts the app to Home. The returned position is
// either its insertion slot or the scroll pixel of the new folder page.
struct folder_edit folder_member_edit(int slot, int slots, int pins, int members,
    int from, int target, bool stale, int page_size, int width);
int folder_saved_pins(int action, int dock, int saved, int from, int to);

#endif
