// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum prefs_mode { PREFS_INITIAL = -1, PREFS_SYSTEM, PREFS_LIGHT, PREFS_DARK, PREFS_AUTO };
bool prefs_dark(int mode, bool system_dark, int now, int light, int night);
int prefs_schedule(int hour, int minute, int other);

struct prefs_theme {
    uint32_t ink, background, fill, muted, rule, fade, tint, pane, stroke, selected;
    uint32_t track_on, track_off, detail, badge, preview, tabs, tab;
    int manual_mode;
    int32_t preview_ink;
};
struct prefs_theme prefs_theme(bool dark);

struct prefs_layout {
    int margin, function_width, preview_width, preview_height;
    int pitch, short_edge, nav_width;
    bool compact, pin_transition;
};
struct prefs_layout prefs_layout(int width, int height, int horizontal_insets, int vertical_insets,
                                 float density, int pitch, int smallest_dp, int width_dp);

// The workspace preview reports the effective columns in the high byte,
// rows in the low byte. Stored zero means automatic, on either axis.
enum { PREFS_COLUMNS = 4, PREFS_ROWS = 10 };
struct prefs_grid {
    int columns[PREFS_COLUMNS];
    int stored_rows, effective_columns, first, last, current;
    int choices[PREFS_ROWS];
};
struct prefs_grid prefs_grid(unsigned shape, int saved_rows, bool changed_column);
bool prefs_shrinks(unsigned initial, unsigned next);

enum { PREFS_OPTICS = 19, PREFS_RECIPES = 6, PREFS_LAUNCHER_STYLE = 7 };
struct prefs_glass {
    int values[PREFS_OPTICS], preset;
    bool enabled, launcher;
};
enum prefs_edit {
    PREFS_LOAD, PREFS_RECIPE, PREFS_STYLE, PREFS_SLIDER, PREFS_REDUCE, PREFS_ENABLE, PREFS_LAUNCHER, PREFS_GUIDE_STYLE
};
struct prefs_material {
    int blurred[PREFS_OPTICS], sharp[PREFS_OPTICS], folder[PREFS_OPTICS];
    bool launcher, controls, rims;
};
// Returns whether both independent icon rim preferences should be removed.
bool prefs_edit(struct prefs_glass *glass, enum prefs_edit action, int key, int value);
struct prefs_material prefs_material(const struct prefs_glass *glass);

// The two recipe rows retain their original (possibly negative) selected
// indices so an unselected row never highlights the first button.
enum { PREFS_TUNING = 16, PREFS_EXTRA = 3 };
struct prefs_panel {
    int style, first, second, count, sliders[PREFS_TUNING];
    bool reset, enabled, launcher, reduced;
};
struct prefs_panel prefs_panel(const struct prefs_glass *g, bool lite, bool fine, bool pro);

enum { PREFS_SWATCHES = 9, PREFS_DOCK = 4 };
struct prefs_card {
    uint32_t sky[3], colors[PREFS_SWATCHES], dock, stroke;
    float icons[PREFS_DOCK * 5];
};
struct prefs_card prefs_card(bool style, bool first);

// A grid edit binds the natural row choices before applying a stored row
// limit. The current offset changes positions only, never the natural shape.
enum { PREFS_OPEN_GRID, PREFS_COLUMN, PREFS_ADJUST };
enum { PREFS_TABS = 5 + PREFS_COLUMNS + PREFS_ROWS };
bool prefs_grid_tabs(int32_t *tabs, int shape, int rows, int action);
int prefs_grid_result(int shape, int initial);
