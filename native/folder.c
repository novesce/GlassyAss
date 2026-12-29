// SPDX-License-Identifier: GPL-3.0-only
#include "folder.h"
#include "home.h"
#include "launcher_math.h"
#include "gnu23.h"
#include "ported.h"
#include <stdlib.h>
#include <string.h>

struct folder_grid folder_grid(int count, bool wide, int room, int available,
                               int cell_w, int cell_h, int pad, int min_row,
                               int min_height, int dot_margin, int pitch) {
    int cols = wide ? 4 : 3;
    int rows = gnu_clamp(room / gnu_max(1, min_row), 1, cols);
    int size = cols * rows;
    int pages = count > 0 ? 1 + (count - 1) / size : 1;
    int width = gnu_max(1, gnu_min(available, cell_w * cols + 2 * pad));
    int height = gnu_max(1, gnu_max(min_height, gnu_min(room, cell_h * rows)));
    int dots = gnu_min(pages, gnu_max(1, (width - 2 * dot_margin) / gnu_max(1, pitch)));
    return (struct folder_grid){cols, rows, size, pages, width, height, pad, dots};
}

// LinearLayout distributes the remaining pixels among the remaining
// weights, truncating after each division. Rounding cumulative boundaries
// instead would move the middle column on odd widths.
static void shares(int pixels, int count, int out[4]) {
    int remaining = gnu_max(0, pixels);
    for (int i = 0; i < count; ++i) {
        out[i] = (int)((float)remaining / (count - i));
        remaining -= out[i];
    }
}

// These are the exact LayoutParams assigned to every page, including
// partially populated rows and columns with no pixels left to distribute.
static void cell_sizes(const struct folder_grid *g, int widths[4], int heights[4]) {
    shares(g->width - 2 * g->pad, g->columns, widths);
    shares(g->height, g->rows, heights);
}

static bool tablet(struct folder_screen s) {
    return s.smallest_dp >= 500 || s.width_dp >= 600;
}

static bool spread(struct folder_screen s) {
    return s.landscape || (s.smallest_dp >= 600 && s.hinge);
}

struct folder_layout folder_layout(int count, struct folder_screen s) {
    // A spread display keeps the compact three-column layout even if the
    // unfolded width alone would put it in the tablet tier.
    bool wide = !spread(s) && tablet(s);
    float d = s.density;
    int room = s.height - s.top - s.bottom - ga_dp(122, d);
    int available = s.width - s.left - s.right - ga_dp(24, d);
    int pitch = gnu_max(1, ga_dp(9, d));
    struct folder_grid grid = folder_grid(count, wide, room, available, s.cell_w, s.cell_h,
        ga_dp(8, d), ga_dp(56, d), ga_dp(64, d), ga_dp(12, d), pitch);
    struct folder_layout l = {
        .grid = grid, .pitch = pitch, .panel_bottom = ga_dp(grid.pages > 1 ? 5 : 10, d),
        .label_inset = ga_dp(1, d), .label_top = ga_dp(5, d),
        .dot_side = ga_dp(6, d), .panel_radius = ga_dp(30, d)
    };
    cell_sizes(&grid, l.widths, l.heights);
    return l;
}

static int32_t float_bits(float value) {
    int32_t bits;
    memcpy(&bits, &value, sizeof bits);
    return bits;
}

void folder_open_plan(const struct folder_layout *l, float density, bool dark,
                      int initial, int32_t out[FL_WORDS]) {
    const struct folder_grid *g = &l->grid;
    out[FL_COLUMNS] = g->columns;
    out[FL_ROWS] = g->rows;
    out[FL_SIZE] = g->size;
    out[FL_PAGES] = g->pages;
    out[FL_WIDTH] = g->width;
    out[FL_HEIGHT] = g->height;
    out[FL_DOTS] = port_folder_has_pages(g->pages) ? g->dots : 0;
    out[FL_PAD] = g->pad;
    out[FL_PITCH] = l->pitch;
    out[FL_PANEL_BOTTOM] = l->panel_bottom;
    memcpy(out + FL_WIDTHS, l->widths, sizeof l->widths);
    memcpy(out + FL_HEIGHTS, l->heights, sizeof l->heights);
    out[FL_LABEL_INSET] = l->label_inset;
    out[FL_LABEL_TOP] = l->label_top;
    out[FL_DOT_SIDE] = l->dot_side;
    out[FL_PANEL_RADIUS] = l->panel_radius;
    out[FL_PANEL_COLOR] = port_folder_panel_background(dark);
    out[FL_LABEL_SHADOW] = port_folder_label_shadow(dark);
    out[FL_DOT_COLOR] = port_folder_dot_color(dark);
    out[FL_STRIP_WIDTH] = port_folder_strip_width(g->width, g->pages);
    out[FL_INITIAL] = port_folder_initial_offset(initial, g->width);
    out[FL_GAP_WORDS] = port_folder_gap_words(g->pages, g->size);
    out[FL_POSE_WORDS] = port_folder_pose_words(g->size);
    out[FL_SWIPE_LEFT] = float_bits(port_folder_min_touch(g->width));
    out[FL_SWIPE_RIGHT] = float_bits(port_folder_max_touch(g->width));
    out[FL_TITLE_X] = ga_dp(12, density);
    out[FL_TITLE_Y] = ga_dp(4, density);
    out[FL_PANEL_STROKE] = gnu_max(1, ga_dp(.7f, density));
    out[FL_PANEL_TOP] = ga_dp(16, density);
    out[FL_EXIT_HEIGHT] = ga_dp(36, density);
    out[FL_SHADOW_RADIUS] = float_bits(density * 1.6f);
    out[FL_SHADOW_DY] = float_bits(density * .45f);
    out[FL_TITLE_BLUR] = ga_dp(5, density);
    out[FL_TITLE_DY] = ga_dp(1, density);
    out[FL_FOOTER_HEIGHT] = ga_dp(12, density);
    out[FL_FOOTER_MARGIN] = ga_dp(5, density);
}

int folder_first_dot(const struct folder_grid *g, int page) {
    return gnu_max(0, gnu_min(g->pages - g->dots, page - g->dots / 2));
}

int folder_icon_side(const struct folder_grid *g, int icon, int gutter, int label) {
    int width = (g->width - 2 * g->pad) / g->columns - gutter;
    return gnu_max(1, gnu_min(icon, gnu_min(width, g->height / g->rows - label)));
}

struct folder_position folder_position(int root, int top, int height, int title, int panel, int exit) {
    int center = (root - panel) / 2 - top;
    int y = gnu_max(title, gnu_min(height - panel - exit, center));
    int name = gnu_max(0, gnu_min(y - title, (y - top) / 2));
    return (struct folder_position){name, y, y + panel};
}

struct folder_view folder_view(const struct folder_grid *g, int pixel) {
    // Switch the page just past halfway, but keep its preceding dot until
    // the integer part of the indicator's half-step target advances.
    int x = gnu_max(0, pixel);
    int base = x / g->width, offset = x % g->width;
    int page = gnu_min(g->pages - 1, base + (offset > g->width / 2));
    int dot = gnu_min(g->pages - 1, base + (offset > .9f * g->width));
    return (struct folder_view){page, gnu_max(0, page - 1), gnu_min(g->pages, page + 2),
                                folder_first_dot(g, page), dot};
}

static int dot_index(int page, int start, int dots) {
    int index = page - start;
    return index >= 0 && index < dots ? index : -1;
}

int folder_pages(const struct folder_grid *g, int pixel, int previous, int dot_start,
                 int selected, int members, int icon, float density, int32_t out[FP_WORDS]) {
    struct folder_view v = folder_view(g, pixel);
    // Neither the page nor its indicator changes inside this interval. Use
    // the same strict half and float .9 thresholds as folder_view.
    int x = gnu_max(0, pixel), base = x - x % g->width;
    int half = g->width / 2, dot = (int)(.9f * g->width);
    int offset = x - base;
    out[FP_LOW] = base + (offset > dot ? dot + 1 : offset > half ? half + 1 : 0);
    int high = offset <= half ? half : offset <= dot ? dot : g->width - 1;
    out[FP_HIGH] = base + gnu_min(high, INT32_MAX - base);
    out[FP_PAGE] = v.page;
    out[FP_FIRST] = v.first;
    out[FP_LIMIT] = v.limit;
    out[FP_DOT_START] = g->pages > 1 ? v.first_dot : -1;
    out[FP_SELECTED] = g->pages > 1 ? v.selected : -1;
    bool rebuild = g->pages > 1 && dot_start != v.first_dot;
    bool change = g->pages > 1 && (rebuild || selected != v.selected);
    out[FP_REBUILD] = rebuild;
    out[FP_CLEAR] = change && !rebuild ? dot_index(selected, v.first_dot, g->dots) : -1;
    out[FP_LIGHT] = change ? dot_index(v.selected, v.first_dot, g->dots) : -1;
    if (v.page == previous) return FP_DOT_WORDS;

    int first = previous > 0 ? previous - 1 : 0;
    int limit = previous < 0 ? 0 : gnu_min(g->pages, previous + 2);
    out[FP_FRONT] = gnu_clamp(v.first - first, 0, limit - first);
    out[FP_BACK] = gnu_clamp(limit - v.limit, 0, limit - first);
    out[FP_LEFT] = v.first * g->width;
    out[FP_RIGHT] = (g->pages - v.limit) * g->width;
    out[FP_SIDE] = folder_icon_side(g, icon, ga_dp(4, density), ga_dp(22, density));
    out[FP_CHILD] = port_folder_visible_page(v.page, v.first);
    out[FP_PIXEL] = port_folder_scroll_origin(v.page, g->width);
    out[FP_NUMBER] = port_folder_next_page(v.page);
    out[FP_RANK] = port_folder_page_start(v.page, g->size);
    int n = FP_INSERT;
    for (int page = v.first; page < v.limit; ++page) {
        if (page >= first && page < limit) continue;
        int rank = page * g->size;
        int end = gnu_min(members, rank + g->size);
        out[n++] = page - v.first;
        out[n++] = rank;
        out[n++] = end;
        // A live membership change can empty a still-resident page.
        out[n++] = gnu_max(0, port_folder_items_left(end, rank));
    }
    return n;
}

// The Android strip only needs rank and a populated count per insertion.
// A live edit can leave a stale limit below the first rank.
int folder_pack_pages(int32_t plan[FP_WORDS], int words) {
    if (!port_folder_has_page_edits(words)) return words;
    int n = FP_INSERT;
    for (int i = FP_INSERT; port_folder_has_insertion(i, words); i += FP_STRIDE) {
        int rank = plan[port_offset_1(i)], limit = plan[port_offset_2(i)];
        int count = port_folder_empty_slot(rank, limit) ? 0 : plan[port_offset_3(i)];
        plan[n++] = plan[i] | (count << 2);
        plan[n++] = rank;
    }
    return n;
}

struct folder_snap folder_snap(const struct folder_grid *g, int page, int shown, int duration) {
    int target = gnu_clamp(page, 0, g->pages - 1);
    if (duration < 0)
        duration = shown < 0 || shown > (g->pages - 1) * g->width ? 270 : 750;
    return (struct folder_snap){target * g->width, duration};
}

struct folder_animation folder_animation(struct folder_panel p,
                                         const struct folder_tile tiles[FOLDER_MINIS]) {
    struct folder_animation a = {};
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

static void transform(float *out, struct folder_transform t) {
    out[0] = t.x;
    out[1] = t.y;
    out[2] = t.sx;
    out[3] = t.sy;
}

static void motion_timing(bool open, float *out) {
    out[0] = open;
    out[1] = 30;
    out[2] = 350;
    out[3] = out[1] + out[2] + 300;
    out[4] = 150;
    out[5] = 400;
}

void folder_motion(const struct folder_animation *a, bool open, float out[FA_WORDS]) {
    out[FA_RADIUS] = a->radius;
    motion_timing(open, out + FA_ALPHA);
    transform(out + FA_EXPANDED, (struct folder_transform){0, 0, 1, 1});
    transform(out + FA_PANEL, a->panel);
    for (int i = 0; i < FOLDER_MINIS; ++i)
        transform(out + port_folder_tile_index(i), a->tiles[i]);
}

// Cell origins are grid-relative. Keep the icon's local offset separate
// so the miniature projection retains its original float subtraction order.
static void origins(int pad, const int sizes[4], int count, int out[4]) {
    for (int i = 0; i < count; ++i) {
        out[i] = pad;
        pad += sizes[i];
    }
}

int folder_flat_grid(const struct folder_layout *l, int32_t out[FF_WORDS]) {
    const struct folder_grid *g = &l->grid;
    int left[4], top[4];
    origins(g->pad, l->widths, g->columns, left);
    origins(0, l->heights, g->rows, top);
    out[FL_GAP_WORDS] = gnu_min(g->pages, 3) * g->size * FG_PACKED;
    out[FL_POSE_WORDS] = FD_PIVOTS + 2 * g->size;
    int at = FL_GRID;
    for (int i = 0; i < g->size; ++i) {
        int col = i % g->columns, row = i / g->columns;
        out[at++] = l->widths[col];
        out[at++] = l->heights[row];
        out[at++] = left[col];
        out[at++] = top[row];
        out[at++] = FD_POSES + port_folder_draw_pose_index(i);
        out[at++] = FD_PIVOTS + 2 * i;
    }
    return at;
}

// All icons have fixed square LayoutParams. Only their offsets inside the
// centered label stacks depend on Android text measurement. The expanded
// transform is shared by the panel and every miniature.
int folder_flat_motion(const struct folder_grid *g, struct folder_panel panel,
                       const int32_t *offsets, int count, int side, bool open,
                       float out[FF_TRANSFORMS]) {
    static_assert((int)FF_TRANSFORMS <= FD_PIVOTS);
    int widths[4], heights[4], left[4], top[4];
    cell_sizes(g, widths, heights);
    origins(g->pad, widths, g->columns, left);
    origins(0, heights, g->rows, top);
    struct folder_tile tiles[FOLDER_MINIS] = {};
    int minis = gnu_clamp(count, 0, FOLDER_MINIS);
    for (int i = 0; i < minis; ++i)
        tiles[i] = (struct folder_tile){left[i % g->columns], top[i / g->columns],
                                        offsets[2*i], offsets[2*i+1], side, side};
    struct folder_animation a = folder_animation(panel, tiles);
    out[0] = a.radius;
    motion_timing(open, out + 1);
    transform(out + FA_UI_PANEL, a.panel);
    transform(out + FA_UI_TARGET, open ? (struct folder_transform){0, 0, 1, 1} : a.panel);
    int n = FA_UI_TILES;
    for (int i = 0; i < minis; ++i, n += 4) transform(out + n, a.tiles[i]);
    return n;
}

int folder_motion_plan(struct folder_panel panel, const int32_t *measurements, int count,
                       bool open, float out[FA_CAPACITY]) {
    static_assert(FOLDER_MINIS == 9 && FA_TILE == 5 && FA_EXPANDED == 47);
    struct folder_tile tiles[FOLDER_MINIS] = {};
    count = gnu_clamp(count, 0, FA_CELLS);
    for (int i = 0; i < count && port_folder_is_mini(i); ++i) {
        const int32_t *p = measurements + port_folder_mini_index(i);
        tiles[i] = (struct folder_tile){p[0], p[1], p[2], p[3], p[4], p[5]};
    }
    struct folder_animation a = folder_animation(panel, tiles);
    folder_motion(&a, open, out);
    out[FA_PANEL_TARGET] = port_folder_panel_target(open);
    // Commands are {slot, collapsed transform, target transform}. A zero
    // width skips both animations, including the label. A measured tile
    // with zero height still gets the original all-zero collapsed pose.
    int n = FA_COMMANDS;
    for (int i = 0; i < count; ++i) {
        bool fade = port_folder_after_minis(i);
        int width = fade ? measurements[FA_WIDTHS + i - FOLDER_MINIS] : tiles[i].width;
        if (!width) continue;
        int offset = fade ? FA_FADE : port_folder_tile_index(i);
        out[n++] = i;
        out[n++] = offset;
        out[n++] = fade ? FA_FADE : port_folder_tile_target(open, offset);
    }
    return n;
}

int folder_pack_motion(float *motion, int words) {
    int n = FA_COMMANDS;
    for (int at = FA_COMMANDS; port_folder_has_motion(at, words); at += FA_STEP) {
        int slot = motion[at], collapsed = motion[port_offset_1(at)];
        int target = motion[port_offset_2(at)];
        motion[n++] = port_folder_fade_only(collapsed) ? slot : slot | (collapsed << 4) | (target << 10);
    }
    return n;
}

// Unroll transform reads once. Android consumes the values in setter order,
// without chasing offsets or interpreting the packed command on each tile.
static void reset_pose(const float *src, int offset, float *out) {
    out[0] = src[offset];
    out[1] = src[port_offset_1(offset)];
    out[2] = src[port_offset_2(offset)];
    out[3] = src[port_offset_3(offset)];
}

static void target_pose(const float *src, int offset, float *out) {
    out[0] = src[offset];
    out[1] = src[port_offset_1(offset)];
    out[2] = src[port_offset_2(offset)];
    out[3] = src[port_offset_3(offset)];
}

int folder_playback(const float *motion, int words, bool reset, float out[FA_UI_WORDS]) {
    out[0] = motion[FA_RADIUS];
    memcpy(out + 1, motion + FA_ALPHA, 6 * sizeof(float));
    reset_pose(motion, FA_PANEL, out + FA_UI_PANEL);
    target_pose(motion, motion[FA_PANEL_TARGET], out + FA_UI_TARGET);
    int n = FA_UI_TILES;
    // The planner emits slots in rank order, so fades always form a suffix.
    int at = FA_COMMANDS;
    for (; port_folder_replay_more(at, words); ++at) {
        int command = motion[at], collapsed = port_folder_replay_collapsed(command);
        if (port_folder_replay_fade(collapsed)) break;
        out[n++] = port_folder_replay_slot(command);
        if (reset) {
            reset_pose(motion, collapsed, out + n);
            n += 4;
        }
        target_pose(motion, port_folder_replay_target(command), out + n);
        n += 4;
    }
    out[n++] = -1;
    for (; port_folder_replay_more(at, words); ++at) out[n++] = port_folder_replay_slot(motion[at]);
    out[n++] = -1;
    return n;
}

struct folder_frame folder_frame(float small, float large, float initial, bool open, float fraction) {
    float t = initial + ((open ? 1.f : 0.f) - initial) * fraction;
    return (struct folder_frame){small + (large - small) * t, ga_round(255.f * t)};
}

float folder_radius(float small, float large, float initial, bool open, float fraction) {
    return folder_frame(small, large, initial, open, fraction).radius;
}

int folder_scroll(float start, float end, float fraction) {
    // ValueAnimator interpolates the floats before Math.round, even at negative offsets.
    return ga_round(start + fraction * (end - start));
}

float folder_badge_y(float top, int width) {
    return gnu_max(.23f * width, top);
}

bool folder_close_tap(float x, float y, bool editing, struct folder_rect title, struct folder_rect panel) {
    if (x >= title.left && x < title.right && y >= title.top && y < title.bottom)
        return false;
    // While renaming, a tap anywhere else commits the editor first.
    return editing || x < panel.left || x >= panel.right || y < panel.top || y >= panel.bottom;
}

bool folder_badge(float x, float y, float left, float top, int width) {
    float dx = x - left, dy = y - folder_badge_y(top, width);
    float reach = .235f * width;
    return dx * dx + dy * dy <= reach * reach;
}

int folder_touch(struct folder_cell c, int action, float x, float y) {
    if (action == FC_DOWN || (action == FC_UP && c.captured)) {
        bool hit = c.editing && !c.closing && !c.dragging && !c.renaming &&
                   folder_badge(x, y, c.left, c.top, c.icon);
        if (action == FC_DOWN)
            return hit ? FC_CAPTURE | FC_CONSUME : FC_ARM;
        return hit ? FC_CONSUME | FC_REMOVE : FC_CONSUME;
    }
    if (c.captured)
        return action == FC_CANCEL ? FC_CONSUME : FC_CONSUME | FC_CAPTURE;
    if (action != FC_MOVE || x < -c.slop || y < -c.slop ||
        x >= c.width + c.slop || y >= c.height + c.slop) return FC_STOP;
    return 0;
}

int folder_touch_plan(struct folder_cell c, int action, float x, float y) {
    int touch = folder_touch(c, action, x, y);
    if (port_folder_touch_forward(touch))
        return port_folder_touch_start_timer(touch) ? FC_START_TIMER : port_folder_touch_stop_timer(touch) ? FC_STOP_TIMER : FC_PASS;
    return port_folder_touch_delete(touch) ? FC_DELETE : port_folder_touch_captured(touch) ? FC_TAKE : FC_EAT;
}

enum folder_response folder_input(enum folder_request request, struct folder_input in) {
    if (in.closing || in.dragging) return FC_IGNORE;
    // The timer cancels Android's pending click first. The resulting long
    // click is independently guarded against a stale dialog or open editor.
    if (request == FC_TIMEOUT)
        return in.attached && in.focused && !in.paging ? FC_LONG_CLICK : FC_IGNORE;
    if (in.renaming || !in.current) return FC_IGNORE;
    if (request == FC_LAUNCH)
        return in.editable && in.editing ? FC_IGNORE : FC_OPEN;
    if (request != FC_HOLD || !in.attached) return FC_IGNORE;
    return in.editable ? FC_DRAG : FC_MENU;
}

static void edit_cell(int width, int height, int icon, float *out) {
    out[FB_PIVOT_X] = width * .5f;
    out[FB_PIVOT_Y] = height * .5f;
    out[FB_MIN_Y] = folder_badge_y(0, icon);
    out[FB_RADIUS] = icon * .2f;
    out[FB_HALF] = out[FB_RADIUS] * .45f;
    out[FB_STROKE] = icon * .03f;
}

void folder_edit_layout(int count, const int32_t *sizes, float *out) {
    for (int i = 0; i < count; ++i, sizes += 3, out += FB_STRIDE)
        edit_cell(sizes[0], sizes[1], sizes[2], out);
}

void folder_edit_grid(const struct folder_grid *g, int count, int icon, float *out) {
    int widths[4], heights[4];
    cell_sizes(g, widths, heights);
    for (int i = 0; i < count; ++i, out += FB_STRIDE)
        edit_cell(widths[i % g->columns], heights[i / g->columns], icon, out);
}

int folder_badge_alpha(int64_t elapsed) {
    float alpha = elapsed < 0 || elapsed >= 200 ? 1 : elapsed <= 50 ? 0 : (elapsed - 50) / 150.f;
    // Paint.setAlpha truncates both positive products independently.
    return ((int)(alpha * 243) << 8) | (int)(alpha * 255);
}

int folder_bind_grid(const struct folder_grid *g, int32_t layout[FL_CAPACITY]) {
    // Each row begins with its height. A negative size ends the row or grid.
    int n = FL_GRID, slot = 0;
    for (int y = 0; port_folder_grid_more_rows(y, g->rows); ++y) {
        layout[n++] = layout[port_folder_grid_height_index(y)];
        for (int x = 0; port_folder_grid_more_columns(x, g->columns); ++x, ++slot) {
            layout[n++] = layout[port_folder_grid_width_index(x)];
            layout[n++] = FD_POSES + port_folder_draw_pose_index(slot);
            layout[n++] = FD_PIVOTS + 2 * slot;
        }
        layout[n++] = -1;
    }
    layout[n++] = -1;
    layout[FL_POSE_WORDS] = FD_PIVOTS + 2 * g->size;
    return n;
}

int folder_draw_plan(const struct folder_grid *grid, int count, int icon, int64_t elapsed,
                     float draw[FD_WORDS]) {
    int alpha = folder_badge_alpha(elapsed);
    draw[FD_FILL] = port_folder_badge_fill_opacity(alpha);
    draw[FD_LINE] = port_folder_badge_line_opacity(alpha);
    if (!grid) return FD_POSES + port_folder_draw_pose_index(count);
    // All populated cells share the same icon size. The icon's translated
    // position is still read from the live View after its children draw.
    int widths[4], heights[4];
    cell_sizes(grid, widths, heights);
    float badge[FB_STRIDE];
    edit_cell(0, 0, icon, badge);
    draw[FD_BADGE] = badge[port_offset_2(0)];
    draw[FD_BADGE + 1] = badge[port_offset_3(0)];
    draw[FD_BADGE + 2] = badge[port_offset_5(0)];
    draw[FD_BADGE + 3] = badge[port_offset_4(0)];
    int n = FD_PIVOTS;
    for (int i = 0; i < count; ++i) {
        draw[n++] = widths[i % grid->columns] * .5f;
        draw[n++] = heights[i / grid->columns] * .5f;
    }
    return n;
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
    return gnu_min(cells - 1, (int)(offset * cells / span));
}

static int rank_at(const struct folder_drag *d, struct folder_hit h) {
    const struct folder_grid *g = &d->grid;
    int x = cell(h.x - g->pad, gnu_max(1, g->width - 2 * g->pad), g->columns);
    int y = cell(h.y, g->height, g->rows);
    return gnu_min(d->count - 1, d->page * g->size + y * g->columns + x);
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
    struct folder_effect r = {};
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
                r.rank = gnu_min(d->count, (h.dot + 1) * g->size) - 1;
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

// The original binding emits logical offsets for every cell. The fixed
// grid path emits only the pixel updates needed by the visible strip.
static int plan_moves(const struct folder_grid *g, int current, int origin, int gap, int target,
                      bool animate, bool reduced, bool compact, unsigned laid_out, int32_t *out) {
    int widths[4], heights[4];
    if (compact) cell_sizes(g, widths, heights);
    int first = gnu_max(0, current - 1), last = gnu_min(g->pages - 1, current + 1);
    int start = gnu_clamp(gap - current * g->size, 0, g->size - 1);
    int n = 0;
    for (int rank = first * g->size; rank < (last + 1) * g->size; ++rank) {
        int to = target < 0 ? rank : shifted(rank, origin, target);
        bool keep = animate && to == shifted(rank, origin, gap);
        // Only the origin changes alpha. Do not touch other in-flight cells.
        if (compact && keep && rank != origin) continue;
        int page = rank / g->size;
        int dx = to % g->columns - rank % g->columns;
        int dy = to % g->size / g->columns - rank % g->size / g->columns;
        int dp = to / g->size - page;
        int delay = -1;
        if (keep) {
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
        if (compact) {
            bool measured = laid_out & port_folder_measured_page(page - first);
            int w = measured ? widths[rank % g->columns] : 0;
            int h = measured ? heights[rank % g->size / g->columns] : 0;
            out[n + FG_INDEX] = rank - first * g->size;
            out[n + FG_X] = dx * w + dp * g->width;
            out[n + FG_Y] = dy * h;
            out[n + FG_ALPHA] = rank != origin || target < 0;
            out[n + FG_DELAY] = delay;
            n += FG_STRIDE;
        } else {
            out[n++] = dx;
            out[n++] = dy;
            out[n++] = dp;
            out[n++] = delay;
        }
    }
    return n;
}

int folder_gap(const struct folder_grid *g, int current, int origin, int gap, int target,
               bool animate, bool reduced, unsigned laid_out, int32_t out[FG_WORDS]) {
    return plan_moves(g, current, origin, gap, target, animate, reduced, true, laid_out, out);
}

// The low six bits identify one of 48 cells. Preserve both signed pixel
// offsets in full. Delay codes 0 and 1 mean keep and place respectively.
static int gap_command(int index, int alpha, int delay) {
    int code = port_folder_gap_keep(delay) ? 0 : port_folder_gap_animated(delay) ? delay + 2 : 1;
    return index | (alpha << 6) | (code << 7);
}

int folder_pack_gap(int32_t *gap, int words) {
    int n = 0;
    for (int at = 0; port_folder_gap_has_cell(at, words); at += FG_STRIDE) {
        int delay = gap[port_offset_4(at)];
        gap[n++] = gap_command(gap[at], gap[port_offset_3(at)], delay);
        gap[n++] = gap[port_offset_1(at)];
        gap[n++] = gap[port_offset_2(at)];
    }
    return n;
}

// Keep and place have distinct sentinels. An animation carries its exact
// delay. A keep has no coordinates and leaves the running animator alone.
int folder_gap_plan(const struct folder_grid *g, int current, int origin, int gap, int target,
                    bool animate, bool reduced, unsigned laid_out, int32_t out[FG_WORDS]) {
    int words = folder_gap(g, current, origin, gap, target, animate, reduced, laid_out, out);
    int n = 0;
    for (int at = 0; port_folder_preview_more(at, words); at += FG_STRIDE) {
        int command = gap_command(out[at], out[at + FG_ALPHA], out[at + FG_DELAY]);
        int mode = port_folder_preview_mode(command), dx = out[at + FG_X], dy = out[at + FG_Y];
        out[n++] = port_folder_preview_index(command);
        out[n++] = port_folder_preview_alpha(command);
        if (port_folder_preview_keep(mode)) {
            out[n++] = FG_KEEP;
            continue;
        }
        out[n++] = port_folder_preview_animate(mode) ? port_folder_preview_delay(mode) : FG_PLACE;
        out[n++] = dx;
        out[n++] = dy;
    }
    return n;
}

int folder_moves(const struct folder_grid *g, int current, int origin, int gap,
                 int target, bool animate, bool reduced, int32_t out[FOLDER_WORDS]) {
    return plan_moves(g, current, origin, gap, target, animate, reduced, false, 0, out);
}

int folder_preview(const struct folder_grid *g, int current, int origin, int gap,
                   int target, bool animate, bool reduced, const int32_t sizes[FOLDER_WORDS / 2],
                   int32_t out[FOLDER_WORDS]) {
    int n = folder_moves(g, current, origin, gap, target, animate, reduced, out);
    int rank = gnu_max(0, current - 1) * g->size;
    for (int i = 0; i < n; i += FOLDER_STRIDE, ++rank) {
        out[i] = out[i] * sizes[0] + out[i + 2] * g->width;
        out[i + 1] *= sizes[1];
        out[i + 2] = rank != origin || target < 0;
        sizes += 2;
    }
    return n;
}

int folder_drag_ops(struct folder_effect r, bool drop, bool reduced) {
    int a = r.actions;
    if (port_folder_drag_idle(a)) return drop ? 0 : FO_ACCEPT;
    unsigned ops = port_folder_drag_accept(drop, a) ? FO_ACCEPT : 0;
    if (port_folder_drag_commit(a)) ops = ops * 16 + FO_COMMIT;
    if (port_folder_drag_alarm(r.delay)) ops = ops * 16 + FO_ALARM;
    if (port_folder_drag_collapse(a)) ops = ops * 16 + FO_COLLAPSE;
    if (port_folder_drag_preview(a)) ops = ops * 16 + FO_PREVIEW;
    if (port_folder_drag_hint(a) && !reduced) ops = ops * 16 + FO_HINT;
    if (port_folder_drag_scroll(a)) ops = ops * 16 + FO_SCROLL;
    if (port_folder_drag_reset_timer(a)) ops = ops * 16 + FO_RESET_TIMER;
    return ops;
}

int folder_window_step(int state, enum folder_window_event event, struct folder_window w) {
    int result = state & (FW_CLOSING | FW_COLLAPSED);
    switch (event) {
    case FW_SHOW:
        if (!w.current || !w.attached || (result & FW_CLOSING)) return result;
        result |= FW_OPEN;
        break;
    case FW_BACK:
        if (w.editing) return result | FW_RENAME;
        if ((result & FW_CLOSING) || w.dragging || !w.current) return result;
        result |= FW_CLOSING | FW_CLOSE;
        break;
    case FW_LEAVE:
        result |= FW_COLLAPSED | FW_CLOSE;
        break;
    case FW_CANCEL:
    case FW_RELEASE:
        if (!(result & FW_COLLAPSED)) return result;
        result = (result & ~FW_COLLAPSED) | FW_RESET_STRIP;
        if (event == FW_RELEASE || !w.attached || !w.current || w.finishing) return result;
        result |= FW_OPEN;
        break;
    case FW_ANIMATION_END:
        if ((result & FW_CLOSING) && w.current && !w.dragging) return result | FW_DISMISS;
        return result & FW_COLLAPSED ? result | FW_HIDE : result;
    default:
        return result;
    }
    if (!w.measured || !w.source || w.reduced) {
        if ((result & FW_CLOSING) && w.current) result |= FW_DISMISS;
        return result;
    }
    // Reopening before the collapse finishes continues the live transform.
    if ((result & FW_OPEN) && w.transparent) result |= FW_RESET;
    if ((result & FW_CLOSE) && w.settling) result |= FW_SNAP;
    return result | FW_ANIMATE;
}

void folder_transition(int state, enum folder_window_event event, struct folder_window w,
                       int32_t out[FW_PLAN]) {
    int effects = folder_window_step(state, event, w);
    bool open = port_folder_opening(effects), instant = port_folder_instant(effects);
    bool alpha = instant && port_folder_apply_alpha(effects);
    out[FW_STATE] = port_folder_window_state(effects);
    out[FW_LABEL] = port_folder_rename_pending(effects) ? FW_RENAME : port_folder_restore_strip(effects) ? FW_RESET_STRIP :
                    port_folder_drag_leaving(event) ? FW_LEAVE : 0;
    out[FW_PANEL_ALPHA] = port_folder_hide_panel(effects) ? 0 : alpha ? port_folder_panel_alpha(open) : -1;
    out[FW_NAME_ALPHA] = alpha ? port_folder_name_alpha(open) : -1;
    out[FW_BACKDROP_ALPHA] = alpha ? port_folder_backdrop_alpha(open) : -1;
    out[FW_DISMISS_NOW] = instant && port_folder_dismiss_now(effects);
    out[FW_SNAP_NOW] = !instant && port_folder_snap_now(effects);
    out[FW_DIRECTION] = instant ? -1 : open;
    out[FW_START_SMALL] = port_folder_reset_pose(effects);
}

void folder_window_plan(int state, enum folder_window_event event, struct folder_window w,
                        int32_t out[FW_UI_WORDS]) {
    int32_t p[FW_PLAN];
    folder_transition(state, event, w, p);
    int label = p[FW_LABEL], direction = p[FW_DIRECTION];
    out[FW_UI_STATE] = p[FW_STATE];
    out[FW_UI_CLOSING] = port_folder_dialog_closing(p[FW_STATE]);
    out[FW_UI_LABEL] = port_folder_label_finish(label) ? FW_FINISH_NAME : port_folder_label_restore(label) ? FW_RESTORE_LABEL :
                       port_folder_label_leave(label) ? FW_EXIT_LABEL : FW_NONE;
    out[FW_UI_ACTION] = port_folder_play_transition(direction) ? (port_folder_expand_transition(direction) ? FW_EXPAND : FW_SHRINK) :
        port_folder_apply_title_opacity(p[FW_NAME_ALPHA]) && port_folder_apply_scene_opacity(p[FW_BACKDROP_ALPHA]) ? FW_SET_ALPHA :
        port_folder_apply_panel_opacity(p[FW_PANEL_ALPHA]) ? FW_HIDE_PANEL : FW_IDLE;
    out[FW_UI_ALPHA] = p[FW_PANEL_ALPHA];
    out[FW_UI_TITLE] = p[FW_NAME_ALPHA];
    out[FW_UI_BACKGROUND] = p[FW_BACKDROP_ALPHA];
    out[FW_UI_DISMISS] = p[FW_DISMISS_NOW];
    out[FW_UI_SNAP] = p[FW_SNAP_NOW];
    out[FW_UI_RESET] = p[FW_START_SMALL];
}

struct folder_edit folder_member_edit(int slot, int slots, int pins, int members,
        int from, int target, bool stale, int page_size, int width) {
    if (stale) return (struct folder_edit){.kind = FE_DISMISS};
    if (slot < 0 || slot >= slots || from < 0 || from >= members || target >= members)
        return (struct folder_edit){};
    if (target < 0) {
        if (members == 1) return (struct folder_edit){FE_REPLACE, slot};
        // An extracted icon goes after the folder but outside all saved
        // pins, even when a smaller display temporarily hides some of them.
        return (struct folder_edit){members == 2 ? FE_SPLIT : FE_EXTRACT,
                                    gnu_clamp(pins, slot + 1, slots)};
    }
    if (target == from) return (struct folder_edit){.kind = FE_MENU};
    if (page_size <= 0 || width <= 0 || target / page_size > INT32_MAX / width)
        return (struct folder_edit){};
    return (struct folder_edit){FE_REORDER, target / page_size * width};
}

// Use the original endpoints, including the APPEND sentinel. desk_drop
// normalizes its destination to the last slot before applying the edit.
int folder_saved_pins(int action, int dock, int saved, int from, int to) {
    if (action == PIN) return dock + 1;
    if (action == UNPIN) return dock - 1;
    if ((from >= dock && from < saved) || (to >= dock && to < saved)) return dock;
    return saved;
}

void edit_bar_plan(struct folder_screen s, int fallback_w, int fallback_h,
                   bool dark, bool launcher, int32_t out[EB_WORDS]) {
    int side = gnu_min(s.width, s.height);
    if (side <= 0) side = gnu_min(fallback_w, fallback_h);
    // A landscape phone uses the compact base, but still has phone buttons.
    bool phone = !tablet(s), landscape = spread(s);
    int base = ga_base(side, side, phone, landscape);
    float d = s.density;
    int margin = ga_dp(phone && !landscape ? 28 : 20, d);
    out[EB_LEFT] = s.left + margin;
    out[EB_TOP] = ga_dp(12, d);
    out[EB_RIGHT] = s.right + margin;
    out[EB_WIDTH] = ga_buttonWidth(base, phone);
    out[EB_HEIGHT] = ga_buttonHeight(base, phone);
    out[EB_PAD_X] = ga_dp(10, d);
    out[EB_PAD_Y] = ga_dp(3, d);
    out[EB_FILL] = dark ? (launcher ? 0xbf27272c : 0xbf535356) : 0xb8ffffff;
    out[EB_RADIUS] = ga_dp(20, d);
    out[EB_STROKE] = gnu_max(1, ga_dp(.5f, d));
    out[EB_INK] = dark ? 0xffffffff : 0xff000000;
    out[EB_MENU_FILL] = dark ? 0xf21c1c1e : 0xf2fbf9f9;
    out[EB_MENU_WIDTH] = ga_dp(214, d);
    out[EB_MENU_PAD] = ga_dp(6, d);
    out[EB_MENU_RADIUS] = ga_dp(24, d);
    out[EB_GAP] = ga_dp(8, d);
    out[EB_MARGIN] = ga_dp(2, d);
    out[EB_ICON] = ga_dp(20, d);
    out[EB_ELEVATION] = ga_dp(10, d);
}

void shortcut_menu_plan(struct folder_screen s, bool dark, bool modern, bool folder,
                        int32_t out[SM_WORDS]) {
    float d = s.density;
    int width = gnu_max(1, s.width - s.left - s.right);
    out[SM_LIMIT] = gnu_max(1, s.height - s.top - s.bottom);
    out[SM_LEFT] = s.left;
    out[SM_TOP] = s.top;
    out[SM_RIGHT] = s.left + width;
    out[SM_BOTTOM] = s.top + out[SM_LIMIT];
    out[SM_WIDTH] = gnu_min(width, ga_dp(modern ? 214 : 206, d));
    out[SM_HEIGHT] = 0; // Filled after measuring the scrollable rows.
    out[SM_PADDING] = ga_dp(4, d);
    out[SM_RADIUS] = ga_dp(modern ? 24 : 18, d);
    // Use a lighter wash over the sampled wallpaper. The non-glass
    // fallback is over raw icons and needs higher opacity.
    out[SM_COLOR] = modern ? (dark ? 0xcf1c1c1e : 0xcffbf9f9)
                           : (dark ? 0xf21c1c1e : 0xf2fbf9f9);
    // HWUI can leave a rectangular hole in the elevation shadow. It
    // shows through a clear lens, which already supplies its own edge.
    out[SM_ELEVATION] = modern ? 0 : ga_dp(9, d);
    out[SM_START] = ga_dp(modern ? 36 : 12, d);
    out[SM_END] = ga_dp(modern ? 8 : 36, d);
    out[SM_ROW] = ga_dp(44, d);
    out[SM_MARGIN_X] = modern ? ga_dp(8, d) : 0;
    out[SM_MARGIN_Y] = 0;
    out[SM_LTR_LEFT] = modern;
    out[SM_ICON_INSET] = ga_dp(18, d);
    out[SM_MASK_DP] = modern ? 16 : 0;
    // Capture the type when the menu opens. Folder rename routes through
    // the full folder menu, while app rename goes directly to the catalog.
    int n = 0;
    // The glyph IDs are shared with Android. Order actions independently
    // so Remove always ends the menu, including when App info is omitted.
    struct menu_entry { int glyph, app, folder; };
    static constexpr struct menu_entry rows[] = {
        {MG_INFO,   SM_APP_INFO,   SM_APP_INFO},
        {MG_RENAME, SM_RENAME_APP, SM_RENAME_FOLDER},
        {MG_EDIT,   SM_EDIT_HOME,  SM_EDIT_HOME},
        {MG_MORE,   SM_MORE,       SM_MORE},
        {MG_REMOVE, SM_REMOVE_APP, SM_REMOVE_FOLDER},
    };
    for (size_t i = folder ? 1 : 0; i < gnu_countof(rows); ++i) {
        int glyph = rows[i].glyph;
        int32_t *row = out + SM_ROWS + n++ * SM_ROW_WORDS;
        row[0] = glyph;
        row[1] = folder ? rows[i].folder : rows[i].app;
        row[2] = glyph == MG_REMOVE ? (dark ? 0xffff6961 : 0xffc62521) :
                                     (dark ? 0xffffffff : 0xff161618);
    }
    out[SM_COUNT] = n;
}

int shortcut_pack_rows(int32_t plan[SM_WORDS]) {
    int n = SM_ROWS;
    for (int i = 0; i < plan[SM_COUNT]; ++i) {
        int offset = port_shortcut_row_index(i);
        plan[n++] = plan[offset] | (plan[port_offset_1(offset)] << 8);
        plan[n++] = plan[port_offset_2(offset)];
    }
    return n;
}

int shortcut_transition(float shown, bool open, bool reduced) {
    if (!reduced && shown != (float)open) return SM_ANIMATE;
    return open ? SM_SHOW : SM_DETACH;
}

struct shortcut_frame shortcut_frame(int width, int height, int x, int y,
                                     float start, float target, float fraction) {
    // Use the interpolated Android fraction, including interrupted opens.
    // Each clip edge narrows toward zero, unlike the rounded page scroll.
    float p = fraction * (target - start) + start;
    return (struct shortcut_frame){p, {
        (int)(x * (1 - p)), (int)(y * (1 - p)),
        (int)(x + (width - x) * p), (int)(y + (height - y) * p)
    }};
}

// Four independent strokes at most. Preserve draw order and the individual
// round caps at the pencil tip and wallpaper peak (no joined paths).
void menu_glyphs(float out[MG_WORDS]) {
    static const float icons[MG_COUNT][MG_STRIDE] = {
        [MG_INFO] = {0, 1.45f, 3,
            MG_CIRCLE, 0, 0, 8, 0, 0,
            MG_LINE, 0, 0, 0, 4, 0,
            MG_POINT, 0, -4},
        [MG_RENAME] = {45, 1.45f, 4,
            MG_RECT, -2, -8, 2, 6, 1,
            MG_LINE, -2, -5, 2, -5, 0,
            MG_LINE, -2, 6, 0, 9, 0,
            MG_LINE, 2, 6, 0, 9, 0},
        [MG_EDIT] = {0, 1.45f, 4},
        [MG_REMOVE] = {0, 1.45f, 2,
            MG_CIRCLE, 0, 0, 8, 0, 0,
            MG_LINE, -4, 0, 4, 0, 0},
        [MG_MORE] = {0, 0, 3,
            MG_CIRCLE, -6, 0, 1.5f, 0, 0,
            MG_CIRCLE, 0, 0, 1.5f, 0, 0,
            MG_CIRCLE, 6, 0, 1.5f, 0, 0},
        [MG_WIDGET] = {0, 1.5f, 3,
            MG_RECT, 2, 2, 18, 18, 4,
            MG_LINE, 6, 10, 14, 10, 0,
            MG_LINE, 10, 6, 10, 14, 0},
        [MG_GRID] = {0, 1.5f, 4},
        [MG_WALLPAPER] = {0, 1.5f, 4,
            MG_RECT, 1, 3, 19, 17, 3,
            MG_CIRCLE, 6, 8, 1.5f, 0, 0,
            MG_LINE, 5, 16, 12, 9, 0,
            MG_LINE, 12, 9, 18, 15, 0}
    };
    memcpy(out, icons, sizeof icons);
    for (int i = 0; i < 4; ++i) {
        int col = i % 2, row = i / 2;
        float *edit = out + MG_EDIT * MG_STRIDE + MG_FIRST + MG_STEP * i;
        float *grid = out + MG_GRID * MG_STRIDE + MG_FIRST + MG_STEP * i;
        edit[0] = grid[0] = MG_RECT;
        edit[1] = -8 + row * 10;
        edit[2] = -8 + col * 10;
        edit[3] = edit[1] + 6;
        edit[4] = edit[2] + 6;
        edit[5] = 1.5f;
        grid[1] = 2 + col * 9;
        grid[2] = 2 + row * 9;
        grid[3] = grid[1] + 7;
        grid[4] = grid[2] + 7;
        grid[5] = 2;
    }
}

struct folder_strip folder_strip_init(struct folder_grid grid) {
    return (struct folder_strip){.drag.grid = grid, .page = -1, .first_dot = -1,
                                 .selected = -1, .preview = -1};
}

int folder_mount(struct folder_strip *s, int pixel, bool reset, int members,
                 int icon, float density, int32_t out[FP_WORDS]) {
    const struct folder_grid *g = &s->drag.grid;
    int words = folder_pages(g, pixel, reset ? -1 : s->page, s->first_dot, s->selected,
                             members, icon, density, out);
    s->page = out[FP_PAGE];
    s->first_dot = out[FP_DOT_START];
    s->selected = out[FP_SELECTED];
    // Once the dot has caught up, the next page boundary changes
    // neither selection nor residency. Merge across that boundary so
    // Android can skip the callback into native at the end of a settle.
    int dot = (int)(.9f * g->width), half = g->width / 2;
    if (s->page == s->selected && dot < g->width - 1) {
        int base = s->page * g->width;
        out[FP_LOW] = s->page ? base - g->width + dot + 1 : 0;
        out[FP_HIGH] = base + gnu_min(half, INT32_MAX - base);
    }
    if (s->page == g->pages - 1 && (s->selected == s->page || g->pages == 1))
        out[FP_HIGH] = INT32_MAX;
    return folder_pack_pages(out, words);
}

// A finger can take over a running settle only outside the original
// slop / 3 threshold. The caller supplies the live, rubber-banded offset.
struct folder_snap folder_seek(struct folder_strip *s, enum folder_seek event,
    int target, int duration, int shown, bool reduced) {
    const struct folder_grid *g = &s->drag.grid;
    switch (event) {
    case FS_INTERRUPT:
        if (llabs((int64_t)shown - s->scroll_end) >= duration / 3)
            return (struct folder_snap){shown, -1};
        target = s->page * g->width;
        duration = 0;
        break;
    case FS_PAGE:
        target = folder_snap(g, target, shown, 750).pixel;
        duration = 750;
        break;
    case FS_EDGE:
        duration = 750;
        break;
    case FS_RELEASE: case FS_HINT:
        break;
    }
    s->scroll_start = shown;
    s->scroll_end = target;
    return (struct folder_snap){target, reduced || shown == target ? 0 : duration};
}

int folder_gap_updates(struct folder_strip *s, enum folder_gap_event event, int rank,
                       int members, bool reduced, unsigned laid_out, int32_t out[FG_WORDS]) {
    struct folder_drag *d = &s->drag;
    const struct folder_grid *g = &d->grid;
    if (s->page < 0 || s->page >= g->pages) return 0;
    if (event == FG_BEGIN) {
        folder_start(d, members, s->page, rank);
        s->preview = rank;
    }
    if (d->origin < 0 || s->preview < 0) return 0;
    int target = event == FG_CLEAR ? -1 : event == FG_RESTORE ? d->origin :
                 event == FG_MOVE ? rank : s->preview;
    int words = folder_gap(g, s->page, d->origin, s->preview, target,
                           event == FG_MOVE, reduced, laid_out, out);
    s->preview = target;
    int n = 0, first = gnu_max(0, s->page - 1) * g->size;
    for (int i = 0; i < words; i += FG_STRIDE) {
        int index = out[i + FG_INDEX], delay = out[i + FG_DELAY];
        bool origin = first + index == d->origin;
        // Only the dragged cell changes opacity. Keep still hides
        // that cell if a newly mounted page is awaiting its refresh.
        int slot = (index / g->size) * FA_CELLS + index % g->size;
        out[n++] = gap_command(slot, origin, delay);
        out[n++] = out[i + FG_X];
        out[n++] = out[i + FG_Y];
    }
    return n;
}
