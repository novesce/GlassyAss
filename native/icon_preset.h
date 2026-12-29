// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "gnu23.h"
#include <stddef.h>
#include <stdint.h>

enum { PRESET_SIMPLE, PRESET_ADAPTIVE, PRESET_NON_ADAPTIVE, PRESET_TEXTURE };
enum { PRESET_IOS, PRESET_OVAL, PRESET_SAMSUNG, PRESET_SQUARE };

// Wire order matches IconPreset.java. Colors are straight ARGB, angles are
// degrees, and all other continuous values use thousandths (1000 = 1).
struct preset_paint {
    int32_t color, app, opacity;
};
struct preset_shadow {
    int32_t color, opacity, radius, x, y;
};
struct icon_preset {
    int32_t style, shape, radius, rotation, scale, horizontal, vertical;
    struct preset_paint background, foreground, stroke;
    int32_t width, zoom, x, y, angle;
    struct preset_shadow shadow, inner;
    int32_t trail_color, trail_opacity, trail_length, trail_angle;
    int32_t linear, light_angle, intensity, light_radius;
    int32_t gloss_angle, gloss, gloss_radius;
    int32_t texture, tint, opacity, turn, repeat;
};
enum { PRESET_WORDS = 47 };
static_assert(sizeof(struct icon_preset) == PRESET_WORDS * sizeof(int32_t));

// Premultiplied RGBA bytes. Stride includes any row padding. On failure the
// original is intact. No shared scratch or retained references.
bool icon_preset_apply(const struct icon_preset *preset, void *rgba,
                       unsigned width, unsigned height, size_t stride);
