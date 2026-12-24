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

#endif
