// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "ported.h"
#include <string.h>
#include <math.h>

// The worker's bitmap edge is integral. The live clock can be fractional.
enum { ICON_SHAPE = 14 };

static inline int icon_shape(float *out, float e, int edge) {
    float r = port_artwork_corner_radius(e), k = port_artwork_corner_control(e), inset = port_artwork_layer_inset(edge);
    float shape[] = {r, k, port_artwork_top_end(e, r), port_artwork_top_control(e, k), port_artwork_right_end(e, r), port_artwork_right_control(e, k),
                     port_artwork_bottom_control(e, k), port_artwork_bottom_start(e, r), port_artwork_left_control(e, k), port_artwork_left_start(e, r),
                     port_artwork_layer_left(inset), port_artwork_layer_top(inset), port_artwork_layer_right(edge, inset), port_artwork_layer_bottom(edge, inset)};
    static_assert(sizeof shape / sizeof *shape == ICON_SHAPE);
    memcpy(out, shape, sizeof shape);
    return port_artwork_resource_density(edge);
}

static inline void icon_bounds(int32_t *out, int edge, int w, int h) {
    if (port_artwork_invalid_intrinsic(w, h)) w = h = edge;
    float scale = port_artwork_source_scale(edge, w, h);
    w = port_artwork_source_width(w, scale);
    h = port_artwork_source_height(h, scale);
    out[0] = port_artwork_source_left(edge, w);
    out[1] = port_artwork_source_top(edge, h);
    out[2] = port_artwork_source_right(out[0], w);
    out[3] = port_artwork_source_bottom(out[1], h);
}

// Coordinates are fractions of the square icon. The preview and saved PNG
// share the same transform. Keep panning inside the available overhang.
static inline void icon_frame(float out[4], int width, int height, bool fit, int zoom,
                              float dx, float dy) {
    float base = (fit == (width > height)) ? width : height;
    float scale = (100 + zoom) / (100.f * base);
    float w = width * scale, h = height * scale;
    float x = w > 1 ? fminf(0, fmaxf(1 - w, (1 - w) * .5f + dx)) : (1 - w) * .5f;
    float y = h > 1 ? fminf(0, fmaxf(1 - h, (1 - h) * .5f + dy)) : (1 - h) * .5f;
    out[0] = x; out[1] = y; out[2] = x + w; out[3] = y + h;
}
