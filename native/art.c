// SPDX-License-Identifier: GPL-3.0-only
#include "glass/mobile.h"
#include "glass/software_glass.h"
#include "gnu23.h"
#include "home.h"
#include "launcher_glass.h"
#include "box.h"
#include <math.h>
#ifdef COMPARE_GLASS
#include <assert.h>
#endif
#include <string.h>
#include <stdlib.h>

typedef struct {
    float r, g, b;
} rgb;
[[gnu::const]]
static float cap(float v) { return fminf(1, fmaxf(0, v)); }
[[gnu::const]]
static rgb lerp_unit(rgb a, rgb b, float t) {
    return (rgb){a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}
[[gnu::const]]
static rgb lerp(rgb a, rgb b, float t) { return lerp_unit(a, b, cap(t)); }
[[gnu::const]]
static unsigned channel(float c) { return (unsigned)(cap(c / 255) * 255 + .5f); }
[[gnu::const]]
static uint32_t pixel(rgb c, float grain) {
    return 0xff000000u | channel(c.r + grain) | (channel(c.g + grain) << 8) | (channel(c.b + grain) << 16);
}
// Original layered silk wallpaper. Cache the one-dimensional folds once per
// column. Their edges are kept in physical-pixel space for antialiasing.
static const rgb colors[][7] = {{{9, 18, 56},
                                 {56, 114, 187},
                                 {140, 239, 245},
                                 {17, 41, 112},
                                 {43, 161, 200},
                                 {10, 16, 50},
                                 {75, 101, 248}},
                                {{55, 20, 64},
                                 {197, 75, 101},
                                 {255, 195, 121},
                                 {128, 44, 95},
                                 {255, 111, 83},
                                 {37, 16, 58},
                                 {114, 67, 197}},
                                {{6, 36, 42},
                                 {21, 132, 128},
                                 {176, 228, 139},
                                 {13, 68, 71},
                                 {54, 170, 126},
                                 {6, 27, 44},
                                 {33, 94, 122}},
                                {{27, 17, 55},
                                 {117, 80, 191},
                                 {246, 158, 205},
                                 {67, 35, 118},
                                 {129, 105, 226},
                                 {19, 15, 51},
                                 {68, 62, 155}}};
// The near-black wallpaper is a collection of lit folds in normalized space.
// Cache curve heights per column, then raster in row order for linear writes.
static const rgb deep = {11, 11, 15}, mid = {29, 30, 42}, shine = {96, 101, 158}, pool = {62, 77, 114};
static const float shades[4] = {.04f, .16f, .45f, .1f};
#if (defined(__SSE2__) || defined(__aarch64__)) && !defined(GLASS_BENCH_REFERENCE)
#define NIGHT_SIMD
typedef float lanes [[gnu::vector_size(16)]];
typedef uint32_t words [[gnu::vector_size(16)]];
enum { FOLD_WIDTH = 4 };
#else
typedef float lanes[1];
enum { FOLD_WIDTH = 1 };
#endif
// Store a horizontal run of each curve together. Every scanline reuses
// the normalized x coordinates and reads each edge with one vector load.
struct fold {
    lanes u, edge[5];
};
// Jump to a band's first grain sample without generating or sharing the
// preceding samples. Composition of affine maps modulo 2^32 is exact.
[[gnu::const]]
static uint32_t skip_noise(uint32_t seed, uint32_t n) {
    uint32_t mul = 1664525u, add = 1013904223u;
    for (; n; n >>= 1) {
        if (n & 1)
            seed = seed * mul + add;
        add *= mul + 1u;
        mul *= mul;
    }
    return seed;
}
struct background {
    uint32_t *dst;
    int w, h, theme;
    const struct fold *folds;
};
static void night_rows(void *, int, int);
static void night(uint32_t *dst, int w, int h) {
    size_t groups = ((size_t)w + FOLD_WIDTH - 1) / FOLD_WIDTH;
    struct fold *table = malloc(sizeof(*table) * groups);
    if (!table) {
        for (int i = 0; i < w * h; i++)
            dst[i] = 0xff231b18;
        return;
    }
    for (int x = 0; x < w; x++) {
        float u = (x + .5f) / w;
        struct fold *group = table + x / FOLD_WIDTH;
        int i = x % FOLD_WIDTH;
        group->u[i] = u;
        group->edge[0][i] = u < .493f ? .309f * sqrtf(1 - u / .493f) : -.3f;
        group->edge[1][i] = .397f - .218f * u - .024f * sinf(2 * 3.1415926f * u);
        group->edge[2][i] = .462f - .036f * cosf(3.83f * u - .45f) - .024f * powf(u, 12);
        group->edge[3][i] = .829f - .285f * u - .045f * sinf(5.45f * u - .08f) - .061f * powf(u, 9);
        group->edge[4][i] = u > .51f ? 1 - .395f * powf((u - .51f) / .49f, 1.14f) : 2.f;
    }
    struct background job = {dst, w, h, 4, table};
    raster_compute(night_rows, &job, h, (size_t)w * 4);
    free(table);
}
#ifdef NIGHT_SIMD
// Four adjacent pixels, one lane per column. Keep the scalar operation order,
// including division and the original grain sequence. ARMv7 needs no NEON.
static inline lanes choose(words mask, lanes a, lanes b) {
    return (lanes)((mask & (words)a) | (~mask & (words)b));
}
static inline lanes splat(float x) {
    return (lanes){x, x, x, x};
}
static inline words night_channel(lanes c) {
    // Every channel is in [11, 158] before grain (at most 2.304).
    lanes v = c / 255.f;
    return __builtin_convertvector(v * 255.f + .5f, words);
}

[[gnu::hot, gnu::always_inline]]
static inline words night_four(const struct fold *group, float v, lanes grain) {
    lanes u = group->u;
    lanes t = .25f + .48f * u;
    lanes r = deep.r + (mid.r - deep.r) * t, g = deep.g + (mid.g - deep.g) * t,
          b = deep.b + (mid.b - deep.b) * t;
    lanes light = {};
    for (int i = 0; i < 5; i++) {
        lanes dist = (v - group->edge[i]) * 2340.f;
        words mask = (words)(dist >= 0);
        lanes q = dist * choose(mask, splat(.018f), splat(.006f));
        lanes denom = 1.f + q * q;
        if (i < 4) {
            rgb base = lerp_unit(deep, mid, shades[i]);
            r = choose(mask, splat(base.r), r);
            g = choose(mask, splat(base.g), g);
            b = choose(mask, splat(base.b), b);
        } else {
            lanes f = u * .9f, k = .15f + .67f / denom;
            lanes pr = deep.r + (pool.r - deep.r) * f, pg = deep.g + (pool.g - deep.g) * f,
                  pb = deep.b + (pool.b - deep.b) * f;
            r = choose(mask, pr + (pool.r - pr) * k, r);
            g = choose(mask, pg + (pool.g - pg) * k, g);
            b = choose(mask, pb + (pool.b - pb) * k, b);
        }
        light += (i == 2 ? .85f : i == 0 ? .46f : .72f) / (1.f + dist * dist * .15f);
        lanes glow = choose(mask, splat(.057f), splat(.17f)) / denom;
        r += (shine.r - r) * glow;
        g += (shine.g - g) * glow;
        b += (shine.b - b) * glow;
    }
    light = choose((words)(light > 1), splat(1), light);
    return 0xff000000u | night_channel(r + (shine.r - r) * light + grain)
        | (night_channel(g + (shine.g - g) * light + grain) << 8)
        | (night_channel(b + (shine.b - b) * light + grain) << 16);
}
[[gnu::hot, gnu::always_inline]]
static inline void night_eight(const struct fold *g0, const struct fold *g1, float v,
                               lanes grain0, lanes grain1, words *out0, words *out1) {
    lanes u0 = g0->u, u1 = g1->u;
    lanes t0 = .25f + .48f * u0, t1 = .25f + .48f * u1;
    lanes r0 = deep.r + (mid.r - deep.r) * t0, g0c = deep.g + (mid.g - deep.g) * t0,
          b0 = deep.b + (mid.b - deep.b) * t0;
    lanes r1 = deep.r + (mid.r - deep.r) * t1, g1c = deep.g + (mid.g - deep.g) * t1,
          b1 = deep.b + (mid.b - deep.b) * t1;
    lanes light0 = {}, light1 = {};
    for (int i = 0; i < 5; i++) {
        lanes dist0 = (v - g0->edge[i]) * 2340.f, dist1 = (v - g1->edge[i]) * 2340.f;
        words mask0 = (words)(dist0 >= 0), mask1 = (words)(dist1 >= 0);
        lanes q0 = dist0 * choose(mask0, splat(.018f), splat(.006f));
        lanes q1 = dist1 * choose(mask1, splat(.018f), splat(.006f));
        lanes denom0 = 1.f + q0 * q0, denom1 = 1.f + q1 * q1;
        if (i < 4) {
            rgb base = lerp_unit(deep, mid, shades[i]);
            lanes br = splat(base.r), bg = splat(base.g), bb = splat(base.b);
            r0 = choose(mask0, br, r0);
            g0c = choose(mask0, bg, g0c);
            b0 = choose(mask0, bb, b0);
            r1 = choose(mask1, br, r1);
            g1c = choose(mask1, bg, g1c);
            b1 = choose(mask1, bb, b1);
        } else {
            lanes f0 = u0 * .9f, k0 = .15f + .67f / denom0;
            lanes pr0 = deep.r + (pool.r - deep.r) * f0, pg0 = deep.g + (pool.g - deep.g) * f0,
                  pb0 = deep.b + (pool.b - deep.b) * f0;
            lanes f1 = u1 * .9f, k1 = .15f + .67f / denom1;
            lanes pr1 = deep.r + (pool.r - deep.r) * f1, pg1 = deep.g + (pool.g - deep.g) * f1,
                  pb1 = deep.b + (pool.b - deep.b) * f1;
            r0 = choose(mask0, pr0 + (pool.r - pr0) * k0, r0);
            g0c = choose(mask0, pg0 + (pool.g - pg0) * k0, g0c);
            b0 = choose(mask0, pb0 + (pool.b - pb0) * k0, b0);
            r1 = choose(mask1, pr1 + (pool.r - pr1) * k1, r1);
            g1c = choose(mask1, pg1 + (pool.g - pg1) * k1, g1c);
            b1 = choose(mask1, pb1 + (pool.b - pb1) * k1, b1);
        }
        float rw = i == 2 ? .85f : i == 0 ? .46f : .72f;
        light0 += rw / (1.f + dist0 * dist0 * .15f);
        light1 += rw / (1.f + dist1 * dist1 * .15f);
        lanes glow0 = choose(mask0, splat(.057f), splat(.17f)) / denom0;
        lanes glow1 = choose(mask1, splat(.057f), splat(.17f)) / denom1;
        r0 += (shine.r - r0) * glow0;
        g0c += (shine.g - g0c) * glow0;
        b0 += (shine.b - b0) * glow0;
        r1 += (shine.r - r1) * glow1;
        g1c += (shine.g - g1c) * glow1;
        b1 += (shine.b - b1) * glow1;
    }
    light0 = choose((words)(light0 > 1), splat(1), light0);
    light1 = choose((words)(light1 > 1), splat(1), light1);
    *out0 = 0xff000000u | night_channel(r0 + (shine.r - r0) * light0 + grain0)
        | (night_channel(g0c + (shine.g - g0c) * light0 + grain0) << 8)
        | (night_channel(b0 + (shine.b - b0) * light0 + grain0) << 16);
    *out1 = 0xff000000u | night_channel(r1 + (shine.r - r1) * light1 + grain1)
        | (night_channel(g1c + (shine.g - g1c) * light1 + grain1) << 8)
        | (night_channel(b1 + (shine.b - b1) * light1 + grain1) << 16);
}
#endif
static void night_rows(void *data, int first, int end) {
    struct background *job = data;
    uint32_t *dst = job->dst;
    int w = job->w, h = job->h;
    const struct fold *table = job->folds;
    uint32_t seed = skip_noise(321, (uint32_t)first * w);
    for (int y = first; y < end; y++) {
        int x = 0;
        float v = (y + .5f) / h;
#ifdef NIGHT_SIMD
#ifdef COMPARE_GLASS
        uint32_t start_seed = seed;
#endif
        for (; x + 8 <= w; x += 8) {
            lanes grain0, grain1;
            for (int i = 0; i < 4; i++) {
                seed = seed * 1664525u + 1013904223u;
                grain0[i] = ((int)(seed >> 24) - 128) * .018f;
            }
            for (int i = 0; i < 4; i++) {
                seed = seed * 1664525u + 1013904223u;
                grain1[i] = ((int)(seed >> 24) - 128) * .018f;
            }
            words p0, p1;
            const struct fold *fg = table + x / FOLD_WIDTH;
            night_eight(fg, fg + 1, v, grain0, grain1, &p0, &p1);
            memcpy(dst + (size_t)y * w + x, &p0, sizeof p0);
            memcpy(dst + (size_t)y * w + x + 4, &p1, sizeof p1);
        }
        for (; x + 4 <= w; x += 4) {
            lanes grain;
            for (int i = 0; i < 4; i++) {
                seed = seed * 1664525u + 1013904223u;
                grain[i] = ((int)(seed >> 24) - 128) * .018f;
            }
            words pixels = night_four(table + x / FOLD_WIDTH, v, grain);
            memcpy(dst + (size_t)y * w + x, &pixels, sizeof pixels);
        }
#ifdef COMPARE_GLASS
        // Replay this row with scalar arithmetic, including the grain.
        int vector_end = x;
        x = 0;
        seed = start_seed;
#endif
#endif
        for (; x < w; x++) {
            const struct fold *group = table + x / FOLD_WIDTH;
            int lane = x % FOLD_WIDTH;
            float u = group->u[lane];
            rgb base = lerp_unit(deep, mid, .25f + .48f * u);
            float light = 0;
            for (int i = 0; i < 5; i++) {
                float dist = (v - group->edge[i][lane]) * 2340;
                float q = dist * (dist < 0 ? .006f : .018f);
                if (dist >= 0) {
                    base = i < 4 ? lerp_unit(deep, mid, shades[i])
                                 : lerp_unit(lerp_unit(deep, pool, u * .9f), pool, .15f + .67f / (1 + q * q));
                }
                float ridge = (i == 2 ? .85f : i == 0 ? .46f : .72f) / (1 + dist * dist * .15f);
                light += ridge;
                base = lerp_unit(base, shine, (dist < 0 ? .17f : .057f) / (1 + q * q));
            }
            seed = seed * 1664525 + 1013904223;
            uint32_t px = pixel(lerp(base, shine, light), ((int)(seed >> 24) - 128) * .018f);
#if defined(NIGHT_SIMD) && defined(COMPARE_GLASS)
            if (x < vector_end) assert(dst[(size_t)y * w + x] == px);
#endif
            dst[(size_t)y * w + x] = px;
        }
    }
}
static void silk_cols(void *data, int first, int end) {
    struct background *job = data;
    uint32_t *dst = job->dst;
    int w = job->w, h = job->h, theme = job->theme;
    const rgb *p = colors[(unsigned)theme % 4];
    uint32_t rng = skip_noise(8213, (uint32_t)first * h);
    for (int x = first; x < end; x++) {
        float u = (x + .5f) / w;
        float k1 = .33f + .135f * sinf(3.9f * u + .6f);
        float k2 = .50f + .13f * cosf(3.9f * u - .25f);
        float k3 = .68f + .12f * cosf(4.01f * u - 1.5f);
        float k4 = .83f + .105f * cosf(4.6f * u - 1.9f);
        for (int y = 0; y < h; y++) {
            float v = (y + .5f) / h, a = v - k1, b = v - k2, c = v - k3, d = v - k4;
            rgb z = lerp(p[0], p[1], .18f + .85f * u + v * .37f);
            z = lerp(z, p[2], .74f / (1 + 42 * a * a + 4 * (u - .8f) * (u - .8f)));
            rgb f = lerp(p[3], p[4], .92f / (1 + 90 * a * a) + .21f * (1 - u));
            f = lerp(f, p[2], .40f / (1 + 9000 * a * a));
            z = lerp(z, f, a * h + .5f);
            f = lerp(p[5], p[6], .75f / (1 + 95 * b * b) + .15f * u);
            f = lerp(f, p[2], .50f / (1 + 900 * b * b));
            z = lerp(z, f, b * h + .5f);
            f = lerp(p[3], p[4], (.3f + .62f * u) / (1 + 140 * c * c));
            f = lerp(f, p[2], .3f / (1 + 8000 * c * c));
            z = lerp(z, f, c * h + .5f);
            z = lerp(z, lerp(p[5], p[6], (.72f - .4f * u) / (1 + 120 * d * d)), d * h + .5f);
            z = lerp(z, p[0], .15f + .24f * cap((.23f - v) * 6));
            rng = 1664525u * rng + 1013904223u;
            dst[(size_t)y * w + x] = pixel(z, ((int)(rng >> 24) - 128) * .013f);
        }
    }
}
void paint_art(uint32_t *dst, int w, int h, int theme) {
    if (theme == 4) {
        night(dst, w, h);
        return;
    }
    struct background job = {dst, w, h, theme, nullptr};
    raster_compute(silk_cols, &job, w, (size_t)h * 4);
}
// Based on Pear Music native/vk.c's default material. Pear uses RGBA
// memory order, which is also the AndroidBitmap RGBA_8888 byte order.
static const struct glass_optics standard = {.refraction = .5f,
                                             .dispersion = -1,
                                             .specular = 1.45f,
                                             .fresnel = 1.15f,
                                             .key_x = -.48f,
                                             .key_y = -.877f,
                                             .saturation = 1.1f,
                                             .outer_catch = -1,
                                             .shadow = .55f,
                                             .caustic = .46f,
                                             .rim_width = 1,
                                             .magnify = .056f,
                                             .kf_m0 = {.97120714f, -.16421387f, -.016494242f, .12749985f},
                                             .kf_m1 = {-.048786223f, .85587746f, -.016592238f, .12749985f},
                                             .kf_m2 = {-.048844453f, -.1640854f, 1.0034289f, .12749985f},
                                             .kf_lobe0 = {1, .17364818f, 0, .75f},
                                             .kf_lobe1 = {1.15f, .6156615f, 11.333333f, 0}};
static float curve(int amount, float high) {
    return amount <= 50 ? amount * .02f : 1 + (amount - 50) * high;
}
static struct lens pane(struct rect r, float radius, float d, float bevel) {
    return (struct lens){r.x + r.w * .5f,
                         r.y + r.h * .5f,
                         r.w * .5f,
                         r.h * .5f,
                         radius,
                         fminf(d * 15, fminf(r.w, r.h) * .20f) * bevel,
                         .95f,
                         1};
}
struct composite {
    struct software_glass *field;
    uint32_t *dst;
    const uint32_t *bg;
    unsigned width;
};
static void composite_rows(void *data, int first, int end) {
    struct composite *j = data;
    glass_span(j->field, j->dst, nullptr, j->bg, (size_t)first * j->width, (size_t)(end - first) * j->width,
               false);
}
static void pear_options(const int *p, float d, struct glass_material *material, struct glass_optics *o) {
    struct glass_material m = glass_material(p[0], p[2], p[1], (unsigned)fmaxf(1, roundf(d)));
    if (p[2] < 0)
        m.dock_softness = m.softness = 0;
    struct glass_optics optics = standard;
    optics.refraction = curve(p[4], .036f);
    optics.dispersion = p[6] * .0095f;
    // The mobile rim is already stroked inside the rounded outline. Confine
    // the reflected lobe to the same band even on high-intensity presets.
    optics.specular = .20f * curve(p[7], .036f);
    optics.rim_width = .5f + p[8] * .01f;
    optics.caustic = p[9] * .0004f;
    optics.fresnel = .35f * curve(p[10], .04f);
    optics.outer_catch = p[11] * .01f;
    optics.shadow = p[12] * .01f;
    optics.saturation = curve(p[14], .032f);
    optics.magnify = p[15] * .0014f;
    float theta = p[16] * .062831853f;
    optics.key_x = cosf(theta);
    optics.key_y = sinf(theta);
    *material = m;
    *o = optics;
}

struct library_mix library_mix(const int *p, uint32_t fill) {
    // An alpha-200 wallpaper followed by the card fill. Factor the two
    // source-over operations into one texture with constant coverage.
    unsigned a = (fill >> 24) * (unsigned)p[13] / 45;
    if (a > 245) a = 245;
    unsigned total = a * 255 + (255 - a) * 200;
    struct glass_material m = glass_material(p[0], p[2], p[1], 1);
    // Fold the linear part of software_glass tint() into the same coating.
    // The blur weight is normalized by the light left after this coating.
    float s = p[2] < 0 ? 0 : m.softness, k = s * m.strength;
    float f = (float)(255 * a) / total, coat = f + (1 - f) * .09f * k;
    int blur = (int)lroundf(255 * k * (1 - .09f * s) / (1 - .09f * k));
    uint32_t tint = (uint32_t)lroundf(255 * coat) << 24;
    const float light[] = {.06f, .05f, .045f}; // Android ARGB, low byte first
    if (coat > 0) {
        for (unsigned i = 0; i < 3; i++) {
            float c = (fill >> (8 * i)) & 255;
            float v = (f * c + (1 - f) * 255 * k * light[i]) / coat;
            tint |= (uint32_t)lroundf(v) << (8 * i);
        }
    }
    return (struct library_mix){blur, tint, (int)((total + 127) / 255)};
}

// Cosine-spaced samples keep most vertices in the curved band at the
// perimeter. All cards in a shelf share the same screen-space geometry.
float library_mesh(int side, float radius, float density, const int *p, int divisions,
                   float *xy, float *uv, int16_t *triangles) {
    if (!p || !xy || !uv || !triangles || side < 2 || side > 8192 || !(density > 0 && density <= 16)
        || !(radius >= 0 && radius <= 8192) || divisions < 2 || divisions > 64
        || p[0] < 1 || p[0] > LAUNCHER_GLASS || p[1] <= 0)
        return -1;
    float grid[65];
    int pitch = divisions + 1, n = 0;
    // Preserve mirror symmetry at the steepest part of the fillet.
    for (int i = 0; i <= divisions / 2; ++i) {
        float x = i * 2 == divisions ? 0 : side * .5f * cosf(3.14159265f * i / divisions);
        grid[i] = -x;
        grid[divisions - i] = x;
    }
    for (int j = 0; j < pitch; ++j) {
        for (int i = 0; i < pitch; ++i) {
            int k = pitch * j + i;
            // Round the mesh itself. Map each corner square to a quarter
            // disk along its rays, leaving the rest of the grid unchanged.
            // This avoids eight hardware path clips on every scroll frame.
            float half = side * .5f, r = fminf(radius, half);
            float x = grid[i], y = grid[j];
            float ax = fabsf(x) - (half - r), ay = fabsf(y) - (half - r);
            if (ax > 0 && ay > 0) {
                float shrink = 1 - fmaxf(ax, ay) / sqrtf(ax * ax + ay * ay);
                x -= copysignf(ax * shrink, x);
                y -= copysignf(ay * shrink, y);
            }
            xy[2*k] = x + half;
            xy[2*k+1] = y + half;
            if (p[0] == LAUNCHER_GLASS && k <= (pitch * pitch - 1) / 2)
                launcher_ray(side, radius, x + half, y + half, &uv[2*k], &uv[2*k+1]);
            if (i && j) {
                triangles[n++] = k - pitch - 1;
                triangles[n++] = k - pitch;
                triangles[n++] = k;
                triangles[n++] = k;
                triangles[n++] = k - 1;
                triangles[n++] = k - pitch - 1;
            }
        }
    }
    if (p[0] == LAUNCHER_GLASS) {
        // Mirror the samples as well. A subpixel rounding error at the
        // outer boundary is amplified by the near-vertical arc there.
        for (int i = 0; i < pitch * pitch / 2; i++) {
            int k = pitch * pitch - 1 - i;
            uv[2*k] = side - uv[2*i];
            uv[2*k+1] = side - uv[2*i+1];
        }
        return 0;
    }
    struct glass_material material;
    struct glass_optics optics;
    pear_options(p, density, &material, &optics);
    struct lens l = pane((struct rect){0, 0, side, side}, radius * (.30f + p[3] * .014f),
                         density, .35f + p[5] * .014f);
    glass_rays(&material, &optics, l, xy, uv, pitch * pitch);
    return material.softness * material.strength;
}

static bool compose_glass(const struct grid *g, const uint32_t *bg, uint32_t *dst, const int *p,
                          bool widgets, float radius, float depth) {
    unsigned w = g->width, h = g->height;
    if (!w || !h || w > 8192 || h > 8192 || (size_t)w * h > 4000000)
        return false;
    float d = g->scale;
    if (p[0] == 0 || p[1] == 0)
        return false;
    if (p[0] == LAUNCHER_GLASS)
        return launcher_glass(g, bg, dst, radius, depth, p[2]);
    struct glass_material m;
    struct glass_optics optics;
    pear_options(p, d, &m, &optics);
    float bevel = .35f + p[5] * .014f;
    float roundness = .30f + p[3] * .014f;
    struct lens panes[4] = {pane(g->dock, fminf(g->dock.h, g->dock.w) * .35f * roundness, d, bevel),
                            pane(g->search, g->search.h * .5f * roundness, d, bevel)};
    if (p[18])
        panes[1].opacity = 0;
    int count = 2;
    if (widgets && (g->widgets & LEFT_WIDGET))
        panes[count++] = pane(g->clock, fminf(g->clock.w, g->clock.h) * .19f * roundness, d, bevel);
    if (widgets && (g->widgets & RIGHT_WIDGET))
        panes[count++] = pane(g->month, fminf(g->month.w, g->month.h) * .19f * roundness, d, bevel);
    if (radius >= 0) {
        count = 1;
        panes[0] = pane(g->dock, radius * roundness, d, bevel);
        panes[0].depth = fminf(d * 15, fminf(g->dock.w, g->dock.h) * depth) * bevel;
    }
    // Refraction samples neighboring source pixels. For an in-place call,
    // finish the lighting field before writing any pixels back to the source.
    if (!dst) return false;
#ifdef GLASS_BENCH_REFERENCE
    bool direct = false;
#else
    bool direct = dst != bg;
#endif
    if (direct) {
        if (!glass_bake(dst, bg, w, h, &m, &optics, panes, count))
            return false;
#ifndef COMPARE_GLASS
        return true;
#endif
    }
    struct software_glass *cache = nullptr;
    struct software_glass *field = glass_prepare(&cache, bg, w, h, 1, &m, &optics, panes, count);
    if (!field) {
        glass_free(cache);
        return false;
    }
    if (!direct) {
        struct composite job = {field, dst, bg, w};
        raster_compute(composite_rows, &job, h, w * 4);
    }
#ifdef COMPARE_GLASS
    size_t pixels = (size_t)w * h;
    // Check both cached paths independently against the completed bake.
    uint32_t *overlay = calloc(pixels, sizeof *overlay), *reference = malloc(pixels * sizeof *reference);
    assert(overlay && reference);
    glass_span(field, reference, nullptr, bg, 0, pixels, false);
    assert(memcmp(reference, dst, pixels * sizeof *reference) == 0);
    glass_span(field, reference, overlay, bg, 0, pixels, false);
    assert(memcmp(reference, dst, pixels * sizeof *reference) == 0);
    free(reference);
    free(overlay);
#endif
    glass_free(cache);
    return true;
}

bool paint_lens(const uint32_t *bg, uint32_t *dst, int w, int h, int pad, float radius, float depth,
                float density, const int *settings) {
    if (!bg || !dst || w < 3 || h < 3 || pad < 0 || pad >= (w + 1) / 2 || pad >= (h + 1) / 2 ||
        !(density > 0) || !(radius >= 0) || !(depth > 0))
        return false;
    // Small independent surfaces run on the existing single optics executor.
    struct grid g = {
        .width = w, .height = h, .scale = density, .dock = {pad, pad, w - 2 * pad, h - 2 * pad}};
    return compose_glass(&g, bg, dst, settings, false, radius, depth);
}

// Triangular radius 30 with replicated edge pixels. The second difference
// of the triangle is [1, -2, 1], so each next output costs three samples.
// Pack three independent weighted sums into one unsigned word. The largest
// lane is 255 * 31^2 < 2^18. A negative first difference can borrow across
// lanes, but adding it back to the sum cancels the borrow modulo 2^64.
static inline uint64_t blur_rgb(uint32_t p) {
    return (p & 255u) | ((uint64_t)(p & 0xff00u) << 12) | ((uint64_t)(p & 0xff0000u) << 24);
}

static inline uint32_t blur_pixel(uint64_t sum) {
    uint32_t r = sum & 0x3ffffu, g = (sum >> 20) & 0x3ffffu, b = sum >> 40;
    // 139665 * 961 = 2^27 + 337. For a quotient at most 255,
    // the excess is less than one remainder step, so truncation is exact.
    return 0xff000000u | (uint32_t)(r * 139665ULL >> 27) |
           (uint32_t)(g * 139665ULL >> 27) << 8 | (uint32_t)(b * 139665ULL >> 27) << 16;
}

struct blur_job {
    uint32_t *pixels, *tmp;
    int w, h;
};

static void blur_rows(void *data, int first, int end) {
    const struct blur_job *job = data;
    int w = job->w;
    for (int y = first; y < end; ++y) {
        const uint32_t *src = job->pixels + y * w;
        uint32_t *dst = job->tmp + y * w;
        // The left half, including the center, is the repeated first pixel.
        // Logical index x stores sample x - 31, with 63 live entries.
        uint64_t ring[64];
        uint64_t base = blur_rgb(src[0]), sum = 496 * base, delta = -30ULL * base;
        for (int i = 0; i <= 31; ++i)
            ring[i] = base;
        for (int i = 1; i <= 30; ++i) {
            uint64_t v = blur_rgb(src[i < w ? i : w - 1]);
            ring[i + 31] = v;
            sum += (31 - i) * v;
            delta += v;
        }
        for (int x = 0; x < w; ++x) {
            dst[x] = blur_pixel(sum);
            uint64_t v = blur_rgb(src[x + 31 < w ? x + 31 : w - 1]);
            ring[(x + 62) & 63] = v;
            delta += v + ring[x & 63] - 2 * ring[(x + 31) & 63];
            sum += delta;
        }
    }
}

static void blur_columns(void *data, int first, int end) {
    const struct blur_job *job = data;
    int w = job->w, h = job->h;
    // Walk each row in short contiguous spans. Keep the accumulators in L1
    // and give the vectorizer independent columns instead of a recurrence.
    enum { SPAN = 128 };
    uint32_t sum[3][SPAN], delta[3][SPAN];
    for (int left = first; left < end; left += SPAN) {
        int n = end - left < SPAN ? end - left : SPAN;
        const uint32_t *src = job->tmp + left;
        for (int x = 0; x < n; ++x) {
            for (int k = 0; k < 3; ++k) {
                uint32_t base = (src[x] >> (8 * k)) & 255u;
                sum[k][x] = 496 * base;
                delta[k][x] = -30u * base;
            }
        }
        for (int i = 1; i <= 30; ++i) {
            const uint32_t *row = src + (i < h ? i : h - 1) * w;
            for (int x = 0; x < n; ++x) {
                for (int k = 0; k < 3; ++k) {
                    uint32_t v = (row[x] >> (8 * k)) & 255u;
                    sum[k][x] += (31 - i) * v;
                    delta[k][x] += v;
                }
            }
        }
        for (int y = 0; y < h; ++y) {
            const uint32_t *a = src + (y < 31 ? 0 : y - 31) * w;
            const uint32_t *b = src + y * w;
            const uint32_t *c = src + (y + 31 < h ? y + 31 : h - 1) * w;
            uint32_t *restrict dst = job->pixels + left + y * w;
            for (int x = 0; x < n; ++x) {
                uint32_t p = 0xff000000u;
                for (int k = 0; k < 3; ++k) {
                    int shift = 8 * k;
                    p |= (sum[k][x] / 961u) << shift;
                    delta[k][x] += ((a[x] >> shift) & 255u) + ((c[x] >> shift) & 255u)
                                   - 2 * ((b[x] >> shift) & 255u);
                    sum[k][x] += delta[k][x];
                }
                dst[x] = p;
            }
        }
    }
}

// Three boxes give sigma sqrt(r*(r+1)). Blur the reduced Home field
// before applying the lens, so its edge highlights stay sharp. This pass
// must not operate on shared wallpaper or widget bitmaps.
bool folder_blur(uint32_t *pixels, int w, int h, float density) {
    if (!pixels || w < 1 || h < 1 || w > 8192 || h > 8192 || (size_t)w * h > 90000 ||
        !(density > 0 && density <= 1)) return false;
    int radius = (int)fmaxf(1, floorf(12.f * density));
    struct area work = scratch_dense(box_bytes(w, h, radius));
    if (!work.base) return false;
    box_rgba(pixels, (uint32_t *)work.base, w, h, radius);
    scratch_free(&work);
    return true;
}

bool panel_blur(uint32_t *pixels, int w, int h) {
    if (!pixels || w <= 0 || h <= 0 || w > 8192 || h > 8192 || (size_t)w * h > 4000000)
        return false;
    struct area work = scratch_dense((size_t)w * h * sizeof(uint32_t));
    uint32_t *tmp = (uint32_t *)work.base;
    if (!tmp)
        return false;
    struct blur_job job = {pixels, tmp, w, h};
    // Skip worker creation for small panels. Each pass joins before the next reads its output.
    bool parallel = w * h >= 96000;
    if (parallel)
        start_tiles();
    raster_compute(blur_rows, &job, h, (size_t)w * sizeof *tmp);
    raster_compute(blur_columns, &job, w, (size_t)h * sizeof *tmp);
    if (parallel)
        stop_tiles();
    scratch_free(&work);
    return true;
}

bool paint_glass(const struct grid *g, const uint32_t *bg, uint32_t *dst, const int *settings,
                 bool widgets) {
    if (!settings[0] || !settings[1])
        return false;
    start_tiles();
    bool ok = compose_glass(g, bg, dst, settings, widgets, -1, 0);
    stop_tiles();
    return ok;
}
bool paint_scene(const struct grid *g, uint32_t *bg, uint32_t *dst, int palette, const int *settings) {
    start_tiles();
    if (palette >= 0)
        paint_art(bg, g->width, g->height, palette);
    bool ok = compose_glass(g, bg, dst, settings, g->widgets, -1, 0);
    stop_tiles();
    return ok;
}

// Find the largest empty central square while the worker already owns
// the rim's premultiplied pixels. Keep two texels for translation and
// bilinear filtering. Smaller holes cost more to clip than to blend.
int icon_rim_inset(const uint32_t *pixels, int edge) {
    if (!pixels || edge < 80 || edge > 512) return 0;
    int inset = 0;
    for (int y = 0; y < edge - inset; ++y) {
        const uint32_t *row = pixels + y * edge;
        for (int x = inset; x < edge - inset; ++x) {
            if (!row[x]) continue;
            int depth = x < edge - 1 - x ? x : edge - 1 - x;
            if (depth > y) depth = y;
            if (depth > edge - 1 - y) depth = edge - 1 - y;
            inset = depth + 1;
            if (inset + 2 > edge / 4) return 0;
            if (inset > y || inset >= edge - y) break;
        }
    }
    return inset + 2;
}

// One transparent edge shared across all shortcuts. Sample Pear's own
// material on a neutral card and extract just its edge lighting. Reusing the
// reflection keeps the icon center, including live clock hands, untouched.
bool paint_icon_rim(uint32_t *dst, int edge, float density, const int *style) {
    if (!dst || !style || edge < 2 || edge > 512 || !(density > 0 && density <= 16)
        || style[0] < 2 || style[0] > LAUNCHER_GLASS || style[1] <= 0)
        return false;
    float stroke = fmaxf(1, floorf(density));
    float r = .25f * (edge + stroke);
    if (style[0] == LAUNCHER_GLASS)
        return launcher_rim(dst, edge, edge, r, stroke, 0, false);

    int pad = (int)ceilf(5 * density), w = edge + 2 * pad;
    size_t pixels = (size_t)w * w;
    struct area work = scratch_new(pixels * sizeof(uint32_t) * 2);
    uint32_t *card = (uint32_t *)work.base;
    if (!card)
        return false;
    uint32_t *lit = card + pixels;
    for (size_t i = 0; i < pixels; i++)
        card[i] = 0xff303030u;
    // The artwork mask determines the corner shape even for a square dock.
    int options[19];
    for (int i = 0; i < 19; i++)
        options[i] = style[i];
    options[3] = 50;
    float width = fmaxf(1, density * (.5f + .01f * style[8]));
#ifdef GLASS_BENCH_REFERENCE
    bool ok = paint_lens(card, lit, w, w, pad, r, .2f, density, options);
#else
    struct glass_material m;
    struct glass_optics o;
    pear_options(options, density, &m, &o);
    struct lens l = pane((struct rect){pad, pad, edge, edge}, r * (.30f + 50 * .014f),
                         density, .35f + options[5] * .014f);
    glass_rim_samples(lit, card, w, pad, r, width, &m, &o, l);
    bool ok = true;
#ifdef COMPARE_GLASS
    uint32_t *reference = malloc(pixels * sizeof *reference);
    assert(reference && paint_lens(card, reference, w, w, pad, r, .2f, density, options));
    assert(reference[(w / 2) * w + w / 2] == lit[(w / 2) * w + w / 2]);
#endif
#endif
    if (ok) {
        float base = lit[(w / 2) * w + w / 2] & 255;
        float theta = style[16] * .062831853f, kx = cosf(theta), ky = sinf(theta);
        float half = edge * .5f;
        for (int y = 0; y < edge; y++) {
            float v = y + .5f - half, dy = half - fabsf(v);
            for (int x = 0; x < edge; x++) {
                float u = x + .5f - half, dx = half - fabsf(u);
                float d = dx < r && dy < r ? r - hypotf(r - dx, r - dy) : fminf(dx, dy);
                unsigned alpha = 0;
                if (d > -.5f && d < width + .5f) {
#if defined(COMPARE_GLASS) && !defined(GLASS_BENCH_REFERENCE)
                    assert(lit[(y + pad) * w + x + pad] == reference[(y + pad) * w + x + pad]);
#endif
                    float light = (lit[(y + pad) * w + x + pad] & 255) - base;
                    float dot = (u * kx + v * ky) / fmaxf(1, hypotf(u, v));
                    float shine = cap(fabsf(dot)) * (dot > 0 ? 1.f : .55f);
                    float strength = (10 + shine * (42 + .55f * style[7]) + .65f * fmaxf(light, 0));
                    alpha = (unsigned)lroundf(fminf(200, strength) * cap(style[1] * .01f) *
                                             cap(d + .5f) * cap(width + .5f - d));
                }
                dst[y * edge + x] = alpha * 0x01010101u;
            }
        }
    }
#if defined(COMPARE_GLASS) && !defined(GLASS_BENCH_REFERENCE)
    free(reference);
#endif
    scratch_free(&work);
    return ok;
}
