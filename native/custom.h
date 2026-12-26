// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>
#include <stddef.h>

enum { CUSTOM_HEX = 7 };
uint32_t custom_parse(const uint16_t *text, size_t n);
void custom_code(char *dst, uint32_t color);

struct custom_picker {
    float hsv[3], saturation[3], brightness[3];
    int progress[3];
};
// channel -1 refreshes all bars on swatch or valid text input.
struct custom_picker custom_picker(const float *hsv, int channel, int progress);

struct custom_layout { int columns, height; bool pinned; };
struct custom_layout custom_layout(int width, int height, int insets, float density, float font_scale);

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
