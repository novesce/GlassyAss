// SPDX-License-Identifier: GPL-3.0-only
// CPU counterpart to shaders/{blur,glass}.spvasm. The optical field is a
// function of the artwork, material and lens geometry, never of the ink.
// Cache it before compositing so even a single CPU can reuse it on scroll.
#include "software_glass.h"
#include "blend.h"
#include "mobile.h"
#include "../gnu23.h"
#include "../../generated/tuned_params.h"
#ifdef COMPARE_GLASS
#include <assert.h>
#endif
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#if defined(__aarch64__) && defined(__AARCH64EL__)
#include <arm_neon.h>
#elif defined(__SSE2__)
#include <emmintrin.h>
#endif

typedef float color [[gnu::vector_size(16)]];
typedef uint8_t bytes4 [[gnu::vector_size(4)]];
// Offline GCC sweep in tools/gfx/tune.py. The production ABI is unchanged.
#ifndef GA_STRIP
#define GA_STRIP 16
#endif
#ifndef GA_ROWS
#define GA_ROWS 32
#endif
enum { TW = 64, TH = GA_ROWS, LEVELS = 7, MAX_PANES = 32 };
enum { EMPTY, NEEDED, READY };
struct image {
    int w, h, cols, rows;
    uint32_t *pixels;
    unsigned char *tiles;
};
struct pane {
    struct lens lens;
    float radius, scaled, reach, blend_x, blend_y, softness;
    float bevel, bend, outer_h, outer_bend, catch, inset, flat;
    float opacity, transmission;
    color coat;
};
struct tile {
    uint32_t mask, next;
    uint64_t revision;
};
struct software_glass {
    struct area memory;
    struct image level[LEVELS];
    struct tile *tiles;
    int batch, halo, output_start;
    float *light[3];
    uint64_t generation, revision;
    struct glass_material m;
    struct glass_optics o;
    struct pane panes[MAX_PANES];
    unsigned count;
    float shadow_span, dispersion;
    bool specular;
};

[[gnu::const, gnu::always_inline]]
static inline float lo(float a, float b) { return a < b ? a : b; }
[[gnu::const, gnu::always_inline]]
static inline float hi(float a, float b) { return a > b ? a : b; }
[[gnu::const, gnu::always_inline]]
static inline float sat(float v) { return lo(hi(v, 0.f), 1.f); }
[[gnu::const, gnu::always_inline]]
static inline float mix(float a, float b, float t) { return a + (b - a) * t; }
[[gnu::const, gnu::always_inline]]
static inline color blend(color a, color b, float t) { return a + (b - a) * t; }
[[gnu::const, gnu::always_inline]]
static inline float luma(color c) {
    return .2125999927520752f * c[0] + .7152000069618225f * c[1] + .0722000002861023f * c[2];
}
static inline float square(float x) { return x * x; }
static inline color portable_unpack(uint32_t p) {
    bytes4 v;
    memcpy(&v, &p, sizeof v);
    return __builtin_convertvector(v, color) * (1.f / 255.f);
}
static inline uint32_t portable_pack(color c) {
    // Vulkan stores the intermediate levels in UNORM8, including rounding
    // at each level. All filter weights are nonnegative and sum to one.
    bytes4 v = __builtin_convertvector(c * 255.f + .5f, bytes4);
    uint32_t p;
    memcpy(&p, &v, sizeof p);
    return p;
}
// GCC scalarizes the four-byte convertvector on ARM64. Widen once per
// sample and use a single four-lane conversion. No overread on the last
// texel of a page. ARMv7 keeps the portable path (NEON is optional there).
[[gnu::const, gnu::always_inline]]
static inline color expand_rgba(uint32_t p) {
#if defined(__aarch64__) && defined(__AARCH64EL__)
    uint16x8_t pairs = vmovl_u8(vreinterpret_u8_u32(vdup_n_u32(p)));
    return vcvtq_f32_u32(vmovl_u16(vget_low_u16(pairs))) * (1.f / 255.f);
#elif defined(__SSE2__)
    __m128i zero = _mm_setzero_si128();
    __m128i pairs = _mm_unpacklo_epi8(_mm_cvtsi32_si128((int)p), zero);
    return _mm_cvtepi32_ps(_mm_unpacklo_epi16(pairs, zero)) * (1.f / 255.f);
#else
    return portable_unpack(p);
#endif
}
[[gnu::const, gnu::always_inline]]
static inline uint32_t narrow_rgba(color c) {
#if defined(__aarch64__) && defined(__AARCH64EL__)
    uint16x4_t halves = vmovn_u32(vcvtq_u32_f32(c * 255.f + .5f));
    return vget_lane_u32(vreinterpret_u32_u8(vmovn_u16(vcombine_u16(halves, halves))), 0);
#elif defined(__SSE2__)
    __m128i v = _mm_cvttps_epi32(c * 255.f + .5f);
    __m128i halves = _mm_packs_epi32(v, v);
    return (uint32_t)_mm_cvtsi128_si32(_mm_packus_epi16(halves, halves));
#else
    return portable_pack(c);
#endif
}
static inline color unpack(uint32_t p) {
#if defined(GLASS_BENCH_REFERENCE) || defined(COMPARE_GLASS)
    return portable_unpack(p);
#else
    return expand_rgba(p);
#endif
}
static inline uint32_t pack(color c) {
#if defined(GLASS_BENCH_REFERENCE) || defined(COMPARE_GLASS)
    return portable_pack(c);
#else
    return narrow_rgba(c);
#endif
}
// Both subtexel and channel values are in [0, 256]. Binary32 spacing
// at 2^23 is one, so adding the bias rounds once in the current mode.
// Subtraction is exact. Avoid a libm call per coordinate on ARMv7.
[[gnu::const, gnu::always_inline]]
static inline float round_grid(float x) {
#if FLT_RADIX == 2 && FLT_MANT_DIG == 24 && FLT_EVAL_METHOD == 0 && \
    !defined(__FAST_MATH__) && !defined(GLASS_BENCH_REFERENCE)
    float rounded = (x + 0x1p23f) - 0x1p23f;
#ifdef COMPARE_GLASS
    assert(rounded == nearbyintf(x));
#endif
    return rounded;
#else
    return nearbyintf(x);
#endif
}
struct coord {
    int a, b;
    float frac;
};
[[gnu::const, gnu::always_inline]]
static inline struct coord coord(float uv, int n) {
    float p = lo(hi(uv * n - .5f, 0.f), n - 1.f);
    int a = (int)p;
    // Match the 8-bit subtexel grid measured against the Vulkan snapshots.
    return (struct coord){a, gnu_min(a + 1, n - 1), round_grid((p - a) * 256.f) / 256.f};
}
static inline color bilinear(const struct image *im, struct coord x, struct coord y) {
    const uint32_t *a = im->pixels + y.a * im->w, *b = im->pixels + y.b * im->w;
    return blend(blend(unpack(a[x.a]), unpack(a[x.b]), x.frac), blend(unpack(b[x.a]), unpack(b[x.b]), x.frac),
                 y.frac);
}
static inline color sample(const struct image *im, float u, float v) {
    return bilinear(im, coord(u, im->w), coord(v, im->h));
}

// Request only tiles that can feed the final lenses. Propagate the filter
// support backwards through the pyramid, then evaluate in dependency order.
static void need(struct image *im, int left, int top, int right, int bottom) {
    int x0 = gnu_max(left, 0) / TW, y0 = gnu_max(top, 0) / TH;
    int x1 = (gnu_min(right, im->w) + TW - 1) / TW, y1 = (gnu_min(bottom, im->h) + TH - 1) / TH;
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++) {
            unsigned char *t = im->tiles + y * im->cols + x;
            if (*t == EMPTY) *t = NEEDED;
        }
}
static void dependencies(struct image *src, const struct image *dst) {
    // The largest axial tap is four source texels away. Include its
    // bilinear neighbour and round the requested support outwards.
    for (int y = 0; y < dst->rows; y++)
        for (int x = 0; x < dst->cols; x++)
            if (dst->tiles[y * dst->cols + x] == NEEDED)
                need(src, x * TW * src->w / dst->w - 5, y * TH * src->h / dst->h - 5,
                     (x + 1) * TW * src->w / dst->w + 6, (y + 1) * TH * src->h / dst->h + 6);
}
struct blur_pass {
    struct image *src, *dst;
    float spread;
    bool up;
};
static inline void taps(struct coord c[5], int x, int n, int src, float step, bool up) {
    float uv = (x + .5f) / n;
    c[1] = coord(uv - step, src);
    c[3] = coord(uv + step, src);
    if (up) {
        c[0] = coord(uv - 2 * step, src);
        c[2] = coord(uv, src);
        c[4] = coord(uv + 2 * step, src);
    }
}
#ifndef GLASS_BENCH_REFERENCE
// Each output would independently unpack 52 RGBA values.
// Cache the five horizontal interpolants per source row in L1. Keep the
// vertical arithmetic, rounding and addition tree identical to bilinear().
[[gnu::pure, gnu::always_inline]]
static inline color vertical(color stripe[][5], int k, struct coord y) {
    return blend(stripe[y.a][k], stripe[y.b][k], y.frac);
}
[[gnu::hot]]
static void reconstruct(const struct image *src, struct image *dst, float step,
                        int x0, int end, int y0, int bottom) {
    struct coord rows[TH][5];
    int count = bottom - y0;
    if (count <= 0) return;
    for (int j = 0; j < count; j++)
        taps(rows[j], y0 + j, dst->h, src->h, (1.f / src->h) * step, true);
    int base = rows[0][0].a, span = rows[count - 1][4].b - base + 1;
    for (int j = 0; j < count; j++)
        for (int k = 0; k < 5; k++) {
            rows[j][k].a -= base;
            rows[j][k].b -= base;
        }
    // Both dimensions are ceil(dst / 2). The centers of TH consecutive
    // samples span at most TH / 2 source rows (also for an odd final
    // level). Allow four taps on each side, the bilinear neighbour,
    // and outward rounding. Keep columns on the same small stack frame.
    enum { source_rows = (TH + 1) / 2 + 11 };
    alignas(GA_ALIGNMENT) color stripe[source_rows][5];
#if GA_STRIP
    // A scan of neighbouring output columns repeatedly reads the same
    // packed texels. Widen each source texel once per strip. Store columns
    // together so a vertical walk hits consecutive cache lines. Each level
    // is ceil(dst/2); allow 8 halo texels, the neighbour and rounding.
    enum { capacity = GA_STRIP / 2 + 11 };
    alignas(GA_ALIGNMENT) color texels[capacity][source_rows];
    int left = 0;
#endif
    for (int x = x0; x < end; x++) {
        struct coord u[5];
        taps(u, x, dst->w, src->w, (1.f / src->w) * step, true);
#if GA_STRIP
        if ((x - x0) % GA_STRIP == 0) {
            left = u[0].a;
            struct coord last[5];
            taps(last, gnu_min(x + GA_STRIP, end) - 1, dst->w, src->w, (1.f / src->w) * step, true);
            int width = last[4].b - left + 1;
#ifdef COMPARE_GLASS
            assert(width <= capacity && span <= source_rows);
#endif
            for (int r = 0; r < span; r++) {
                const uint32_t *p = src->pixels + (base + r) * src->w + left;
                for (int i = 0; i < width; i++) texels[i][r] = expand_rgba(p[i]);
            }
        }
        for (int k = 0; k < 5; k++) {
            const color *a = texels[u[k].a - left], *b = texels[u[k].b - left];
            for (int r = 0; r < span; r++) stripe[r][k] = blend(a[r], b[r], u[k].frac);
        }
#else
        for (int r = 0; r < span; r++) {
            const uint32_t *p = src->pixels + (base + r) * src->w;
            for (int k = 0; k < 5; k++)
                stripe[r][k] = blend(expand_rgba(p[u[k].a]), expand_rgba(p[u[k].b]), u[k].frac);
        }
#endif
        for (int j = 0; j < count; j++) {
            const struct coord *v = rows[j];
            color diag = (vertical(stripe, 3, v[3]) + vertical(stripe, 1, v[1])) +
                         (vertical(stripe, 3, v[1]) + vertical(stripe, 1, v[3]));
            color axial = (vertical(stripe, 3, v[2]) + vertical(stripe, 1, v[2])) +
                          (vertical(stripe, 2, v[3]) + vertical(stripe, 2, v[1]));
            color far = (vertical(stripe, 4, v[2]) + vertical(stripe, 0, v[2])) +
                        (vertical(stripe, 2, v[4]) + vertical(stripe, 2, v[0]));
            color sum = vertical(stripe, 2, v[2]) * .10546875f + diag * .07708740234375f;
            sum += axial * .0902099609375f;
            sum += far * .05633544921875f;
            dst->pixels[(y0 + j) * dst->w + x] = narrow_rgba(sum);
        }
    }
}
#endif
#ifndef GLASS_BENCH_REFERENCE
// Exactly aligned RGBA blocks can be averaged as bytes widened to 10 bits.
// Keep the bias until after summing both rows. Two successive rounded
// half-adds would brighten some pixels. tests/blur.c bounds every pair sum.
#if defined(__SSE2__)
static inline __m128i sum_pairs(const uint32_t *a, const uint32_t *b) {
    __m128i top = _mm_loadu_si128((const __m128i_u *)a);
    __m128i bottom = _mm_loadu_si128((const __m128i_u *)b);
    __m128i mask = _mm_set1_epi16(255);
    __m128i rb = _mm_add_epi16(_mm_and_si128(top, mask), _mm_and_si128(bottom, mask));
    __m128i ga = _mm_add_epi16(_mm_srli_epi16(top, 8), _mm_srli_epi16(bottom, 8));
    __m128i lo = _mm_unpacklo_epi16(rb, ga), hi = _mm_unpackhi_epi16(rb, ga);
    return _mm_add_epi16(_mm_unpacklo_epi64(lo, hi), _mm_unpackhi_epi64(lo, hi));
}
#endif
// ARMv7 is built without a NEON requirement. Isolate alternate bytes
// into two 16-bit lanes, each with space for all four inputs and the bias.
static inline uint32_t average_word(uint32_t a,uint32_t b,uint32_t c,uint32_t d) {
    constexpr uint32_t mask = 0x00ff00ffu;
    constexpr uint32_t bias = 0x00020002u;
    uint32_t even = (a&mask) + (b&mask) + (c&mask) + (d&mask) + bias;
    uint32_t odd  = ((a>>8)&mask) + ((b>>8)&mask) + ((c>>8)&mask) + ((d>>8)&mask) + bias;
    return ((even>>2)&mask) | (((odd>>2)&mask)<<8);
}
[[gnu::always_inline]]
static inline void reduce_four(const uint32_t *a, const uint32_t *b, uint32_t *dst) {
#if defined(__aarch64__) && defined(__AARCH64EL__) && !defined(GA_TEST_SWAR)
    // Deinterleave adjacent pixels in the load. No alignment requirement.
    uint32x4x2_t top = vld2q_u32(a), bottom = vld2q_u32(b);
    uint8x16_t x = vreinterpretq_u8_u32(top.val[0]), y = vreinterpretq_u8_u32(top.val[1]);
    uint8x16_t u = vreinterpretq_u8_u32(bottom.val[0]), v = vreinterpretq_u8_u32(bottom.val[1]);
    uint16x8_t lo = vaddq_u16(vaddl_u8(vget_low_u8(x), vget_low_u8(y)),
                               vaddl_u8(vget_low_u8(u), vget_low_u8(v)));
    uint16x8_t hi = vaddq_u16(vaddl_high_u8(x, y), vaddl_high_u8(u, v));
    vst1q_u8((uint8_t *)dst, vrshrn_high_n_u16(vrshrn_n_u16(lo, 2), hi, 2));
#elif defined(__SSE2__) && !defined(GA_TEST_SWAR)
    __m128i bias = _mm_set1_epi16(2);
    __m128i lo = _mm_srli_epi16(_mm_add_epi16(sum_pairs(a, b), bias), 2);
    __m128i hi = _mm_srli_epi16(_mm_add_epi16(sum_pairs(a + 4, b + 4), bias), 2);
    _mm_storeu_si128((__m128i_u *)dst, _mm_packus_epi16(lo, hi));
#else
    for (int i=0; i<4; ++i)
        dst[i] = average_word(a[2*i],a[2*i+1],b[2*i],b[2*i+1]);
#endif
}
static inline bool exact_pair(const struct coord c[5], int at) {
    return c[1].a == at * 2 && c[3].a == at * 2 + 1 && c[1].frac == 0 && c[3].frac == 0;
}
// A half-resolution reduction often lands exactly on source texels.
// Test the quantized fractions, including at odd sizes. A weight rounded
// UP to one must still blend: a + (b-a) can differ from b by one ULP.
static inline color reduce_sample(const struct image *src, struct coord x, struct coord y) {
    const uint32_t *row = src->pixels + y.a * src->w;
    if (y.frac == 0) {
        color a = expand_rgba(row[x.a]);
        return x.frac == 0 ? a : blend(a, expand_rgba(row[x.b]), x.frac);
    }
    if (x.frac == 0)
        return blend(expand_rgba(row[x.a]), expand_rgba(src->pixels[y.b * src->w + x.a]), y.frac);
    return bilinear(src, x, y);
}
#endif
[[gnu::hot]]
static inline void filter_range(void *ctx, int first, int last, bool shortcuts) {
    const struct blur_pass *pass = ctx;
    struct image *src = pass->src, *dst = pass->dst;
    bool up = pass->up;
    float step = up ? pass->spread : .5f;
#ifdef GLASS_BENCH_REFERENCE
    (void)shortcuts;
#else
    // With two odd dimensions almost every sample is fractional. Keep
    // the branch-free four-tap path in that case.
    bool reduce = shortcuts && !up && (!(src->w & 1) || !(src->h & 1));
#endif
    for (int by = first; by < last; by++)
        for (int bx = 0; bx < dst->cols; bx++) {
            unsigned char *state = dst->tiles + by * dst->cols + bx;
            if (*state != NEEDED) continue;
            int x0 = bx * TW, end = gnu_min(x0 + TW, dst->w), bottom = gnu_min((by + 1) * TH, dst->h);
#ifndef GLASS_BENCH_REFERENCE
            bool cached = up && step >= 0 && step <= 2 && src->h <= (dst->h + 1) / 2 &&
                          src->w <= (dst->w + 1) / 2;
            if (cached) {
                reconstruct(src, dst, step, x0, end, by * TH, bottom);
#ifndef COMPARE_GLASS
                *state = READY;
                continue;
#endif
            }
#endif
            struct coord columns[TW][5];
            for (int x = x0; x < end; x++)
                taps(columns[x - x0], x, dst->w, src->w, (1.f / src->w) * step, up);
#ifndef GLASS_BENCH_REFERENCE
            // Only set a bit for four complete pairs. Never read the next
            // tile, a clamped border or a tap whose fraction rounded to one.
            static_assert(TW == 64);
            uint64_t exact = 0;
            if (reduce && src->w == 2 * dst->w && src->h == 2 * dst->h) {
                for (int x = x0; x < end; ++x)
                    exact |= (uint64_t)exact_pair(columns[x-x0], x) << (x-x0);
                exact &= exact >> 1;
                exact &= exact >> 2;
            }
#endif
            for (int y = by * TH; y < bottom; y++) {
                struct coord v[5] = {};
                taps(v, y, dst->h, src->h, (1.f / src->h) * step, up);
#ifndef GLASS_BENCH_REFERENCE
                uint64_t blocks = exact && exact_pair(v, y) ? exact : 0;
#ifndef COMPARE_GLASS
                // A full aligned span needs no per-block tests or tap loads.
                if (blocks == (UINT64_MAX >> 3)) {
                    const uint32_t *a = src->pixels + (2*y)*src->w + 2*x0;
                    uint32_t *q = dst->pixels + y*dst->w + x0;
                    for (int i=0; i<TW; i+=4, a+=8) reduce_four(a, a+src->w, q+i);
                    continue;
                }
#endif
#endif
                for (int x = x0; x < end; x++) {
#ifndef GLASS_BENCH_REFERENCE
                    if ((blocks >> (x-x0)) & 1) {
                        const uint32_t *a = src->pixels + (2*y)*src->w + 2*x;
                        uint32_t *q = dst->pixels + y*dst->w + x;
                        reduce_four(a, a + src->w, q);
#ifdef COMPARE_GLASS
                        for (int k = 0; k < 4; ++k) {
                            const struct coord *c = columns[x-x0+k];
                            color pair = bilinear(src,c[3],v[3]) + bilinear(src,c[1],v[1]);
                            color other = bilinear(src,c[3],v[1]) + bilinear(src,c[1],v[3]);
                            const uint32_t *b = a+src->w;
                            assert(q[k] == average_word(a[2*k],a[2*k+1],b[2*k],b[2*k+1]));
                            assert(q[k] == pack((pair + other)*.25f));
                        }
#endif
                        x += 3;
                        continue;
                    }
#endif
                    const struct coord *u = columns[x - x0];
#ifndef GLASS_BENCH_REFERENCE
                    if (reduce) {
                        color pair = reduce_sample(src, u[3], v[3]) + reduce_sample(src, u[1], v[1]);
                        color other = reduce_sample(src, u[3], v[1]) + reduce_sample(src, u[1], v[3]);
                        dst->pixels[y * dst->w + x] = narrow_rgba((pair + other) * .25f);
#ifndef COMPARE_GLASS
                        continue;
#endif
                    }
#endif
                    color diag = (bilinear(src, u[3], v[3]) + bilinear(src, u[1], v[1])) +
                                 (bilinear(src, u[3], v[1]) + bilinear(src, u[1], v[3]));
                    color sum = diag * .25f;
                    if (up) {
                        color axial = (bilinear(src, u[3], v[2]) + bilinear(src, u[1], v[2])) +
                                      (bilinear(src, u[2], v[3]) + bilinear(src, u[2], v[1]));
                        color far = (bilinear(src, u[4], v[2]) + bilinear(src, u[0], v[2])) +
                                    (bilinear(src, u[2], v[4]) + bilinear(src, u[2], v[0]));
                        sum = bilinear(src, u[2], v[2]) * .10546875f + diag * .07708740234375f;
                        sum += axial * .0902099609375f;
                        sum += far * .05633544921875f;
                    }
#if defined(COMPARE_GLASS) && !defined(GLASS_BENCH_REFERENCE)
                    if (reduce || cached) assert(dst->pixels[y * dst->w + x] == pack(sum));
#endif
                    dst->pixels[y * dst->w + x] = pack(sum);
                }
            }
            *state = READY;
        }
}

static void filter_tiles(void *ctx, int first, int last) {
    filter_range(ctx, first, last, true);
}

// Continuous corners, with per-axis interpolation to a circle for capsules.
static struct pane resolve(const struct software_glass *g, struct lens l) {
    const float scale = 1.5286649465560913f;
    float half = lo(l.hw, l.hh), r = lo(hi(l.corner, 0), half), inv = 1.f / hi(r, .0001f);
    float bx = sat((scale - l.hw * inv) * 1.891557216644287f),
          by = sat((scale - l.hh * inv) * 1.891557216644287f);
    bool wide = l.hw > 2 * l.hh, clear = g->m.look == 3;
    float bevel = lo(hi(l.depth, 1), hi(half, 1)), power = lo(hi(l.intensity * g->o.refraction, 0), 3.6f);
    float gain = clear ? 2.75f : wide ? 1.65f : 2.2f;
    float outer_h = hi(bevel * (wide ? .72f : .62f), 2 * g->m.scale);
    // Beyond this inset all position-dependent rim, bevel and shadow
    // terms have reached zero, even at the maximum optical settings.
    float wall = hi(6 * g->o.rim_width, g->o.kf_lobe1[0] * g->o.rim_width + g->o.kf_lobe1[3]);
    float inset = hi(hi(scale * r, wall * g->m.scale + 1), hi(bevel, outer_h)) + 1;
    float softness = wide ? g->m.dock_softness : g->m.softness;
    return (struct pane){.inset = inset,
                         .flat = hi(wall * g->m.scale + 1, hi(bevel, outer_h)) + 1,
                         .lens = l,
                         .radius = r,
                         .scaled = r * scale,
                         .reach = mix(r * scale, r, hi(bx, by)),
                         .blend_x = bx,
                         .blend_y = by,
                         .softness = softness,
                         .opacity = sat(l.opacity) * g->m.strength,
                         .transmission = fmaf(-.09f, softness, 1),
                         .coat = (color){.045f, .05f, .06f, 0} * softness,
                         .bevel = bevel,
                         .bend = lo(bevel * gain * power, half),
                         .outer_h = outer_h,
                         .outer_bend = lo(outer_h * (wide ? 1.15f : .85f) * power, half * .5f),
                         .catch = g->o.outer_catch >= 0     ? g->o.outer_catch
                                  : clear || g->m.look == 6 ? 0
                                  : wide                    ? .20f
                                                            : .42f};
}
static inline float distance_to_edge(const struct pane *p, float x, float y) {
    float side = hi(x, y);
    if (p->radius <= .00001f) return side;
    // At a half-pixel boundary even a few ULPs decide between the shadow
    // and the antialiased face. Preserve the shader's calculation there.
    if (side <= -p->scaled && p->blend_x == 0 && p->blend_y == 0) return side;
    float inv = 1.f / hi(p->scaled, .0001f);
    float u = hi((x + p->scaled) * inv, 0), v = hi((y + p->scaled) * inv, 0);
    float len = sqrtf(u * u + v * v);
#ifndef GLASS_BENCH_REFERENCE
    // On a straight edge t is zero, so the polynomial's denominator
    // is one. For v > u only blend_x survives. On the other axis keep
    // both blends unless disabled: mix(a, b, 1) can round differently.
    if (p->blend_x == 0 && ((u == 0 && v > 0) || (v == 0 && p->blend_y == 0))) {
        float curve = (len + 1) - 1;
        return lo(side + p->reach, 0) + p->scaled * (curve - 1);
    }
#endif
    float t = hi(u, v) > .00001f ? lo(u, v) / hi(hi(u, v), .0001f) : 0;
    float k = fmaf(-.9260540008544922f, t, 3.1560099124908447f);
    k = fmaf(k, t, -3.6412200927734375f);
    k = fmaf(k, t, 1.268030047416687f);
    k = fmaf(k, t, .2685309946537018f);
    float curve = (len + 1) - 1.f / hi(fmaf(-t * t * sat(len), k, 1.f), .0001f);
    if (p->blend_x > 0 || p->blend_y > 0) {
        float a = hi(fmaf(u, 1.5286649465560913f, -.5286650061607361f), 0);
        float b = hi(fmaf(v, 1.5286649465560913f, -.5286650061607361f), 0);
        float circle = fmaf(sqrtf(a * a + b * b), .6541655659675598f, .3458344340324402f);
        curve = mix(mix(curve, circle, p->blend_x), mix(curve, circle, p->blend_y),
                    sat(v > u ? t - .5f : 1.5f - t));
    }
    return lo(side + p->reach, 0) + p->scaled * (curve - 1);
}
static inline float dome(float d, float h) {
    float t = sat(d / h);
    return 1 - sat(sqrtf((2 - t) * t));
}
static inline float shadow(float x) {
    x = 4 * sat(x * .5f + .5f) - 2;
    float p = fmaf(.0029544830322265625f, x * x, -.0344543457f);
    p = fmaf(p, x * x, .168212891f);
    p = fmaf(p, x * x, -.560546875f);
    return sat(fmaf(p, x, .5f));
}
#ifndef GLASS_BENCH_REFERENCE
static inline color sample_line(const uint32_t *line, int stride, int n, float uv) {
    struct coord c = coord(uv, n);
    return blend(unpack(line[c.a * stride]), unpack(line[c.b * stride]), c.frac);
}
#endif
static inline color spectrum(color mid, color p1, color m1, color p2, color m2, color p3, color m3) {
    const float a = 1.f / 3.f, b = 2.f / 3.f;
    return (color){.5f * fmaf(p1[0], a, fmaf(p2[0], b, p3[0])),
                   a * fmaf(p2[1] + m2[1], a, fmaf(p1[1] + m1[1], b, mid[1])),
                   .5f * fmaf(m1[2], a, fmaf(m2[2], b, m3[2])), 1};
}
static inline color fringe(const struct image *im, float u, float v, float du, float dv) {
    struct coord x = coord(u, im->w), y = coord(v, im->h);
    color mid = bilinear(im, x, y);
    if (du == 0 && dv == 0) return mid;
    const float a = 1.f / 3.f, b = 2.f / 3.f;
    color p1, m1, p2, m2, p3, m3;
#ifndef GLASS_BENCH_REFERENCE
    // Along a straight rim all six neighbours can share one texel
    // row or column. Only skip a zero-weight interpolation, never a
    // fraction rounded up to one or shifted off-grid by magnification.
    bool column = du == 0 && x.frac == 0;
    if (column || (dv == 0 && y.frac == 0)) {
        const uint32_t *line = im->pixels + (column ? x.a : y.a * im->w);
        int stride = column ? im->w : 1, n = column ? im->h : im->w;
        float t = column ? v : u, d = column ? dv : du;
        p1 = sample_line(line, stride, n, t + d * a);
        m1 = sample_line(line, stride, n, t - d * a);
        p2 = sample_line(line, stride, n, t + d * b);
        m2 = sample_line(line, stride, n, t - d * b);
        p3 = sample_line(line, stride, n, t + d);
        m3 = sample_line(line, stride, n, t - d);
    } else
#endif
    {
        p1 = sample(im, u + du * a, v + dv * a);
        m1 = sample(im, u - du * a, v - dv * a);
        p2 = sample(im, u + du * b, v + dv * b);
        m2 = sample(im, u - du * b, v - dv * b);
        p3 = sample(im, u + du, v + dv);
        m3 = sample(im, u - du, v - dv);
    }
    return spectrum(mid, p1, m1, p2, m2, p3, m3);
}
static inline float linear(float c) {
    c = sat(c);
    return c <= .040449936f ? c * .0773993805f : powf(fmaf(c, .94786733f, .05213270f), 2.4f);
}
static inline float srgb(float c) {
    c = sat(c);
    return c <= .00313080495f ? c * 12.92f : fmaf(powf(c, .4166666567f), 1.055f, -.055f);
}
static inline float highlight(float edge, float dot, const float *lobe) {
    float a = edge * sat((dot - lobe[1]) / hi(1 - lobe[1], .000001f));
    return a / hi(fmaf(lobe[2], 1 - a, 1), .000001f);
}
static inline float mapped(const float *m, color c) {
    return lo(1, hi(-.75f, m[0] * c[0] + m[1] * c[1] + m[2] * c[2] + m[3]));
}
// Both highlights and the caustic depend on geometry alone. Across a
// straight row only the linear-light mapping needs the individual pixels.
struct glint { float alpha, caustic; };
static inline struct glint glint(const struct software_glass *g, float d, float nx, float ny) {
    const struct glass_optics *o = &g->o;
    float scale = g->m.scale, wall = hi(6 * scale * o->rim_width, .0001f);
    const float *s = o->kf_lobe0, *b = o->kf_lobe1;
    float dp = d / scale - b[3], hd = hi(b[0] * o->rim_width, .0001f);
    if (!(g->specular && dp <= hd + 1.f / scale) && !(o->caustic > .00001f && d < wall)) return (struct glint){};
    float dot = o->key_x * nx + o->key_y * ny, aa = sat(fmaf(dp, scale, .5f));
    float hs = hi(s[0] * o->rim_width, .0001f);
    float ts = sat(dp / hs);
    float sharp = aa * sat(fmaf(hs - dp, scale, .5f)) * (ts < 1 ? fmaf(-s[3], ts, 1) : 0);
    float diffuse = aa * sat(fmaf(hd - dp, scale, .5f)) * (1 - sat(dp / hd));
    // Both lobes are narrower than 90 degrees, so at most one of the
    // opposed key/fill directions contributes to either lobe.
    float alpha = sat(sat(highlight(sharp, fabsf(dot), s) + highlight(diffuse, fabsf(dot), b)) * o->specular);
    float fall = 1 - sat(d / wall);
    float caustic = fall * fall * fall * hi(dot, -.55f * dot) * .22f * o->caustic;
    return (struct glint){alpha, caustic};
}
static inline color reflection(const struct glass_optics *o, color body, struct glint light) {
    if (light.alpha + light.caustic <= .00001f) return body;
    color lin = {linear(body[0]), linear(body[1]), linear(body[2]), 1};
    color lit = {mapped(o->kf_m0, lin), mapped(o->kf_m1, lin), mapped(o->kf_m2, lin), 1};
    lin = blend(lin, lit, light.alpha) + light.caustic;
    return (color){srgb(lin[0]), srgb(lin[1]), srgb(lin[2]), 1};
}

static inline color tint(const struct software_glass *g, const struct pane *p, color light) {
    float s = p->softness;
    const struct glass_optics *o = &g->o;
    float lum = luma(light);
    float boost = g->m.look == 5 ? .35f : g->m.look == 6 ? 0 : (1 - sat(fmaf(-lum, .45f, 1))) * .3f * s;
    boost = fmaf(boost, o->saturation, hi(o->saturation - 1, 0) * .22f);
    color rich = light + (light - lum) * boost;
    return rich * p->transmission + p->coat;
}
static inline color fill(color c, color blur, float s) {
    float l = luma(blur);
    // Apply the same two mixes to all RGB lanes together. Lighting
    // ignores the fourth lane and writes opaque alpha at the final store.
#if defined(__aarch64__) && defined(__AARCH64EL__) && !defined(GLASS_BENCH_REFERENCE)
    color val = blend(vminq_f32(c, blur), vmaxq_f32(c, blur), l);
    return blend(c, val, s * .32f);
#elif defined(__SSE2__) && !defined(GLASS_BENCH_REFERENCE)
    color val = blend(_mm_min_ps(c, blur), _mm_max_ps(c, blur), l);
    return blend(c, val, s * .32f);
#else
    for (int i = 0; i < 3; i++) {
        float val = mix(lo(c[i], blur[i]), hi(c[i], blur[i]), l);
        c[i] = mix(c[i], val, s * .32f);
    }
    return c;
#endif
}
static inline void surface_normal(const struct pane *p, float px, float py, float bx, float by,
                                  float *x, float *y) {
    float qx = hi(0, bx + p->reach), qy = hi(0, by + p->reach), len2 = qx * qx + qy * qy;
    float nx = bx > by ? 1 : 0, ny = 1 - nx;
    if (p->radius > .00001f && len2 > 1e-10f) {
        float inv = 1.f / sqrtf(len2);
        nx = qx * inv;
        ny = qy * inv;
    }
    if (px < 0) nx = -nx;
    if (py < 0) ny = -ny;
    *x = nx;
    *y = ny;
}

// Bake the central ray once at each mesh vertex. Use the same lens shape,
// bend and normal as shade(). Library cards approximate dispersion with
// one texture sample both during movement and at rest.
void glass_rays(const struct glass_material *m, const struct glass_optics *o, struct lens l,
                const float *xy, float *uv, int count) {
    struct software_glass field = {.m = *m, .o = *o};
    struct pane p = resolve(&field, l);
    for (int i = 0; i < count; i++) {
        float x = xy[2*i], y = xy[2*i+1], px = x - l.cx, py = y - l.cy;
        float bx = fabsf(px) - l.hw, by = fabsf(py) - l.hh;
        float d = -distance_to_edge(&p, bx, by), nx, ny;
        surface_normal(&p, px, py, bx, by, &nx, &ny);
        float inner = dome(hi(0, d), p.bevel), outer = dome(hi(0, d), p.outer_h);
        float amount = o->magnify > .00001f ? 1 : inner;
        float weight = outer * p.catch;
        float bend = mix(p.bend * inner * amount, -p.outer_bend * outer, weight);
        float scale = o->magnify * (1 - weight);
        uv[2*i] = x - (nx * bend + px * scale) * m->strength;
        uv[2*i+1] = y - (ny * bend + py * scale) * m->strength;
    }
}
// Inside the straight section of a wide capsule all rays in a row have
// the same vertical component. Keep the original x coordinate even here:
// multiplying by the reciprocal width can round down to (x - 1, 256).
struct straight_row {
    float d, ny, inner, outer;
    struct glint glint;
    struct coord tap[7], catch, soft;
    bool disperse;
};
static inline color vertical_fringe(const struct image *im, struct coord x, const struct straight_row *r) {
    const struct coord *t = r->tap;
    if (!x.frac) {
        const uint32_t *line = im->pixels + x.a;
        color a = unpack(line[t[0].a * im->w]), b = unpack(line[t[0].b * im->w]);
        color mid = blend(a, b, t[0].frac);
        if (!r->disperse) return mid;
        // The extremal rays bracket all seven quantized positions. When
        // they share a texel pair, only their fractions differ.
        if (t[5].a == t[6].a)
            return spectrum(mid, blend(a, b, t[1].frac), blend(a, b, t[2].frac),
                            blend(a, b, t[3].frac), blend(a, b, t[4].frac),
                            blend(a, b, t[5].frac), blend(a, b, t[6].frac));
        color c[6];
        for (int k = 0; k < 6; ++k) {
            struct coord v = t[k+1];
            c[k] = blend(unpack(line[v.a * im->w]), unpack(line[v.b * im->w]), v.frac);
        }
        return spectrum(mid, c[0], c[1], c[2], c[3], c[4], c[5]);
    }
    color mid = bilinear(im, x, t[0]);
    if (!r->disperse) return mid;
    return spectrum(mid, bilinear(im, x, t[1]), bilinear(im, x, t[2]),
                    bilinear(im, x, t[3]), bilinear(im, x, t[4]),
                    bilinear(im, x, t[5]), bilinear(im, x, t[6]));
}
// Specialize the straight and general paths at compile time so the row
// path drops the two-dimensional fringe and all geometry-only branches.
[[gnu::always_inline]]
static inline color shade_at(const struct software_glass *g, const struct pane *p, int x, int y, color base,
                             color under, const struct straight_row *row, const struct coord *col) {
    const struct image *bg = &g->level[0], *soft = &g->level[LEVELS - 1];
    const struct glass_optics *o = &g->o;
    float px = x + .5f - p->lens.cx, py = y + .5f - p->lens.cy;
    float bx = fabsf(px) - p->lens.hw, by = fabsf(py) - p->lens.hh;
    if ((row ? by : hi(bx, by)) >= .5f + g->shadow_span) return under;
    float d = row ? row->d : -distance_to_edge(p, bx, by);
    float opacity = p->opacity;
    if (d <= -.5f) {
        if (o->shadow <= .00001f || d <= -.5f - g->shadow_span) return under;
        return under * (1 - shadow((-d - .5f) / g->shadow_span) * o->shadow * .44f * opacity);
    }
#ifndef GLASS_BENCH_REFERENCE
    // Edge tiles and capsules often contain a large flat interior. Once
    // both domes, reflection lobes and caustic have expired, the normal
    // cannot affect any sample unless the lens is magnifying the artwork.
    bool flat = d >= p->flat && o->magnify <= .00001f;
    color shortcut;
    if (flat) {
        float s = p->softness;
        color blur = s > .00001f ? unpack(soft->pixels[y * bg->w + x]) : base;
        shortcut = blend(under, tint(g, p, blend(base, blur, s)), opacity);
#ifndef COMPARE_GLASS
        return shortcut;
#endif
    }
#endif
    float nx = 0, ny;
    if (row) ny = row->ny;
    else surface_normal(p, px, py, bx, by, &nx, &ny);
    float inner = row ? row->inner : dome(d, p->bevel);
    float outer = row ? row->outer : dome(d, p->outer_h);
    float travel = p->bend * inner, off = p->outer_bend * outer;
    float dx = 1.f / bg->w, dy = 1.f / bg->h, u = (x + .5f) * dx, v = (y + .5f) * dy;
    float ox = nx * dx * off, oy = ny * dy * off;
    float s = p->softness;
    color blur = s > .00001f ? unpack(soft->pixels[y * bg->w + x]) : base;
    color light = blend(base, blur, s);
    if (travel > .00001f || o->magnify > .00001f) {
        float ax = nx * dx * travel, ay = ny * dy * travel;
        color c = row ? vertical_fringe(bg, *col, row) :
            fringe(bg, u - ax - px * dx * o->magnify, v - ay - py * dy * o->magnify, ax * g->dispersion,
                   ay * g->dispersion);
        light = blend(light, fill(c, blur, s), o->magnify > .00001f ? 1 : inner);
        float weight = outer * p->catch;
        if (weight > .00001f)
            light = blend(light, row ? bilinear(bg, *col, row->catch) : sample(bg, u + ox, v + oy), weight);
    }
    color body = tint(g, p, light);
    if (s * outer > .00001f && g->m.look != 6) {
        float w = square(square(sat(luma(body)) * .5f + .5f) * outer) * s * (.28f * o->fresnel);
        body = blend(body, row ? bilinear(soft, *col, row->soft) :
                     sample(soft, u + ox * .65f, v + oy * .65f), w);
    }
    color lit = reflection(o, body, row ? row->glint : glint(g, d, nx, ny));
    if (g->specular) lit += (1.f - lit) * (inner * inner * inner * (.035f * o->fresnel));
    float t = sat(d + .5f);
    color result = blend(under, lit, opacity * t * t * (3 - 2 * t));
#if defined(COMPARE_GLASS) && !defined(GLASS_BENCH_REFERENCE)
    if (flat)
        for (int i = 0; i < 3; i++)
            assert(shortcut[i] == result[i]);
#endif
    return result;
}
static color shade(const struct software_glass *g, const struct pane *p, int x, int y, color base,
                          color under) {
    return shade_at(g, p, x, y, base, under, NULL, NULL);
}

// The foreground changes independently of the glass. Preserve sub-byte
// precision until source-over, just as the final imageStore does.
static inline unsigned channel(unsigned front, float light, float k) {
    float value = (front * (1.f / 255.f) + light * k) * 255.f;
    return (unsigned)round_grid(lo(value, 255.f));
}

static inline void store_light(struct software_glass *g, uint32_t *dst, int i, color lit) {
    if (dst) {
        i -= g->output_start;
        // Match bake_span's clamp and ties-to-even rounding, not the
        // intermediate pyramid's half-up UNORM conversion.
#if defined(__SSE2__) && !defined(GLASS_BENCH_REFERENCE)
        __m128 bounded = _mm_min_ps(_mm_max_ps(lit, _mm_setzero_ps()), _mm_set1_ps(1));
        __m128i rgba = _mm_cvtps_epi32(bounded * 255.f);
        __m128i pairs = _mm_packs_epi32(rgba, rgba);
        dst[i] = (uint32_t)_mm_cvtsi128_si32(_mm_packus_epi16(pairs, pairs)) | 0xff000000u;
#elif defined(__aarch64__) && defined(__AARCH64EL__) && !defined(GLASS_BENCH_REFERENCE)
        float32x4_t bounded = vminq_f32(vmaxq_f32(lit, vdupq_n_f32(0)), vdupq_n_f32(1));
        uint16x4_t pairs = vmovn_u32(vcvtnq_u32_f32(bounded * 255.f));
        dst[i] = vget_lane_u32(vreinterpret_u32_u8(vmovn_u16(vcombine_u16(pairs, pairs))), 0) | 0xff000000u;
#else
        unsigned r = channel(0, sat(lit[0]), 1.f);
        unsigned green = channel(0, sat(lit[1]), 1.f);
        unsigned b = channel(0, sat(lit[2]), 1.f);
        dst[i] = 0xff000000u | (b << 16) | (green << 8) | r;
#endif
#ifdef COMPARE_GLASS
        for (int c = 0; c < 3; c++)
            assert(((dst[i] >> (8 * c)) & 255) == channel(0, sat(lit[c]), 1.f));
#endif
    } else {
        for (int c = 0; c < 3; c++)
            g->light[c][i] = sat(lit[c]);
    }
}

// Inside large panes the normal has no effect. Magnification can still
// sample the original texture, but all seven dispersion taps coincide.
static void interior(struct software_glass *g, uint32_t *dst, const struct pane *p, int x0, int y0,
                     int end, int bottom) {
    const struct image *bg = g->level, *soft = bg + LEVELS - 1;
    float s = p->softness, alpha = p->opacity, mag = g->o.magnify;
    float dx = 1.f / bg->w, dy = 1.f / bg->h;
    struct coord u[TW];
    if (mag > .00001f)
        for (int x = x0; x < end; x++) {
            float px = x + .5f;
            u[x - x0] = coord(px * dx - (px - p->lens.cx) * dx * mag, bg->w);
        }
    for (int y = y0; y < bottom; y++) {
        float py = y + .5f;
        struct coord v = coord(py * dy - (py - p->lens.cy) * dy * mag, bg->h);
        for (int x = x0; x < end; x++) {
            int i = y * bg->w + x;
            color base = unpack(bg->pixels[i]);
            color blur = s > .00001f ? unpack(soft->pixels[i]) : base;
            color field = blend(base, blur, s);
            if (mag > .00001f) field = blend(field, fill(bilinear(bg, u[x - x0], v), blur, s), 1);
            color lit = blend(base, tint(g, p, field), alpha);
            store_light(g, dst, i, lit);
        }
    }
}

#ifndef GLASS_BENCH_REFERENCE
static void straight_tile(struct software_glass *g, uint32_t *dst, const struct pane *p,
                          int x0, int y0, int end, int bottom) {
    const struct image *bg = g->level;
    float dx = 1.f / bg->w, dy = 1.f / bg->h;
    alignas(GA_ALIGNMENT) struct coord columns[TW];
    for (int x = x0; x < end; ++x)
        columns[x-x0] = coord((x + .5f) * dx, bg->w);
    float px = x0 + .5f - p->lens.cx, bx = fabsf(px) - p->lens.hw;
    for (int y = y0; y < bottom; ++y) {
        float py = y + .5f - p->lens.cy, by = fabsf(py) - p->lens.hh;
        struct straight_row r = {0};
        r.d = -distance_to_edge(p, bx, by);
        float nx;
        surface_normal(p, px, py, bx, by, &nx, &r.ny);
        r.glint = glint(g, r.d, nx, r.ny);
        r.inner = dome(r.d, p->bevel);
        r.outer = dome(r.d, p->outer_h);
        float v = (y + .5f) * dy;
        float ay = r.ny * dy * (p->bend * r.inner), oy = r.ny * dy * (p->outer_bend * r.outer);
        float center = v - ay, delta = ay * g->dispersion;
        r.tap[0] = coord(center, bg->h);
        r.disperse = delta != 0;
        if (r.disperse) {
            float a = delta * (1.f / 3.f), b = delta * (2.f / 3.f);
            r.tap[1] = coord(center + a, bg->h);
            r.tap[2] = coord(center - a, bg->h);
            r.tap[3] = coord(center + b, bg->h);
            r.tap[4] = coord(center - b, bg->h);
            r.tap[5] = coord(center + delta, bg->h);
            r.tap[6] = coord(center - delta, bg->h);
        }
        r.catch = coord(v + oy, bg->h);
        r.soft = coord(v + oy * .65f, bg->h);
        for (int x = x0; x < end; ++x) {
            int i = y * bg->w + x;
            color base = unpack(bg->pixels[i]);
            color lit = shade_at(g, p, x, y, base, base, &r, columns + (x - x0));
#ifdef COMPARE_GLASS
            color ref = shade(g, p, x, y, base, base);
            for (int k = 0; k < 3; ++k) assert(lit[k] == ref[k]);
#endif
            store_light(g, dst, i, lit);
        }
    }
}
#endif

// Tiles are disjoint writes, even when several panes cast overlapping
// shadows. Apply the panes in the same order as the shader's bit scan.
struct lighting {
    struct software_glass *g;
    uint32_t *dst;
    uint32_t changed;
    int first_row;
    // A sliding pane without magnification samples stationary artwork.
    // Only rows close to its old or new horizontal edges need repainting.
    struct {
        float top, bottom;
    } fixed[MAX_PANES];
};
static void light_tiles(void *ctx, int first, int last) {
    const struct lighting *job = ctx;
    struct software_glass *g = job->g;
    const struct image *bg = g->level;
    for (int by = first + job->first_row; by < last + job->first_row; by++)
        for (int bx = 0; bx < bg->cols; bx++) {
            struct tile *t = &g->tiles[by * bg->cols + bx];
            // One-shot output also owns the uncovered pixels. Coalesce
            // adjacent empty tiles, including the partial right edge.
            if (job->dst && !t->next) {
                int left = bx * TW;
                while (bx + 1 < bg->cols && !t[1].next) {
                    ++bx;
                    ++t;
                }
                int right = gnu_min((bx + 1) * TW, bg->w);
                int bottom = gnu_min((by + 1) * TH, bg->h);
                int i = by * TH * bg->w + left;
                // Home usually has full-width empty bands above the dock.
                // The output is disjoint. Let libc copy one contiguous span
                // per band rather than setting up a copy for every scanline.
                if (left == 0 && right == bg->w)
                    memcpy(job->dst + (i - g->output_start), bg->pixels + i,
                           (size_t)(bottom - by * TH) * bg->w * sizeof(uint32_t));
                else
                    for (int y = by * TH; y < bottom; ++y, i += bg->w)
                        memcpy(job->dst + (i - g->output_start), bg->pixels + i, (right - left) * sizeof(uint32_t));
                continue;
            }
            uint32_t old = t->mask;
            t->mask = t->next;
            t->next = 0;
            if (old == t->mask && !(old & job->changed)) continue;
            // A tile vacated by the lens also needs its plain backdrop restored.
            if (!t->mask) {
                t->revision = g->revision;
                continue;
            }
            int x0 = bx * TW, end = gnu_min(x0 + TW, bg->w), bottom = gnu_min((by + 1) * TH, bg->h);
            if (!(t->mask & (t->mask - 1))) {
                unsigned k = __builtin_ctz(t->mask);
                if (old == t->mask && by * TH >= job->fixed[k].top && bottom <= job->fixed[k].bottom)
                    continue;
                const struct pane *p = &g->panes[k];
                float hx = p->lens.hw - p->inset, hy = p->lens.hh - p->inset;
                if (x0 >= p->lens.cx - hx && end <= p->lens.cx + hx && by * TH >= p->lens.cy - hy &&
                    bottom <= p->lens.cy + hy) {
                    t->revision = g->revision;
                    interior(g, job->dst, p, x0, by * TH, end, bottom);
                    continue;
                }
#ifndef GLASS_BENCH_REFERENCE
                // bx is largest at one endpoint. Where bx <= by and
                // both x terms in the corner curve and normal clamp to
                // zero, the signed distance and normal depend only on y.
                if (job->dst && g->o.magnify == 0) {
                    float bx_max = hi(fabsf(x0 + .5f - p->lens.cx), fabsf(end - .5f - p->lens.cx))
                                   - p->lens.hw;
                    // Distance to the closest row in this tile, conservatively
                    // allowing a continuous y between its two pixel centres.
                    float by_min = hi(0, hi(by * TH + .5f - p->lens.cy, p->lens.cy - (bottom - .5f)))
                                   - p->lens.hh;
                    if (bx_max <= by_min && bx_max <= -hi(p->scaled, p->reach)) {
                        straight_tile(g, job->dst, p, x0, by * TH, end, bottom);
                        continue;
                    }
                }
#endif
            }
            t->revision = g->revision;
            for (int y = by * TH; y < bottom; y++)
                for (int x = x0; x < end; x++) {
                    int i = y * bg->w + x;
                    color base = unpack(bg->pixels[i]), under = base;
                    for (unsigned bits = t->mask; bits; bits &= bits - 1)
                        under = shade(g, g->panes + __builtin_ctz(bits), x, y, base, under);
                    store_light(g, job->dst, i, under);
                }
        }
}

uint64_t glass_revision(const struct software_glass *g) {
    return g ? g->revision : 0;
}

void glass_damage(const struct software_glass *g, uint64_t since, glass_damage_fn *mark, void *ctx) {
    const struct image *bg = g->level;
    for (int y = 0; y < bg->rows; y++) {
        const struct tile *tiles = g->tiles + y * bg->cols;
        int x = 0;
        while (x < bg->cols) {
            if (tiles[x].revision <= since) {
                ++x;
                continue;
            }
            int left = x++;
            while (x < bg->cols && tiles[x].revision > since) ++x;
            mark(ctx, left * TW, y * TH, gnu_min(x * TW, bg->w), gnu_min((y + 1) * TH, bg->h));
        }
    }
}

void glass_free(struct software_glass *g) {
    if (g) area_free(&g->memory);
    free(g);
}
static bool allocate(struct software_glass *g, int w, int h, uint32_t *output, bool diffuse, bool dense) {
    const bool once = output != nullptr;
    size_t size = once ? 0 : 3 * ((size_t)w * h * sizeof(float) + 64);
    for (int n = 0; n < LEVELS; n++) {
        int div = 1 << gnu_min(n, LEVELS - 1 - n);
        struct image *im = g->level + n;
        im->w = (w + div - 1) / div;
        im->h = (h + div - 1) / div;
        im->cols = (im->w + TW - 1) / TW;
        im->rows = (im->h + TH - 1) / TH;
        size += (size_t)im->cols * im->rows * (n ? 1 : sizeof(struct tile)) + 128;
        if (n && !once) size += (size_t)im->w * im->h * sizeof(uint32_t);
    }
    // In a banded bake the odd levels share scratch with the pending
    // lighting rows. The first and last odd levels are the largest.
    size_t plane = 0;
    if (once && diffuse) {
        plane = (size_t)w * h;
        if (g->batch) {
            const struct image *half = g->level + 1;
            plane = gnu_max((size_t)half->w * half->h, (size_t)w * (g->batch * TH + g->halo));
        }
        size += plane * sizeof(uint32_t);
    }
    // area_new requests transparent huge pages. Whole 2 MiB mappings
    // can avoid two fragmented ends on Linux. Leave small reusable areas
    // alone and cap virtual padding at 1/16 of the requested bytes.
    if (once && size > (4u << 20)) {
        const size_t block = 2u << 20;
        size_t rounded = (size + block - 1) & ~(block - 1);
        if (rounded - size <= size / 16) size = rounded;
    }
    if (!once) g->memory = area_new(size, false);
    else g->memory = dense ? scratch_dense(size) : scratch_new(size);
    if (!g->memory.base) return false;
    if (!once)
        for (int c = 0; c < 3; c++)
            g->light[c] = take(&g->memory, (size_t)w * h * sizeof(float));
    size_t tile_bytes = (size_t)g->level->cols * g->level->rows * sizeof(struct tile);
    g->tiles = take(&g->memory, tile_bytes);
    // A recycled area may contain unrelated data. Pane masks are ORed
    // into next, and lighting reads the previous mask before overwriting it.
    if (once) memset(g->tiles, 0, tile_bytes);
    // Each pass joins before the next starts. On short bakes the
    // destination holds odd levels and scratch holds the final blur.
    // Swap roles for banded lighting. Cached fields keep all levels.
    uint32_t *work = plane ? take(&g->memory, plane * sizeof(uint32_t)) : nullptr;
    uint32_t *odd = g->batch ? work : output, *even = g->batch ? output : work;
    for (int n = LEVELS - 1; n > 0; n--) {
        struct image *im = g->level + n;
        if (!once) im->pixels = take(&g->memory, (size_t)im->w * im->h * sizeof(uint32_t));
        else if (!diffuse) im->pixels = nullptr;
        else im->pixels = (n & 1) ? odd : even;
        im->tiles = take(&g->memory, (size_t)im->cols * im->rows);
    }
    return true;
}

static bool valid(const uint32_t *background, unsigned w, unsigned h, const struct glass_material *m,
                  const struct glass_optics *o, const struct lens *lenses, unsigned count) {
    return background && m && m->strength && o && lenses && count && count <= MAX_PANES &&
           w && h && w <= 8192 && h <= 8192 && (size_t)w * h <= 33554432;
}

static void material(struct software_glass *g, const struct glass_material *m, const struct glass_optics *o) {
    g->m = *m;
    g->o = *o;
    g->shadow_span = 16 * m->scale * o->shadow;
    g->dispersion = o->dispersion >= 0 ? o->dispersion : m->look == 6 ? .34f : .1f;
    g->specular = o->specular > .00001f && (m->look != 6 || o->specular > 1);
}

void glass_rim_samples(uint32_t *dst, uint32_t *uniform, int side, int pad, float radius, float width,
                       const struct glass_material *m, const struct glass_optics *o, struct lens lens) {
    // Every normalized convolution preserves a constant image. Reuse it
    // at both scales and run the original shader only at the sampled rim.
    struct software_glass g = {};
    material(&g, m, o);
    g.level[0] = g.level[LEVELS - 1] = (struct image){.w = side, .h = side, .pixels = uniform};
    struct pane p = resolve(&g, lens);
    color base = unpack(uniform[0]);
    int center = side / 2;
    store_light(&g, dst, center * side + center, shade(&g, &p, center, center, base, base));
    float half = side * .5f - pad;
    for (int y = pad; y < side - pad; y++) {
        float dy = half - fabsf(y + .5f - side * .5f);
        for (int x = pad; x < side - pad; x++) {
            float dx = half - fabsf(x + .5f - side * .5f);
            if (dx >= width + .5f && dy >= width + .5f && (dx >= radius || dy >= radius)) {
                x = side - x - 1;
                continue;
            }
            float d = dx < radius && dy < radius ? radius - hypotf(radius - dx, radius - dy) : lo(dx, dy);
            if (d > -.5f && d < width + .5f)
                store_light(&g, dst, y * side + x, shade(&g, &p, x, y, base, base));
        }
    }
}

static void render_field(struct software_glass *g, uint32_t *dst, const uint32_t *background,
                         uint64_t generation, const struct glass_material *m, const struct glass_optics *o,
                         const struct lens *lenses, unsigned count) {
    struct image *bg = g->level;
    bool clear = bg->pixels != background || generation != g->generation || m->spread != g->m.spread;
    bool reset = clear || memcmp(m, &g->m, sizeof *m) || memcmp(o, &g->o, sizeof *o);
    uint32_t changed = reset ? UINT32_MAX : 0;
    if (!reset) {
        for (unsigned i = 0; i < count; i++)
            if (i >= g->count || memcmp(&g->panes[i].lens, lenses + i, sizeof *lenses)) changed |= 1u << i;
        if (!changed && count == g->count) return;
    }
    g->revision++;
    bg->pixels = (uint32_t *)background;
    g->generation = generation;
    g->count = count;
    // One-shot bakes already resolved every pane to size the row buffer.
    if (!dst) material(g, m, o);
    if (clear)
        for (int n = 1; n < LEVELS; n++) {
            struct image *im = g->level + n;
            memset(im->tiles, EMPTY, (size_t)im->cols * im->rows);
        }
    struct lighting job = {.g = g, .dst = dst, .changed = changed};
    for (unsigned i = 0; i < count; i++) {
        struct lens l = lenses[i];
        struct pane *p = &g->panes[i];
        struct lens old = p->lens;
        if (!dst) *p = resolve(g, l);
        float cy = old.cy;
        old.cy = l.cy;
        if (!reset && o->magnify == 0 && !memcmp(&old, &l, sizeof l)) {
            float h = l.hh - p->inset;
            job.fixed[i].top = hi(l.cy, cy) - h;
            job.fixed[i].bottom = lo(l.cy, cy) + h;
        }
        if (l.opacity <= 0) continue;
        int x = (int)floorf(l.cx - l.hw), y = (int)floorf(l.cy - l.hh);
        int r = (int)ceilf(l.cx + l.hw), b = (int)ceilf(l.cy + l.hh);
        int pad = (int)ceilf(g->shadow_span) + 1;
        for (int j = gnu_max(0, y - pad) / TH; j * TH < gnu_min(bg->h, b + pad); j++)
            for (int k = gnu_max(0, x - pad) / TW; k * TW < gnu_min(bg->w, r + pad); k++)
                g->tiles[j * bg->cols + k].next |= 1u << i;
        if (p->softness > .00001f) {
            int halo = (int)ceilf(p->outer_bend * .65f) + 2;
            need(g->level + LEVELS - 1, x - halo, y - halo, r + halo, b + halo);
        }
    }
    for (int n = LEVELS - 1; n > 1; n--)
        dependencies(g->level + n - 1, g->level + n);
    for (int n = 1; n < LEVELS; n++) {
        struct image *im = g->level + n;
        if (!memchr(im->tiles, NEEDED, (size_t)im->cols * im->rows)) continue;
        struct blur_pass job = {im - 1, im, m->spread, n > 3};
        raster_compute(filter_tiles, &job, im->rows, (size_t)im->w * TH * 4);
    }
    size_t pitch = (size_t)bg->w * sizeof(uint32_t);
    if (!g->batch) {
        raster_compute(light_tiles, &job, bg->rows, pitch * TH);
        return;
    }
    // The destination now holds the final blur. Only the Fresnel tap
    // can reach into earlier rows. Delay publishing that tail until the
    // last batch that can sample it, including the bilinear neighbour.
    job.dst = g->level[1].pixels;
    int committed = 0;
    for (int first = 0; first < bg->rows; first += g->batch) {
        int rows = gnu_min(g->batch, bg->rows - first);
        int bottom = gnu_min((first + rows) * TH, bg->h);
        job.first_row = first;
        g->output_start = committed * bg->w;
        raster_compute(light_tiles, &job, rows, pitch * TH);
        int ready = bottom == bg->h ? bottom : gnu_max(0, bottom - g->halo);
        memcpy(dst + g->output_start, job.dst, (ready - committed) * pitch);
        if (bottom > ready)
            memmove(job.dst, job.dst + (ready - committed) * bg->w, (bottom - ready) * pitch);
        committed = ready;
    }
}

struct software_glass *glass_prepare(struct software_glass **cache, const uint32_t *background, unsigned w,
                                     unsigned h, uint64_t generation, const struct glass_material *m,
                                     const struct glass_optics *o, const struct lens *lenses,
                                     unsigned count) {
    if (!valid(background, w, h, m, o, lenses, count)) return nullptr;
    struct software_glass *g = *cache;
    if (!g || g->level->w != (int)w || g->level->h != (int)h) {
        glass_free(g);
        *cache = g = calloc(1, sizeof *g);
        if (!g || !allocate(g, w, h, nullptr, true, false)) {
            free(g);
            *cache = nullptr;
            return nullptr;
        }
    }
    render_field(g, nullptr, background, generation, m, o, lenses, count);
    return g;
}

bool glass_bake(uint32_t *dst, const uint32_t *background, unsigned w, unsigned h,
                const struct glass_material *m, const struct glass_optics *o,
                const struct lens *lenses, unsigned count) {
    if (!dst || dst == background || !valid(background, w, h, m, o, lenses, count)) return false;
    struct software_glass g = {};
    bool diffuse = false;
    material(&g, m, o);
    for (unsigned i = 0; i < count; ++i) {
        struct pane *p = &g.panes[i];
        *p = resolve(&g, lenses[i]);
        if (lenses[i].opacity <= 0 || !(p->softness > .00001f)) continue;
        diffuse = true;
        if (m->look != 6)
            g.halo = gnu_max(g.halo, (int)ceilf(p->outer_bend * .65f) + 2);
    }
    // Keep roughly a quarter plane, with enough tile rows for parallel
    // Home bakes. Short lenses and unusually deep rims use the single pass.
    int rows = (int)h / TH;
    int batch = gnu_max(rows >= 12 ? 8 : 1, (rows / 4) - g.halo / TH);
    if (diffuse && batch * TH + g.halo < (int)h * 3 / 4)
        g.batch = batch;
    // Only a covered single lens is guaranteed to touch every tile.
    // Let Linux populate bounded dense scratch; never prefault sparse Home.
    const struct lens l = lenses[0];
    const bool dense = count == 1 && diffuse &&
        l.cx <= l.hw && l.cy <= l.hh && l.cx + l.hw >= w && l.cy + l.hh >= h;
    if (!allocate(&g, w, h, dst, diffuse, dense)) return false;
    render_field(&g, dst, background, 1, m, o, lenses, count);
    scratch_free(&g.memory);
    return true;
}

// Keep the common full-width case contiguous and the output unaliased
// so the compiler can vectorize both the full frame and short spans.
static inline void flatten_span(uint32_t *restrict dst, const uint32_t *overlay, const uint32_t *bg, size_t n,
                                bool bgr) {
    for (size_t i = 0; i < n; ++i) {
        uint32_t o = overlay[i], b = bg[i], k = 255 - (o >> 24);
        uint32_t r = (o & 255) + div255((b & 255) * k + 127),
                 g = (o >> 8 & 255) + div255((b >> 8 & 255) * k + 127),
                 bl = (o >> 16 & 255) + div255((b >> 16 & 255) * k + 127);
        r = r > 255 ? 255 : r;
        g = g > 255 ? 255 : g;
        bl = bl > 255 ? 255 : bl;
        dst[i] = 0xff000000u | (bgr ? r << 16 | g << 8 | bl : bl << 16 | g << 8 | r);
    }
}
static void lit_span(uint32_t *restrict dst, const uint32_t *overlay, const struct software_glass *glass,
                     size_t offset, size_t n, bool bgr) {
    const float *lo8 = glass->light[bgr ? 2 : 0] + offset, *mid = glass->light[1] + offset,
                *hi8 = glass->light[bgr ? 0 : 2] + offset;
    for (size_t i = 0; i < n; i++) {
        uint32_t o = overlay[i];
        float k = 1.f - (o >> 24) * (1.f / 255.f);
        unsigned r = channel((o >> (bgr ? 16 : 0)) & 255, lo8[i], k);
        unsigned g = channel((o >> 8) & 255, mid[i], k);
        unsigned b = channel((o >> (bgr ? 0 : 16)) & 255, hi8[i], k);
        dst[i] = 0xff000000u | (b << 16) | (g << 8) | r;
    }
}
// Launcher wallpaper is opaque. There is no foreground ink during a bake.
// Keep the same rounding as lit_span without allocating a transparent overlay.
static void bake_span(uint32_t *restrict dst, const struct software_glass *g, size_t start, int n) {
    for (int i = 0; i < n; i++) {
        size_t at = start + i;
        unsigned r = channel(0, g->light[0][at], 1.f);
        unsigned green = channel(0, g->light[1][at], 1.f);
        unsigned b = channel(0, g->light[2][at], 1.f);
        dst[i] = 0xff000000u | (b << 16) | (green << 8) | r;
    }
}
void glass_span(const struct software_glass *g, uint32_t *dst, const uint32_t *overlay, const uint32_t *bg,
                size_t offset, size_t length, bool bgr) {
    if (!g) {
        if (!overlay)
            memcpy(dst + offset, bg + offset, length * sizeof(*dst));
        else
            flatten_span(dst + offset, overlay + offset, bg + offset, length, bgr);
        return;
    }
    const struct image *im = g->level;
    int y = offset / im->w, x = offset % im->w;
    while (length) {
        const struct tile *row = g->tiles + (y / TH) * im->cols;
        int end = x + (int)gnu_min(length, (size_t)(im->w - x));
        while (x < end) {
            int k = x / TW;
            bool lit = row[k].mask != 0;
            while (++k * TW < end && (row[k].mask != 0) == lit) {
            }
            int n = gnu_min(k * TW, end) - x;
            if (!overlay) {
                if (lit)
                    bake_span(dst + offset, g, offset, n);
                else
                    memcpy(dst + offset, bg + offset, n * sizeof(*dst));
            } else if (lit)
                lit_span(dst + offset, overlay + offset, g, offset, n, bgr);
            else
                flatten_span(dst + offset, overlay + offset, bg + offset, n, bgr);
            length -= n;
            offset += n;
            x += n;
        }
        x = 0;
        y++;
    }
}
