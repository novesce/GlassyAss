// SPDX-License-Identifier: GPL-3.0-only
#include "routes.h"
#include "look.h"
#include "mini.h"
#include "power.h"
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
        .frame = {p->kind, p->progress, f.panel_x, f.panel_y, f.home_x, f.scale},
        .duration = p->animation.duration,
        .closing = port_panel_closing(p->animation.open),
        .immediate = port_panel_immediate(p->animation.duration),
        .vertical = port_panel_vertical(kind),
        .title = port_panel_title_library(kind) ? 0 : port_panel_title_search(kind) ? 1 : 2,
        .tint = port_panel_tint(kind)
    };
    int flags = route_frame(p->progress);
    for (int sampled = 0; sampled <= 1; ++sampled) {
        bool covered = port_panel_covered(sampled, flags);
        int mask = covered ? flags : flags & ~ROUTE_COVER;
        view.layer[sampled] = (struct route_backdrop){
            .alpha = port_panel_sample(sampled, covered) ? 1 : f.home_alpha,
            .reveal = port_panel_reveal_home(mask), .covered = port_panel_cover_home(mask), .sliding = port_panel_slide_layers(mask)
        };
    }
    return view;
}

// Return the preference index so Java reads its live value after cancelling
// children. A negative result ends tracking and consumes the pointer stream.
int route_move_action(int result) {
    if (port_panel_shortcut_move(result)) return -(port_panel_shortcut_up(result) ? LK_UP : LK_DOWN);
    if (port_panel_move_control(result)) return -PANEL_CONTROL;
    if (port_panel_move_settle(result)) return -PANEL_SETTLE;
    if (port_panel_move_display(result)) return port_panel_move_capture(result) ? PANEL_CAPTURE : PANEL_DRAW;
    return port_panel_move_block(result) ? PANEL_BLOCK : PANEL_PASS;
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

static void zoom_row(float *out, int i, const float src[ZOOM_FIELDS]) {
    float cx = (src[0] + src[2]) * .5f, cy = (src[1] + src[3]) * .5f, half = src[5] * .5f;
    out[i] = src[0];
    out[port_offset_1(i)] = src[1];
    out[port_offset_2(i)] = src[2];
    out[port_offset_3(i)] = src[3];
    out[port_offset_4(i)] = src[4];
    out[port_offset_5(i)] = (int)src[6];
    out[port_offset_6(i)] = (int)src[7];
    out[port_offset_7(i)] = cx - half;
    out[port_offset_8(i)] = cy - half;
    out[port_offset_9(i)] = cx + half;
    out[port_offset_10(i)] = cy + half;
}

int route_zoom_tick(const float curve[Z_PARAMS], int pos, float t, float row[ROUTE_STRIDE]) {
    static_assert(ROUTE_HEADER == 5 && ROUTE_STRIDE == 11);
    int next = port_launch_frame_offset(t, ZOOM_MS);
    if (!port_launch_frame_changed(pos, next) || next < ROUTE_HEADER || next > ROUTE_ZOOM_FLOATS - ROUTE_STRIDE)
        return -1;
    float src[ZOOM_FIELDS];
    launch_sample(curve, (next - ROUTE_HEADER) / ROUTE_STRIDE, src);
    zoom_row(row, 0, src);
    // Negative surface alpha encodes the two distinct endpoint draws.
    if (!port_launch_after_first(next)) row[6] = RZ_ICON_ONLY;
    else if (next == ROUTE_ZOOM_FLOATS - ROUTE_STRIDE) row[6] = RZ_FILLED;
    return next;
}

bool route_zoom_start(float out[RZ_WORDS], int width, int height, float d, bool night,
                      int screen_x, int screen_y, int x, int y, int w, int h) {
    struct rect tile = {(int32_t)((uint32_t)x - screen_x), (int32_t)((uint32_t)y - screen_y), w, h};
    if (!out || !launch_curve(out + RZ_CURVE, width, height, d, tile)) return false;
    route_zoom_tick(out + RZ_CURVE, -1, 0, out + ROUTE_HEADER);
    out[RZ_ALPHA] = launch_icon_alpha(0, false);
    out[ROUTE_DURATION] = ZOOM_MS;
    out[ROUTE_HANDOFF] = 2.f / 3;
    out[ROUTE_DEADLINE] = 300;
    out[ROUTE_CLEANUP] = 900;
    out[ROUTE_FILL] = (int32_t)(night ? 0xff18181bu : 0xfff9f9fbu);
    return true;
}

bool route_zoom(float out[ROUTE_ZOOM_FLOATS], int width, int height, float d, bool night,
                int screen_x, int screen_y, int x, int y, int w, int h) {
    if (!route_zoom_start(out, width, height, d, night, screen_x, screen_y, x, y, w, h))
        return false;
    float curve[Z_PARAMS], src[ZOOM_FIELDS];
    for (int i = 0; i < Z_PARAMS; ++i) curve[i] = out[RZ_CURVE + i];
    for (int ms = 0; ms <= ZOOM_MS; ++ms) {
        launch_sample(curve, ms, src);
        zoom_row(out, ROUTE_HEADER + ms * ROUTE_STRIDE, src);
    }
    return true;
}

// Preserve mini_task's ownership and revision rules. Result callbacks
// acquire the same owner and dialog without opening another panel.
int route_dialog(int plan, int tool, bool resume) {
    static constexpr int destination[RT_TOOLS] = {
        RD_SETTINGS, RD_THEMES, RD_LOCK, RD_GAMES, RD_CONTROLS, RD_APPS
    };
    if (plan == MINI_WAIT) return 0;
    int effects = plan & (MINI_PARK | MINI_RELEASE | MINI_ATTACH | MINI_RESTORE);
    if (port_mini_reopen_task(plan)) effects |= RT_REOPEN;
    int next = RD_READY;
    if (resume) {
        if (plan & MINI_CLOSE) next = RD_CLOSE;
        else if (plan & MINI_SETUP) next = RD_SETUP;
        else if ((plan & MINI_OPEN) && (unsigned)tool < RT_TOOLS) next = destination[tool];
    }
    return effects | (next << RT_DESTINATION);
}

int route_updates(const struct route_display *a, const struct route_display *b) {
    if (!a || a->frame[0] != b->frame[0])
        return RU_X | (b->vertical ? RU_Y : 0) | RU_SCALE | RU_ALPHA | RU_SCRIM | RU_SAMPLED;
    int mask = 0;
    if (a->frame[2] != b->frame[2] || a->frame[4] != b->frame[4]) mask |= RU_X;
    if (b->vertical && a->frame[3] != b->frame[3]) mask |= RU_Y;
    if (a->frame[5] != b->frame[5]) mask |= RU_SCALE;
    if (a->frame[1] != b->frame[1]) mask |= RU_ALPHA;
    if (a->layer[0].alpha != b->layer[0].alpha) mask |= RU_SCRIM;
    if (a->layer[1].alpha != b->layer[1].alpha) mask |= RU_SAMPLED;
    return mask;
}

void route_panel_layout(int32_t out[RP_WORDS], int kind, int navigation, int ime,
                        bool direct, int32_t fast_color) {
    static_assert(FAST == 4);
    out[RP_BOTTOM] = route_padding(kind, navigation, ime);
    out[RP_BACK] = route_back(false, kind, false);
    out[RP_BACK_TEXT] = route_back(false, kind, true);
    out[RP_FOCUS] = kind == PANEL_SEARCH;
    for (int mode = AUTOMATIC; mode <= FAST; ++mode) {
        int32_t *row = out + RP_MODES + mode * RP_STRIDE;
        row[RP_BACKGROUND] = mode == FAST ? fast_color : (int32_t)0xff1c3460u;
        row[RP_FALLBACK] = mode == FAST ? fast_color : (int32_t)0xbe000000u;
        row[RP_SOURCE] = mode == AERO ? RS_WALLPAPER : mode == FAST ? RS_SOLID : RS_SOFT;
        row[RP_COPY] = kind == PANEL_LIBRARY && mode == FULL;
        row[RP_RECLAIM] = kind == PANEL_LIBRARY && direct && mode != FAST ? 250 : 0;
    }
}
