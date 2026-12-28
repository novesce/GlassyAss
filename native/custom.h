// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>
#include <stddef.h>

enum { CUSTOM_HEX = 7 };
uint32_t custom_parse(const uint16_t *text, size_t n);
void custom_code(char *dst, uint32_t color);

enum {
    CUSTOM_HUE = 1, CUSTOM_SATURATION = 2, CUSTOM_BRIGHTNESS = 4,
    CUSTOM_SAT_RAMP = 8, CUSTOM_VALUE_RAMP = 16,
};
struct custom_picker {
    int changed;
    float hsv[3], saturation[3], brightness[3];
    int progress[3];
};
// channel -1 refreshes all bars on swatch or valid text input.
struct custom_picker custom_picker(const float *hsv, int channel, int progress);

// Low 12 bits first. Commands 1..3 carry a nine-bit seek position,
// followed by optional saturation and value ramp refreshes (4 and 5).
uint64_t custom_picker_updates(const struct custom_picker *p);

struct custom_layout { int columns, height; bool pinned; };
struct custom_layout custom_layout(int width, int height, int insets, float density, float font_scale);

// One descriptor per button in display order. A negative sample base means
// plain choices. Only the last cell of a short row has a spacer weight.
enum { CUSTOM_CELLS = 14, CUSTOM_CELL_WORDS = 5 };
bool custom_grid(int32_t *cells, int size, int columns, int selected, int sample_base);

// In display order within each editor section. Numeric labels show the
// persisted value, even if SeekBar clamps an old value to a newer minimum.
enum custom_slider_id {
    CUSTOM_OPACITY, CUSTOM_SHINE, CUSTOM_ANGLE, CUSTOM_CURVE, CUSTOM_STROKE,
    CUSTOM_DEPTH, CUSTOM_GRAIN, CUSTOM_WASH, CUSTOM_FRAME, CUSTOM_SIZE, CUSTOM_FONT,
    CUSTOM_SLIDERS
};
struct custom_slider {
    int op, key, minimum, range, value;
};
enum custom_actions {
    CUSTOM_PROMPT_COLORS = 1, CUSTOM_PROMPT_TEXTURE = 2,
    CUSTOM_LINK_ONE = 4, CUSTOM_LINK_ALL = 8,
};
struct custom_panel {
    int mode, pattern, photo, actions;
    struct custom_slider sliders[CUSTOM_SLIDERS];
};
struct custom_panel custom_panel(const int32_t *draft, unsigned area, int flags, int overrides);

// Only visible color rows are emitted. Key zero is the "Match accents"
// action, distinct from the individual accent swatch. Material and global
// fields share indices, but never appear together on the same page.
enum { CUSTOM_SWATCHES = 17 };
struct custom_swatch {
    int32_t value;
    int key, op, reset;
    bool automatic;
};
int custom_swatches(struct custom_swatch *out, const int32_t *draft, const int32_t *defaults,
                    int page, unsigned area, int flags, int slot, bool active);

// A sheet reuses the original panel and single-grid storage. Material
// swatches only use surface keys, leaving room for both tile grids.
enum { CUSTOM_PAGE_WORDS = 240 };
int custom_page(int32_t *out, const int32_t *draft, const struct custom_panel *panel,
                const struct custom_swatch *rows, int count, int page, int columns,
                int flags, int slot, bool active, int *first_grid);

// A binding packs the view kind, preference/action key and caption index.
// Only the visible bindings follow a page update. Android caches the static
// captions per visited page and owns the actual Views and accessibility.
enum { CUSTOM_BINDINGS = 32 };
enum custom_kind {
    CE_HEADING, CE_NOTE, CE_INK, CE_SLIDER, CE_OPTIONS, CE_LINK,
    CE_PALETTE, CE_EDGES, CE_TEXTURES, CE_ADD_TEXTURE, CE_RESET
};
enum custom_link {
    CE_OPTICS, CE_WIDGET_OPTIONS, CE_MOVE, CE_ADD, CE_PACKS, CE_FONTS,
    CE_ICONS, CE_RENAME, CE_GRID, CE_ANIMATIONS, CE_WALLPAPER, CE_STYLE,
    CE_APPEARANCE, CE_LIBRARY, CE_MINIS, CE_CONTROLS, CE_SEARCH, CE_GENERAL,
    CE_LINK_COUNT
};
int custom_colors(struct custom_swatch *out, const int32_t *draft, const int32_t *defaults,
                  int page, unsigned area, const int32_t *bindings, int count);
int custom_titles(int page, const char *titles[static CUSTOM_BINDINGS]);
int custom_bind(int32_t out[static CUSTOM_BINDINGS], int page, int flags,
                int slot, bool active, bool lite, int mode);
