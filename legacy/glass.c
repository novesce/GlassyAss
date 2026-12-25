// SPDX-License-Identifier: GPL-3.0-only
// Build-time only. The pinned strip is stationary, so even an ARMv5 phone
// can display the actual lens with one opaque blit and no optics buffers.
#include "home.h"
#include <math.h>
#include <stdio.h>

enum { WIDTH = 320, HEIGHT = 68 };
static uint32_t sky[HEIGHT][WIDTH], strip[HEIGHT][WIDTH];

// Precompute a small opaque wallpaper. The lower edge converges on the
// exact background of the dock so its baked lens needs no alpha blend.
static int wallpaper(void) {
    enum { W = 128, H = 224 };
    printf("%d %d\n", W, H);
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            float u = (float)x / W, v = (float)y / H;
            float a = .57f - .43f * u + .2f * u * u - v;
            float b = .94f - .65f * u * u - v;
            float fade = fminf(1, fmaxf(0, (.79f - v) * 6));
            float c = fade * expf(-fabsf(a) * (a < 0 ? 21 : 4));
            float d = fade * expf(-fabsf(b) * (b > 0 ? 32 : 6));
            float rim = fade * expf(-fabsf(a) * 130);
            putchar((int)(10 + 17*c + 55*d + 35*rim));
            putchar((int)(20 + 66*c + 32*d + 42*rim));
            putchar((int)fminf(255, 44 + 95*c + 101*d + 47*rim));
        }
    }
    return ferror(stdout) || fflush(stdout);
}

int main(int argc, char **argv) {
    (void)argv;
    if (argc > 1) return wallpaper();
    const int style[19] = {2,72,65,50,16,28,3,2,22,0,9,4,4,45,50,0,63,0,0};
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            // A soft band of light across the dark blue of the Legacy sky.
            float t = (x - 115 + (y - 34) * 1.7f) / 90.f;
            float light = (.24f + expf(-t*t)) * sinf(3.14159265f * y / (HEIGHT-1))
                        * sinf(3.14159265f * x / (WIDTH-1));
            unsigned r = 25 + 22*light, g = 39 + 68*light, b = 66 + 79*light;
            sky[y][x] = 0xff000000u | r | (g << 8) | (b << 16);
        }
    }
    if (!paint_lens(&sky[0][0], &strip[0][0], WIDTH, HEIGHT, 3, 21, .2f, 1.f, style))
        return 1;
    printf("%d %d\n", WIDTH, HEIGHT);
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            uint32_t p = strip[y][x];
            // Composite the lens against the solid foot of the wallpaper
            // once, including a narrow, antialiased edge reflection.
            float dx = fmaxf(0, fabsf(x + .5f - WIDTH*.5f) - (WIDTH*.5f - 24));
            float dy = fmaxf(0, fabsf(y + .5f - HEIGHT*.5f) - (HEIGHT*.5f - 24));
            float dist = 21 - sqrtf(dx*dx + dy*dy);
            float coverage = fminf(1, fmaxf(0, dist + .5f));
            float rim = fmaxf(0, 1 - fabsf(dist - .5f)) * (56 - y * .54f);
            const int base[3] = {10, 20, 44};
            for (int k = 0; k < 3; ++k) {
                float lit = ((p >> (8*k)) & 255) + rim;
                putchar((int)fminf(255, base[k] + (lit - base[k])*coverage));
            }
        }
    }
    return ferror(stdout) || fflush(stdout);
}
