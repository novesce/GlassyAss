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
    int pitch, short_edge, nav_width, sidebar;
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

// The edit result travels in the return register. The render state stays
// exactly 63 words, including all three material variants used by panes.
enum prefs_binding {
    PREFS_STYLE_MASK = 7, PREFS_NO_SELECTION = 6, PREFS_TUNE = 8,
    PREFS_CLEAR_RIMS = 16, PREFS_DRAW_LENS = 32, PREFS_IS_REDUCED = 64
};
int prefs_binding(const struct prefs_glass *g, const struct prefs_material *m, bool reset);

// Density and fixed preview artwork are stable over Home's lifetime.
enum { PREFS_LEVELS = PREFS_TUNING + 1, PREFS_EDITOR_DOCK = 24,
       PREFS_EDITOR_KEYS = PREFS_EDITOR_DOCK + 4 * PREFS_DOCK,
       PREFS_EDITOR_WORDS = PREFS_EDITOR_KEYS + PREFS_LEVELS };
const char *prefs_editor(int32_t values[PREFS_OPTICS], int32_t layout[PREFS_EDITOR_WORDS], float density);

// Themes rows in view insertion order. A positive word is a slider key,
// a negative word is a widget followed by its checked state or selection.
enum prefs_widget {
    PREFS_GLASS_SWITCH = -1, PREFS_MODE_SWITCH = -2, PREFS_RIMS_SWITCH = -3,
    PREFS_MODE_NOTE = -4, PREFS_STYLE_GROUP = -5, PREFS_REDUCE_SWITCH = -6,
    PREFS_FINE_ROW = -7, PREFS_RECIPE_FIRST = -8, PREFS_RECIPE_SECOND = -9, PREFS_PRO_ROW = -10
};
enum { PREFS_ROW_WORDS = 1 + PREFS_LEVELS + 2 * 9, PREFS_EXPLANATION = 192 };
int prefs_rows(int32_t rows[PREFS_ROW_WORDS], const struct prefs_glass *g,
               int mode, bool fine, bool pro);
void prefs_explanation(char out[PREFS_EXPLANATION], int mode, bool automatic);
