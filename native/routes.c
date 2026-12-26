// SPDX-License-Identifier: GPL-3.0-only
#include "routes.h"
#include "gnu23.h"
#include "launcher_math.h"
#include "widgets.h"
#include "ported.h"
#include <limits.h>

int route_frame(float progress) {
    return (progress > 0 && progress < 1 ? ROUTE_SLIDING : 0)
         | (progress == 1 ? ROUTE_COVER : 0) | (progress < 1 ? ROUTE_REVEAL : 0);
}

struct route_display route_display(const struct panel_host *p, int kind, struct panel_frame f) {
    struct route_display view = {
        .frame = {p->kind, p->progress, f.panel_x, f.panel_y, f.home_x, f.scale,
                  p->animation.open, p->animation.duration},
        .tint = port_panel_tint(kind)
    };
    int flags = route_frame(p->progress);
    for (int sampled = 0; sampled <= 1; ++sampled) {
        bool covered = port_panel_covered(sampled, flags);
        view.frame[8 + 2 * sampled] = port_panel_sample(sampled, covered) ? 1 : f.home_alpha;
        view.frame[9 + 2 * sampled] = covered ? flags : flags & ~ROUTE_COVER;
    }
    return view;
}

int route_shortcuts(bool editing, int up, int down) {
    return editing ? 0 : (up != 0) | ((down != 0) << 1);
}

int route_padding(int kind, int navigation, int ime) {
    // Library scrolls under the handle. Search lifts its own field.
    return kind == PANEL_LIBRARY ? ime : kind == PANEL_SEARCH ? navigation : gnu_max(navigation, ime);
}

enum route_back route_back(bool editing, int kind, bool text) {
    if (editing) return ROUTE_EDIT;
    if (!kind) return ROUTE_PASS;
    return kind == PANEL_SEARCH && text ? ROUTE_CLEAR : ROUTE_CLOSE;
}

struct route_edit route_edit(bool opening) {
    return (struct route_edit){opening, 100, 30000, opening ? START_EDIT : END_EDIT};
}

void route_pose(int slot, int seed, bool widget, int64_t elapsed, struct rect b, float out[5]) {
    edit_pose(slot ^ seed, widget, elapsed, out);
    out[3] = b.x + b.w * .5f;
    out[4] = b.y + b.h * .5f;
}

// VelocityTracker reports px/s as float. Match Java narrowing even for a
// malformed sample, without rounding fractional speeds across a fling gate.
int route_speed(float velocity) {
    if (isnan(velocity)) return 0;
    if (velocity >= (float)INT_MAX) return INT_MAX;
    if (velocity <= (float)INT_MIN) return INT_MIN;
    return (int)velocity;
}

void route_metrics(int icon, float d, int width, int out[RM_COUNT], float detail[2]) {
    static constexpr float dp[RM_COUNT] = {
        [RM_LIST_BOTTOM] = 70, [RM_FIELD] = 44, [RM_CORNER] = 24, [RM_RULE] = .5f,
        [RM_ELEVATION] = 4, [RM_START] = 42, [RM_END] = 38, [RM_LENS_W] = 17,
        [RM_LENS_H] = 18, [RM_LENS_START] = 14, [RM_INSET] = 8, [RM_TAG] = 28,
        [RM_SCAN] = 36, [RM_HEADING] = 20, [RM_GAP] = 12, [RM_LABEL_INSET] = 13,
        [RM_TITLE_TOP] = 6, [RM_ROW] = 14, [RM_EMPTY] = 10
    };
    for (int i = 0; i < RM_COUNT; i++) out[i] = ga_dp(dp[i], d);
    out[RM_RULE] = gnu_max(1, out[RM_RULE]);
    out[RM_SCANNER] = width >= ga_dp(240, d);
    out[RM_HISTORY] = 6;
    out[RM_DIVIDER] = icon + out[RM_GAP];
    out[RM_ARRIVAL_MS] = 300;
    detail[0] = out[RM_SCAN] * .5f; // Fixed square locator slot
    detail[1] = .3f * d;           // Caption size increment in px
}

struct route_glyph route_glyph(int width, int height, float d) {
    float x = width * .5f, y = height * .5f, r = 3.2f * d;
    int gap = ga_dp(7, d);
    return (struct route_glyph){x - ga_dp(2, d), y - gap, y, y + gap, 1.9f * d,
                                 x, y, ga_dp(9, d), 1.6f * d, x - r, y - r, x + r, y + r};
}

struct route_spacing route_spacing(const struct find_grid *g, struct find_bounds b) {
    struct find_margins m = find_margins(g, b);
    // Unlike the width adjustment, translation ignores parent padding.
    return (struct route_spacing){m.list, m.field, -gnu_max(0, b.inset_bottom - b.surface_bottom)};
}

int route_focus(int height, float shift, int top, int row_top, int row_height, float d) {
    return find_focus(height - ga_dp(52, d) + (int)shift, top + row_top, row_height);
}

bool route_blank(float y, int scroll, int top, int bottom) {
    y += scroll;
    return !(y >= top && y < bottom);
}

bool route_submit(int64_t now, int64_t previous) {
    return now >= previous && (uint64_t)now - (uint64_t)previous >= 500;
}

struct route_list route_suggestions(int available, int columns) {
    return (struct route_list){gnu_min(available, columns), gnu_min(available, 2 * columns)};
}

struct route_list route_results(int available) {
    return (struct route_list){gnu_min(available, 3), gnu_min(available, 8)};
}

bool route_zoom(float out[ROUTE_ZOOM_FLOATS], int width, int height, float d, bool night,
                int screen_x, int screen_y, int x, int y, int w, int h) {
    // Expand the compact launch_zoom records backwards in the same array.
    // Preserve the original integer subtraction before float conversion.
    struct rect tile = {(int32_t)((uint32_t)x - screen_x), (int32_t)((uint32_t)y - screen_y), w, h};
    if (!out || !launch_zoom(out, width, height, d, tile)) return false;
    static_assert(ROUTE_STRIDE >= (int)ZOOM_FIELDS);
    for (int i = ZOOM_MS; i >= 0; --i) {
        const float *src = out + i * ZOOM_FIELDS;
        float *dst = out + ROUTE_HEADER + i * ROUTE_STRIDE;
        float cx = (src[0] + src[2]) * .5f, cy = (src[1] + src[3]) * .5f, half = src[5] * .5f;
        float row[] = {src[0], src[1], src[2], src[3], src[4], (int)src[6], (int)src[7],
                       cx - half, cy - half, cx + half, cy + half};
        static_assert(gnu_countof(row) == ROUTE_STRIDE);
        for (int j = 0; j < ROUTE_STRIDE; ++j) dst[j] = row[j];
    }
    out[ROUTE_DURATION] = ZOOM_MS;
    out[ROUTE_HANDOFF] = 2.f / 3;
    out[ROUTE_DEADLINE] = 300;
    out[ROUTE_CLEANUP] = 900;
    out[ROUTE_FILL] = (int32_t)(night ? 0xff18181bu : 0xfff9f9fbu);
    return true;
}
