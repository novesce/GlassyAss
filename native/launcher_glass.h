// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "home.h"

enum { LAUNCHER_GLASS = 7 };
// Input and output are distinct tightly packed RGBA buffers. A negative
// radius selects both Home surfaces. Blur is in working bitmap pixels.
bool launcher_glass(const struct grid *g, const uint32_t *src, uint32_t *out, float radius,
                    float depth, float blur);

// Precompose the card tint and the two wallpaper scales. Output values
// are the blur weight, straight ARGB tint and final coverage, all in bytes
// except the packed tint. Called once per material change.
struct library_mix { int blur; uint32_t tint; int alpha; };
struct library_mix library_mix(const int *options, uint32_t fill);

// Returns the softened wallpaper fraction or a negative value on failure.
float library_mesh(int side, float radius, float density, const int *options, int divisions,
                   float *xy, float *uv, int16_t *triangles);
void launcher_ray(int side, float radius, float x, float y, float *u, float *v);

// Straight Android ARGB input, premultiplied AndroidBitmap RGBA output.
// The control variant has a separate angular profile and a soft inset.
bool launcher_rim(uint32_t *dst, int w, int h, float radius, float density, uint32_t argb, bool control);
int icon_rim_inset(const uint32_t *pixels, int edge);
bool paint_icon_rim(uint32_t *dst, int edge, float density, const int *style);
