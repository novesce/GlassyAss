// SPDX-License-Identifier: GPL-3.0-only
#include "control_edit.h"
#include "gnu23.h"
#include <math.h>
#include <stdlib.h>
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

struct control_board control_board(const struct control_edit_grid *g, int available) {
    struct control_board b = {.padding = (int)(g->small * .22f),
                              .remove = (int)(g->small * .35f),
                              .height = available > g->height ? available : g->height};
    int step = g->small + g->gap;
    for (int i = 0; i < CONTROL_SLOTS; ++i) {
        b.slots[i].x = g->left + i % CONTROL_COLUMNS * step;
        b.slots[i].y = g->tiles + i / CONTROL_COLUMNS * step;
    }
    return b;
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

int control_edit_step(int32_t order[CONTROL_SLOTS], int count, enum control_change action,
                      int index, int value, const int32_t *original, int saved) {
    if (saved < 0 || saved > CONTROL_SLOTS || (saved && !original)) return -1;
    int n = control_change(order, count, action, index, value);
    if (n < 0) return -1;
    unsigned mask = 1u << index;
    if (action == CONTROL_SWAP) mask |= 1u << value;
    if (action == CONTROL_REMOVE) mask = (2u << count) - (1u << index);
    if (n > count) mask |= 1u << n;
    bool dirty = saved != n || (n && memcmp(order, original, sizeof *order * n));
    return n | (int)((mask & ((1u << CONTROL_SLOTS)-1)) << 4) | (dirty ? CONTROL_DIRTY : 0);
}

int control_edit_page(int page, float down, float up, int threshold) {
    if (page < 0 || page > 2 || !(fabsf(up-down) > threshold)) return -1;
    return gnu_clamp(page + (down > up ? 1 : -1), 0, 2);
}

static bool valid(struct control_catalog c) {
    if (c.count < 0 || c.length < 0 || (c.count && (!c.ends || !c.matches)) ||
        (c.length && !c.text)) return false;
    int start = 0;
    for (int i = 0; i < c.count; ++i) {
        int end = c.ends[i];
        if (end < start || end > c.length) return false;
        start = end;
    }
    return start == c.length;
}

static bool contains(const uint16_t *label, int size, const uint16_t *query, int length) {
    for (int i = 0; i <= size - length; ++i) {
        if (label[i] == query[0] && label[i+length-1] == query[length-1] &&
            (length <= 2 || !memcmp(label+i+1, query+1, (size_t)(length-2)*sizeof *query)))
            return true;
    }
    return false;
}

int control_filter(struct control_catalog c, const uint16_t *query, int length,
                   const int32_t *order, int used) {
    if (!valid(c) || length < 0 || (length && !query) ||
        used < 0 || used > CONTROL_SLOTS || (used && !order)) return -1;
    int count = 0;
    for (int i = 0; i < c.count; ++i) {
        int j = 0;
        while (j < used && order[j] != i) ++j;
        if (j < used) continue; // replacement excludes the outgoing tile too
        int start = i ? c.ends[i-1] : 0, size = c.ends[i] - start;
        if (!length || (size >= length && contains(c.text+start, size, query, length)))
            c.matches[count++] = i;
    }
    return count;
}

static bool same_package(struct control_catalog c, int other, int start, int size) {
    int pos = other ? c.ends[other-1] : 0;
    return size == c.ends[other]-pos &&
           (!size || !memcmp(c.text+start, c.text+pos, (size_t)size * sizeof *c.text));
}

// Keep the first visible activity of each package. Compare the complete key
// on a hash collision. The output stays in launcher order, not hash order.
int control_packages(struct control_catalog c, const uint16_t *self, int length) {
    if (!valid(c) || length <= 0 || !self || (size_t)c.count > SIZE_MAX/2/sizeof(int32_t))
        return -1;
    if (!c.count) return 0;
    size_t capacity = (size_t)c.count * 2;
    int32_t *seen = calloc(capacity, sizeof *seen);
    int count = 0;
    for (int i = 0; i < c.count; ++i) {
        int start = i ? c.ends[i-1] : 0, size = c.ends[i] - start;
        size_t bytes = (size_t)size * sizeof *self;
        if (size == length && !memcmp(c.text+start, self, bytes)) continue;
        // Under memory pressure the already selected indices are sufficient.
        if (!seen) {
            int j = 0;
            while (j < count && !same_package(c, c.matches[j], start, size)) ++j;
            if (j == count) c.matches[count++] = i;
            continue;
        }
        uint32_t hash = 0;
        for (int j = start; j < c.ends[i]; ++j) hash = 31u*hash + c.text[j];
        size_t k = hash % capacity;
        while (seen[k]) {
            if (same_package(c, seen[k]-1, start, size)) break;
            if (++k == capacity) k = 0;
        }
        if (seen[k]) continue;
        seen[k] = i+1;
        c.matches[count++] = i;
    }
    free(seen);
    return count;
}
