// SPDX-License-Identifier: GPL-3.0-only
#include "icon_preset.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    enum { W = 49, H = 49, STRIDE = W * 4 + 3 };
    unsigned char src[H][STRIDE], dst[H][STRIDE];
    memset(src, 255, sizeof src);
    for (int y = 15; y < 34; ++y)
        for (int x = 20; x < 29; ++x)
            memset(src[y] + 4 * x, 0, 3);
    struct icon_preset m = {
        .shape = PRESET_OVAL,
        .radius = 1000,
        .scale = 1000,
        .zoom = 1000,
        .background = {.color = 0xff102040, .opacity = 1000},
        .foreground = {.color = 0xffeb9032, .opacity = 1000},
    };
    memcpy(dst, src, sizeof dst);
    assert(!icon_preset_apply(&m, dst, W, H, W * 4 - 1));
    assert(!icon_preset_apply(&m, dst, W, 0, STRIDE));
    assert(!memcmp(src, dst, sizeof dst));
    assert(icon_preset_apply(&m, dst, W, H, STRIDE));
    assert(!memcmp(dst[0], "\0\0\0\0", 4));
    assert(!memcmp(dst[24] + 4 * 24, "\xeb\x90\x32\xff", 4));
    assert(!memcmp(dst[24] + 4 * 38, "\x10\x20\x40\xff", 4));

    // The central mark survives a gradient and transparent padding.
    memset(dst, 0, sizeof dst);
    for (int y = 6; y < 43; ++y) {
        for (int x = 6; x < 43; ++x) {
            memset(dst[y] + 4 * x, x >= 21 && x <= 27 && y >= 13 && y <= 35 ? 255 : 30 + y, 3);
            dst[y][4 * x + 3] = 255;
        }
    }
    assert(icon_preset_apply(&m, dst, W, H, STRIDE));
    assert(!memcmp(dst[24] + 4 * 24, "\xeb\x90\x32\xff", 4));
    assert(!memcmp(dst[24] + 4 * 32, "\x10\x20\x40\xff", 4));

    m.trail_length = 1000;
    m.trail_opacity = 1000;
    m.trail_color = 0xff000000;
    memcpy(dst, src, sizeof dst);
    assert(icon_preset_apply(&m, dst, W, H, STRIDE));
    assert(!memcmp(dst[24] + 4 * 38, "\0\0\0\xff", 4));
    assert(!memcmp(dst[24] + 4 * 10, "\x10\x20\x40\xff", 4));

    m.trail_angle = 45;
    m.background.opacity = 400;
    m.shadow = (struct preset_shadow){0xffaaccee, 570, 90, 30, 40};
    m.inner = (struct preset_shadow){0xff182844, 600, 200, 0, -90};
    m.texture = 7;
    m.tint = 0xff779955;
    m.opacity = 350;
    m.repeat = 1000;
    m.horizontal = 11;
    m.vertical = 18;
    for (int i = 0; i < 4; ++i) {
        m.shape = i;
        m.style = i;
        memcpy(dst, src, sizeof dst);
        assert(icon_preset_apply(&m, dst, W, H, STRIDE));
        for (int y = 0; y < H; ++y) {
            for (int x = 0; x < W; ++x)
                for (int c = 0; c < 3; ++c)
                    assert(dst[y][4 * x + c] <= dst[y][4 * x + 3]);
            assert(!memcmp(dst[y] + 4 * W, src[y] + 4 * W, STRIDE - 4 * W));
        }
    }
    puts("icon preset OK");
}
