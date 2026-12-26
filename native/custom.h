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
