// SPDX-License-Identifier: GPL-3.0-only
#include "ported.h"
#include "gnu23.h"
#include "prefsmodel.h"
#include <math.h>
#include <string.h>

bool prefs_dark(int mode, bool system_dark, int now, int light, int night) {
    switch (mode) {
    case PREFS_LIGHT: return false;
    case PREFS_DARK: return true;
    case PREFS_AUTO:
        return light < night ? now < light || now >= night : now >= night && now < light;
    default: return system_dark;
    }
}

int prefs_schedule(int hour, int minute, int other) {
    if ((unsigned)hour >= 24 || (unsigned)minute >= 60)
        return -1;
    int next = hour * 60 + minute;
    return next == other ? -1 : next;
}

struct prefs_theme prefs_theme(bool dark) {
    return (struct prefs_theme){
        .ink = dark ? 0xffffffff : 0xff000000,
        .background = dark ? 0xff000000 : 0xfff2f1f6,
        .fill = dark ? 0xff1c1c1e : 0xffffffff,
        .muted = 0xff8b8b8b,
        .rule = dark ? 0x0dffffff : 0x5c3c3c43,
        .fade = dark ? 0 : 0x00ffffff,
        .tint = dark ? 0x99212121 : 0x99ffffff,
        .pane = dark ? 0xff1d1d1d : 0xfffbf9f9,
        .stroke = dark ? 0x38ffffff : 0x99ffffff,
        .selected = dark ? 0x0effffff : 0x0d000000,
        .track_on = dark ? 0xff30d158 : 0xff34c759,
        .track_off = dark ? 0x33ffffff : 0x1a000000,
        .detail = dark ? 0xffc6c6c6 : 0xff5e5e5e,
        .badge = dark ? 0xff4b4b4b : 0xfff3f3f3,
        .preview = port_settings_preview_surface(dark), .preview_ink = port_settings_preview_ink(dark),
        .tabs = dark ? 0xff303034 : 0x1f767680,
        .tab = dark ? 0xff58585c : 0xffffffff,
        .manual_mode = dark ? PREFS_DARK : PREFS_LIGHT,
    };
}

[[gnu::const]]
static int dp(int units, float density) { return (int)roundf(units * density); }

struct prefs_layout prefs_layout(int width, int height, int horizontal_insets, int vertical_insets,
                                 float d, int pitch, int smallest_dp, int width_dp) {
    int w = width - horizontal_insets, h = height - vertical_insets;
    // Two labelled, non-shifting items. Material splits the available
    // pixels equally up to the active item cap, then distributes at most
    // one spare pixel per item. The glass outline surrounds both items.
    int border = 2 * dp(4, d);
    int room = gnu_max(0, w - border);
    int items = 2 * gnu_min(room / 2, dp(168, d));
    int space = gnu_clamp(h - dp(292, d), dp(176, d), dp(458, d));
    float scale = width > 0 && height > 0
        ? fminf((width - dp(52, d)) / (float)width, space / (float)height) : 0;
    return (struct prefs_layout){
        .margin = gnu_max(dp(16, d), (w - dp(640, d)) / 2),
        .nav_width = gnu_max(1, gnu_min(w, border + items + gnu_min(2, room - items))),
        .function_width = gnu_max(dp(224, d), gnu_min(dp(640, d), w - dp(32, d)) - dp(42, d)),
        .preview_width = gnu_max(1, (int)roundf(width * scale)),
        .preview_height = gnu_max(1, (int)roundf(height * scale)),
        .pitch = pitch > 0 ? pitch : dp(86, d),
        .short_edge = gnu_min(width, height),
        .compact = smallest_dp < 500 && width_dp < 600 && width <= height,
        .pin_transition = h >= dp(440, d),
    };
}

struct prefs_grid prefs_grid(unsigned shape, int saved_rows, bool changed_column) {
    int last = gnu_min((int)(shape & 255), PREFS_ROWS);
    int rows = changed_column ? 0 : saved_rows;
    struct prefs_grid grid = {
        .columns = {0, 4, 5, 6},
        .stored_rows = rows,
        .effective_columns = (shape >> 8) & 255,
        .first = gnu_min(3, last),
        .last = last,
        .current = rows >= 3 ? gnu_min(rows, last) : last,
    };
    // Only a deliberate tap on the last tab resets to automatic. Preserve
    // an out-of-range saved value when the user only moves the offset.
    for (int r = grid.first; r < last; ++r)
        grid.choices[r - grid.first] = r;
    return grid;
}

static unsigned cells(unsigned shape) { return ((shape >> 8) & 255) * (shape & 255); }
bool prefs_shrinks(unsigned initial, unsigned next) { return cells(next) < cells(initial); }

// Pear Music recipes with accent tint and reduced chrome in the last two slots.
static const int recipes[PREFS_RECIPES][PREFS_OPTICS] = {
    {2, 70, 50, 50, 55, 50, 22, 50, 50, 0, 50, 48, 36, 45, 50, 0, 75, 0, 0},
    {3, 95, 18, 88, 92, 84, 48, 88, 72, 82, 86, 88, 62, 12, 82, 45, 63, 0, 0},
    {2, 90, 36, 78, 76, 78, 30, 92, 84, 94, 78, 75, 68, 22, 58, 28, 63, 0, 0},
    {3, 94, 4, 56, 82, 70, 44, 98, 64, 92, 88, 72, 54, 8, 62, 38, 61, 0, 0},
    {6, 96, 10, 80, 96, 88, 96, 84, 68, 76, 80, 92, 52, 10, 92, 55, 63, 0, 0},
    {4, 46, 62, 52, 18, 24, 4, 34, 28, 0, 24, 26, 38, 68, 64, 0, 75, 0, 1},
};
// The handset uses a one-dp highlight instead of the wider desktop specular band.
static const int defaults[PREFS_OPTICS] =
    {2, 72, 65, 50, 16, 28, 3, 2, 22, 0, 9, 4, 4, 45, 50, 0, 63, 0, 0};
enum { STYLE, INTENSITY, DIFFUSION, REDUCED = 18 };

bool prefs_edit(struct prefs_glass *g, enum prefs_edit action, int key, int value) {
    static const int diffusion[] = {50, 20, 85, 45, 0};
    switch (action) {
    case PREFS_LOAD: break;
    case PREFS_RECIPE:
        if (value >= PREFS_RECIPES) break;
        memcpy(g->values, value < 0 ? defaults : recipes[value], sizeof g->values);
        g->launcher = false;
        g->enabled = true;
        g->preset = value;
        return value < 0;
    case PREFS_GUIDE_STYLE:
        // The guide combines Launcher glass and the five optical styles.
        // Switching back to a tuned style must keep its recipe and diffusion.
        if ((unsigned)value > gnu_countof(diffusion)) break;
        g->launcher = (unsigned)value == gnu_countof(diffusion);
        if (g->launcher || g->values[STYLE] == value + 2) break;
        [[fallthrough]];
    case PREFS_STYLE:
        if ((unsigned)value >= gnu_countof(diffusion)) break;
        g->values[STYLE] = value + 2;
        g->values[DIFFUSION] = diffusion[value];
        g->preset = -1;
        break;
    case PREFS_SLIDER:
        if (key < INTENSITY || key >= REDUCED) break;
        g->values[key] = value;
        g->preset = -1;
        break;
    case PREFS_REDUCE: g->values[REDUCED] = value != 0; break;
    case PREFS_ENABLE: g->enabled = value != 0; break;
    case PREFS_LAUNCHER: g->launcher = value != 0; break;
    }
    return false;
}

struct prefs_material prefs_material(const struct prefs_glass *g) {
    struct prefs_material result = {
        .launcher = g->enabled && g->launcher,
        .controls = g->enabled && (g->launcher || (g->values[INTENSITY] != 0 && !g->values[REDUCED])),
        .rims = g->enabled && (g->launcher || g->values[INTENSITY] > 0),
    };
    int *v = result.blurred;
    memcpy(v, g->launcher ? defaults : g->values, sizeof result.blurred);
    if (g->launcher) {
        v[STYLE] = PREFS_LAUNCHER_STYLE;
        v[INTENSITY] = 100;
        v[DIFFUSION] = 25;
    }
    if (!g->enabled) v[STYLE] = 0;
    memcpy(result.sharp, v, sizeof result.sharp);
    result.sharp[DIFFUSION] = -1;
    // Open folders already sample the softened Home scene. Keep the edge
    // crisp and refract the colours of the icons beneath the panel. Respect
    // explicit presets and fine tuning, including a zero intensity.
    memcpy(result.folder, v, sizeof result.folder);
    if (result.launcher) {
        result.folder[DIFFUSION] = 0;
    } else if (g->enabled && !memcmp(v, defaults, 18 * sizeof *v)) {
        static constexpr int folder[] = {2, 92, 8, 50, 77, 71, 42, 78, 65, 60, 72, 68, 35, 45, 68, 0, 63};
        memcpy(result.folder, folder, sizeof folder);
    }
    return result;
}

struct prefs_panel prefs_panel(const struct prefs_glass *g, bool lite, bool fine, bool pro) {
    struct prefs_panel p = {
        .reset = !lite, .enabled = !lite && g->enabled,
        .launcher = !lite && g->enabled && g->launcher,
        .reduced = g->values[REDUCED] != 0,
        .style = (int)((unsigned)g->values[STYLE] - 2),
        .first = g->preset, .second = (int)((unsigned)g->preset - PREFS_RECIPES / 2),
    };
    if (p.enabled && !p.launcher && fine) {
        p.sliders[p.count++] = DIFFUSION;
        p.sliders[p.count++] = 17; // Accent tint precedes roundness.
        p.sliders[p.count++] = 3;
        if (pro)
            for (int i = 4; i <= 16; ++i) p.sliders[p.count++] = i;
    }
    return p;
}

// Geometry is in a 24-unit coordinate system. The Android canvas supplies
// the pixel scale after measurement and draws the same nine-color sequence.
struct prefs_card prefs_card(bool style, bool first) {
    static constexpr uint32_t skies[2][2][3] = {
        {{0xff354168, 0xff13152e}, {0xffbcdbff, 0xff90aafe}},
        {{0xffffb853, 0xffe84b6d, 0xff5637b1}, {0xff539ad6, 0xff15507d, 0xff83d2e1}},
    };
    struct prefs_card card = {
        .colors = {0xfff8f9fe, 0xff263552, 0xff2bc75d, 0xff3683ff, 0xfffe6a4c,
                   0xfff4bb3a, 0xff8b63ed, 0xfff8f9fe, 0xff51bad6},
        .dock = first ? 0x55ffffff : 0xb0d8dbe4,
        .stroke = first ? 0xb0ffffff : 0,
    };
    memcpy(card.sky, skies[style][first], sizeof card.sky);
    for (int i = 0; i < PREFS_DOCK; ++i) {
        float x = 2.2f + i * 5.35f;
        float tile[] = {x, .75f, x + 3.5f, 4.25f, .8f};
        memcpy(card.icons + i * 5, tile, sizeof tile);
    }
    return card;
}

bool prefs_grid_tabs(int32_t *tabs, int shape, int rows, int action) {
    struct prefs_grid g = prefs_grid(port_style_grid_shape(shape), rows, action == PREFS_COLUMN);
    tabs[0] = g.stored_rows;
    tabs[1] = g.effective_columns;
    tabs[2] = g.first;
    tabs[3] = g.last;
    tabs[4] = g.current;
    memcpy(tabs + 5, g.columns, sizeof g.columns);
    memcpy(tabs + 5 + PREFS_COLUMNS, g.choices, (g.last - g.first + 1) * sizeof *tabs);
    // grid_rows only applies a limit in this range.
    return g.stored_rows >= 3 && g.stored_rows < g.last;
}

int prefs_grid_result(int shape, int initial) {
    // The workspace has at most 14 columns, leaving the sign bit free.
    return prefs_shrinks(initial, port_style_grid_shape(shape)) ? shape | INT32_MIN : shape;
}
