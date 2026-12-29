// SPDX-License-Identifier: GPL-3.0-only
#include "launcher_glass.h"
#include "box.h"
#include "glass/glass.h"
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

// With and without a full-width scratch buffer, blur must be exactly
// three separable passes over the individually refracted source panels.
static void blurred_panels(void) {
    enum { N = 136 * 131 };
    static uint32_t src[N], image[N], ref[N], pane[N], temp[N];
    for (unsigned i = 0; i < N; ++i) src[i] = (i + 11) * 0xbedeb735u ^ (i >> 4);
    for (int i = 0; i < 48; ++i) {
        int w = 83 + i, h = 123 - i;
        int x = i % 3 == 0 ? 0 : 5, y = i % 9;
        int cols = w - x, rows = h - y;
        struct grid g = {.width = w, .height = h, .dock = {x, y, cols, rows}};
        float r = i % 2 ? .43f * cols : 17.f;
        assert(launcher_glass(&g, src, image, r, .2f, (i+1)*1.73205f));
        assert(launcher_glass(&g, src, ref, r, .2f, 0));
        for (int k = 0; k < rows; ++k)
            memcpy(pane + k*cols, ref + (k+y)*w + x, cols*sizeof *pane);
        box_rgba(pane, temp, cols, rows, i+1);
        for (int k = 0; k < rows; ++k)
            memcpy(ref + (k+y)*w + x, pane + k*cols, cols*sizeof *pane);
        assert(!memcmp(image, ref, w*h*sizeof *image));

        // When the search panel overlaps the dock it must sample the original wallpaper.
        g.search = (struct rect){0, 2, w, 31};
        assert(launcher_glass(&g, src, image, -1, 0, 16));
        g.dock = g.search;
        assert(launcher_glass(&g, src, ref, 15.5f, .2f, 16));
        assert(!memcmp(image + w*2, ref + w*2, w*31*sizeof *image));
    }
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
    // Compare sampled rim pixels with the complete lens in sanitizer builds.
    const int sides[] = {2, 3, 16, 31, 64, 101, 164};
    for (int i = 0; i < 7; ++i) {
        p[0] = 2 + i % 5;
        p[2] = i & 1 ? 100 : 0;
        p[8] = i & 2 ? 100 : 0;
        p[15] = i & 1 ? 0 : 100;
        assert(paint_icon_rim(other, sides[i], 1 + i * .55f, p));
    }
    p[1] = 0;
    assert(!paint_icon_rim(img, n, 2.8125f, p));
}
static void coating(int *p, uint32_t fill) {
    struct library_mix m = library_mix(p, fill);
    struct glass_material g = glass_material(p[0], p[2], p[1], 1);
    float s = p[2] < 0 ? 0 : g.softness;
    float a = fminf(245, (int)(fill >> 24) * p[13] / 45) / 255.f;
    float f = (m.tint >> 24) / 255.f;
    assert(m.alpha >= 200 && m.alpha <= 255 && m.blur >= 0 && m.blur <= 255);
    if (!s || !g.strength)
        assert(!m.blur);
    // Reference: software glass on neutral light, then alpha-200 wallpaper
    // over a midtone background and finally the day/night card fill.
    const float light[] = {.045f, .05f, .06f};
    for (int sample = 0; sample <= 255; sample += 17) {
        float soft = 255 - sample;
        float field = sample + (soft - sample) * s;
        float texture = sample + (soft - sample) * (m.blur / 255.f);
        for (int i = 0; i < 3; i++) {
            int shift = 16 - 8 * i;
            float color = (fill >> shift) & 255, tint = (m.tint >> shift) & 255;
            float lit = field * (1 - .09f * s) + 255 * light[i] * s;
            float pane = sample + (lit - sample) * g.strength;
            float old = color * a + (1 - a) * (200 * pane + 55 * 127) / 255.f;
            float mixed = (tint * f + texture * (1 - f)) * (m.alpha / 255.f)
                        + 127 * (255 - m.alpha) / 255.f;
            assert(fabsf(old - mixed) <= 1.5f);
        }
    }
}

static void material(void) {
    int p[19] = {};
    const int diffusion[] = {-1, 0, 65, 100};
    for (p[0] = 1; p[0] <= 6; p[0]++)
        for (p[1] = 0; p[1] <= 100; p[1] += 25)
            for (unsigned i = 0; i < sizeof diffusion / sizeof diffusion[0]; i++) {
                p[2] = diffusion[i];
                for (p[13] = 0; p[13] <= 100; p[13]++) {
                    coating(p, 0x65323237);
                    coating(p, 0x38fafafa);
                    coating(p, 0xab333333);
                    coating(p, 0x6dfafafa);
                }
            }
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
    blurred_panels();
    rims();
    puts("Launcher glass, Control Center and both icon rim modes passed.");
}
