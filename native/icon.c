// SPDX-License-Identifier: GPL-3.0-only
#include "home.h"
#include <math.h>
#include <stddef.h>

// One pass over the unbadged source, before it gets a plate or a shadow.
// Canvas uses premultiplied RGBA. Only the last byte is needed for fitting.
static unsigned alpha(const uint8_t *data, int stride, int x, int y) {
    return data[(size_t)y * stride + 4 * x + 3];
}

static int span(const uint8_t *p, int stride, int size, bool vertical, int *origin) {
    for (int i = 2; i <= 3; ++i) {
        int cross = size / i;
        int lo = size, hi = -1;
        for (int j = 0; j < size; ++j) {
            if (alpha(p, stride, vertical ? cross : j, vertical ? j : cross) < 120)
                continue;
            if (lo == size)
                lo = j;
            hi = j;
        }
        if (lo < hi) {
            *origin = lo;
            return hi - lo + 1;
        }
    }
    return 0;
}

// Sample the four sides and the corners of the same continuous shape drawn by
// Artwork. Ignore an isolated low-alpha sample from subpixel antialiasing.
static bool covers(const uint8_t *p, int stride, int left, int top, int side, float scale) {
    int missed = 0;
    for (int j = 0; j < 16; j++) {
        float t = j / 8.f;
        float u = 1.f - t;
        float x = j < 8 ? .299f * u * u * u + .276f * t * u * u : .299f + (t - 1) * .402f;
        float y = j < 8 ? .299f * t * t * t + .276f * u * t * t : 0;
        int a = (int)roundf((.5f + scale * (x - .5f)) * (side - 1));
        int b = (int)roundf((.5f + scale * (y - .5f)) * (side - 1));
        for (int k = 0; k < 4; k++) {
            if (alpha(p, stride, left + a, top + b) < 60 && ++missed == 2)
                return false;
            int tmp = a;
            a = side - 1 - b;
            b = tmp;
        }
    }
    return true;
}

struct icon_fit icon_fit(const uint8_t *p, int stride, int size) {
    struct icon_fit box = {0};
    if (!p || size <= 0 || size > 4096 || stride < 4 * size)
        return box;
    int x0 = size, x1 = -1, y0 = size, y1 = -1;
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            if (!alpha(p, stride, x, y))
                continue;
            if (x < x0)
                x0 = x;
            if (x > x1)
                x1 = x;
            if (y < y0)
                y0 = y;
            y1 = y;
        }
    }
    if (x1 < x0)
        return box;
    box = (struct icon_fit){x0, y0, x1 + 1, y1 + 1, false};
    int left = 0, top = 0;
    int w = span(p, stride, size, false, &left), h = span(p, stride, size, true, &top);
    int side = w < h ? w : h;
    int outer = x1 - x0 > y1 - y0 ? x1 - x0 + 1 : y1 - y0 + 1;
    if (side < 4 || side < .76f * outer)
        return box;
    left += (w - side) / 2;
    top += (h - side) / 2;
    if (!covers(p, stride, left, top, side, .95f))
        return box;
    if (!covers(p, stride, left, top, side, 1.f)) {
        float low = .95f, high = 1.f;
        for (int step = 0; step < 4; step++) {
            float mid = (low + high) * .5f;
            if (covers(p, stride, left, top, side, mid))
                low = mid;
            else
                high = mid;
        }
        int crop = (int)roundf(side * low * .93f);
        left += (side - crop) / 2;
        top += (side - crop) / 2;
        side = crop;
    }
    return (struct icon_fit){left, top, left + side, top + side, true};
}
