// SPDX-License-Identifier: GPL-3.0-only
// Build-time only. The pinned strip is stationary, so even an ARMv5 phone
// can display the actual lens with one opaque blit and no optics buffers.
#include "home.h"
#include <math.h>
#include <stdio.h>

enum { WIDTH = 320, HEIGHT = 68 };
static uint32_t sky[HEIGHT][WIDTH], strip[HEIGHT][WIDTH];

int main(void) {
    const int style[19] = {2,72,65,50,16,28,3,2,22,0,9,4,4,45,50,0,63,0,0};
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            // A soft band of light across the dark blue of the Legacy sky.
            float t = (x - 115 + (y - 34) * 1.7f) / 90.f;
            float light = (.24f + expf(-t*t)) * sinf(3.14159265f * y / (HEIGHT-1))
                        * sinf(3.14159265f * x / (WIDTH-1));
            unsigned r = 10 + 22*light, g = 20 + 68*light, b = 44 + 79*light;
            sky[y][x] = 0xff000000u | r | (g << 8) | (b << 16);
        }
    }
    if (!paint_lens(&sky[0][0], &strip[0][0], WIDTH, HEIGHT, 4, 18, .2f, 1.f, style))
        return 1;
    printf("%d %d\n", WIDTH, HEIGHT);
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            uint32_t p = strip[y][x];
            putchar(p & 255);
            putchar((p >> 8) & 255);
            putchar((p >> 16) & 255);
        }
    }
    return ferror(stdout) || fflush(stdout);
}
