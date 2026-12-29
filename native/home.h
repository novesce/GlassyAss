// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "indicator.h"
#include "panels.h"
#include <stdbool.h>
#include <stdint.h>
enum { MAX_COMMANDS = 192 };
enum { ICON = 1, DOCK, CLOCK, MONTH, SEARCH, DOT, DROP, PAGE_START, PAGE_END, GRID_RUN };
enum {
    NONE = -1,
    OPEN_CLOCK = -2,
    OPEN_MONTH = -3,
    OPEN_SEARCH = -4,
    OPEN_LIBRARY = -5,
    SETTINGS = -6,
    CONTEXT = -7,
    SWAP = -8,
    MERGE = -9,
    EDIT = -10,
    APPEND = -11,
    WIDGET_MENU = -12,
    EXIT_EDIT = -13,
    PICKUP = -14,
    REORDER = -15,
    PIN = -16,
    UNPIN = -17
};
enum { DOWN, MOVE, UP, CANCEL, LONG_PRESS, HOME, PAGE, LOCATE, START_EDIT, END_EDIT, POINTER_CHANGE };
struct rect {
    float x, y, w, h;
};
struct command {
    float kind, slot, x, y, w, h, alpha, flags;
};
enum { LEFT_WIDGET = 1, RIGHT_WIDGET = 2, BOTH_WIDGETS = 3 };
enum { GRID_MAX_COLS = 14, GRID_MAX_ROWS = 10 };
struct widget_cells {
    int col, row, w, h;
};
// Workspace scroll distances use the child bounds plus the inter-page gap.
// Fling duration and edge damping still use the full viewport width.
struct page_layout {
    int left, top, width, height, stride;
    bool fade, tablet;
};
struct grid {
    float width, height, top, bottom, scale, cell_w, cell_h, side, icon, label, dock_icon;
    int cols, rows, first, capacity, dock_count, natural_top, offset;
    bool vertical, prefer_right;
    int duo; // Signed displacement to the adjacent page on an open foldable.
    int tray; // Signed tablet dock pitch, negative when the Library is on the left.
    struct rect dock, search, clock, month;
    unsigned widgets;
    // Only the resolved slots reserve cells. Keep requests intact when
    // changing the row limit or making a hidden widget available again.
    struct widget_cells requested[2], slots[2];
    uint8_t first_cells[GRID_MAX_COLS * GRID_MAX_ROWS];
    struct page_layout pager;
};
struct contact {
    float x, y;
    int left, top, right, bottom, slop, badge;
    bool hold;
};
struct home {
    struct contact contact;
    struct grid g;
    int effect;
    int locating; // slot + 1 while waiting for the target page
    int64_t focus_ns;
    int count, pages, goal, press, over, mode, edge, src, dst;
    float page, x0, y0, x, y, base, grabx, graby;
    int64_t step, on_edge, hover;
    bool reduced, moved, reorder;
    int slop, velocity, raw, origin, duration;
    float page_velocity; // px/s at the last release or retarget
    bool editing, haptic, dot_animation, indicator_down;
    int dot_delay, touch_slop;
    struct indicator indicator;
    struct panel_motion panel;
    int panel_inset;
    float travel, last_x, residue;
    const unsigned char *folders;
    int anchor; // Preserve the same logical page through a fold or recreation.
    int dock_capacity, dock_limit; // limit is pins + 1, zero until the first restore
};
// The settings preview uses the same constrained icon and caption sizes
// and page effects as the full-size workspace.
struct cell_metrics {
    int icon, label;
};
struct cell_metrics cell_metrics(int short_edge, int pitch, float density, bool compact,
                                 int percent, bool fixed, bool hidden);
struct page_effect {
    float scale, alpha, angle;
};
struct page_effect page_effect(int effect, float phase);
struct library_grid {
    int cols, side, gap, span, icon, mini;
};
struct library_grid library_grid(int available, int icon, float scale);
struct library_grid library_custom(int width, int icon, float scale, int columns, int percent);
float library_pull(float ratio);
float library_return(float seconds);
struct release {
    int target, ms;
};
struct release page_release(int start, int pages, int width, int raw, float dx, float travel, int velocity,
                            float density, int slop, bool tablet);
int page_pixel(int raw, int width, int pages);
bool page_capture(float dx, float dy, int slop);
struct display {
    int top, bottom, left, right, columns, pill_width;
    bool tablet, folded_out, rtl, fixed_labels, hide_labels, large_tablet;
};
void grid_widgets(struct grid *g, unsigned mask);
void grid_rows(struct grid *g, int rows, int offset);
int grid_origin_y(const struct grid *g);
enum { TRAY_LEFT, TRAY_TOP, TRAY_PITCH, TRAY_APPS, TRAY_DIVIDER, TRAY_RTL, TODAY_X, TODAY_Y,
       TODAY_WIDTH, TODAY_HEIGHT, TODAY_CARD, TODAY_GAP, TRAY_WORDS };
void grid_tray(struct grid *g, int pins, int suggested, int out[TRAY_WORDS]);
struct grid grid_profile(int w, int h, float density, struct display screen, bool widgets, int percent);
struct grid grid_make(float w, float h, float scale, float top, float bottom, int columns, bool widgets,
                      int percent);
int home_anchor(const struct home *);
void home_restore(struct home *, int);
void home_resize(struct home *, struct grid, int, bool);
int input(struct home *, int, float, float, int64_t);
int render(struct home *, struct command *, int64_t);
int hit(struct home *, float, float);
// page, page count, followed by (action, left, top, right, bottom) records.
enum { HOME_NODE_FIELDS = 5, HOME_NODE_WORDS = 2 + MAX_COMMANDS * HOME_NODE_FIELDS };
int home_nodes(const struct home *, unsigned hosted, int32_t out[HOME_NODE_WORDS]);
int home_edges(const struct home *);
bool animating(const struct home *);
void paint_art(uint32_t *pixels, int width, int height, int palette);
bool paint_scene(const struct grid *, uint32_t *, uint32_t *, int, const int *);
bool paint_lens(const uint32_t *bg, uint32_t *dst, int w, int h, int pad, float radius, float depth,
                float density, const int *settings);
bool panel_blur(uint32_t *pixels, int w, int h);
bool folder_blur(uint32_t *pixels, int w, int h, float density);
bool paint_glass(const struct grid *, const uint32_t *, uint32_t *, const int *options, bool widgets);

int home_repeat_us(const struct home *, int64_t now);
int wait_ms(const struct home *, int64_t);
int workspace_slot(int kind, int columns, int dock);
void workspace_order(const int *codes, int count, int *out);
int google_rank(const char *name);
double calculate(double x, double y, int op);

struct icon_fit {
    int left, top, right, bottom;
    bool fill;
};
struct icon_fit icon_fit(const uint8_t *rgba, int stride, int size);

// Common Home controls, computed once per activity at its display density.
enum { HOME_DP = 76, HOME_TITLE = 36, HOME_TRACKING = HOME_DP + HOME_TITLE,
       HOME_CONTROLS = HOME_TRACKING + 2, HOME_OPTIONS = 14 };
void home_controls(float density, int *out);
void home_options(const int *appearance, int palette, int *out);
// A regular save has position -1. Expanding a folder uses the live pin
// count before clamping it to the size of the edited workspace.
enum { HOME_INSERT, HOME_PINS, HOME_WRITE, HOME_SAVE_WORDS };
void home_save(int count, int pins, bool preserve, int position, int members, int *out);

// Compile both switch transitions once, alongside pixel metrics. Unknown
// preference keys only refresh the layout, as in SettingsHub's generic rows.
enum home_effect {
    HOME_WALLPAPER = 1, HOME_WIDGETS = 2, HOME_RESTORE_MASK = 4, HOME_REBAKE = 8,
    HOME_HISTORY = 16, HOME_USAGE = 32, HOME_ICONS = 64, HOME_LABELS = 128, HOME_MOTION = 256
};
int home_switch(const char *key, bool value);
