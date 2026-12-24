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
struct folder_drag {
    struct folder_grid grid;
    int count, page, origin, gap, hover, direction;
    enum { FD_IDLE, FD_TRACK, FD_EDGE, FD_SETTLE, FD_OUTSIDE, FD_CLOSED } phase;
};

void folder_start(struct folder_drag *d, int count, int page, int origin);
struct folder_effect folder_step(struct folder_drag *d, enum folder_event event,
                                 struct folder_hit hit);

// Four words per cell on the current and adjacent pages.
enum { FOLDER_STRIDE = 4, FOLDER_WORDS = 3 * 16 * FOLDER_STRIDE };
int folder_moves(const struct folder_grid *grid, int current, int origin, int gap,
                 int target, bool animate, bool reduced, int32_t out[FOLDER_WORDS]);

#endif
