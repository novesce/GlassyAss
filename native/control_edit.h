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
