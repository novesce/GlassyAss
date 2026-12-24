// SPDX-License-Identifier: GPL-3.0-only
#include "folder.h"
#include <stdlib.h>

static int min_i(int a, int b) { return a < b ? a : b; }
static int max_i(int a, int b) { return a > b ? a : b; }

struct folder_grid folder_grid(int count, bool wide, int room, int available,
                               int cell_w, int cell_h, int pad, int min_row,
                               int min_height, int dot_margin, int pitch) {
    int cols = wide ? 4 : 3;
    int rows = min_i(cols, max_i(1, room / max_i(1, min_row)));
    int size = cols * rows;
    int pages = count > 0 ? 1 + (count - 1) / size : 1;
    int width = max_i(1, min_i(available, cell_w * cols + 2 * pad));
    int height = max_i(1, max_i(min_height, min_i(room, cell_h * rows)));
    int dots = min_i(pages, max_i(1, (width - 2 * dot_margin) / max_i(1, pitch)));
    return (struct folder_grid){cols, rows, size, pages, width, height, pad, dots};
}

int folder_first_dot(const struct folder_grid *g, int page) {
    return max_i(0, min_i(g->pages - g->dots, page - g->dots / 2));
}

void folder_start(struct folder_drag *d, int count, int page, int origin) {
    *d = (struct folder_drag){.grid = d->grid, .count = count, .page = page,
        .origin = origin, .gap = origin, .hover = -1, .phase = FD_TRACK};
}

static int cell(float offset, int span, int cells) {
    if (!(offset > 0)) return 0;
    if (offset >= span) return cells - 1;
    return min_i(cells - 1, (int)(offset * cells / span));
}

static int rank_at(const struct folder_drag *d, struct folder_hit h) {
    const struct folder_grid *g = &d->grid;
    int x = cell(h.x - g->pad, max_i(1, g->width - 2 * g->pad), g->columns);
    int y = cell(h.y, g->height, g->rows);
    return min_i(d->count - 1, d->page * g->size + y * g->columns + x);
}

static void stop_hint(struct folder_drag *d, struct folder_effect *r) {
    if (d->direction) {
        r->actions |= FOLDER_SCROLL;
        r->pixel = d->page * d->grid.width;
        d->direction = 0;
    }
}

// One outstanding timer. Repeated samples in the same cell or zone must
// leave its deadline alone. The Android UI thread serializes alarms and input.
struct folder_effect folder_step(struct folder_drag *d, enum folder_event event,
                                 struct folder_hit h) {
    struct folder_effect r = {0};
    const struct folder_grid *g = &d->grid;
    if (d->phase == FD_IDLE) return r;
    if (event == FOLDER_END || event == FOLDER_DROP) {
        r.actions = FOLDER_RESET_TIMER;
        stop_hint(d, &r);
        bool closed = d->phase == FD_CLOSED;
        d->phase = FD_IDLE;
        if (event == FOLDER_END || (!closed && !h.inside && !h.strip)) return r;
        r.actions |= FOLDER_ACCEPT;
        r.rank = -1;
        if (!closed && h.inside) {
            int under = rank_at(d, h);
            // A dot explicitly chooses the page tail. Otherwise wait for
            // preview dwell unless the old gap belongs to another page.
            if (h.dot >= 0)
                r.rank = min_i(d->count, (h.dot + 1) * g->size) - 1;
            else
                r.rank = d->gap / g->size == d->page ? d->gap : under;
            if (r.rank == d->origin && (h.dot >= 0 || under != d->origin)) return r;
        }
        r.actions |= FOLDER_COMMIT;
        return r;
    }
    if (d->phase == FD_CLOSED) return r;
    if (event == FOLDER_ALARM) {
        switch (d->phase) {
        case FD_OUTSIDE:
            d->phase = FD_CLOSED;
            r.actions = FOLDER_COLLAPSE;
            return r;
        case FD_EDGE:
            d->page += d->direction;
            d->direction = 0;
            d->phase = FD_SETTLE;
            r.actions = FOLDER_SCROLL | FOLDER_RESET_TIMER;
            r.pixel = d->page * g->width;
            r.delay = 900;
            return r;
        case FD_SETTLE:
            d->phase = FD_TRACK;
            break; // Re-evaluate the stationary pointer on the new page.
        case FD_TRACK:
            if (d->hover >= 0 && d->hover != d->gap) {
                r.actions = FOLDER_PREVIEW;
                r.rank = d->gap = d->hover;
            }
            return r;
        default: return r;
        }
    }
    if (event == FOLDER_EXIT || !h.inside) {
        if (d->phase == FD_OUTSIDE) return r;
        stop_hint(d, &r);
        d->phase = FD_OUTSIDE;
        d->hover = -1;
        r.actions |= FOLDER_RESET_TIMER;
        r.delay = 400;
        return r;
    }
    if (d->phase == FD_SETTLE) return r;
    if (d->phase == FD_OUTSIDE) r.actions |= FOLDER_RESET_TIMER;
    float edge = .45f * (g->width - 2 * g->pad) / g->columns;
    int dir = h.x < edge && d->page > 0 ? -1 :
              h.x > g->width - edge && d->page < g->pages - 1 ? 1 : 0;
    if (dir) {
        if (d->direction == dir) return r;
        d->phase = FD_EDGE;
        d->direction = dir;
        d->hover = -1;
        r.actions = FOLDER_HINT | FOLDER_RESET_TIMER;
        r.pixel = d->page * g->width + (int)(dir * .07f * g->width);
        r.delay = 500;
        return r;
    }
    if (d->phase == FD_EDGE) {
        stop_hint(d, &r);
        r.actions |= FOLDER_RESET_TIMER;
    }
    d->phase = FD_TRACK;
    int rank = h.dot < 0 ? rank_at(d, h) : -1;
    if (rank != d->hover) {
        d->hover = rank;
        r.actions |= FOLDER_RESET_TIMER;
        if (rank >= 0 && rank != d->gap) r.delay = 250;
    }
    return r;
}

static int shifted(int rank, int origin, int gap) {
    if (rank > origin && rank <= gap) return rank - 1;
    if (rank < origin && rank >= gap) return rank + 1;
    return rank;
}

int folder_moves(const struct folder_grid *g, int current, int origin, int gap,
                 int target, bool animate, bool reduced, int32_t out[FOLDER_WORDS]) {
    int first = max_i(0, current - 1), last = min_i(g->pages - 1, current + 1);
    int start = max_i(0, min_i(g->size - 1, gap - current * g->size));
    int n = 0;
    for (int rank = first * g->size; rank < (last + 1) * g->size; ++rank) {
        int page = rank / g->size;
        int to = target < 0 ? rank : shifted(rank, origin, target);
        int dx = to % g->columns - rank % g->columns;
        int dy = to % g->size / g->columns - rank % g->size / g->columns;
        int dp = to / g->size - page;
        int delay = -1;
        if (animate && to == shifted(rank, origin, gap)) {
            delay = -2; // Keep an in-flight animation.
        } else if (animate && !reduced && page == current) {
            delay = 0;
            if (dp) {
                dx = to < rank ? -1 : 1;
                dy = dp = 0;
            } else {
                int steps = abs(to % g->size - start);
                float interval = 30;
                for (int i = 0; i < steps; ++i, interval *= .9f) delay += (int)interval;
            }
        }
        out[n++] = dx;
        out[n++] = dy;
        out[n++] = dp;
        out[n++] = delay;
    }
    return n;
}
