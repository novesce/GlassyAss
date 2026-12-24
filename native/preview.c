// SPDX-License-Identifier: GPL-3.0-only
#include "preview.h"
#include <math.h>

static void tile(float *out, float x, float y, float side, float radius) {
    out[0] = x;
    out[1] = y;
    out[2] = x + side;
    out[3] = y + side;
    out[4] = radius;
}

// The miniature has a fixed portrait aspect ratio. A negative mask
// suppresses the widget row, zero leaves its two slots empty.
int preview_tiles(float *out, int width, int height, int columns, int widgets) {
    if (width <= 0 || height <= 0 || columns < 4 || columns > 6)
        return 0;
    float step = width / (columns + 2.f / 3);
    float side = step * 2 / 3, pad = step * .5f;
    float top = side;
    int n = 0;
    if (widgets >= 0) {
        float span = step + side;
        for (int i = 0; i < 2; ++i)
            if (widgets & (1 << i))
                tile(out + n++ * PREVIEW_WORDS, i ? width - pad - span : pad, top, span, side * .44f);
        top += step * 13 / 6;
    }
    for (float y = top; y + side < height - step / 3 && n + columns <= PREVIEW_TILES; y += step * 7 / 6)
        for (int col = 0; col < columns; ++col)
            tile(out + n++ * PREVIEW_WORDS, pad + col * step, y, side, side * .21f);
    return n;
}

void preview_frame(float *out, int width, int height, int effect, float progress) {
    for (int i = 0; i < 2; i++, out += PREVIEW_FRAME / 2) {
        float phase = progress - i;
        struct page_effect pose = page_effect(effect, phase);
        bool zoom = effect == 4 && phase != 0 && fabsf(phase) < 1;
        out[0] = -phase * width;
        out[1] = zoom ? width * .5f : 0;
        out[2] = zoom ? height * .5f : 0;
        out[3] = effect == 2 ? pose.angle : 0;
        out[4] = effect == 3 ? pose.angle : 0;
        out[5] = zoom ? pose.scale : 1;
        out[6] = effect == 5 ? pose.alpha : out[5];
    }
}
