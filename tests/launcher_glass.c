// SPDX-License-Identifier: GPL-3.0-only
#include "launcher_glass.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void optics(void) {
    enum { w = 121, h = 111, center = 55 * w + 60 };
    struct grid g = {.width = w, .height = h, .dock = {10, 5, 101, 101}, .search = {3, 2, 12, 2}};
    uint32_t src[w*h], dst[w*h];
    for (int i = 0; i < w*h; i++)
        src[i] = 0xff000000u | (i % w) | ((i / w) << 8);
    assert(launcher_glass(&g, src, dst, 25, .2f, 0));
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            if (i < 10 || i >= 111 || j < 5 || j >= 106 ||
                (i >= 40 && i <= 80 && j >= 35 && j <= 75))
                assert(dst[j*w+i] == src[j*w+i]);
    double t = .5 / 20.2;
    unsigned shift = (unsigned)lround(50.5 * (1 - sqrt(t * (2 - t))));
    assert((dst[center - 50] & 255) == 10 + shift);
    assert((dst[center + 50] & 255) == 110 - shift);
    assert(((dst[center - w * 50] >> 8) & 255) == 5 + shift);
    assert(((dst[center + w * 50] >> 8) & 255) == 105 - shift);
    for (int i = 0; i < w*h; i++)
        src[i] = 0xb4421993;
    assert(launcher_glass(&g, src, dst, -1, 0, 25));
    assert(!memcmp(src, dst, sizeof src));
    g.dock = (struct rect){120,110,1,1};
    assert(launcher_glass(&g, src, dst, 2, .2f, 25));
    assert(dst[w*h-1] == src[w*h-1]);
    g.dock.x = 121;
    assert(!launcher_glass(&g, src, dst, 3, .2f, 1));
    assert(!launcher_glass(&g, src, src, 3, .2f, 1));
}

static void rims(void) {
    enum { n = 165, center = n * (n / 2) + n / 2 };
    int p[] = {7, 100, 25, 50, 16, 28, 3, 2, 22, 0, 9, 4, 4, 45, 50, 0, 63, 0, 0};
    uint32_t img[n*n], other[n*n];
    assert(launcher_rim(img, n, n, 41, 2.8125f, 0x40555555, false));
    assert(img[0] == 0 && img[center] == 0x40151515);
    assert(img[n/2] == img[n+n/2] && img[3*n+n/2] == img[center]);
    assert(launcher_rim(img, n, n, 41, 2.8125f, 0x66555555, true));
    assert(img[0] == 0 && img[center] >> 24 > 0 && img[center] >> 24 < 128);
    assert(!launcher_rim(img, n, n, 0, NAN, 0, true));
    for (int style = 7; style >= 2; style--) {
        p[0] = style;
        assert(paint_icon_rim(img, n, 2.8125f, p));
        assert(!img[0] && !img[center] && img[n/2]);
        assert(!img[4*n+n/2]);
        for (int i = 0; i < n*n; i++)
            assert(img[i] == (img[i] >> 24) * 0x01010101u);
        if (style == 7) {
            assert(img[n/2] == img[n+n/2] && !img[2*n+n/2]);
            assert(img[n/2] > img[center + n/2]);
        }
    }
    p[0] = 2;
    p[16] = 0;
    assert(paint_icon_rim(other, n, 2.8125f, p));
    assert(memcmp(img, other, sizeof img));
    assert(other[center+n/2] > other[n/2]);
    p[1] = 0;
    assert(!paint_icon_rim(img, n, 2.8125f, p));
}
static void material(void) {
    int p[19] = {2, 72, 65};
    for (int fill = 0; fill <= 100; fill++) {
        p[13] = fill;
        struct library_mix m = library_mix(p, 0xab333333);
        assert(m.alpha >= 200 && m.alpha <= 255 && m.blur > 0 && m.blur <= 255);
        assert((m.tint & 0xffffff) == 0x333333);
        for (int sample = 0; sample <= 255; sample += 17) {
            float a = fminf(245, 171 * fill / 45) / 255.f;
            float f = (m.tint >> 24) / 255.f;
            float old = 51 * a + (1 - a) * (200 * sample + 55 * 127) / 255.f;
            float mixed = (51 * f + sample * (1 - f)) * (m.alpha / 255.f)
                        + 127 * (255 - m.alpha) / 255.f;
            assert(fabsf(old - mixed) <= 1.f);
        }
    }
    p[2] = -1;
    assert(!library_mix(p, 0x6dfafafa).blur);
}

static void scrolling(void) {
    enum { divisions = 16, stride = divisions + 1, count = stride * stride, faces = 6 * divisions * divisions };
    float xy[count*2], uv[count*2];
    int16_t tris[faces];
    int p[] = {7, 100, 25, 50, 16, 28, 3, 2, 22, 0, 9, 4, 4, 45, 50, 0, 63, 0, 0};
    for (int mode = 7; mode >= 2; --mode) {
        p[0] = mode;
        float blur = library_mesh(432, 78, 2.8125f, p, divisions, xy, uv, tris);
        assert(blur >= 0 && blur <= 1);
        assert(xy[count-1] == 216 && xy[count] == 216);
        assert(uv[count-1] == 216 && uv[count] == 216);
        for (int i = 0; i < faces; ++i)
            assert(tris[i] >= 0 && tris[i] < count);
        for (int i = 0; i < count; ++i) {
            float dx = fmaxf(0, fabsf(xy[2*i] - 216) - 138);
            float dy = fmaxf(0, fabsf(xy[2*i+1] - 216) - 138);
            assert(hypotf(dx, dy) <= 78.01f);
            for (int axis = 0; axis < 2; ++axis) {
                float a = uv[2*i + axis], b = uv[2*(count-1-i) + axis];
                assert(isfinite(a) && fabsf(a + b - 432) < .1f);
            }
        }
        if (mode == 7) {
            // At the mid-edge the launcher ray bends in by half the width.
            assert(uv[divisions + 1] == 216);
            float u, v;
            launcher_ray(101, 25, .5f, 50.5f, &u, &v);
            float t = .5f / 20.2f;
            assert(fabsf(u - .5f - 50.5f * (1 - sqrtf(t * (2 - t)))) < .001f && v == 50.5f);
        }
    }
    assert(library_mesh(432, 78, 2, p, 65, xy, uv, tris) < 0);
    p[0] = 0;
    assert(library_mesh(432, 78, 2, p, divisions, xy, uv, tris) < 0);
}

int main(void) {
    material();
    scrolling();
    optics();
    rims();
    puts("Launcher glass, Control Center and both icon rim modes passed.");
}
