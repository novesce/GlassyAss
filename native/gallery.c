// SPDX-License-Identifier: GPL-3.0-only
#include "gallery.h"
#include "gnu23.h"
#include <math.h>
#include <stdlib.h>

int gallery_match(const uint16_t *text, int units, int *ends, int rows,
                  const uint16_t *query, int length) {
    if (rows < 0 || rows > INT32_MAX/2 || units < 0 || length < 0 ||
        (!ends && rows) || (!text && units) || (!query && length)) return -1;
    int last = 0, longest = 0;
    for (int i = 0; i < rows * 2; i++) {
        if (ends[i] < last || ends[i] > units) return -1;
        longest = gnu_max(longest, ends[i] - last);
        last = ends[i];
    }
    if (last != units) return -1;
    if (length > longest) return 0;
    if (!length) {
        for (int i = 0; i < rows; ++i) ends[i] = i;
        return rows;
    }

    // Build the prefix table once, even for repetitive names and long queries.
    int local[128];
    int *prefix = (size_t)length <= gnu_countof(local) ? local : calloc(length, sizeof(int));
    if (!prefix) return -1;
    prefix[0] = 0;
    for (int i = 1, k = 0; i < length; ++i) {
        while (k && query[k] != query[i]) k = prefix[k - 1];
        if (query[k] == query[i]) k++;
        prefix[i] = k;
    }
    int count = 0, start = 0;
    for (int i = 0; i < rows; ++i) {
        int end = ends[2*i + 1];
        bool hit = false;
        for (int j = 0; j < 2 && !hit; ++j) {
            int stop = ends[2*i + j];
            if (stop - start >= length) {
                for (int p = start, k = 0; p < stop; ++p) {
                    while (k && query[k] != text[p]) k = prefix[k - 1];
                    if (query[k] == text[p] && ++k == length) { hit = true; break; }
                }
            }
            start = stop;
        }
        start = end;
        if (hit) ends[count++] = i;
    }
    if (prefix != local) free(prefix);
    return count;
}

bool gallery_decode(int w, int h, int edge, bool legacy, int result[2]) {
    if (w <= 0 || h <= 0 || edge <= 0 || !result) return false;
    int side = gnu_max(w, h);
    if (legacy) {
        int sample = 1;
        while (side / sample > edge) sample *= 2;
        result[0] = sample;
        result[1] = 0;
    } else {
        float ratio = (float)edge / side;
        if (ratio >= 1) return false;
        result[0] = gnu_max(1, (int)roundf(w * ratio));
        result[1] = gnu_max(1, (int)roundf(h * ratio));
    }
    return true;
}

int gallery_event(float *s, int event, float a, float b, float value, int width, int height) {
    float factor = s[PHOTO_FACTOR], x = s[PHOTO_X], y = s[PHOTO_Y];
    float w = width, h = height;
    switch (event) {
    case PHOTO_RESET:
        s[PHOTO_FACTOR] = 1;
        s[PHOTO_X] = s[PHOTO_Y] = 0;
        break;
    case PHOTO_DOWN:
        s[PHOTO_SWIPE] = factor == 1;
        s[PHOTO_DOWN_X] = a;
        s[PHOTO_DOWN_Y] = b;
        break;
    case PHOTO_CANCEL:
        s[PHOTO_SWIPE] = 0;
        break;
    case PHOTO_UP: {
        bool swipe = s[PHOTO_SWIPE] != 0;
        s[PHOTO_SWIPE] = 0;
        float dx = a - s[PHOTO_DOWN_X];
        if (swipe && fabsf(dx) > fmaxf(value, fabsf(b - s[PHOTO_DOWN_Y])))
            return dx < 0 ? 1 : -1;
        break;
    }
    case PHOTO_PAN:
        if (factor > 1 && value == 1) {
            s[PHOTO_X] -= a;
            s[PHOTO_Y] -= b;
        }
        break;
    case PHOTO_SCALE: case PHOTO_TOGGLE: {
        if (!(factor >= 1 && factor <= 6)) break;
        float target = event == PHOTO_TOGGLE ? (factor > 1 ? 1 : 2) : gnu_clamp(factor * value, 1.f, 6.f);
        if (!isfinite(target)) break;
        float ratio = target / factor;
        s[PHOTO_X] = ratio * x + (1 - ratio) * (a - w / 2);
        s[PHOTO_Y] = ratio * y + (1 - ratio) * (b - h / 2);
        s[PHOTO_FACTOR] = target;
        break;
    }
    case PHOTO_DRAW: {
        if (!(a > 0 && b > 0)) break;
        float fit = fminf(w/a, h/b) * factor;
        float dw = fit * a, dh = fit * b;
        float limit_x = fmaxf(0, (dw - w)/2), limit_y = fmaxf(0, (dh - h)/2);
        s[PHOTO_X] = gnu_clamp(x, -limit_x, limit_x);
        s[PHOTO_Y] = gnu_clamp(y, -limit_y, limit_y);
        s[PHOTO_LEFT] = (w - dw)/2 + s[PHOTO_X];
        s[PHOTO_TOP] = (h - dh)/2 + s[PHOTO_Y];
        s[PHOTO_RIGHT] = s[PHOTO_LEFT] + dw;
        s[PHOTO_BOTTOM] = s[PHOTO_TOP] + dh;
        break;
    }
    }
    return 0;
}
