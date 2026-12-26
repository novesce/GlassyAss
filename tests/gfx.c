// SPDX-License-Identifier: GPL-3.0-only
// tools/gfx/check.sh compares the complete emitted planes, including padding.
#include "launcher_glass.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

enum { MAX_PIXELS = 768 * 192, RUNS = 15 };
static uint32_t src[MAX_PIXELS], dst[MAX_PIXELS];
static size_t checked;

#ifdef MEASURE_SCRATCH
#include "glass/mobile.h"
// Host linker wrappers report requested temporary storage, independent
// of page rounding and the optics thread's spare capacity.
static size_t scratch_bytes;
struct area __real_scratch_new(size_t);
struct area __real_scratch_dense(size_t);
struct area __wrap_scratch_new(size_t n) {
    scratch_bytes = n;
    return __real_scratch_new(n);
}
struct area __wrap_scratch_dense(size_t n) {
    scratch_bytes = n;
    return __real_scratch_dense(n);
}
#endif

// Original full precision displacement, independently evaluated for each
// pixel. No reflection, early row exit, packed channels or tap sharing.
static uint32_t lerp(uint32_t a, uint32_t b, unsigned weight) {
    uint32_t out = 0;
    for (unsigned shift = 0; shift < 32; shift += 8) {
        unsigned x = a >> shift & 255, y = b >> shift & 255;
        out |= ((x * (256 - weight) + y * weight + 128) >> 8) << shift;
    }
    return out;
}
static uint32_t reference(const uint32_t *p, int stride, int w, int h, int i, int j,
                          float radius, float depth) {
    float side = fminf(w, h), r = fminf(radius, side * .5f), band = fmaxf(.001f, side * depth);
    float x = i + .5f - w * .5f, y = j + .5f - h * .5f;
    float u = fabsf(x) - w * .5f, v = fabsf(y) - h * .5f;
    float inside = u > -r && v > -r ? r - sqrtf((u+r)*(u+r) + (v+r)*(v+r)) : -fmaxf(u, v);
    if (inside >= band) return p[j*stride+i];
    float t = fmaxf(0, inside) / band;
    float shift = side * (depth <= .1f ? .1f : .5f) * (1.f - sqrtf(t * (2.f - t)));
    float bend = fminf(1.5f * r, side * .5f);
    float a = fmaxf(0, u + bend), b = fmaxf(0, v + bend), len = sqrtf(a*a + b*b);
    if (len > .001f) {
        a /= len;
        b /= len;
    } else {
        a = u >= v;
        b = 1 - a;
    }
    float radial = 1.f / fmaxf(.001f, sqrtf(x*x + y*y));
    a = copysignf(a, x) + x * radial;
    b = copysignf(b, y) + y * radial;
    shift /= fmaxf(.001f, sqrtf(a*a + b*b));
    x = fmaxf(0, fminf(w-1, i - shift*a));
    y = fmaxf(0, fminf(h-1, j - shift*b));
    int col = (int)x, row = (int)y;
    unsigned wx = (unsigned)((x - col) * 256 + .5f), wy = (unsigned)((y - row) * 256 + .5f);
    p += row * stride + col;
    int right = col+1 < w, below = row+1 < h ? stride : 0;
    return lerp(lerp(p[0], p[right], wx), lerp(p[below], p[below+right], wx), wy);
}

static void refraction(void) {
    const float depths[] = {.03f, .1f, .2f, .45f};
    for (int n = 0; n < 80; ++n) {
        int w = 1 + n * 113 % 347, h = 1 + n * 43 % 137;
        int pad = n % 5, stride = w + 2 * pad;
        struct grid g = {.width = stride, .height = h + 2 * pad, .dock = {pad, pad, w, h}};
        float radius = (n % 7) * 13.125f, depth = depths[n % 4];
        assert(launcher_glass(&g, src, dst, radius, depth, 0));
        for (int j = -pad; j < h+pad; ++j)
            for (int i = -pad; i < w+pad; ++i) {
                int k = (j+pad)*stride + i+pad;
                uint32_t expected = i < 0 || i >= w || j < 0 || j >= h ? src[k] :
                    reference(src + pad*(stride+1), stride, w, h, i, j, radius, depth);
                assert(dst[k] == expected);
                ++checked;
            }
    }
}

static uint64_t now(void) {
    struct timespec t;
    assert(!clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t));
    return (uint64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}

static void lens(int w, int h, int pad, int mode, int n, bool folder, bool bench) {
    int style[] = {mode, 72, 65, 50, 16, 28, 3, 2, 22, 0, 9, 4, 4, 45, 50, 0, 63, 0, 0};
    assert(w*h <= MAX_PIXELS);
    if (mode == LAUNCHER_GLASS) style[2] = 10;
    if (folder) {
        const int preset[] = {2,92,8,50,77,71,42,78,65,60,72,68,35,45,68,0,63,0,0};
        memcpy(style, preset, sizeof preset);
    }
    if (n) {
        style[2] = n % 3 ? n * 83 % 101 : -1;
        style[3] = n * 47 % 101;
        style[4] = n * 17 % 101;
        style[6] = n % 4 ? n * 23 % 101 : 0;
        style[9] = style[11] = style[12] = n * 29 % 101;
        if (n % 7 == 0) style[15] = 41;
    }
#ifdef MEASURE_SCRATCH
    scratch_bytes = 0;
#endif
    uint64_t times[RUNS];
    for (int run = bench ? -2 : 0; run < (bench ? RUNS : 1); ++run) {
        src[(n+run+2) % (w*h)] ^= 0x0071c5de;
        uint64_t start = now();
        assert(paint_lens(src, dst, w, h, pad, (h-2*pad)*(folder ? .1f : .5f), .2f, 1.875f, style));
        uint64_t elapsed = now() - start;
        if (run < 0) continue;
        int j = run;
        while (j && times[j-1] > elapsed) {
            times[j] = times[j-1];
            --j;
        }
        times[j] = elapsed;
    }
    if (bench) fprintf(stderr, "mode %d, %dx%d, median %.3f ms thread CPU\n",
                       mode, w, h, times[RUNS/2] * 1e-6);
#ifdef MEASURE_SCRATCH
    if (bench) fprintf(stderr, "scratch %zu bytes\n", scratch_bytes);
#endif
    assert(fwrite(dst, sizeof *dst, w*h, stdout) == (size_t)(w*h));
    checked += w*h;
}

int main(int argc, char **argv) {
    bool bench = argc == 2 && !strcmp(argv[1], "--bench");
    for (unsigned i = 0; i < MAX_PIXELS; ++i) src[i] = i * 0x768309dbu ^ (i >> 2);
    if (!bench) refraction();
    for (unsigned i = 0; i < MAX_PIXELS; ++i) src[i] |= 0xff000000u;
    lens(516, 142, 14, 2, 0, false, bench);
    lens(516, 142, 14, 7, 0, false, bench);
    lens(319, 329, 13, 2, 0, true, bench);
    lens(313, 341, 11, 2, 3, true, bench);
    if (!bench) {
        for (int n = 1; n <= 32; ++n)
            lens(193 + n * 73 % 544, 23 + n * 29 % 148, n % 10, 1 + n % 7, n, false, false);
        fprintf(stderr, "%zu pixels checked or emitted\n", checked);
    }
    return 0;
}
