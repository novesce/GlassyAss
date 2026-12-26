// SPDX-License-Identifier: GPL-3.0-only
#include "gnu23.h"
#include "custom.h"
#include <math.h>

// Only six ASCII digits, with one optional leading '#'. Zero is an invalid
// sentinel distinct from every opaque color (including black and white).
uint32_t custom_parse(const uint16_t *text, size_t n) {
    if (!text || (n != 6 && n != 7) || (n == 7 && text[0] != '#')) return 0;
    uint32_t rgb = 0;
    for (size_t i = n - 6; i < n; ++i) {
        unsigned c = text[i], hex = c - '0';
        if (hex > 9) {
            unsigned letter = (c | 32u) - 'a';
            if (letter > 5) return 0;
            hex = letter + 10;
        }
        rgb = (rgb << 4) | hex;
    }
    return rgb | 0xff000000u;
}

void custom_code(char *dst, uint32_t color) {
    dst[0] = '#';
    for (int i = 6; i; --i, color >>= 4)
        dst[i] = "0123456789ABCDEF"[color & 15];
}

// Android supplies the unrounded colorToHSV result. Only replace the channel
// that moved. Reconstructing from the three bar positions loses hue at gray,
// saturation at black, and precision on every subsequent drag.
struct custom_picker custom_picker(const float *hsv, int channel, int progress) {
    struct custom_picker p = {};
    for (int i = 0; i < 3; ++i) {
        int scale = i == 0 ? 1 : 100, max = i == 0 ? 360 : 100;
        float value = channel == i ? gnu_clamp(progress, 0, max) / (float)scale : hsv[i];
        p.hsv[i] = value;
        p.progress[i] = (int)roundf(value * scale);
    }
    p.brightness[0] = p.saturation[0] = p.hsv[0];
    p.saturation[1] = p.saturation[2] = p.brightness[2] = 1;
    p.brightness[1] = p.hsv[1];
    return p;
}

struct custom_layout custom_layout(int width, int height, int insets, float d, float font_scale) {
    bool pinned = height - insets >= (int)roundf(490 * d);
    return (struct custom_layout){
        // The original comparison promoted fontScale to double.
        .columns = width < (int)roundf(340 * d) || font_scale > 1.2 ? 2 : 3,
        .pinned = pinned,
        .height = pinned ? gnu_min((int)roundf(132 * d), height / 6) : (int)roundf(106 * d),
    };
}
