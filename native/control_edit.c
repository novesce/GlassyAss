// SPDX-License-Identifier: GPL-3.0-only
#include "control_edit.h"
#include <string.h>

// The fixed controls occupy two rows of large tiles. Three rows of
// shortcuts stay reserved, including the empty circles during editing.
struct control_edit_grid control_edit_grid(int width, int height, int short_side, bool tablet,
                                 int header, int footer, int margin) {
    int base = tablet ? short_side / 2 - 15 : short_side;
    if (base > width) base = width;
    if (base < 1) base = 1;
    int step = base >= 100 ? base / 100 : 1;
    for (int size = base;; size -= step) {
        int s = size * 18 / 100, g = size / 25, large = size * 2 / 5;
        int top = size / 10 + 4 * g + g / 2 + s / 2 - (tablet ? s : 0);
        if (top < header) top = header;
        int first = top + 2 * (large + g);
        int add = first + 2 * (s + g) + s + margin;
        if (add + footer <= height || size <= base / 2)
            return (struct control_edit_grid){(width - 2 * large - g) / 2, top, s, large,
                                         g, first, add, add + footer};
    }
}

// Entries are indices into the editor's immutable catalog. A drop exchanges
// two occupied slots; only removal compacts the remaining controls.
int control_change(int32_t order[CONTROL_SLOTS], int count, enum control_change change,
                   int position, int value) {
    if (count < 0 || count > CONTROL_SLOTS || position < 0 || position > count)
        return -1;
    if (change == CONTROL_SET) {
        if (value < 0 || position == CONTROL_SLOTS) return -1;
        for (int i = 0; i < count; ++i)
            if (order[i] == value && i != position) return -1;
        order[position] = value;
        return count + (position == count);
    }
    if (position == count) return -1;
    if (change == CONTROL_REMOVE) {
        memmove(order + position, order + position + 1,
                (size_t)(count - position - 1) * sizeof *order);
        order[--count] = 0;
        return count;
    }
    if (change != CONTROL_SWAP || value < 0 || value >= count) return -1;
    int32_t tmp = order[position];
    order[position] = order[value];
    order[value] = tmp;
    return count;
}
