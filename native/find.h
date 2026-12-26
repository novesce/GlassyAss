// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>

// Android dispatch still goes to the ScrollView and its children. These
// actions only affect the keyboard. Event values match MotionEvent.
enum find_event { FIND_DOWN = 0, FIND_UP = 1, FIND_MOVE = 2, FIND_CANCEL = 3, FIND_POINTER_DOWN = 5 };
enum find_ime { FIND_KEEP, FIND_HIDE, FIND_SHOW };
struct find_pull {
    int pointer;
    float x0, y0, last_y, pull;
    bool tracking, dragging, hidden;
};
struct find_input {
    int event, pointer, slop;
    float x, y;
    bool can_up, can_down, focused, has_text;
};
enum find_ime find_touch(struct find_pull *, struct find_input);

struct find_grid {
    int columns, pitch, icon, top, cell_top, gap, label_width, chip_gap;
    int hit_gap, hit_end;
};
struct find_grid find_grid(int columns, int cell, int icon, int width, int height, bool tablet, float density);

struct find_bounds {
    int width, surface_width, left, right;
    int padding_bottom, inset_bottom, surface_bottom;
};
struct find_margins {
    int list, field;
};
struct find_margins find_margins(const struct find_grid *, struct find_bounds);
int find_hit(const struct find_grid *, int width, int padding, float text_width);
int find_focus(int height, int row_top, int row_height);

struct find_history {
    int used, rows;
};
// Feed measured chips in display order. Zero starts a row, a positive
// value separates chips in the row, and -1 ends the two-row history.
int find_chip(struct find_history *, const struct find_grid *, int width);
// Replace the fitting prefix of measured widths with its row gaps.
int find_chips(const struct find_grid *, int *widths, int count);

// The title occupies bit zero. The other bits follow the displayed rows,
// whose identities are positions in the overlay's immutable search index.
enum { FIND_RESULTS = 8 };
struct find_display {
    int count, ids[FIND_RESULTS];
};
int find_changes(struct find_display *previous, const int *ids, int count);

// The title precedes the visible cells, matching the Android child positions.
enum { FIND_MORE, FIND_COUNT, FIND_TOGGLE, FIND_TITLE, FIND_CELLS, FIND_WORDS = FIND_CELLS + FIND_RESULTS };
enum { FIND_ARRIVE = 1, FIND_FIRST = 2, FIND_DIVIDER = 4 };
void find_rows(int *out, struct find_display *previous, const int *ids,
               int first, int total, bool expanded);

// The bind plan replaces flags with delays, -1 for stationary rows.
enum { FIND_SOURCE = FIND_WORDS, FIND_DIVIDERS, FIND_BIND_WORDS };
void find_bind(int *out, struct find_display *previous, const int *ids,
               int first, int total, bool expanded, bool reduced);
enum { FIND_SUGGEST_WORDS = 7 };
void find_suggestions(int *out, int first_count, int total, int pitch);

struct find_arrival {
    float alpha, translation;
    int delay_ms;
};
struct find_arrival find_arrival(int position, float fraction);
