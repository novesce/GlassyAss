// SPDX-License-Identifier: GPL-3.0-only
#include "gnu23.h"
#include "home.h"
#include <math.h>
#include <stddef.h>

#if defined(__aarch64__)
#include <arm_neon.h>
#elif defined(__SSE2__)
#include <emmintrin.h>
#endif

// Inspect the unbadged source before it gets a plate or a shadow.
// Canvas uses premultiplied RGBA. Only the last byte is needed for fitting.
[[gnu::pure, gnu::always_inline]]
static inline unsigned alpha(const uint8_t *data, int stride, int x, int y) {
    return data[(size_t)y * stride + 4 * x + 3];
}

// Only called for 16 complete RGBA pixels in one row. Neither Android
// bitmap row strides nor subimage pointers need to be vector aligned.
#if defined(__aarch64__) || defined(__SSE2__)
[[gnu::pure, gnu::always_inline]]
static inline bool transparent16(const uint8_t *p) {
#if defined(__aarch64__)
    return vmaxvq_u8(vld4q_u8(p).val[3]) == 0;
#else
    __m128i a = _mm_or_si128(_mm_loadu_si128((const __m128i_u *)p),
                             _mm_loadu_si128((const __m128i_u *)(p + 16)));
    __m128i b = _mm_or_si128(_mm_loadu_si128((const __m128i_u *)(p + 32)),
                             _mm_loadu_si128((const __m128i_u *)(p + 48)));
    __m128i zero = _mm_cmpeq_epi8(_mm_or_si128(a, b), _mm_setzero_si128());
    return (_mm_movemask_epi8(zero) & 0x8888) == 0x8888;
#endif
}
#endif

// Short margins are common on padded icons. On SSE2 the set bits
// are 3, 7, 11 and 15, so the first/last set bit gives the pixel index.
#if defined(__SSE2__)
static inline unsigned alpha4(const uint8_t *p) {
    __m128i v = _mm_loadu_si128((const __m128i_u *)p);
    return ~_mm_movemask_epi8(_mm_cmpeq_epi8(v, _mm_setzero_si128())) & 0x8888u;
}
#endif

[[gnu::pure, gnu::always_inline]]
static inline int first_alpha(const uint8_t *row, int limit) {
    int x = 0;
#if defined(__aarch64__) || defined(__SSE2__)
    while (x + 16 <= limit && transparent16(row + 4 * x))
        x += 16;
#endif
#if defined(__SSE2__)
    while (x + 4 <= limit) {
        unsigned m = alpha4(row + 4 * x);
        if (m)
            return x + __builtin_ctz(m) / 4;
        x += 4;
    }
#elif defined(__aarch64__)
    while (x + 8 <= limit && !vmaxv_u8(vld4_u8(row + 4 * x).val[3]))
        x += 8;
    while (x + 4 <= limit && !(row[4 * x + 3] | row[4 * x + 7] | row[4 * x + 11] | row[4 * x + 15]))
        x += 4;
#endif
    while (x < limit && !row[4 * x + 3])
        ++x;
    return x;
}

[[gnu::pure, gnu::always_inline]]
static inline int past_alpha(const uint8_t *row, int limit, int width) {
    int x = width;
#if defined(__aarch64__) || defined(__SSE2__)
    while (x - limit >= 16 && transparent16(row + 4 * (x - 16)))
        x -= 16;
#endif
#if defined(__SSE2__)
    while (x - limit >= 4) {
        unsigned m = alpha4(row + 4 * (x - 4));
        if (m)
            return x - 4 + (32 - __builtin_clz(m)) / 4;
        x -= 4;
    }
#elif defined(__aarch64__)
    while (x - limit >= 8 && !vmaxv_u8(vld4_u8(row + 4 * (x - 8)).val[3]))
        x -= 8;
    while (x - limit >= 4 && !(row[4 * x - 1] | row[4 * x - 5] | row[4 * x - 9] | row[4 * x - 13]))
        x -= 4;
#endif
    while (x > limit && !row[4 * x - 1])
        --x;
    return x;
}

// Once the first and last occupied rows are known, only pixels outside
// the current horizontal bounds can expand the box. Stop at full width.
static struct icon_fit alpha_bounds(const uint8_t *p, int stride, int width, int height) {
    int top = 0, bottom = height, left = width, right = 0;
    for (; top < height; ++top) {
        const uint8_t *row = p + (size_t)top * stride;
        left = first_alpha(row, width);
        if (left != width) {
            right = past_alpha(row, left + 1, width);
            break;
        }
    }
    if (top == height)
        return (struct icon_fit){};
    for (; bottom > top + 1; --bottom) {
        const uint8_t *row = p + (size_t)(bottom - 1) * stride;
        int x = first_alpha(row, width);
        if (x != width) {
            if (x < left)
                left = x;
            right = past_alpha(row, x >= right ? x + 1 : right, width);
            break;
        }
    }
    for (int y = top + 1; y < bottom - 1 && (left || right < width); ++y) {
        const uint8_t *row = p + (size_t)y * stride;
        left = first_alpha(row, left);
        right = past_alpha(row, right, width);
    }
    return (struct icon_fit){left, top, right, bottom, false};
}

static int span(const uint8_t *p, int stride, int size, bool vertical, int *origin) {
    size_t step = vertical ? (size_t)stride : 4;
    for (int i = 2; i <= 3; ++i) {
        const uint8_t *line = p + (size_t)(size / i) * (vertical ? 4 : stride) + 3;
        int lo = 0, hi = size - 1;
        while (lo < hi && line[lo * step] < 120)
            ++lo;
        while (hi > lo && line[hi * step] < 120)
            --hi;
        if (lo < hi) {
            *origin = lo;
            return hi - lo + 1;
        }
    }
    return 0;
}

// Sample the four sides and the corners of the same continuous shape drawn by
// Artwork. Ignore an isolated low-alpha sample from subpixel antialiasing.
static bool covers(const uint8_t *p, int stride, int left, int top, int side, float scale) {
    int missed = 0;
    for (int j = 0; j < 16; j++) {
        float t = j / 8.f;
        float u = 1.f - t;
        float x = j < 8 ? .299f * u * u * u + .276f * t * u * u : .299f + (t - 1) * .402f;
        float y = j < 8 ? .299f * t * t * t + .276f * u * t * t : 0;
        int a = (int)roundf((.5f + scale * (x - .5f)) * (side - 1));
        int b = (int)roundf((.5f + scale * (y - .5f)) * (side - 1));
        for (int k = 0; k < 4; k++) {
            if (alpha(p, stride, left + a, top + b) < 60 && ++missed == 2)
                return false;
            int tmp = a;
            a = side - 1 - b;
            b = tmp;
        }
    }
    return true;
}

static struct icon_fit fit_shape(const uint8_t *p, int stride, struct icon_fit box,
                                 int left, int top, int w, int h) {
    int side = gnu_min(w, h);
    int width = box.right - box.left, height = box.bottom - box.top;
    int outer = gnu_max(width, height);
    if (side < 4 || side < .76f * outer)
        return box;
    left += (w - side) / 2;
    top += (h - side) / 2;
    if (!covers(p, stride, left, top, side, .95f))
        return box;
    if (!covers(p, stride, left, top, side, 1.f)) {
        float low = .95f, high = 1.f;
        for (int step = 0; step < 4; step++) {
            float mid = (low + high) * .5f;
            if (covers(p, stride, left, top, side, mid))
                low = mid;
            else
                high = mid;
        }
        int crop = (int)roundf(side * low * .93f);
        left += (side - crop) / 2;
        top += (side - crop) / 2;
        side = crop;
    }
    return (struct icon_fit){left, top, left + side, top + side, true};
}

struct icon_fit icon_fit(const uint8_t *p, int stride, int size) {
    if (!p || size <= 0 || size > 4096 || stride < 4 * size)
        return (struct icon_fit){};
    struct icon_fit box = alpha_bounds(p, stride, size, size);
    if (!box.right)
        return box;
    int left = 0, top = 0;
    int w = span(p, stride, size, false, &left), h = span(p, stride, size, true, &top);
    return fit_shape(p, stride, box, left, top, w, h);
}
