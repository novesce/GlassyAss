// SPDX-License-Identifier: GPL-3.0-only
#include "home.h"
#include "gnu23.h"
#include "ios_spring.h"
#include "launch_shell.h"
#include "ported.h"
#include "launcher_math.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
enum { REST, PRESS, SCROLL, DRAG, PRE_DRAG };
static float limit(float v, float lo, float hi) { return fmaxf(lo, fminf(v, hi)); }
static bool inside(struct rect r, float x, float y) {
    return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}
// Android rounds dimensions to pixels separately. The profile then uses integer
// division for the cell, the padding in each cell and the dock margins.
static int dp(float units, float density) { return (int)(units * density + .5f); }
static int inset(int cell, int icon) { return (cell - icon) / 2; }
static int caption_height(float size) { return (int)ceilf(1.45f * size); }

struct cell_metrics cell_metrics(int short_edge, int pitch, float d, bool compact,
                                 int percent, bool fixed, bool hidden) {
    int base = (int)(short_edge * (compact ? .153f : .10f));
    int requested = (int)(base * (limit(percent, 70, 120) / 100.f));
    // FreeSans needs a full baseline, descenders and a little clearance. The
    // old four-pixel minimum left a one-pixel caption in a dense six-column grid.
    int minLabel = (int)limit(dp(8.5f, d), 1, fmaxf(1, floorf(pitch * .15f)));
    // Leave space below the descenders before the next icon begins.
    const float lineHeight = 1.8f;
    int reserved = hidden ? 4 : (int)ceilf(lineHeight * minLabel);
    int icon = (int)limit(requested, 1, fmaxf(1, pitch - reserved));
    int padding = inset(pitch, icon);
    int labelPad = fixed ? inset(pitch, base) : padding;
    int maxLabel = (int)fminf(dp(12.5f, d), floorf((pitch - icon) / lineHeight));
    int nominal = (int)(labelPad * (compact ? .7f : .5f));
    int label = hidden ? 0 : limit(nominal, minLabel, fmaxf(minLabel, maxLabel));
    return (struct cell_metrics){icon, label};
}

struct page_effect page_effect(int effect, float phase) {
    phase = limit(phase, -1.f, 1.f);
    float distance = fabsf(phase);
    float scale = effect == 4 && distance < 1.f ? 1.f - .5f * distance : 1.f;
    float alpha = effect == 5 ? 1.f - distance : scale;
    float angle = effect == 2 ? 20.f * phase : effect == 3 ? 40.f * phase : 0;
    return (struct page_effect){scale, alpha, angle};
}

// The cover is a single phone page with a side dock. Opening a book
// adds a second page without changing the widget editor's cell space.
// duo is the signed displacement from Home to the other half.
static bool book_grid(struct grid *g, int w, int h, float d, struct display s,
                      bool widgets, int percent) {
    int width=w-s.left-s.right, height=h-s.top-s.bottom;
    int gap=dp(9,d), pill=dp(25,d);
    if (width<dp(280,d) || height<dp(362,d)) return false;
    int left=s.left, right=w-s.right, center=w/2;
    bool open=gnu_min(center-left,right-center)>=dp(274,d) && height>=dp(450,d)
              && w>=dp(580,d) && gnu_min(w,h)>=dp(480,d);
    int half=open ? gnu_min(center-left,right-center) : width;
    int cols=s.columns ? gnu_clamp(s.columns,4,6) : 4;
    int pitch=gnu_min((half-3*gap)/(cols+1), (height-4*gap-pill)/6);
    pitch=gnu_min(pitch,dp(101,d));
    if (pitch<dp(42,d)) return false;
    int rows=6, rail=pitch, block=cols*pitch;
    int origin=open ? (s.rtl ? center-half : center) : left;
    int cover=origin+(half-block-rail-gap)/2;
    int shelf=s.rtl ? cover : cover+block+gap;
    int x=cover+(s.rtl ? rail+gap : 0);
    int step=gnu_min((height-pill-4*gap)/rows,pitch+pitch/8);
    int top=s.top+(height-pill-gap-rows*step)/2;
    struct cell_metrics cell=cell_metrics(gnu_min(dp(385,d),half),pitch,d,true,percent,
                                          s.fixed_labels,s.hide_labels);
    int padding=inset(step,cell.icon);
    g->vertical=true;
    g->cols=cols; g->rows=rows; g->capacity=cols*rows;
    g->cell_w=pitch; g->cell_h=step;
    g->icon=g->dock_icon=cell.icon;
    g->label=cell.label;
    g->side=x;
    g->top=g->natural_top=top+padding;
    g->dock_count=4;
    g->dock=(struct rect){shelf,top+step,rail,4*step};
    int pw=gnu_min(block,gnu_max(s.pill_width,dp(62,d)));
    g->search=(struct rect){x+(block-pw)/2,h-s.bottom-gap-pill,pw,pill};
    g->bottom=g->search.y;
    if(open) {
        int other=(s.rtl ? center : center-half)+(half-block)/2;
        g->duo=other-x;
    }
    g->pager=(struct page_layout){.left=left,.top=top,.width=width,.height=height,
        .stride=width+dp(8,d),.fade=true,.tablet=open};
    grid_widgets(g,widgets?BOTH_WIDGETS:0);
    return true;
}

struct grid grid_profile(int w, int h, float d, struct display screen, bool widgets, int percent) {
    int left = screen.left, right = screen.right, top = screen.top, bottom = screen.bottom;
    int width = w - left - right;
    struct grid g = {.width = w, .height = h, .scale = d};
    if (screen.folded_out && book_grid(&g,w,h,d,screen,widgets,percent)) return g;
    bool landscape = w > h, spread = landscape;
    bool tablet = screen.tablet, rail = spread && !tablet;
    int cols = screen.columns ? (int)limit(screen.columns, 4, 6) : tablet ? 5 : 4;
    int edge = dp(8, d), pad = dp(5.5f, d), head = top + dp(rail ? 10 : 20, d);
    int indicator = dp(22, d), gap = dp(8, d), pill = dp(24, d);
    int dockGap = bottom + pad + (tablet ? 0 : edge);
    int pitch, rows;
    if (!spread) {
        int space = width - 2 * (pad + (tablet ? 0 : edge));
        pitch = (int)fmaxf(1, space / cols);
        rows = (h - head - dockGap - pitch - edge - gap - indicator) / pitch;
    } else if (rail) {
        pitch = (h - head - indicator - 2 * gap) / 4;
        pitch = (int)fmaxf(1, fminf(pitch, (h - head - bottom) / 4));
        cols = (width - pitch - 3 * dp(16, d)) / pitch;
        rows = 4;
    } else {
        // Initial measurement and the subsequent window-inset update each
        // run two vertical fits, accounting for the previous dock height.
        int available = h - head - indicator - 2 * gap - edge - pad;
        pitch = 0;
        for (int i = 0; i < 4; i++)
            pitch = (available - (i >= 2 ? bottom : 0) - pitch) / 4;
        pitch = (int)fmaxf(1, pitch);
        cols = (width - 2 * pad) / pitch;
        rows = 4;
    }
    // Use both window axes. A phone in landscape keeps its own layout.
    bool pad_ui = tablet && !screen.folded_out && gnu_min(w, h) >= dp(600, d)
        && width >= dp(560, d) && h - top - bottom >= dp(460, d);
    int tray = 0;
    if (pad_ui) {
        // Six columns on an 800dp portrait tablet. Fit the two-square
        // widget footprints on the same pitch as the surrounding apps.
        int inner = width - 2 * dp(24, d);
        constexpr int max_cols = 10;
        if (!screen.columns) cols = gnu_clamp(inner / dp(111, d), 5, max_cols);
        else cols = gnu_clamp(screen.columns, 4, 6);
        pitch = gnu_min(dp(138, d), inner / cols);
        tray = gnu_min(dp(84, d), (width - 2 * dp(14, d)) / 7);
        int available = h - head - dockGap - tray - edge - gap - pill;
        rows = gnu_clamp((available + pitch / 3) / pitch, 3, 8);
        pitch = gnu_min(pitch, available / rows);
    }
    // Safety for very short windows and extreme aspect ratios outside of
    // the handset profiles. Keep the search control clear of the last row.
    cols = (int)limit(cols, 4, GRID_MAX_COLS);
    rows = (int)limit(rows, 1, spread && !pad_ui ? 4 : GRID_MAX_ROWS);
    int maxWidth = rail ? (width - 3 * dp(16, d)) / (cols + 1) : width / cols;
    int maxHeight = rail ? (h - head - bottom - gap - pill) / rows
                         : (h - head - dockGap - edge - gap - pill) / (rows + 1);
    if (pad_ui) maxHeight = (h - head - dockGap - tray - edge - gap - pill) / rows;
    pitch = (int)fmaxf(1, fminf(pitch, fminf(maxWidth, maxHeight)));
    // The expanded workspace can fit more columns than its dock profile.
    int dockCount = rail ? rows : (cols > 6 ? 6 : cols);
    if (pad_ui) dockCount = gnu_clamp((width - 2 * dp(14, d)) / tray - 1, 6, 10);
    int side = rail ? dp(16, d) : (width - pitch * cols) / 2;
    int gridX = left + side;
    if (rail && screen.rtl)
        gridX += pitch + dp(16, d);
    int base = pad_ui ? gnu_min(dp(640, d), gnu_min(w, h)) : gnu_min(w, h);
    struct cell_metrics cell = cell_metrics(base, pitch, d, !tablet && !spread,
                                            percent, screen.fixed_labels, screen.hide_labels);
    int icon = pad_ui ? gnu_min(cell.icon, tray - dp(8, d)) : cell.icon;
    int padding = inset(pitch, icon);
    g.label = cell.label;
    g.cell_w = g.cell_h = pitch;
    g.cols = cols;
    g.rows = rows;
    g.side = gridX;
    g.top = head + padding;
    g.icon = g.dock_icon = icon;
    g.dock_count = dockCount;
    g.vertical = rail;
    if (rail) {
        int x = screen.rtl ? left + dp(16, d) : w - right - dp(16, d) - pitch;
        g.dock = (struct rect){x, head, pitch, pitch * dockCount};
    } else
        g.dock = (struct rect){left + (width - pitch * dockCount) / 2, h - dockGap - pitch,
                               pitch * dockCount, pitch};
    if (pad_ui) {
        int span = (dockCount + 1) * tray;
        g.tray = screen.rtl ? -tray : tray;
        g.dock = (struct rect){left + (width - span) / 2, h - dockGap - tray, span, tray};
    }
    // Keep the reference minimum target if the alternative typeface is narrower.
    int pillWidth = (int)fminf(width, fmaxf(screen.pill_width, dp(61.5f, d)));
    int pillBottom = rail ? h - bottom - gap : (int)g.dock.y - edge - gap;
    g.search = (struct rect){left + (width - pillWidth) / 2, pillBottom - pill, pillWidth, pill};
    g.bottom = g.search.y;
    // Borrow from the workspace top margin only when the last baseline
    // would touch the page control. Keep the icon and touch origins in sync.
    int lastBottom = g.top + (rows - 1) * pitch + icon + caption_height(g.label);
    if (lastBottom > g.bottom)
        g.top = fmaxf(top + padding, g.top - (lastBottom - g.bottom));
    g.natural_top = g.top;
    g.capacity = cols * rows;
    // Workspace.setInsets and t1c.onLayout. The page extends below the
    // last row to the bottom inset. Its local origin excludes cell padding.
    int margin = tablet ? (int)limit(w - (2 * cols - 1) * pitch, 0, w * .14f) / 2 : edge;
    int pageLeft = rail ? gridX - left : margin;
    int pageRight = rail ? pitch + 3 * dp(16, d) - pageLeft : margin;
    bool fade = rail || screen.large_tablet;
    int spacing = fade ? gap : (int)fmaxf(gap, pageLeft + 1);
    int child = (int)fmaxf(1, width - pageLeft - pageRight);
    g.pager = (struct page_layout){.left = left + pageLeft,
                                   .top = head,
                                   .width = child,
                                   .height = (int)fmaxf(1, h - bottom - head),
                                   .stride = child + spacing,
                                   .fade = fade,
                                   .tablet = tablet};
    grid_widgets(&g, widgets ? BOTH_WIDGETS : 0);
    return g;
}
// Limit the grid after calculating the display's natural cell pitch.
// Keep the dock, search bar and widget hit targets in the same pixel space.
void grid_rows(struct grid *g, int rows, int offset) {
    if (rows >= 3 && rows < g->rows) {
        g->rows = rows;
        g->capacity = g->cols * rows;
    }
    g->offset = ga_max(0, ga_min(offset, 100));
    grid_widgets(g, g->widgets);
}

int grid_origin_y(const struct grid *g) { return (int)g->top - inset(g->cell_h, g->icon); }

static bool overlaps(struct widget_cells a, struct widget_cells b) {
    return a.col < b.col + b.w && b.col < a.col + a.w &&
           a.row < b.row + b.h && b.row < a.row + a.h;
}

// Clamp before adding or multiplying any persisted coordinates. On rotation
// keep as much of the requested span as fits, then minimize travel in cells.
static struct widget_cells fit_widget(const struct grid *g, struct widget_cells want,
                                      struct widget_cells occupied, int budget) {
    want.w = ga_min(want.w, g->cols);
    want.h = ga_min(want.h, g->rows);
    want.col = ga_max(0, ga_min(want.col, g->cols - want.w));
    want.row = ga_max(0, ga_min(want.row, g->rows - want.h));
    if (want.w * want.h <= budget && !overlaps(want, occupied))
        return want;

    struct widget_cells best = {};
    int area = 0, distance = 0;
    for (int w = want.w; w > 0; --w)
        for (int h = want.h; h > 0; --h) {
            if (w * h > budget || w * h < area)
                continue;
            for (int y = 0; y <= g->rows - h; ++y)
                for (int x = 0; x <= g->cols - w; ++x) {
                    struct widget_cells candidate = {x, y, w, h};
                    int travel = abs(want.col - x) + abs(want.row - y);
                    if ((w * h > area || travel < distance) && !overlaps(candidate, occupied)) {
                        best = candidate;
                        area = w * h;
                        distance = travel;
                    }
                }
        }
    return best;
}

static struct rect widget_rect(const struct grid *g, struct widget_cells r) {
    if (!r.w) return (struct rect){};
    int px = inset(g->cell_w, g->icon), py = inset(g->cell_h, g->icon);
    return (struct rect){g->side + r.col * g->cell_w + px, g->top + r.row * g->cell_h,
                         r.w * g->cell_w - 2 * px, r.h * g->cell_h - 2 * py};
}

static void position_grid(struct grid *g) {
    // Symmetric integer padding can make the last widget one pixel taller
    // than the last icon. Reserve that pixel even at the zero offset.
    int last = g->natural_top + (g->rows - 1) * g->cell_h + g->icon + caption_height(g->label);
    int space = ga_max(0, (int)g->bottom - last);
    if (g->slots[0].row + g->slots[0].h == g->rows || g->slots[1].row + g->slots[1].h == g->rows)
        space -= ((int)g->cell_h - (int)g->icon) % 2;
    int shift = space < 0 ? space : (space * g->offset + 50) / 100;
    int delta = g->natural_top + shift - g->top;
    g->top += delta;
    g->pager.top += delta;
    g->pager.height -= delta;
    g->clock = widget_rect(g, g->slots[0]);
    g->month = widget_rect(g, g->slots[1]);
}

void grid_widgets(struct grid *g, unsigned mask) {
    mask &= BOTH_WIDGETS;
    struct widget_cells want[2] = {{0, 0, 2, 2}, {2, 0, 2, 2}};
    unsigned custom = 0;
    for (int i = 0; i < 2; ++i) {
        struct widget_cells r = g->requested[i];
        if ((mask & (1u << i)) && r.w > 0 && r.h > 0) {
            want[i] = r;
            custom |= 1u << i;
        }
        g->slots[i] = (struct widget_cells){};
    }
    // Preserve the original short-window behavior for the stock layout.
    g->widgets = g->rows < 3 && !custom ? 0 : mask;
    g->first = g->capacity;
    if (g->widgets) {
        // The editor can pin slot 1. Otherwise prefer a lone custom slot.
        // Leave one cell for an app and one for the other enabled widget.
        bool right_first = g->prefer_right || custom == RIGHT_WIDGET;
        int a = mask == RIGHT_WIDGET || (mask == BOTH_WIDGETS && right_first);
        int b = 1 - a;
        int budget = g->capacity - 1;
        g->slots[a] = fit_widget(g, want[a], (struct widget_cells){}, budget - (mask == BOTH_WIDGETS));
        if (mask == BOTH_WIDGETS)
            g->slots[b] = fit_widget(g, want[b], g->slots[a], budget - g->slots[a].w * g->slots[a].h);

        // Pack once per layout. Rendering, taps, folder drops and vacant
        // cells on the last page all index this same row-major sequence.
        g->first = 0;
        for (int k = 0; k < g->capacity; ++k) {
            struct widget_cells cell = {k % g->cols, k / g->cols, 1, 1};
            if (!overlaps(cell, g->slots[0]) && !overlaps(cell, g->slots[1]))
                g->first_cells[g->first++] = k;
        }
    }
    position_grid(g);
}
struct grid grid_make(float w, float h, float d, float top, float bottom, int columns, bool widgets,
                      int percent) {
    struct display screen = {
        .top = top, .bottom = bottom, .columns = columns,
        .tablet = fminf(w, h) >= 500 * d || w >= 600 * d, .large_tablet = fminf(w, h) >= 720 * d};
    return grid_profile(w, h, d, screen, widgets, percent);
}
static inline int spread_capacity(const struct grid *g) {
    return g->duo ? 2*g->capacity : g->capacity;
}
static int first(const struct home *s, int page) {
    return s->g.dock_count + (page ? s->g.first + (page - 1) * spread_capacity(&s->g) : 0);
}
static int page_of(const struct home *s, int slot) {
    return slot < first(s, 1) ? 0 : 1 + (slot - first(s, 1)) / spread_capacity(&s->g);
}
int home_anchor(const struct home *s) {
    if(s->goal<=0 || !s->g.capacity) return 0;
    if(s->anchor>0 && s->anchor<s->count && page_of(s,s->anchor)==s->goal)
        return s->anchor;
    return first(s,s->goal);
}
void home_restore(struct home *s, int anchor) {
    if(anchor<=0 || s->count<1 || !s->g.capacity) return;
    s->anchor=gnu_min(anchor,s->count-1);
    s->page=s->goal=page_of(s,s->anchor);
    s->raw=s->goal*s->g.pager.stride;
}
void home_resize(struct home *s, struct grid g, int count, bool reduced) {
    int page = s->goal, anchor=home_anchor(s);
    bool folding = !!s->g.duo != !!g.duo;
    int capacity = g.dock_count, limit = s->dock_limit;
    if (limit > 0 && limit - 1 < capacity) g.dock_count = limit - 1;
    if (count >= 0 && g.dock_count > count) g.dock_count = count;
    *s = (struct home){.g = g, .count = count, .reduced = reduced, .press = NONE, .over = NONE,
                       .dock_capacity = capacity, .dock_limit = limit};
    int extra = count - g.dock_count - g.first;
    s->pages = 1 + (extra > 0 ? 1 + (extra - 1) / spread_capacity(&g) : 0);
    s->slop = dp(16, g.scale);
    s->touch_slop = dp(8, g.scale);
    s->contact.badge = NONE;
    s->page = s->goal = page >= s->pages ? s->pages - 1 : page;
    s->raw = s->goal * g.pager.stride;
    if(folding) home_restore(s,anchor);
    else s->anchor=anchor;
}
// Share the exact dock bounds with the background worker. Suggested
// shortcuts and Library are transient and never enter the saved icon order.
void grid_tray(struct grid *g, int pins, int suggested, int out[TRAY_WORDS]) {
    if (out) memset(out, 0, TRAY_WORDS * sizeof *out);
    if (!g->tray) {
        if (g->duo && out) {
            int gap = dp(12,g->scale);
            out[TODAY_X]=(int)g->side+g->duo;
            out[TODAY_Y]=grid_origin_y(g);
            out[TODAY_WIDTH]=g->cols*(int)g->cell_w;
            out[TODAY_HEIGHT]=(int)g->bottom-out[TODAY_Y];
            out[TODAY_CARD]=gnu_min(dp(186,g->scale),gnu_max(dp(124,g->scale),out[TODAY_WIDTH]/2));
            out[TODAY_GAP]=gap;
        }
        return;
    }
    int pitch = abs(g->tray), space = (int)g->dock.w / pitch;
    int count = gnu_clamp(pins, 0, space - 1);
    int extra = gnu_clamp(suggested, 0, gnu_min(3, space - count - 1));
    int width = (count + extra + 1) * pitch;
    g->dock.x += ((int)g->dock.w - width) / 2;
    g->dock.w = width;
    if (out) {
        bool rtl = g->tray < 0;
        out[TRAY_LEFT] = (int)g->dock.x + (rtl ? 0 : count * pitch);
        out[TRAY_TOP] = (int)g->dock.y;
        out[TRAY_PITCH] = pitch;
        out[TRAY_APPS] = extra;
        out[TRAY_DIVIDER] = count ? gnu_max(1, dp(1, g->scale)) : 0;
        out[TRAY_RTL] = rtl;
    }
}
// Keep the glass footprint fixed. Actual pins and a pending insertion
// share the same pixel-aligned coordinates for drawing and hit testing.
static struct rect dock_cell(const struct grid *g, int slot, int count) {
    if (g->tray) {
        int pitch = abs(g->tray);
        int start = g->tray < 0 ? g->dock.x + g->dock.w - count * pitch : g->dock.x;
        return (struct rect){start + slot * pitch, g->dock.y, pitch, pitch};
    }
    struct rect r = {g->dock.x, g->dock.y, g->cell_w, g->cell_h};
    if (g->vertical)
        r.y += inset(g->dock.h, count * g->cell_h) + slot * g->cell_h;
    else
        r.x += inset(g->dock.w, count * g->cell_w) + slot * g->cell_w;
    return r;
}
static int dock_index(const struct grid *g, float x, float y, int count, bool clamp) {
    if (!count) return NONE;
    struct rect first = dock_cell(g, 0, count);
    float pos = g->vertical ? (y - first.y) / first.h : (x - first.x) / first.w;
    if (pos < 0) return clamp ? 0 : NONE;
    if (pos >= count) return clamp ? count - 1 : NONE;
    return (int)pos;
}
static struct rect cell(const struct home *s, int slot, int page) {
    const struct grid *g = &s->g;
    if (slot < g->dock_count) return dock_cell(g, slot, g->dock_count);
    int k = slot - first(s, page);
    if (!page && g->widgets)
        k = g->first_cells[k];
    int offset=0;
    if (page && g->duo) {
        if (k<g->capacity) offset=g->duo;
        else k-=g->capacity;
    }
    return (struct rect){g->side + offset + (k % g->cols) * g->cell_w + (page - s->page) * g->pager.stride,
                         grid_origin_y(g) + k / g->cols * g->cell_h, g->cell_w, g->cell_h};
}
static struct rect icon(const struct home *s, int i, int p) {
    struct rect r = cell(s, i, p);
    int a = s->g.icon;
    return (struct rect){r.x + inset(r.w, a), r.y + inset(r.h, a), a, a};
}
static inline int node_box(int32_t *out, int n, int action, struct rect box) {
    if (n > HOME_NODE_WORDS - HOME_NODE_FIELDS || box.w <= 0 || box.h <= 0) return n;
    out[n++] = action;
    out[n++] = (int)box.x;
    out[n++] = (int)box.y;
    out[n++] = (int)(box.x + box.w);
    out[n++] = (int)(box.y + box.h);
    return n;
}

// One snapshot per layout or page change. Use the destination page even
// during a spring so the accessibility tree never contains two partial pages.
int home_nodes(const struct home *s, unsigned hosted, int32_t out[HOME_NODE_WORDS]) {
    if (!s || !out || !s->g.capacity || !s->pages) return 0;
    const struct grid *g = &s->g;
    int page = s->goal, n = 2;
    out[0] = page;
    out[1] = s->pages;
    if (!page) {
        unsigned widgets = g->widgets & ~hosted;
        if (widgets & LEFT_WIDGET) n = node_box(out,n,OPEN_CLOCK,g->clock);
        if (widgets & RIGHT_WIDGET) n = node_box(out,n,OPEN_MONTH,g->month);
    }
    const int end = gnu_min(s->count,first(s,page+1));
    float shift = fmaxf(0,caption_height(g->label) - inset(g->cell_h,g->icon));
    for (int i = first(s,page); i < end; ++i) {
        struct rect box = cell(s,i,page);
        box.x -= (page - s->page) * g->pager.stride;
        box.y += shift;
        box.h = fminf(box.h,g->search.y - box.y);
        n = node_box(out,n,i,box);
    }
    n = node_box(out,n,OPEN_SEARCH,g->search);
    // Android views provide their own nodes for hosted widgets, suggested
    // apps and the tablet library button. Only include real pins here.
    for (int i = 0; i < g->dock_count; ++i)
        n = node_box(out,n,i,dock_cell(g,i,g->dock_count));
    return n;
}

int hit(struct home *s, float x, float y) {
    const struct grid *g = &s->g;
    if (inside(g->dock, x, y)) {
        if (g->tray && (g->tray > 0 ? x >= g->dock.x + g->dock.w - g->tray : x < g->dock.x - g->tray))
            return OPEN_LIBRARY;
        int slot = dock_index(g, x, y, g->dock_count, false);
        return slot < s->count ? slot : NONE;
    }
    // The caption belongs to its own row even where it extends beyond
    // the cell's default lower inset. Preserve the rendered icon origins.
    int tail = caption_height(g->label);
    float shift = fmaxf(0, tail - inset(g->cell_h, g->icon));
    if (inside(g->search, x, y))
        return OPEN_SEARCH;
    for (int p = (int)fmaxf(0, floorf(s->page)); p < s->pages && p <= s->page + 1; p++) {
        if (fabsf(s->page - p) >= 1)
            continue;
        if (!p && g->widgets) {
            float local = x + s->page * g->pager.stride;
            struct rect clock = g->clock, month = g->month;
            clock.h += tail;
            month.h += tail;
            if ((g->widgets & LEFT_WIDGET) && inside(clock, local, y))
                return OPEN_CLOCK;
            if ((g->widgets & RIGHT_WIDGET) && inside(month, local, y))
                return OPEN_MONTH;
        }
        for (int i = first(s, p); i < first(s, p + 1) && i < s->count; i++)
            if (inside(cell(s, i, p), x, y - shift))
                return i;
    }
    return NONE;
}
// Two large tiles plus three gutters. Keep the reference integer division
// sequence, including a second column-count pass after calculating padding.
struct library_grid library_grid(int width, int icon, float scale) {
    int pad = dp(12, scale), minpad = dp(4, scale);
    int side = 2 * icon + 3 * pad, estimate = (int)limit(width / side, 1, 4);
    int half = (int)fmaxf(minpad, (width - side * estimate) / (4 * estimate));
    int cols = (int)limit(width / (2 * half + side), 2, 4);
    if (cols * side + (cols - 1) * 2 * half > width) {
        half = minpad;
        side = (width - (cols - 1) * 2 * half) / cols;
        icon = (int)fmaxf(1, (side - 3 * pad) / 2);
    }
    return (struct library_grid){cols,     side,
                                 2 * half, side * cols + (cols - 1) * 2 * half,
                                 icon,     (int)fmaxf(1, icon / 2 - 2 * (pad / 2 / 2))};
}
// The 201-entry pull interpolator is zero through sample 99, then
// increments by .01 per sample, saturating at the upper end.
float library_pull(float ratio) { return limit(2.f * ratio - .99f, 0, 1); }
// Unit mass, stiffness 200, critical damping, released from rest.
// Evaluate at the frame time, so missed callbacks cannot stretch the spring.
float library_return(float seconds) {
    return ios_spring_crisp_at((ios_spring){.position=1}, sqrt(200.), seconds).position;
}
// Use device pixels throughout. The page being tracked can go beyond
// the strip, while the visible displacement is capped at 7 percent.
static int scroll_pixel(int raw, int width, int end) {
    int bound = (int)limit(raw, 0, end);
    if (bound == raw)
        return raw;
    return (int)lround(ios_spring_rubber(raw,0,end,.07*width));
}
int page_pixel(int raw, int width, int pages) {
    return scroll_pixel(raw, width, (pages - 1) * width);
}
static void position_page(struct home *s) {
    int stride = s->g.pager.stride;
    int pixel = scroll_pixel(s->raw, s->g.width, (s->pages - 1) * stride);
    s->page = (float)pixel / stride;
}
bool page_capture(float dx, float dy, int slop) {
    if (!dx)
        return false;
    float angle = atanf(fabsf(dy / dx)), unit = .5235988f;
    if (angle > 2 * unit)
        return false;
    float multiplier = angle <= unit ? 1.f : 1.f + 4 * sqrtf((angle - unit) / unit);
    return (int)fabsf(dx) > (int)roundf(slop * multiplier);
}
// t1c.m compares child centers to the viewport center, preferring the
// earlier page on a tie. The two centers differ with a side dock or cutout.
static int nearest_page(struct page_layout page, int width, int pixel) {
    int center = pixel + width / 2 - page.left - page.width / 2;
    return (int)ceilf((float)center / page.stride - .5f);
}
static struct release release_page(int start, int pages, int width, struct page_layout page, int raw,
                                   float dx, float travel, int velocity, float density, int slop) {
    int delta = (int)dx, speed = abs(velocity);
    bool fling = travel > slop && speed > (int)(500 * density);
    int direction = fling ? velocity : delta;
    int target = start + (direction < 0 ? 1 : -1);
    if ((!fling && abs(delta) <= .4f * page.width) || target < 0 || target >= pages) {
        int end = (pages - 1) * page.stride;
        int pixel = scroll_pixel(raw, width, end);
        int nearest = (int)limit(nearest_page(page, width, pixel), 0, pages - 1);
        return (struct release){nearest, pixel < 0 || pixel > end ? 270 : 750};
    }
    if (fling && abs(delta) > .33f * page.width && (delta < 0) != (velocity < 0))
        target = start;
    int half = width / 2, remaining = abs(target * page.stride - raw);
    int duration = 750;
    if (half && speed >= (int)(250 * density) && speed) {
        float distance = fminf(1, remaining / (2.f * half));
        float arc = (float)sin((float)((distance - .5f) * .4712389167638204));
        float ms = 1000.f * ((half * arc + half) / fmaxf(speed, (int)(1500 * density)));
        duration = (int)((page.tablet ? 2.5f : 4.f) * roundf(ms));
    }
    return (struct release){target, duration ? duration : remaining};
}
// Standalone swipes have no workspace padding or gap.
struct release page_release(int start, int pages, int width, int raw, float dx, float travel, int velocity,
                            float density, int slop, bool tablet) {
    struct page_layout page = {.width = width, .stride = width, .tablet = tablet};
    return release_page(start, pages, width, page, raw, dx, travel, velocity, density, slop);
}
// The pager tests integer touch coordinates against a half-page extension.
static bool page_contains(const struct grid *g, float x, float y) {
    int w = (int)g->width;
    return (int)x >= -w / 2 && (int)x < 3 * w / 2 && (int)y >= 0 && (int)y < g->height;
}
// The nominal Android paging deadline leaves 13.5 time constants for
// the critical spring. Evaluate by timestamp, including at a retarget.
static inline ios_spring page_at(const struct home *s, int64_t elapsed) {
    ios_spring start={s->origin,s->page_velocity,s->goal*s->g.pager.stride};
    return ios_spring_crisp_at(start,13500./s->duration,elapsed*1e-9);
}
static void settle(struct home *s, int target, int duration, int64_t now) {
    s->page_velocity=s->duration ? page_at(s,now-s->step).velocity : 0;
    s->goal = (int)limit(target, 0, s->pages - 1);
    s->origin = s->raw;
    s->step = now;
    s->duration = duration;
    if (s->reduced || !duration || s->page == s->goal) {
        s->page = s->goal;
        s->raw = s->goal * s->g.pager.stride;
        s->duration = 0;
    }
}
static int drag_target(struct home *s, float x, float y, float *distance) {
    struct rect src = cell(s, s->press, page_of(s, s->press));
    if (s->press >= s->g.dock_count)
        src.x += (s->page - s->base) * s->g.pager.stride;
    float cx = src.x + src.w * .5f + x - s->grabx, cy = src.y + src.h * .5f + y - s->graby;
    // The pointer chooses the container. Only then use the dragged center
    // to choose the nearest cell in that container. Grabbing a shortcut near
    // its top edge must never turn a workspace drop into a dock replacement.
    const struct grid *g = &s->g;
    if (inside(g->dock, x, y)) {
        // Reserve space at the pointer before choosing any replacement.
        if (s->press >= g->dock_count && g->dock_count < s->dock_capacity)
            return PIN;
        int slot = dock_index(g, cx, cy, g->dock_count, true);
        return slot < s->count ? slot : NONE;
    }
    int dest = hit(s, cx, cy);
    if (dest >= 0 && dest < g->dock_count) return NONE;
    if (dest >= 0 && distance) {
        struct rect r = cell(s, dest, page_of(s, dest));
        *distance = hypotf(cx - r.x - r.w * .5f, cy - r.y - r.h * .5f);
    }
    return dest;
}
static bool merge_target(struct home *s, int from, int dest, float distance) {
    return from >= s->g.dock_count && dest >= s->g.dock_count && from != dest &&
           distance <= s->g.icon * (s->folders && s->folders[dest] ? .71f : .55f);
}
enum { REORDER_NS = 650000000 };
static void hover(struct home *s, int64_t now) {
    float distance = 0;
    int over = drag_target(s, s->x, s->y, &distance);
    bool reorder = s->press >= s->g.dock_count && over >= s->g.dock_count && over != s->press && !s->edge &&
                   !merge_target(s, s->press, over, distance);
    if (over != s->over || reorder != s->reorder)
        s->hover = now;
    s->over = over;
    s->reorder = reorder;
}
// Share exact float math and integer rounding with the draw path.
static inline int raw_at(const struct home *s, int64_t elapsed, int64_t span) {
    if (elapsed>=span) return s->goal*s->g.pager.stride;
    return (int)lround(page_at(s,elapsed).position);
}

int home_repeat_us(const struct home *s, int64_t now) {
    // A dot fade, hold timer, focus, or drag can change pixels independently.
    if (s->mode != REST || !s->duration || s->editing || s->locating || s->dot_animation ||
            s->dot_delay || s->indicator_down || now <= s->step ||
            s->raw == s->goal * s->g.pager.stride) return 0;
    int64_t span = (int64_t)s->duration * 1000000, elapsed = now - s->step;
    if (span - elapsed <= 4000000 || raw_at(s, elapsed + 4000000, span) != s->raw) return 0;
    // A reversal can first coast away from its new target. Do not assume
    // monotonicity across that turning point when suppressing redraws.
    double distance=s->goal*s->g.pager.stride-s->origin;
    if (distance*s->page_velocity<0 ||
        fabs(s->page_velocity)*s->duration>13500.*fabs(distance)) return 0;
    // Round down to avoid delaying the first vsync with a different pixel.
    int lo = 4000, hi = ga_min(s->duration, 250) * 1000;
    while (hi - lo > 32) {
        int mid = lo + (hi - lo) / 2;
        if (raw_at(s, elapsed + mid * INT64_C(1000), span) == s->raw)
            lo = mid;
        else hi = mid;
    }
    return lo;
}

static void advance(struct home *s, int64_t now) {
    if (s->mode == DRAG && s->edge && now - s->on_edge >= 500000000) {
        settle(s, s->goal + s->edge, 750, now);
        s->on_edge = now;
        s->over = NONE;
        s->reorder = false;
    }
    if ((s->mode != REST && s->mode != DRAG) || !s->duration || now <= s->step)
        return;
    // Subtract timestamps before conversion. A 120 Hz display advances by
    // 8.333 ms, so rounding the endpoints independently introduces judder.
    int64_t elapsed = now - s->step;
    int64_t span = (int64_t)s->duration * 1000000;
    s->raw = raw_at(s, elapsed, span);
    position_page(s);
    if (elapsed >= span)
        s->duration = 0;
    if (s->mode == DRAG)
        hover(s, now);
}
int home_edges(const struct home *s) {
    if (s->editing || s->mode == PRE_DRAG || s->mode == DRAG || s->mode == SCROLL || s->pages < 1)
        return -1;
    int pixel = (int)roundf(s->page * s->g.pager.stride);
    int nearest = nearest_page(s->g.pager, s->g.width, pixel);
    return (nearest <= 0 ? 1 : 0) | (nearest >= s->pages - 1 ? 2 : 0);
}
static struct indicator_frame update_pebble(struct home *s, int event, float x, float y, int64_t t) {
    struct rect r = s->g.search;
    struct indicator_input in = {.now_ns = t,
                                 .x = r.x,
                                 .y = r.y,
                                 .w = r.w,
                                 .h = r.h,
                                 .density = s->g.scale,
                                 .pages = s->pages,
                                 .page = s->page,
                                 .paging = s->mode == SCROLL || s->duration > 0,
                                 .editing = s->editing,
                                 .reduced = s->reduced,
                                 .event = event,
                                 .touch_x = x,
                                 .touch_y = y,
                                 .slop = s->touch_slop};
    struct indicator_frame f = indicator_update(&s->indicator, in);
    if (f.target >= 0 && f.target != s->goal) {
        settle(s, f.target, 750, t);
        s->haptic = true;
    }
    s->dot_animation = f.animating;
    s->dot_delay = f.wait_ms;
    return f;
}
int input(struct home *s, int action, float x, float y, int64_t t) {
    advance(s, t);
    if (action == DOWN || action == START_EDIT || action == HOME || action == PAGE || action == LOCATE) {
        s->locating = 0;
        s->focus_ns = 0;
    }
    // Swapping the active pointer must not move the page or turn the
    // second finger into an icon tap. Keep the travel accumulated so far.
    if (action == POINTER_CHANGE) {
        if (s->mode == SCROLL || s->mode == PRESS) {
            s->x0 = s->last_x = x;
            s->y0 = y;
            s->residue = 0;
            s->velocity = 0;
            s->moved = true;
            s->press = NONE;
        }
        return NONE;
    }
    if (action == START_EDIT || action == END_EDIT) {
        s->editing = action == START_EDIT;
        update_pebble(s, INDICATOR_CANCEL, x, y, t);
        s->indicator_down = false;
        return NONE;
    }
    if (action == DOWN || s->indicator_down) {
        if (action == LONG_PRESS)
            return NONE;
        static const int map[] = {INDICATOR_DOWN, INDICATOR_MOVE, INDICATOR_UP, INDICATOR_CANCEL};
        struct indicator_frame f =
            update_pebble(s, action >= DOWN && action <= CANCEL ? map[action] : INDICATOR_CANCEL, x, y, t);
        s->indicator_down = f.consumed && (action == DOWN || action == MOVE);
        if (f.consumed && action <= CANCEL)
            return f.search ? OPEN_SEARCH : NONE;
    }
    float dx = x - s->x0, dy = y - s->y0;
    int slop = s->slop;
    // The shortcut preview keeps the icon in place until cumulative path
    // length passes 16 dp, or a new move arrives after one second.
    bool pickup = false;
    if (s->mode == PRE_DRAG && action == MOVE) {
        s->travel += (int)hypotf(x - s->x, y - s->y);
        if (s->travel > dp(16, s->g.scale) || t - s->hover > INT64_C(1000000000)) {
            s->mode = DRAG;
            pickup = true;
            s->hover = t;
        }
    }
    s->x = x;
    s->y = y;
    switch (action) {
    case LOCATE:
        if (!(x >= 0 && x < s->count))
            break;
        s->locating = (int)x + 1;
        x = x < s->g.dock_count ? 0 : page_of(s, (int)x) - s->goal;
        // fall through
    case HOME:
    case PAGE:
        s->mode = REST;
        s->press = NONE;
        if (!s->duration)
            s->raw = (int)roundf(s->page * s->g.pager.stride);
        settle(s, action == HOME ? 0 : s->goal + (int)x, 750, t);
        break;
    case DOWN:
        // Re-grab the unbounded scroller, including any edge excursion.
        // Converting the damped screen offset back to raw here would apply
        // the rubber band twice on the very next MOVE.
        s->mode = s->duration && abs(s->raw - s->goal * s->g.pager.stride) >= slop / 3 &&
                          page_contains(&s->g, x, y)
                      ? SCROLL
                      : PRESS;
        if (s->mode == PRESS) {
            s->page = s->goal;
            s->raw = s->goal * s->g.pager.stride;
        }
        s->duration = 0;
        s->base = s->page;
        s->velocity = 0;
        s->last_x = x;
        s->travel = s->residue = 0;
        s->moved = false;
        s->x0 = x;
        s->y0 = y;
        s->press = hit(s, x, y);
        if (s->press == OPEN_SEARCH)
            s->press = NONE;

        break;
    case LONG_PRESS:
        if (s->mode != PRESS || s->moved)
            break;
        if (s->press == OPEN_CLOCK || s->press == OPEN_MONTH) {
            s->src = s->press == OPEN_CLOCK ? 0 : 1;
            s->mode = REST;
            return WIDGET_MENU;
        }
        if (s->press < 0) {
            s->mode = REST;
            return s->editing ? NONE : SETTINGS;
        }
        s->src = s->press;
        s->mode = PRE_DRAG;
        s->travel = 0;
        s->hover = t;
        s->over = s->press;
        s->reorder = false;
        s->edge = 0;
        s->grabx = s->x0;
        s->graby = s->y0;
        return EDIT;
    case MOVE:
        // In edit mode pickup works in both directions. Starting a swipe
        // between icons or on a caption still turns the page.
        if (s->mode == PRESS && s->editing && s->press >= 0 &&
            dx * dx + dy * dy > (float)s->touch_slop * s->touch_slop &&
            (s->press < s->g.dock_count ||
             inside(icon(s, s->press, page_of(s, s->press)), s->x0, s->y0))) {
            s->mode = DRAG;
            s->grabx = s->x0;
            s->graby = s->y0;
            s->edge = 0;
            pickup = true;
        }
        if (s->mode == DRAG) {
            int edge = inside(s->g.dock, x, y) ? 0 : x < 50 ? -1 : x > s->g.width - 50 ? 1 : 0;
            if (edge != s->edge) {
                s->on_edge = t;
                s->edge = edge;
            }
            hover(s, t);
            if (pickup) return PICKUP;
            break;
        }
        if (s->mode == PRESS && (fabsf(dx) > slop || fabsf(dy) > slop)) {
            s->moved = true;
            // A steep initial sample only rejects this MOVE. An unclaimed
            // upward gesture can still curve into a horizontal page swipe.
            if (page_contains(&s->g, x, y) && page_capture(dx, dy, slop)) {
                s->mode = SCROLL;
                s->travel = fabsf(dx);
                s->last_x = x;
            }
        } else if (s->mode == SCROLL) {
            float delta = s->last_x + s->residue - x;
            s->travel += fabsf(delta);
            if (fabsf(delta) >= 1.f) {
                s->last_x = x;
                s->residue = delta - (int)delta;
                s->raw += (int)delta;
                position_page(s);
            }
        }
        break;
    case UP: {
        int mode = s->mode, from = s->press, dest = hit(s, x, y);
        float distance = 0;
        if (mode == DRAG)
            dest = drag_target(s, x, y, &distance);
        s->mode = REST;
        s->press = NONE;
        s->edge = 0;
        s->src = from;
        s->dst = dest;
        if (mode == PRE_DRAG)
            return from == dest ? CONTEXT : NONE;
        if (mode == DRAG) {
            if (dest == PIN) {
                s->dst = dock_index(&s->g, x, y, s->g.dock_count + 1, true);
                return PIN;
            }
            if (from == dest && fabsf(dx) + fabsf(dy) < slop * 2)
                return CONTEXT;
            // A drop in a vacant cell on the final page appends the
            // shortcut, preserving the relative order of occupied cells.
            if (dest == NONE && s->goal == s->pages - 1) {
                for (int slot = s->count; slot < first(s, s->pages); ++slot)
                    if (inside(cell(s, slot, s->goal), x, y))
                        return from < s->g.dock_count ? UNPIN : APPEND;
            }
            if (dest >= 0 && dest != from) {
                if (from < s->g.dock_count && dest < s->g.dock_count)
                    return REORDER;
                if (merge_target(s, from, dest, distance))
                    return MERGE;
                if (dest == s->over && s->reorder && t - s->hover >= REORDER_NS)
                    return REORDER;
                return SWAP;
            }
        }
        if (mode == PRESS && !s->moved && from == dest && fabsf(dx) <= slop && fabsf(dy) <= slop) {
            if (s->editing)
                return from >= 0 ? CONTEXT : EXIT_EDIT;
            return dest;
        }
        // The parent handles Search and both side panels. An unclaimed
        // vertical drag (in particular, swipe-up) never opens a surface.
        if (mode == SCROLL) {
            float travel = s->travel + fabsf(s->last_x + s->residue - x);
            struct release result = release_page(s->goal, s->pages, s->g.width, s->g.pager, s->raw,
                                                 dx, travel, s->velocity, s->g.scale, slop);
            settle(s, result.target, result.ms, t);
            if (s->duration) {
                // Finger travel is opposite content travel. Bound only a new
                // fling so it cannot carry the page past the selected snap.
                float cap=fabsf(s->goal*s->g.pager.stride-(float)s->origin)*13500.f/s->duration;
                s->page_velocity=limit(-(float)s->velocity,-cap,cap);
            }
        }
        break;
    }
    case CANCEL: {
        bool paging = s->mode == SCROLL;
        s->mode = REST;
        s->edge = 0;
        s->press = NONE;
        if (paging) {
            struct release r = release_page(s->goal, s->pages, s->g.width, s->g.pager, s->raw,
                                            0, 0, 0, s->g.scale, slop);
            settle(s, r.target, r.ms, t);
        } else if (!s->duration)
            settle(s, s->goal, 270, t);
        break;
    }
    }
    return NONE;
}
static bool settling(const struct home *s) {
    return (s->mode == DRAG || s->mode == REST) && s->duration > 0;
}
bool animating(const struct home *s) {
    return s->dot_animation || (settling(s) && s->raw != s->goal * s->g.pager.stride);
}
static int drag_delay(const struct home *s, int64_t now) {
    if (s->mode != DRAG)
        return 0;
    int64_t delay = s->reorder ? s->hover + REORDER_NS - now : 0;
    if ((s->edge < 0 && s->goal > 0) || (s->edge > 0 && s->goal + 1 < s->pages))
        delay = s->on_edge + 500000000 - now;
    return delay > 0 ? (int)((delay + 999999) / 1000000) : 0;
}
int wait_ms(const struct home *s, int64_t now) {
    int drag = drag_delay(s, now);
    int wait = drag > 0 && (!s->dot_delay || drag < s->dot_delay) ? drag : s->dot_delay;
    // The last fraction of a pixel can last over 150 ms. Keep the logical
    // stop time (and indicator countdown), but stop repainting identical frames.
    if (settling(s) && s->raw == s->goal * s->g.pager.stride) {
        int64_t left = (int64_t)s->duration * 1000000 - (now - s->step);
        int finish = left > 0 ? (int)((left + 999999) / 1000000) : 1;
        if (!wait || finish < wait)
            wait = finish;
    }
    return wait;
}
static void emit(struct command *cmd, int *n, int kind, int slot, struct rect r, float a, int flags) {
    if (*n < MAX_COMMANDS - 1)
        cmd[(*n)++] = (struct command){kind, slot, r.x, r.y, r.w, r.h, a, flags};
}
static void item(struct home *s, struct command *c, int *n, int i, int p) {
    if (i == s->press && s->mode == DRAG)
        return;
    struct rect r = icon(s, i, p);
    if (s->mode == DRAG && s->over == i) {
        float distance = 0;
        int target = drag_target(s, s->x, s->y, &distance);
        bool group = target == i && merge_target(s, s->press, i, distance);
        emit(c, n, DROP, i, r, 1, group);
    }
    emit(c, n, ICON, i, r, s->mode == PRESS && s->press == i ? .58f : 1, 0);
}
int render(struct home *s, struct command *c, int64_t t) {
    advance(s, t);
    struct indicator_frame pebble = update_pebble(s, INDICATOR_FRAME, 0, 0, t);
    int n = 0;
    const struct grid *g = &s->g;
    for (int p = (int)fmaxf(0, floorf(s->page)); p < s->pages && p <= s->page + 1; p++) {
        if (fabsf(s->page - p) >= 1)
            continue;
        // Describe a transform once per visible page. The dock, indicator
        // and picked-up item keep device coordinates. No offscreen bitmap.
        float phase = s->page - p;
        bool overscroll = s->page < 0 || s->page > s->pages - 1;
        float offset = -phase * g->pager.stride;
        // Workspace.L0 fades the contents independently of the selected
        // page effect, including during edge damping. Drag skips this fade.
        bool fade = g->pager.fade && s->mode != DRAG;
        int type = !overscroll && s->effect >= 2 && s->effect <= 5 ? s->effect : 1;
        bool effect = !s->reduced && phase != 0 && (type != 1 || fade);
        if (effect) {
            struct page_effect pose = page_effect(type, phase);
            float x = offset + g->pager.left, y = g->pager.top;
            if (type != 2) {
                x += g->pager.width * .5f;
                y += g->pager.height * .5f;
            }
            if (fade)
                pose.alpha *= 1.f - fabsf(phase);
            emit(c, &n, PAGE_START, p, (struct rect){x, y, pose.scale, pose.angle}, pose.alpha, type);
        }
        if (!p && (g->widgets & LEFT_WIDGET)) {
            struct rect r = g->clock;
            r.x += offset;
            emit(c, &n, CLOCK, OPEN_CLOCK, r, 1, (int)roundf(g->clock.x));
        }
        if (!p && (g->widgets & RIGHT_WIDGET)) {
            struct rect r = g->month;
            r.x += offset;
            emit(c, &n, MONTH, OPEN_MONTH, r, 1, (int)roundf(g->month.x));
        }
        int start = first(s, p), end = first(s, p + 1);
        if (end > s->count)
            end = s->count;
        // Retain the drawing commands for a complete unpressed page. Widgets,
        // the dock, drag overlays and touch feedback always stay live.
        if (end > start && !s->editing && s->mode != DRAG &&
            !(s->mode == PRESS && s->press >= start && s->press < end))
            emit(c, &n, GRID_RUN, p, (struct rect){0, 0, g->width, g->height}, offset, end - start);
        // Preview the insertion without mutating saved order until release.
        bool insert = s->mode == DRAG && s->reorder && t - s->hover >= REORDER_NS;
        for (int i = start; i < end; i++) {
            if (!insert) {
                item(s, c, &n, i, p);
                continue;
            }
            if (i == s->over) {
                emit(c, &n, DROP, i, icon(s, i, p), 1, 0);
                continue;
            }
            int slot = i;
            if (i >= s->press && i < s->over)
                ++slot;
            if (i <= s->press && i > s->over)
                --slot;
            emit(c, &n, ICON, slot, icon(s, i, p), 1, 0);
        }
        if (effect)
            emit(c, &n, PAGE_END, p, (struct rect){}, 1, 0);
    }
    emit(c, &n, DOCK, NONE, g->dock, 1, 0);
    bool pin = s->mode == DRAG && s->over == PIN;
    bool shift = s->mode == DRAG && s->press < g->dock_count &&
                 s->over >= 0 && s->over < g->dock_count;
    if (pin || shift) {
        // Preview the final order without moving the source used to
        // calculate the grab offset or mutating the saved workspace.
        int count = g->dock_count + pin;
        int gap = pin ? dock_index(g, s->x, s->y, count, true) : s->over;
        for (int i = 0, src = 0; i < count; ++i) {
            struct rect r = dock_cell(g, i, count);
            r.x += inset(r.w, g->icon);
            r.y += inset(r.h, g->icon);
            r.w = r.h = g->icon;
            if (i == gap) {
                emit(c, &n, DROP, i, r, 1, 0);
            } else {
                if (shift && src == s->press) ++src;
                if (src < s->count) emit(c, &n, ICON, src++, r, 1, 0);
            }
        }
    } else {
        for (int i = 0; i < s->count && i < g->dock_count; i++)
            item(s, c, &n, i, 0);
    }
    emit(c, &n, SEARCH, OPEN_SEARCH, g->search, pebble.search_alpha, 0);
    for (int i = 0; i < pebble.count; i++) {
        struct indicator_dot dot = pebble.dots[i];
        float r = dot.diameter * .5f;
        emit(c, &n, DOT, dot.page, (struct rect){dot.cx - r, dot.cy - r, 2 * r, 2 * r}, dot.alpha, 0);
    }
    if (s->mode == DRAG) {
        int i = s->press, p = page_of(s, i);
        struct rect r = icon(s, i, p);
        if (i >= g->dock_count)
            r.x += (s->page - s->base) * g->pager.stride;
        r.x += s->x - s->grabx;
        r.y += s->y - s->graby;
        emit(c, &n, ICON, i, r, 1, 1);
    }
    return n;
}

void home_controls(float density, int *out) {
    for (int v = 0; v < HOME_DP; ++v) out[v] = port_mainui_density_pixel(v, density);
    for (int size = 0; size < HOME_TITLE; ++size) {
        int bold = port_mainui_bold_title(size);
        out[HOME_DP + size] = bold;
        out[HOME_TRACKING + bold] = gp_bits(port_mainui_title_tracking(size));
    }
}

// The three groups share a single dialog buffer. Complement the chosen
// value so Auto (zero) can carry a selection without a second array.
void home_options(const int *appearance, int palette, int *out) {
    static_assert(LA_SIZES == 2 && LA_GRIDS == 7 && LA_COUNT == 11);
    for (int i = 0; i < 5; ++i) {
        out[i] = port_mainui_option_selected(i, palette) ? ~i : i;
        int size = appearance[port_mainui_size_slot(i)];
        out[5 + i] = port_mainui_option_selected(i, appearance[LA_SIZE]) ? ~size : size;
    }
    for (int i = 0; i < 4; ++i) {
        int columns = appearance[port_mainui_grid_slot(i)];
        out[10 + i] = port_mainui_option_selected(i, appearance[LA_COLUMNS]) ? ~columns : columns;
    }
}

void home_save(int count, int pins, bool preserve, int position, int members, int *out) {
    bool expand = port_mainui_placed_folder(position);
    int size = expand ? (int)((unsigned)count + members - 1u) : count;
    out[HOME_INSERT] = expand ? port_mainui_ungroup_insert(position, pins) : -1;
    out[HOME_PINS] = pins < size ? pins : size;
    out[HOME_WRITE] = port_mainui_store_order(preserve);
}

int home_switch(const char *key, bool value) {
    if (!strcmp(key, "movingWallpaper")) return HOME_WALLPAPER;
    if (!strcmp(key, "widgets")) return HOME_WIDGETS | HOME_REBAKE | (value ? HOME_RESTORE_MASK : 0);
    if (!strcmp(key, "blur")) return HOME_REBAKE;
    if (!strcmp(key, "recents")) return port_desk_clear_recents(value) ? HOME_HISTORY : 0;
    if (!strcmp(key, "suggest")) return port_desk_clear_suggestions(value) ? HOME_USAGE : 0;
    if (!strcmp(key, "icons")) return HOME_ICONS;
    if (!strcmp(key, "labels")) return HOME_LABELS | HOME_REBAKE;
    if (!strcmp(key, "reduced")) return HOME_MOTION;
    return 0;
}

// App Library has its own scale. Leave Home geometry and tap quadrants
// unchanged. A very narrow viewport may fit fewer cards than requested.
struct library_grid library_custom(int width, int icon, float scale, int columns, int percent) {
    struct library_grid g = library_grid(width, icon, scale);
    if (columns >= 1 && columns <= 4) {
        int gap = dp(8, scale), pad = dp(12, scale);
        int possible = (width - gap) / (dp(76, scale) + gap);
        g.cols = (int)limit(columns, 1, fmaxf(1, possible));
        g.gap = gap;
        g.side = (width - gap * (g.cols + 1)) / g.cols;
        g.side = (int)limit(g.side, 2, dp(268, scale));
        g.span = g.side * g.cols + (g.cols - 1) * gap;
        g.icon = (int)fmaxf(1, (g.side - 3 * pad) / 2);
        g.mini = (int)fmaxf(1, g.icon / 2 - 2 * (pad / 4));
    }
    if (percent != 100) {
        percent = (int)limit(percent, 70, 120);
        int edge = g.side / 2, pad = dp(12, scale) / 2;
        g.icon = (int)limit((g.icon * percent + 50) / 100, 1, fmaxf(1, edge - pad));
        g.mini = (int)limit((g.mini * percent + 50) / 100, 1, fmaxf(1, (edge - 3 * pad) / 2));
    }
    return g;
}
