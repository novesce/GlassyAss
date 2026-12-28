// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "find.h"
#include "launch.h"

// Retain a frame independently of the latest action. A later wallpaper
// change can select the other backdrop without advancing the gesture.
enum route_frame {
    ROUTE_SLIDING = 1 << 8, ROUTE_COVER = 1 << 9, ROUTE_REVEAL = 1 << 10
};
int route_frame(float progress);
// Direct-buffer prefix shared with PanelHost. A wallpaper can arrive or
// disappear between animation frames. Both variants must remain available.
struct route_backdrop {
    float alpha;
    uint8_t reveal, covered, sliding;
};
struct route_display {
    float frame[6];
    int32_t duration;
    uint8_t closing, immediate, vertical, title;
    struct route_backdrop layer[2];
    int32_t tint;
};
struct route_display route_display(const struct panel_host *host, int kind, struct panel_frame f);
int route_move_action(int result);
int route_shortcuts(bool editing, int up, int down);
int route_padding(int kind, int navigation, int ime);
enum route_back { ROUTE_PASS, ROUTE_EDIT, ROUTE_CLEAR, ROUTE_CLOSE };
enum route_back route_back(bool editing, int kind, bool text);

// Button scale, duration, idle timeout and workspace event share one plan.
struct route_edit { int scale, duration, idle, event; };
struct route_edit route_edit(bool opening);
void route_pose(int slot, int seed, bool widget, int64_t elapsed, struct rect bounds, float out[5]);
int route_speed(float velocity);

// A fixed search field and its two action glyphs. The close glyph uses the
// same two separate strokes as Canvas.drawLine in the Android view.
enum route_metric {
    RM_LIST_BOTTOM, RM_FIELD, RM_CORNER, RM_RULE, RM_ELEVATION, RM_START, RM_END,
    RM_LENS_W, RM_LENS_H, RM_LENS_START, RM_INSET, RM_TAG, RM_SCAN, RM_SCANNER,
    RM_HEADING, RM_GAP, RM_LABEL_INSET, RM_TITLE_TOP, RM_ROW, RM_EMPTY, RM_HISTORY,
    RM_DIVIDER, RM_ARRIVAL_MS, RM_COUNT
};
void route_metrics(int icon, float density, int width, int out[RM_COUNT], float detail[2]);
struct route_glyph {
    float dots_x, top, middle, bottom, dot_radius;
    float cx, cy, radius, stroke, left, y0, right, y1;
};
struct route_glyph route_glyph(int width, int height, float density);
struct route_spacing { int list, field, shift; };
struct route_spacing route_spacing(const struct find_grid *, struct find_bounds);
int route_focus(int height, float shift, int top, int row_top, int row_height, float density);
bool route_blank(float y, int scroll, int top, int bottom);
bool route_submit(int64_t now, int64_t previous);
struct route_list { int first, total; };
struct route_list route_suggestions(int available, int columns);
struct route_list route_results(int available);

// Launch table metadata followed by one complete draw record per ms.
// Integer colors are signed ARGB values exactly representable as floats.
enum { ROUTE_DURATION, ROUTE_HANDOFF, ROUTE_DEADLINE, ROUTE_CLEANUP, ROUTE_FILL,
       ROUTE_HEADER, ROUTE_STRIDE = 11,
       ROUTE_ZOOM_FLOATS = ROUTE_HEADER + (ZOOM_MS + 1) * ROUTE_STRIDE };
bool route_zoom(float out[ROUTE_ZOOM_FLOATS], int width, int height, float density, bool night,
                int screen_x, int screen_y, int x, int y, int w, int h);

// The overlay retains only the clock, the current draw record and the curve.
enum { RZ_ALPHA = ROUTE_HEADER + ROUTE_STRIDE, RZ_CURVE = RZ_ALPHA + 1, RZ_WORDS = RZ_CURVE + Z_PARAMS,
       RZ_ICON_ONLY = -1, RZ_FILLED = -2 };
bool route_zoom_start(float out[RZ_WORDS], int width, int height, float density, bool night,
                      int screen_x, int screen_y, int x, int y, int w, int h);
int route_zoom_tick(const float curve[Z_PARAMS], int pos, float t, float row[ROUTE_STRIDE]);

// Dialog routing runs in the same batch as mini_task. Low bits are
// attachment effects, the high byte is the single resume destination.
enum route_tool { RT_SETTINGS, RT_THEMES, RT_LOCK, RT_GAMES, RT_CONTROLS, RT_APPS, RT_TOOLS };
enum route_destination {
    RD_WAIT, RD_READY, RD_CLOSE, RD_SETUP, RD_SETTINGS, RD_THEMES,
    RD_LOCK, RD_GAMES, RD_CONTROLS, RD_APPS
};
enum { RT_REOPEN = 32, RT_DESTINATION = 8 };
int route_dialog(int plan, int tool, bool resume);

// PanelHost consumes deltas only between consecutive delivered frames.
// Full bindings are mandatory for a fresh mount, reset or interrupted settle.
enum route_update {
    RU_X = 1, RU_Y = 2, RU_SCALE = 4, RU_ALPHA = 8, RU_SCRIM = 16, RU_SAMPLED = 32
};
int route_updates(const struct route_display *previous, const struct route_display *next);

// Indexed by live PowerBudget mode. Source availability can change even
// while the playhead is stationary, without another call into native code.
enum { RP_BOTTOM, RP_BACK, RP_BACK_TEXT, RP_FOCUS, RP_MODES,
       RP_BACKGROUND = 0, RP_FALLBACK, RP_SOURCE, RP_COPY, RP_RECLAIM, RP_STRIDE,
       RP_WORDS = RP_MODES + 5 * RP_STRIDE };
enum route_source { RS_SOFT, RS_WALLPAPER, RS_SOLID };
void route_panel_layout(int32_t out[RP_WORDS], int kind, int navigation, int ime,
                        bool direct, int32_t fast_color);
