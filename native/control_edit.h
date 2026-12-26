// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { CONTROL_SLOTS = 12, CONTROL_COLUMNS = 4 };
enum control_change { CONTROL_SET, CONTROL_REMOVE, CONTROL_SWAP };
struct control_edit_grid {
    int left, top, small, large, gap, tiles, add, height;
};
struct control_edit_grid control_edit_grid(int width, int height, int short_side, bool tablet,
                                 int header, int footer, int margin);
int control_change(int32_t order[CONTROL_SLOTS], int count, enum control_change change,
                   int position, int value);

// Low four bits hold the new count, followed by twelve changed slot bits
// (including the add affordance) and a flag for unsaved edits.
enum { CONTROL_DIRTY = 1 << 16 };
int control_edit_step(int32_t order[CONTROL_SLOTS], int count, enum control_change action,
                      int index, int value, const int32_t *original, int saved);
int control_edit_page(int page, float down, float up, int threshold);

// Layout suffix for the board, after the original eight grid words.
struct control_board {
    int padding, remove, height;
    struct { int x, y; } slots[CONTROL_SLOTS];
};
struct control_board control_board(const struct control_edit_grid *g, int available);

// The picker and recorder keep their Android objects in their original order.
// Text is packed in UTF-16, with exclusive ends, including empty labels.
struct control_catalog {
    int count, length;
    const int32_t *ends;
    const uint16_t *text;
    int32_t *matches;
};
int control_filter(struct control_catalog c, const uint16_t *query, int length,
                   const int32_t *order, int used);
int control_packages(struct control_catalog c, const uint16_t *self, int length);
