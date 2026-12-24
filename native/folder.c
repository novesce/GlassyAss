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

int folder_icon_side(const struct folder_grid *g, int icon, int gutter, int label) {
    int width = (g->width - 2 * g->pad) / g->columns - gutter;
    return max_i(1, min_i(icon, min_i(width, g->height / g->rows - label)));
}

struct folder_position folder_position(int root, int top, int height, int title, int panel, int exit) {
    int center = (root - panel) / 2 - top;
    int y = max_i(title, min_i(height - panel - exit, center));
    int name = max_i(0, min_i(y - title, (y - top) / 2));
    return (struct folder_position){name, y, y + panel};
}

struct folder_view folder_view(const struct folder_grid *g, int pixel) {
    // Switch the page just past halfway, but keep its preceding dot until
    // the integer part of the indicator's half-step target advances.
    int x = max_i(0, pixel);
    int base = x / g->width, offset = x % g->width;
    int page = min_i(g->pages - 1, base + (offset > g->width / 2));
    int dot = min_i(g->pages - 1, base + (offset > .9f * g->width));
    return (struct folder_view){page, max_i(0, page - 1), min_i(g->pages, page + 2),
                                folder_first_dot(g, page), dot};
}

struct folder_snap folder_snap(const struct folder_grid *g, int page, int shown, int duration) {
    int target = max_i(0, min_i(g->pages - 1, page));
    if (duration < 0)
        duration = shown < 0 || shown > (g->pages - 1) * g->width ? 270 : 750;
    return (struct folder_snap){target * g->width, duration};
}

struct folder_animation folder_animation(struct folder_panel p,
                                         const struct folder_tile tiles[FOLDER_MINIS]) {
    struct folder_animation a = {0};
    if (p.width <= 0 || p.height <= 0) return a;
    // Preserve the live transform when reopening during an unfinished exit.
    a.panel = (struct folder_transform){
        p.left + p.home_x - p.panel_x + p.translation_x,
        p.top + p.home_y - p.panel_y + p.translation_y,
        p.source_width / p.width, p.source_height / p.height};
    a.radius = p.width * .25f;
    // Home always displays a 3x3 miniature, even for four-column folders.
    // Scale independently on each axis to undo the parent aspect ratio.
    float mini = (1 - .2f * p.unit) / 3;
    float pitch = mini + .025f * p.unit;
    float center = .075f * p.unit + mini / 2;
    for (int i = 0; i < FOLDER_MINIS; ++i) {
        struct folder_tile t = tiles[i];
        if (t.width <= 0 || t.height <= 0) continue;
        float cx = (center + (i % 3) * pitch) * p.width;
        float cy = (center + (i / 3) * pitch) * p.height;
        a.tiles[i] = (struct folder_transform){
            cx - t.column_left - t.left - t.width / 2.f,
            cy - p.grid_top - t.row_top - t.top - t.height / 2.f,
            mini * p.width / t.width, mini * p.height / t.height};
    }
    return a;
}

float folder_radius(float small, float large, float initial, bool open, float fraction) {
    float t = initial + ((open ? 1.f : 0.f) - initial) * fraction;
    return small + (large - small) * t;
}

void folder_start(struct folder_drag *d, int count, int page, int origin) {
    *d = (struct folder_drag){.grid = d->grid, .count = count, .page = page,
        .origin = origin, .gap = origin, .hover = -1, .phase = FD_TRACK};
}

struct folder_hit folder_sample(struct folder_drag *d, enum folder_event event,
                                float x, float y, const struct folder_bounds *b) {
    const struct folder_grid *g = &d->grid;
    bool strip = false;
    if (event == FOLDER_MOVE || event == FOLDER_DROP) {
        x -= b->box_left;
        y -= b->box_top;
        strip = event == FOLDER_DROP && x >= b->exit_left && x < b->exit_right &&
                y >= b->exit_top && y < b->exit_bottom;
        d->x = x - b->panel_left;
        d->y = y - b->panel_top;
    }
    bool inside = d->x >= 0 && d->x < g->width &&
                  d->y >= b->title_top - b->panel_top && d->y < b->panel_height;
    int dot = -1;
    // The LTR strip consists of contiguous equal-width hit targets. A
    // rebuilt strip has no targets until its first child has been laid out.
    if (inside && g->pages > 1 && b->pitch > 0 && d->y >= b->dots_top &&
        d->y < b->dots_bottom && d->x >= b->dot_left) {
        int i = ((int)d->x - b->dot_left) / b->pitch;
        if (i < g->dots) dot = b->first_dot + i;
    }
    return (struct folder_hit){d->x, d->y - b->grid_top, dot, inside, strip};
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

int folder_preview(const struct folder_grid *g, int current, int origin, int gap,
                   int target, bool animate, bool reduced, const int32_t sizes[FOLDER_WORDS / 2],
                   int32_t out[FOLDER_WORDS]) {
    int n = folder_moves(g, current, origin, gap, target, animate, reduced, out);
    int rank = max_i(0, current - 1) * g->size;
    for (int i = 0; i < n; i += FOLDER_STRIDE, ++rank) {
        out[i] = out[i] * sizes[0] + out[i + 2] * g->width;
        out[i + 1] *= sizes[1];
        out[i + 2] = rank != origin || target < 0;
        sizes += 2;
    }
    return n;
}
