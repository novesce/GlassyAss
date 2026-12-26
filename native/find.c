// SPDX-License-Identifier: GPL-3.0-only
#include "find.h"
#include "ported.h"
#include "gnu23.h"
#include <stdint.h>
#include <math.h>
#include <string.h>

enum find_ime find_touch(struct find_pull *p, struct find_input in) {
    switch (in.event) {
    case FIND_DOWN:
        *p = (struct find_pull){.pointer = in.pointer, .x0 = in.x, .y0 = in.y,
                                .last_y = in.y, .tracking = true};
        return FIND_KEEP;
    case FIND_POINTER_DOWN:
    case FIND_UP:
    case FIND_CANCEL:
        p->tracking = false;
        return FIND_KEEP;
    case FIND_MOVE:
        if (!p->tracking || p->pointer != in.pointer)
            return FIND_KEEP;
        break;
    default:
        return FIND_KEEP;
    }

    float delta = in.y - p->last_y;
    p->last_y = in.y;
    // Sample before ScrollView consumes this MOVE. Returning through the
    // list earns no pull distance, even on the MOVE that reaches the top.
    p->pull = in.can_up ? 0 : fmaxf(0, p->pull + delta);
    if (!p->dragging) {
        float travel = fabsf(in.y - p->y0);
        if (travel <= in.slop || travel <= fabsf(in.x - p->x0))
            return FIND_KEEP;
        p->dragging = true;
    }
    if (!in.focused)
        return FIND_KEEP;
    if (p->pull > 0) {
        if (p->pull < 2 * in.slop)
            return FIND_KEEP;
        p->tracking = false;
        return FIND_SHOW;
    }
    if (!p->hidden && (delta > 0 || in.can_down || in.has_text)) {
        p->hidden = true;
        return FIND_HIDE;
    }
    return FIND_KEEP;
}

struct find_grid find_grid(int columns, int cell, int icon, int width, int height, bool tablet, float d) {
    int count = gnu_clamp(columns, 1, 4);
    int pitch = cell > 0 ? cell : (int)roundf(86 * d);
    int size = icon > 0 ? icon : (int)roundf(56 * d);
    bool rail = width > height && !tablet;
    // Home.dp rounds positive dimensions. The field gap alone truncates.
    return (struct find_grid){
        .columns = count, .pitch = pitch, .icon = size,
        .top = (int)roundf((rail ? 10 : 20) * d), .cell_top = (pitch - size) / 2,
        .gap = (int)(8 * d), .label_width = gnu_max(1, count * pitch / 2 - (int)roundf(38 * d)),
        .chip_gap = (int)roundf(12 * d), .hit_gap = (int)roundf(4 * d), .hit_end = (int)roundf(54 * d)
    };
}

struct find_margins find_margins(const struct find_grid *g, struct find_bounds b) {
    int width = b.width > 0 ? b.width : b.surface_width;
    int side = (width - b.left - b.right - g->columns * g->pitch) / 2;
    // The list stays put. Only the field widens as the keyboard rises
    // above the navigation inset, respecting PanelHost's existing padding.
    int ime = gnu_max(b.padding_bottom, b.inset_bottom);
    int lift = gnu_max(0, ime - b.surface_bottom);
    int shrink = (int)((long long)g->gap * lift / gnu_max(1, ime));
    return (struct find_margins){gnu_max(0, side - g->gap), gnu_max(g->gap, side - shrink)};
}

int find_hit(const struct find_grid *g, int width, int padding, float text_width) {
    int start = padding + g->hit_gap + (int)text_width;
    return start < width - g->hit_end ? start : -1;
}

// The keyboard can leave less room than the heading and one result.
// Keep the first icon centered if even the row's padding cannot fit.
int find_focus(int height, int row_top, int row_height) {
    if (height <= 0 || row_height <= 0 || (int64_t)row_top + row_height <= height)
        return 0;
    int64_t offset = (int64_t)row_top + (row_height - height) / 2;
    return offset > INT32_MAX ? INT32_MAX : gnu_max(0, (int)offset);
}

int find_chip(struct find_history *h, const struct find_grid *g, int width) {
    if (!h->rows || h->used + g->chip_gap + width > g->columns * g->pitch) {
        if (h->rows == 2)
            return -1;
        ++h->rows;
        h->used = 0;
    }
    int gap = h->used ? g->chip_gap : 0;
    h->used += width + gap;
    return gap;
}

int find_chips(const struct find_grid *g, int *widths, int count) {
    struct find_history history = {};
    for (int i = 0; port_find_chip_next(i, count); ++i) {
        int gap = find_chip(&history, g, widths[i]);
        if (gap < 0) return i;
        widths[i] = gap;
    }
    return count;
}

int find_changes(struct find_display *previous, const int *ids, int count) {
    if ((unsigned)count > FIND_RESULTS || (unsigned)previous->count > FIND_RESULTS)
        return -1;
    int mask = count && !previous->count;
    for (int i = 0; i < count; ++i) {
        int j = 0;
        while (j < previous->count && previous->ids[j] != ids[i]) ++j;
        if (j == previous->count) mask |= 2 << i;
    }
    if (count) memcpy(previous->ids, ids, count * sizeof *ids);
    previous->count = count;
    return mask;
}

void find_rows(int *out, struct find_display *previous, const int *ids,
               int first, int total, bool expanded) {
    int count = (int[]){first, total}[port_find_count_index(expanded)];
    int changes = find_changes(previous, ids, count);
    out[FIND_MORE] = total > first;
    out[FIND_COUNT] = count;
    out[FIND_TOGGLE] = port_find_toggle_rows(expanded);
    out[FIND_TITLE] = changes & FIND_ARRIVE;
    for (int i = 0; port_find_more_rows(i, count); ++i)
        out[FIND_CELLS + i] = (changes & port_find_arrival_bit(i + 1) ? FIND_ARRIVE : 0)
            | (port_find_first_result(i) ? FIND_FIRST : 0) | (port_find_row_divider(i, count) ? FIND_DIVIDER : 0);
}

struct find_arrival find_arrival(int position, float fraction) {
    // OvershootInterpolator(.5). Only alpha is clamped, so the row
    // travels slightly past its final baseline before settling back.
    float u = fraction - 1;
    float t = u * u * (1.5f * u + .5f) + 1;
    float alpha = fminf(1, fmaxf(0, (t - .3f) / .7f));
    return (struct find_arrival){alpha, 50 * (t - 1), 50 * (position % 5)};
}

// Resolve the initial frame in the same batch as identity changes. The title
// is child zero, followed by the cells. Dividers form a contiguous prefix.
void find_bind(int *out, struct find_display *previous, const int *ids,
               int first, int total, bool expanded, bool reduced) {
    find_rows(out, previous, ids, first, total, expanded);
    out[FIND_SOURCE] = -1;
    out[FIND_DIVIDERS] = 0;
    for (int i = -1; i < out[FIND_COUNT]; ++i) {
        int at = port_find_result_word(i), flags = out[at];
        if (port_find_result_source(flags)) out[FIND_SOURCE] = i;
        if (port_find_result_divider(flags)) ++out[FIND_DIVIDERS];
        out[at] = reduced || port_find_result_static(flags) ? -1 : find_arrival(i + 1, 0).delay_ms;
    }
}

void find_suggestions(int *out, int first_count, int total, int pitch) {
    int rows = total > first_count ? 2 : total > 0;
    out[0] = rows;
    int at = 1;
    for (int r = 0; r < rows; ++r) {
        int first = r ? first_count : 0;
        out[at++] = port_find_suggestion_first(first) ? first_count : total;
        out[at++] = port_find_suggestion_height(first, pitch);
        out[at++] = port_find_suggestion_toggle(first);
    }
}
