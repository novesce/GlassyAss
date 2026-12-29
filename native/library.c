// SPDX-License-Identifier: GPL-3.0-only
#include "library.h"
#include "cards.h"
#include "shelf.h"
#include "sections.h"
#include "gnu23.h"
#include "launcher_math.h"
#include "ported.h"
#include <stddef.h>

void library_metrics(struct library_screen s, int32_t out[LIB_METRICS]) {
    float d = s.density;
    int pad = ga_dp(12, d) / 2, edge = s.side / 2;
    int pitch = gnu_max(1, (edge - 3 * pad) / 2);
    out[LIB_PAD] = pad;
    out[LIB_EDGE] = edge;
    out[LIB_MINI_START] = pad + (pitch - s.mini) / 2;
    out[LIB_MINI_END] = out[LIB_MINI_START] + pitch;
    out[LIB_CAPTION] = ga_dp(37, d);
    out[LIB_PITCH] = s.side + out[LIB_CAPTION];

    int top = gnu_max(0, ga_dp(48, d) - s.top);
    out[LIB_TOP] = top;
    out[LIB_FIELD_HEIGHT] = ga_dp(44, d);
    out[LIB_FIELD_BOTTOM] = top + out[LIB_FIELD_HEIGHT];
    out[LIB_SHADE] = out[LIB_FIELD_BOTTOM] + ga_dp(120, d) - ga_dp(92, d);
    out[LIB_LIST_TOP] = top + ga_dp(100, d) - ga_dp(48, d);
    out[LIB_SHELF_TOP] = out[LIB_LIST_TOP] + ga_dp(16, d);
    out[LIB_BOTTOM] = ga_dp(26, d) + s.bottom;
    int margin = gnu_max(0, (s.width - s.left - s.right - s.span) / 2);
    // Preserve the original asymmetric relative insets and truncation.
    out[LIB_LIST_START] = gnu_max(0, margin - (int)(.8f * ((s.cell_width - s.icon) / 2)));
    out[LIB_LIST_END] = gnu_max(0, margin - (int)(.8f * ((s.cell_height - s.icon) / 2)));
    out[LIB_EMPTY_TOP] = out[LIB_LIST_TOP] + ga_dp(40, d);
    int result_pitch = (int)(s.cell_width * .8f);
    out[LIB_RESULT_SIZE] = (int)(s.icon * .8f);
    out[LIB_RESULT_HEIGHT] = gnu_max(ga_dp(48, d), result_pitch);
    out[LIB_RESULT_INSET] = (result_pitch - out[LIB_RESULT_SIZE]) / 2;
    out[LIB_INSET] = ga_dp(12, d);
    out[LIB_RESULT_TEXT] = result_pitch + out[LIB_INSET];
    out[LIB_CAPTION_TOP] = ga_dp(3, d);
    out[LIB_HEADING_PAD] = ga_dp(6, d);
    out[LIB_HEADING_HEIGHT] = ga_dp(34.5f, d);
    out[LIB_RULE] = gnu_max(1, ga_dp(.5f, d));
    // Index rows expand into free space. Keep text independent of row
    // spacing so smaller alphabets don't turn into oversized glyphs.
    out[LIB_RAIL_PITCH] = ga_dp(48, d);
    out[LIB_RAIL_ASCENT] = out[LIB_RAIL_PITCH] / 2 + ga_dp(4, d);
    out[LIB_RAIL_INSET] = 0;
    out[LIB_PULL] = ga_dp(100, d);
    out[LIB_FIELD_START] = ga_dp(38, d);
    out[LIB_FIELD_CLEAR] = ga_dp(32, d);
    out[LIB_CLEAR_SIZE] = ga_dp(16, d);
    out[LIB_EMPTY_SIZE] = ga_dp(54, d);
    out[LIB_CATEGORY_BOTTOM] = ga_dp(74, d);
    out[LIB_TITLE_START] = ga_dp(14, d);
    out[LIB_TITLE_TOP] = ga_dp(48, d);
    out[LIB_TITLE_BOTTOM] = ga_dp(24, d);

    // Direct icons face the center. Only cards larger than four use
    // the last quadrant for previews, always starting with app index 3.
    static_assert(LIB_MINI_START == 2);
    for (int i = 0; i < LIB_QUADS; ++i) {
        int q = port_shelf_quadrant_start(i);
        bool end = port_library_on_right(i), bottom = port_library_lower_row(i);
        out[port_shelf_corner_slot(q)] = (end ? 0 : 1) + (bottom ? 0 : 2);
        out[port_shelf_pad_start_slot(q)] = end;
        out[port_shelf_pad_top_slot(q)] = bottom ? pad : 0;
        out[port_shelf_pad_bottom_slot(q)] = bottom ? 0 : pad;
        out[port_shelf_mini_x_slot(q)] = out[port_library_mini_column(i)];
        out[port_shelf_mini_y_slot(q)] = out[port_library_mini_row(i)];
        out[port_shelf_mini_item_slot(q)] = port_library_mini_index(i, 3);
    }
}

// Android supplies role-specific sp measurements at layout time. Share
// row pitch with the scrolling, prefetch and glass coverage plans.
void library_text_metrics(int32_t p[LIB_METRICS], float d, float caption, float body, float field) {
    int old = p[LIB_CAPTION];
    // Keep the standard gap for one line. Enlarged category names can
    // wrap to two lines without moving the next row into their bounds.
    if (caption > 15.f * d) {
        int lines = ga_dp(2.6f, caption);
        p[LIB_CAPTION] = gnu_max(old, lines + ga_dp(9, d));
        p[LIB_PITCH] += p[LIB_CAPTION] - old;
    }
    int heading = ga_dp(1.35f, body) + 2 * p[LIB_HEADING_PAD];
    p[LIB_HEADING_HEIGHT] = gnu_max(p[LIB_HEADING_HEIGHT], heading);
    p[LIB_RESULT_HEIGHT] = gnu_max(p[LIB_RESULT_HEIGHT], heading);
    int needed = ga_dp(1.35f, field) + ga_dp(10, d);
    int extra = gnu_max(0, needed - p[LIB_FIELD_HEIGHT]);
    p[LIB_FIELD_HEIGHT] += extra;
    p[LIB_FIELD_BOTTOM] += extra;
    p[LIB_SHADE] += extra;
    p[LIB_LIST_TOP] += extra;
    p[LIB_SHELF_TOP] += extra;
    p[LIB_EMPTY_TOP] += extra;
}

void library_profile(struct library_screen s, bool legacy, bool night, int32_t out[LIB_PROFILE]) {
    library_metrics(s, out);
    out[LIB_SCROLL_BOTTOM] = port_shelf_scroll_padding(legacy, out[LIB_BOTTOM]);
    out[LIB_CANCEL_MAX] = port_shelf_cancel_cap(s.span);
    out[LIB_FIELD_COLOR] = port_shelf_search_color(night);
    out[LIB_CARD_COLOR] = port_shelf_card_fill(night);
    static_assert(LIB_BROWSE == 69 && LIB_QUERY == 74);
    for (int query = 0; query <= 1; ++query) {
        int state = port_shelf_query_profile(query);
        out[state] = port_shelf_clear_visibility(query);
        out[port_offset_1(state)] = out[port_shelf_field_padding_slot(query)];
        out[port_offset_2(state)] = port_shelf_index_visibility(query);
        state = port_shelf_list_profile(query);
        out[port_offset_3(state)] = port_shelf_grid_accessibility(query);
        out[port_offset_4(state)] = port_shelf_results_accessibility(query);
    }
    // All expansion cells have the same fixed size and no padding.
    // Resolve their START|TOP margins once, before library_header reuses
    // the quadrant records. Android still places the cell itself.
    static_assert(LIB_PREVIEW_LTR == 79 && LIB_PREVIEW_RTL == 95 && LIB_PROFILE == 111);
    for (int i = 0; i < LIB_QUADS; ++i) {
        const int32_t *q = out + LIB_QUADRANTS + i * LIB_QUAD_WORDS;
        int x = q[LIB_MINI_X], y = q[LIB_MINI_Y];
        int right = out[LIB_EDGE] - x;
        int32_t *ltr = out + LIB_PREVIEW_LTR + 4 * i, *rtl = out + LIB_PREVIEW_RTL + 4 * i;
        ltr[0] = x;
        rtl[0] = right - s.mini;
        ltr[1] = rtl[1] = y;
        ltr[2] = x + s.mini;
        rtl[2] = right;
        ltr[3] = rtl[3] = y + s.mini;
    }
}

static int group_record(int32_t *group, int words) {
    int n = gnu_max(0, group[0]);
    // A fourth app still launches directly. Only larger groups spend
    // the fourth quadrant on a preview of apps 4 through 7.
    int direct = n <= 4 ? n : 3, minis = n <= 4 ? 0 : gnu_min(4, n - 3);
    group[port_shelf_direct_slot(0)] = direct;
    group[port_shelf_minis_slot(0)] = minis;
    int cells = port_library_group_count(direct, minis);
    group[port_shelf_group_cells_slot(0)] = cells;
    for (int j = 0; port_shelf_more_cells(j, cells); ++j) {
        group[port_shelf_cell_offset_slot(0, j)] = words;
        int size = port_library_group_items(j, direct, minis);
        if (__builtin_add_overflow(words, port_library_rect_words(size), &words)) return -1;
    }
    return words;
}

int library_groups(int32_t *groups, int count, int columns) {
    static_assert(LIB_RECTS == 6);
    columns = gnu_max(1, columns);
    int remaining = 0, words = 0;
    if (count > INT32_MAX / LIB_GROUP_WORDS) return -1;
    for (int i = 0; port_shelf_more_groups(i, count); ++i) {
        int at = port_shelf_group_offset(i);
        words = group_record(groups + at, words);
        if (words < 0) return -1;
        groups[port_shelf_row_start_slot(at)] = !remaining;
        if (!remaining) remaining = columns;
        --remaining;
    }
    return words;
}

void library_cells(int32_t *icons, int32_t *groups, int count, const int32_t *profile) {
    for (int group = 0; port_shelf_build_group(group, count); ++group, groups += LIB_GROUP_WORDS) {
        int cells = groups[LIB_CELLS], direct = groups[LIB_DIRECT], minis = groups[LIB_MINIS];
        const int32_t *offset = groups + LIB_OFFSETS;
        groups[LIB_DIRECT] = port_shelf_hidden_group(cells) ? LIB_END : offset[0];
        for (int i = 0; port_shelf_construct_cell(i, cells); ++i) {
            int32_t *p = icons + offset[i];
            *p++ = LIB_CLIPPED;
            *p++ = i + 1 < cells ? offset[i + 1] : LIB_END;
            *p++ = i;
            if (port_shelf_preview_quadrant(i, direct)) {
                *p++ = minis;
                for (int j = 0; port_shelf_construct_mini(j, minis); ++j) {
                    int m = port_shelf_quadrant_start(j);
                    *p++ = profile[port_shelf_preview_x_index(m)];
                    *p++ = profile[port_shelf_preview_y_index(m)];
                    *p++ = profile[port_shelf_preview_app_index(m)];
                }
            } else {
                int q = port_shelf_quadrant_start(i);
                *p++ = 0;
                *p++ = profile[port_shelf_target_corner_index(q)];
                *p++ = profile[port_shelf_target_start_index(q)];
                *p++ = profile[port_shelf_target_top_index(q)];
                *p++ = profile[port_shelf_target_bottom_index(q)];
            }
        }
    }
}

int library_overview(int32_t *pairs, int count, int columns, int32_t *icons, const int32_t *profile) {
    int words = 0, remaining = 0;
    columns = gnu_max(1, columns);
    for (int i = 0; i < count; ++i, pairs += LIB_PAIR) {
        int32_t group[LIB_GROUP_WORDS] = {pairs[0]};
        words = group_record(group, words);
        if (words < 0) return -1;
        if (!icons) continue; // Size pass leaves the input intact.
        library_cells(icons, group, 1, profile);
        pairs[0] = !remaining;
        pairs[1] = group[LIB_DIRECT];
        if (!remaining) remaining = columns;
        --remaining;
    }
    return words;
}

// All mini offsets now live in the icon stream. Reuse those slots for
// the search vector and begin with an empty software layer range.
void library_header(int32_t *p, float density) {
    p[LIB_BAND] = p[LIB_BAND + 1] = 0;
    p[LIB_LENS_X] = -ga_dp(2.5f, density);
    p[LIB_LENS_Y] = -ga_dp(2, density);
    p[LIB_LENS_RIGHT] = -ga_dp(2.25f, density);
    p[LIB_LENS_WIDTH] = ga_dp(17, density);
    p[LIB_LENS_HEIGHT] = ga_dp(18, density);
    p[LIB_LENS_GAP] = ga_dp(9, density);
}

int library_rail(float *rail, int count, int pitch, int ascent, int gutter) {
    int widest = 0;
    for (int i = 0; i < count; ++i) {
        float measured = rail[port_shelf_label_width_slot(i)];
        if (measured > 0)
            widest = gnu_max(widest, measured >= 0x1p31f ? INT32_MAX : (int)measured);
        rail[port_shelf_label_baseline_slot(i)] = port_library_index_baseline(i, pitch, ascent);
    }
    int width = gnu_max(pitch, port_library_index_width(widest, gutter));
    rail[LIB_RAIL_LTR] = rail[LIB_RAIL_RTL] = width * .5f;
    return width;
}

int64_t library_rail_action(int hit, int last) {
    if (port_shelf_reject_rail(hit)) return -1;
    if (port_shelf_select_rail(hit)) return (INT64_C(1) << 32) | hit;
    return (uint32_t)(port_shelf_reset_rail(hit) ? -1 : last);
}

void library_clear(float *out, int width, int height, int size, int inset, bool rtl) {
    float radius = size * .5f, center = inset + radius;
    float x = rtl ? center : port_library_opposite_center(width, center);
    float y = port_library_midpoint(height), d = port_library_button_inset(radius);
    out[LIB_CLEAR_X] = x;
    out[LIB_CLEAR_Y] = y;
    out[LIB_RADIUS] = radius;
    out[LIB_STROKE] = port_library_button_stroke(radius);
    out[LIB_X0] = port_library_button_left(x, d);
    out[LIB_Y0] = port_library_button_top(y, d);
    out[LIB_X1] = port_library_button_right(x, d);
    out[LIB_Y1] = port_library_button_bottom(y, d);
}

static void resolve_icons(int32_t *data, int words, int first, bool bounds) {
    while (port_shelf_has_dirty_cell(first) && words >= LIB_RECTS && first <= words - LIB_RECTS) {
        int next = data[first], n = data[port_offset_1(first)];
        int at = port_shelf_rect_start(first);
        if (next < LIB_END || n < 1 || n > 4 || words - at < 4 * n) return;
        int l = data[port_offset_2(first)], t = data[port_offset_3(first)];
        int w = data[port_offset_4(first)], h = data[port_offset_5(first)];
        if (bounds) {
            w = port_shelf_cell_width(w, l);
            h = port_shelf_cell_height(h, t);
        }
        bool clipped = false;
        for (int i = 0; port_shelf_more_tiles(i, n); ++i, at += 4) {
            int y = port_offset_1(at), right = port_offset_2(at), bottom = port_offset_3(at);
            clipped |= data[at] < 0 || data[y] < 0 || data[right] > w || data[bottom] > h;
            data[at] += (uint32_t)l;
            data[y] += (uint32_t)t;
            data[right] += (uint32_t)l;
            data[bottom] += (uint32_t)t;
        }
        data[first] = clipped ? LIB_CLIPPED : LIB_READY;
        first = next;
    }
}

void library_icons(int32_t *data, int words, int first) {
    resolve_icons(data, words, first, false);
}

void library_bounds(int32_t *data, int words, int first) {
    resolve_icons(data, words, first, true);
}

struct library_category library_category(float density, int columns, int root, int cell_width,
                                         int cell_height, int icon, int count) {
    columns = gnu_max(1, columns);
    int width = gnu_min(root, cell_width * columns);
    int height = gnu_max(ga_dp(48, density), cell_height);
    int caption = ga_dp(18, density);
    int size = gnu_min(icon, width / columns);
    int edge = gnu_min(size, gnu_max(1, height - caption));
    int y = gnu_clamp(height - edge - caption, 0, (height - edge) / 2);
    int rows = 1 + (count > 0 ? 1 + (count - 1) / columns : 0);
    return (struct library_category){columns, width, height, edge, y, rows};
}

void library_category_plan(int32_t *plan, struct library_category c, int count) {
    plan[0] = c.columns;
    plan[1] = c.width;
    plan[2] = c.height;
    plan[3] = c.edge;
    plan[4] = c.y;
    plan[5] = c.rows;
    for (int row = 1; row < c.rows; ++row)
        plan[port_shelf_category_first(row)] = port_library_row_index(row, c.columns);
    plan[port_shelf_category_end(c.rows - 1)] = count;
}

static int caption_padding(int spare, int low, int high) {
    return gnu_clamp(spare / 2 - 1, low, high);
}

void library_captions(float *widths, int columns, int width, float density) {
    if (columns <= 0) return;
    int cell = width / columns, low = ga_dp(1, density), high = ga_dp(5, density);
    for (int x = 0; port_shelf_bind_column(x, columns); ++x) {
        if (widths[x] < 0) continue;
        float measured = widths[x];
        int spare = measured >= cell ? 0 : cell - (int)ceilf(measured);
        widths[x] = caption_padding(spare, low, high);
    }
}

// Only 2 * (high - low) pixels around the truncation point can affect
// padding. Compile that interval once for every recycled row. Android still
// measures each changed name with the actual TextPaint before setting it.
int library_category_bindings(int32_t *plan, struct library_category c, int count, float density) {
    if (c.columns <= 0 || c.rows < 1 || c.width < 0) return 0;
    int cell = c.width / c.columns, low = ga_dp(1, density), high = ga_dp(5, density);
    int first = gnu_max(0LL, cell - 2LL * (high + 1LL));
    int last = gnu_max(0LL, cell - 2LL * (low + 1LL));
    int64_t words = LIB_CATEGORY_HEADER + (int64_t)c.rows + 2 + last - first;
    if (words > INT32_MAX || last < first) return 0;
    if (plan) {
        library_category_plan(plan, c, count);
        int32_t *table = plan + LIB_CATEGORY_HEADER + c.rows;
        *table++ = first;
        for (int i = first; i <= last; ++i)
            *table++ = caption_padding(cell - i, low, high);
    }
    return (int)words;
}

int library_category_top(int screen, int inset, int available, int height) {
    int center = screen / 2 - inset;
    return gnu_max(0, gnu_min(available - height, center - height / 2));
}

int library_layers(int32_t *out, const struct shelf_update *u) {
    out[0] = u->band.rows.first;
    out[1] = u->band.rows.end;
    out[2] = u->band.min_scroll;
    out[3] = u->band.max_scroll;
    int at = LIB_BAND_HEADER;
    const int ranges[] = {u->drop[0].first, u->drop[0].end, u->drop[1].first, u->drop[1].end,
                          u->add[0].first, u->add[0].end, u->add[1].first, u->add[1].end};
    for (int run = 4; port_shelf_layer_run(run); run += 2) {
        int first = ranges[run - 4], end = ranges[port_offset_1(run) - 4];
        if (first == end) continue;
        out[at++] = first;
        out[at++] = end;
        out[at++] = port_shelf_run_layer_type(run);
    }
    out[4] = at;
    return out[1] - out[0];
}

void library_search(float *out, const struct shelf_search *frame, float progress) {
    out[0] = frame->mode;
    out[1] = frame->body;
    out[2] = frame->hint_x;
    out[3] = port_shelf_preview_complement(frame->body);
    out[4] = port_shelf_search_complete(progress);
}

void library_index(float *out, const struct sections_rail *rail, int pitch, int count) {
    out[0] = rail->step;
    out[1] = rail->origin;
    // Shrink only when a label itself would overlap the next one.
    out[2] = fminf(1.f, rail->step / fmaxf(1.f, pitch * .28f));
    out[3] = rail->step * count;
}

// Vertex reuse and index reuse are independent. A translated shelf can
// keep its exact selection while the same cards, bands and mask survive.
// A new mask invalidates that prefix even if the origins have not moved.
int library_selection(int previous, int total, bool eligible) {
    if (eligible)
        return previous >= 0 && previous <= total ? previous : LIB_SELECT;
    return previous == LIB_FULL || previous == total ? LIB_FULL : LIB_RESTORE;
}

// A fractional pull expands the clip by one pixel. For any integer dy,
// the visible row origins therefore span at most height + side - 1 pixels.
// Count a whole row even when the panel slides part of it offscreen.
int library_capacity(const int32_t *positions, int count, int side, int height) {
    if (count <= 0) return 0;
    if (height <= 0 || side <= 0) return gnu_min(count, CARD_BATCH);
    int first = 0, max = 0;
    for (int i = 0; i < count; ++i) {
        int64_t top = positions[port_shelf_origin_y(i)];
        while (top - positions[2 * first + 1] >= (int64_t)height + side) ++first;
        max = gnu_max(max, i - first + 1);
        if (max == CARD_BATCH) break;
    }
    return max;
}

void library_columns(struct library_viewport *v, const int32_t *positions, int count, int side) {
    *v = (struct library_viewport){.min_dx = INT64_MIN, .max_dx = INT64_MAX,
                                   .side = side, .min_top = 1};
    for (int i = 0; i < count; ++i) {
        int left = positions[port_shelf_origin_x(i)];
        v->min_dx = gnu_max(v->min_dx, 1LL - side - left);
        v->max_dx = gnu_min(v->max_dx, -1LL - left);
        if (v->columns < 0) continue;
        int j = 0;
        while (j < v->columns && v->left[j] != left) ++j;
        if (j == v->columns) {
            if (j == LIB_COLUMNS) v->columns = -1;
            else v->left[v->columns++] = left;
        }
    }
}

// Layout and coverage have different lifetimes. Vertices only grow with
// the visible batch. Coverage is indexed by every card in the whole stack.
int library_storage(struct library_viewport *v, const int32_t *positions, int count,
                    int side, int height, bool legacy, int capacity) {
    static_assert(offsetof(struct library_viewport, storage) == 40);
    static_assert(CARD_FLOATS == 338 && CARD_INDICES == 864);
    library_columns(v, positions, count, side);
    int needed = library_capacity(positions, count, side, height);
    int32_t *out = v->storage;
    if (!legacy && count > 0 && count <= 128) {
        int slots = port_shelf_icon_slot_start(count);
        out[LIB_SLOTS] = slots;
        out[LIB_BOX_BYTES] = port_library_coverage_words(slots);
        out[LIB_MASK_BYTES] = count * sizeof(struct card_cover);
    }
    if (!port_library_needs_space(needed, capacity)) return 0;
    out[LIB_FLOATS] = port_library_float_count(legacy, needed);
    out[LIB_INDICES] = legacy ? 0 : port_library_index_count(needed);
    return needed;
}

// Reserve only the bands that can coexist. As dy increases, a peak must
// occur when some band enters at the top. Include the fractional pull's
// extra pixel and every column, even if a slide hides part of the stack.
int library_mesh_storage(struct library_viewport *v, const int32_t *positions, int count,
                         const struct card_mesh *m, int height, int capacity) {
    int side = m->side;
    int cards = library_storage(v, positions, count, side, height, false, 0);
    if (!cards) return 0;
    int limit = cards * CARD_GRID, peak = 0;
    if (count > 128 || height <= 0 || side <= 0) peak = limit;
    int64_t clip = (int64_t)height + 1;
    for (int j = 0; j < CARD_GRID && peak < limit; ++j) {
        int enter = gnu_clamp(m->enter[j], 1 - side, 0);
        int first = 0;
        for (int i = 0; i < count; ++i) {
            if (i && positions[2*i + 1] == positions[2*i - 1]) continue;
            int64_t dy = (int64_t)enter - positions[2*i + 1];
            while (positions[2*first + 1] + dy + side <= 0) ++first;
            int bands = 0;
            for (int k = first; k < count && bands < limit; ++k) {
                int64_t top = positions[2*k + 1] + dy;
                if (top >= clip) break;
                int lo = 0, hi = CARD_GRID;
                if (top < 0) while (lo < hi && top < m->enter[lo]) ++lo;
                if (top + side > clip) while (hi > lo && top - clip > m->leave[hi-1]) --hi;
                bands += hi - lo;
            }
            peak = gnu_max(peak, bands);
            if (peak >= limit) break;
        }
    }
    peak = gnu_min(peak, limit);
    // Every card adds one vertex line. Check both array sizes on a
    // parent-only resize, even if the maximum band count stayed constant.
    static_assert(CARD_BATCH * CARD_GRID < 256);
    int lines = peak + cards;
    if (peak <= (capacity & 255) && lines <= (capacity >> 8)) return 0;
    v->storage[LIB_FLOATS] = lines * 2 * CARD_ROW;
    v->storage[LIB_INDICES] = peak * 6 * CARD_GRID;
    return (lines << 8) | peak;
}

// During a slide even a partly exposed shelf can keep its exact vertices,
// UVs and indices while the same columns intersect the clip. Match the two
// strict edge tests in cards.c. Irregular layouts still have a safe key.
static int64_t column_key(const struct library_viewport *v, int dx, int width) {
    if (dx >= v->min_dx && (int64_t)dx - width <= v->max_dx) return INT64_MIN;
    if (v->columns < 0) return dx;
    int mask = 0;
    for (int i = 0; i < v->columns; ++i) {
        int64_t x = (int64_t)v->left[i] + dx;
        if (x < width && x + v->side > 0) mask |= 1 << i;
    }
    return mask;
}

uint64_t library_frame(struct library_viewport *v, struct library_sample s, bool flat) {
    static_assert(offsetof(struct library_viewport, dx) == 16);
    static_assert(offsetof(struct library_viewport, height) == 28);
    static_assert(offsetof(struct library_viewport, min_top) == 32);
    static_assert(offsetof(struct library_viewport, max_top) == 36);
    // Preserve fractional registration even if the mesh batch is reusable.
    v->sx = s.width / (s.zoom * s.bitmap_w);
    v->sy = s.height / (s.zoom * s.bitmap_h);
    v->tx = -(float)s.left - (s.x + s.subpixel) / s.zoom;
    v->ty = port_cards_unit_zoom(s.zoom) && s.shift == 0 && !signbit(s.shift)
        ? port_cards_scroll_origin(s.top, s.y)
        : -(float)s.top - s.shift - s.y / s.zoom;
    int dx = s.zoom == 1 ? s.x + s.left + (int)ceilf(s.subpixel) : s.left;
    int dy = s.top + (int)ceilf(s.shift) - s.clip_top;
    int w = s.width + (s.subpixel != 0);
    int h = s.clip_bottom - s.clip_top + (s.shift != truncf(s.shift));
    int64_t key = column_key(v, dx, w);
    bool reuse = v->retained && flat == ((v->retained >> 16) == 0) && key == v->key &&
        (v->columns >= 0 || w == v->width) && h == v->height &&
        dy >= v->min_dy && dy <= v->max_dy;
    v->key = key;
    v->dx = dx;
    v->dy = dy;
    v->width = w;
    v->height = h;
    // The projection of the dy interval into scroll coordinates can
    // change even on a hit (e.g. returning to unit zoom).
    library_retain(v, s, reuse ? v->retained : 0, v->min_dy, v->max_dy);
    return v->retained;
}

void library_retain(struct library_viewport *v, struct library_sample s, uint64_t batch,
                    int min_dy, int max_dy) {
    // A continuation will overwrite the same arrays. Its tail must never
    // become the cached first batch. Empty/failed draws also force a retry.
    v->retained = batch >> 32 ? 0 : batch;
    v->min_dy = min_dy;
    v->max_dy = max_dy;
    v->min_top = 1;
    v->max_top = 0;
    if (!v->retained || s.zoom != 1 || s.shift != 0) return;
    v->min_top = gnu_clamp((int64_t)min_dy + s.clip_top, INT32_MIN, INT32_MAX);
    v->max_top = gnu_clamp((int64_t)max_dy + s.clip_top, INT32_MIN, INT32_MAX);
}
