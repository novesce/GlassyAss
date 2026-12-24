// SPDX-License-Identifier: GPL-3.0-only
#include "launcher_glass.h"
#include "glass/mobile.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

struct field {
    const uint32_t *src;
    uint32_t *out;
    int stride, dst_stride, x, y, w, h;
    float radius, band, distance;
};

static int bound(int v, int n) { return v < 0 ? 0 : v >= n ? n - 1 : v; }

// Linear interpolation in premultiplied RGBA. No color conversion for a
// stationary interior pixel. The two partial sums fit in 16 bits per lane.
static uint32_t mix(uint32_t a, uint32_t b, unsigned f) {
    const unsigned mask = 0x00ff00ff;
    unsigned rb = (a & mask) * (256 - f) + (b & mask) * f + 0x00800080;
    unsigned ga = ((a >> 8) & mask) * (256 - f) + ((b >> 8) & mask) * f + 0x00800080;
    return ((rb >> 8) & mask) | (ga & ~mask);
}
static uint32_t sample(const struct field *p, float x, float y) {
    x = fmaxf(0, fminf(x, p->w - 1));
    y = fmaxf(0, fminf(y, p->h - 1));
    int i = x, j = y, next = i + 1 < p->w;
    const uint32_t *a = p->src + (p->y + j) * p->stride + p->x + i;
    const uint32_t *b = a + (j + 1 < p->h ? p->stride : 0);
    unsigned u = (unsigned)((x - i) * 256 + .5f), v = (unsigned)((y - j) * 256 + .5f);
    return mix(mix(*a, a[next], u), mix(*b, b[next], u), v);
}

// Fillet a rounded rectangle along the surface normal. The projected arc
// has zero slope where it meets the undistorted center. Use a wider radius
// for the normal than the outline so the displacement turns smoothly.
static inline bool offset(const struct field *p, float x, float y, float *ox, float *oy) {
    const float mx = p->w * .5f, my = p->h * .5f, r = p->radius;
    const float bend = fminf(1.5f * r, fminf(mx, my));
    float u = fabsf(x) - mx, v = fabsf(y) - my;
    float inside = -fmaxf(u, v);
    if (u > -r && v > -r)
        inside = r - sqrtf((u + r) * (u + r) + (v + r) * (v + r));
    if (inside >= p->band)
        return false;
    float t = fmaxf(0, inside) / p->band;
    float shift = p->distance * (1.f - sqrtf(t * (2.f - t)));
    float a = fmaxf(0, u + bend), b = fmaxf(0, v + bend);
    float len = sqrtf(a * a + b * b);
    if (len > .001f) {
        a /= len;
        b /= len;
    } else {
        a = u >= v;
        b = 1 - a;
    }
    // Blend the outward normal with the ray from the panel center.
    float radial = 1.f / fmaxf(.001f, sqrtf(x * x + y * y));
    a = copysignf(a, x) + x * radial;
    b = copysignf(b, y) + y * radial;
    shift /= fmaxf(.001f, sqrtf(a * a + b * b));
    *ox = shift * a;
    *oy = shift * b;
    return true;
}

void launcher_ray(int side, float r, float x, float y, float *u, float *v) {
    float half = .5f * side, dx = 0, dy = 0;
    struct field f = {.w = side, .h = side, .radius = fminf(r, half),
                      .band = side * .2f, .distance = half};
    offset(&f, x - half, y - half, &dx, &dy);
    *u = fmaxf(0, fminf(side, x - dx));
    *v = fmaxf(0, fminf(side, y - dy));
}

static void refract(void *ctx, int first, int end) {
    const struct field *p = ctx;
    for (int j = first; j < end; ++j) {
        float y = j + .5f - p->h * .5f;
        uint32_t *to = p->out + j * p->dst_stride;
        const uint32_t *from = p->src + (p->y + j) * p->stride + p->x;
        for (int i = 0; i < p->w; ++i) {
            float x = i + .5f - p->w * .5f, dx, dy;
            to[i] = offset(p, x, y, &dx, &dy) ? sample(p, i - dx, j - dy) : from[i];
        }
    }
}

// The output already contains the source. On each half-row, distance
// inside the rounded outline only increases toward the center. Once the
// profile flattens the rest of that half-row can be left alone.
static void refract_edges(void *ctx, int first, int end) {
    const struct field *p = ctx;
    int pairs = (p->h + 1) / 2;
    for (int k = first; k < end; ++k) {
        // Split the expensive outer rows evenly when raster_compute tiles.
        int j = k;
        if (first != 0 || end != pairs)
            j = k < pairs / 2 ? 2 * k + 1 : 2 * (k - pairs / 2);
        int bottom = p->h - 1 - j;
        uint32_t *top_row = p->out + j * p->dst_stride;
        uint32_t *bottom_row = p->out + bottom * p->dst_stride;
        float y = j + .5f - p->h * .5f;
        for (int i = 0; i < (p->w + 1) / 2; ++i) {
            float x = i + .5f - p->w * .5f, dx, dy;
            if (!offset(p, x, y, &dx, &dy))
                break;
            // Reflect the displacement only. Rounding a reflected sample
            // coordinate instead would change the 8-bit bilinear weights.
            int right = p->w - 1 - i;
            top_row[i] = sample(p, i - dx, j - dy);
            if (right != i)
                top_row[right] = sample(p, right + dx, j - dy);
            if (bottom != j) {
                bottom_row[i] = sample(p, i - dx, bottom + dy);
                if (right != i)
                    bottom_row[right] = sample(p, right + dx, bottom + dy);
            }
        }
    }
}

// Three separable running means approximate the Android blur. Clamp each
// tap at the surface edge. Each output takes two reads per pass.
static void box(const uint32_t *src, uint32_t *dst, int n, int step, int r) {
    unsigned sum[4] = {0}, width = 2 * r + 1;
    for (int j = -r; j <= r; ++j) {
        uint32_t v = src[step * bound(j, n)];
        for (int k = 0; k < 4; k++)
            sum[k] += (v >> (8 * k)) & 255;
    }
    for (int i = 0; i < n; ++i) {
        uint32_t v = 0, left = src[step * bound(i - r, n)], right = src[step * bound(i + r + 1, n)];
        for (int k = 0; k < 4; ++k) {
            v |= (sum[k] + r) / width << (8 * k);
            sum[k] += ((right >> (8 * k)) & 255) - ((left >> (8 * k)) & 255);
        }
        dst[i * step] = v;
    }
}
static bool panel(const struct grid *g, const uint32_t *src, uint32_t *out, struct rect rect,
                  float radius, float depth, float blur, const struct rect *previous) {
    int w = g->width, h = g->height, x = lroundf(rect.x), y = lroundf(rect.y);
    int cols = lroundf(rect.x + rect.w) - x, rows = lroundf(rect.y + rect.h) - y;
    if (x < 0 || y < 0 || cols < 1 || rows < 1 || x > w - cols || y > h - rows)
        return false;
    int side = cols < rows ? cols : rows;
    size_t bytes = (size_t)cols * rows * sizeof *out;
    int radiusPx = blur > 0 ? (int)fminf(48, floorf(blur * .57735f + .5f)) : 0;
    struct field field = {src, out + y * w + x, w, w, x, y, cols, rows, fminf(radius, side * .5f),
                          fmaxf(.001f, side * depth), side * (depth <= .1f ? .1f : .5f)};
    if (!radiusPx) {
        // The later panel replaces the earlier one, even in its stationary
        // center. Restore just their intersection before skipping that center.
        if (previous) {
            int left = lroundf(previous->x), top = lroundf(previous->y);
            int right = lroundf(previous->x + previous->w), bottom = lroundf(previous->y + previous->h);
            if (left < x)
                left = x;
            if (right > x + cols)
                right = x + cols;
            if (left < right)
                for (int j = top > y ? top : y; j < bottom && j < y + rows; ++j)
                    memcpy(out + j * w + left, src + j * w + left, (size_t)(right - left) * sizeof *out);
        }
        raster_compute(refract_edges, &field, (rows + 1) / 2, cols * 8);
        return true;
    }

    struct area work = scratch_new(bytes * 2);
    uint32_t *buffer = (uint32_t *)work.base;
    if (!buffer)
        return false;
    field.out = buffer;
    field.dst_stride = cols;
    raster_compute(refract, &field, rows, cols * 4);
    uint32_t *tmp = buffer + (size_t)cols * rows;
    for (int pass = 0; pass < 3; ++pass) {
        for (int j = 0; j < rows; j++)
            box(buffer + j * cols, tmp + j * cols, cols, 1, radiusPx);
        for (int i = 0; i < cols; i++)
            box(tmp + i, buffer + i, rows, cols, radiusPx);
    }
    for (int j = 0; j < rows; j++)
        memcpy(out + (y + j) * w + x, buffer + j * cols, (size_t)cols * sizeof *out);
    scratch_free(&work);
    return true;
}
bool launcher_glass(const struct grid *g, const uint32_t *src, uint32_t *out, float radius,
                    float depth, float blur) {
    if (!g || !src || !out || src == out || !(g->width >= 1 && g->width <= 8192 &&
        g->height >= 1 && g->height <= 8192 && g->width * g->height <= 4000000))
        return false;
    memcpy(out, src, (size_t)g->width * (size_t)g->height * sizeof *out);
    if (radius >= 0)
        return panel(g, src, out, g->dock, radius, depth, blur, NULL);
    return panel(g, src, out, g->dock, .35f * fminf(g->dock.w, g->dock.h), .2f, blur, NULL)
        && panel(g, src, out, g->search, g->search.h * .5f, .2f, blur, &g->dock);
}

static float saturate(float x) { return fminf(1, fmaxf(0, x)); }

static float highlight(float x, float y, bool control) {
    static const float angle[] = {.01f, .02f, .13f, .23f, .38f, .63f, .88f, .99f};
    static const float alpha[] = {13, 13, 191, 13, 13, 255, 13, 13};
    static const float tile_angle[] = {.08f, .42f, .58f, .92f, 1.f};
    static const float tile_alpha[] = {10, 255, 0, 255, 0};
    const float *t = control ? tile_angle : angle, *a = control ? tile_alpha : alpha;
    float u = atan2f(y, x) * .15915494309f;
    if (u < 0)
        u += 1;
    if (u <= t[0])
        return a[0];
    int n = control ? 5 : 8;
    for (int i = 1; i < n; i++)
        if (u < t[i])
            return a[i - 1] + (a[i] - a[i - 1]) * (u - t[i - 1]) / (t[i] - t[i - 1]);
    return a[n - 1];
}

static unsigned byte(float f) { return (unsigned)(saturate(f) * 255.f + .5f); }

static uint32_t color(float red, float green, float blue, float alpha) {
    return byte(red) | (byte(green) << 8) | (byte(blue) << 16) | (byte(alpha) << 24);
}

// A translucent overlay independent of the wallpaper. Its interior is flat,
// so only the stroke visits atan2, and only the four corners need a square root.
bool launcher_rim(uint32_t *dst, int w, int h, float radius, float density, uint32_t argb, bool control) {
    if (!dst || w <= 0 || h <= 0 || w > 8192 || h > 8192 || w * h > 4000000 ||
        !(density > 0 && density <= 16) || !isfinite(radius) || radius < 0)
        return false;
    float mx = w * .5f, my = h * .5f, r = fminf(radius, fminf(mx, my));
    float width = control ? density : fmaxf(1, roundf(density));
    // App highlights use a 180-unit outline with the gradient anchored in
    // display pixels. The highlight therefore moves with the icon scale.
    bool icon = !argb && !control && w == h && width < w;
    float unit = icon ? 180.f / (w - width) : 1;
    float a = (argb >> 24) / 255.f, b = (argb & 255) * a / 255.f;
    float red = (argb >> 16 & 255) * a / 255.f, green = (argb >> 8 & 255) * a / 255.f;
    if (control) {
        // Neutral control fill underneath the day or night tint.
        float base = (1 - a) * (128.f / 255.f);
        red += base * (134.f / 255.f);
        green += base * (134.f / 255.f);
        b += base * (134.f / 255.f);
        a += base;
    }
    uint32_t fill = color(red, green, b, a);
    uint32_t *mask = NULL;
    int blur = (int)fminf(48, roundf(6 * density)), pad = 3 * blur;
    int cols = w + 2 * pad, rows = h + 2 * pad;
    if (control && blur > 0) {
        mask = calloc((size_t)cols * rows * 2, sizeof *mask);
        if (!mask)
            return false;
    }
    for (int j = 0; j < h; j++) {
        float y = j + .5f - my, dy = my - fabsf(y);
        for (int i = 0; i < w; i++) {
            float x = i + .5f - mx, dx = mx - fabsf(x);
            float d = dx < r && dy < r ? r - sqrtf((r - dx) * (r - dx) + (r - dy) * (r - dy))
                                       : fminf(dx, dy);
            float cover = saturate(d + .5f);
            if (mask)
                mask[(j + pad) * cols + i + pad] = byte(cover);
            if (d >= width + .5f || cover == 0) {
                dst[j * w + i] = cover ? fill : 0;
                continue;
            }
            float edge = icon ? highlight((i + .5f - width * .5f) * unit - mx,
                                           (j + .5f - width * .5f) * unit - my, false)
                               : control ? highlight(y, -x, true) : highlight(x / mx, y / my, false);
            float white = ((icon ? 127.f : 128.f) / (255.f * 255.f)) * edge * saturate(width + .5f - d);
            float under = cover * (1 - white);
            white *= cover;
            dst[j * w + i] = color(red * under + white, green * under + white, b * under + white,
                                    a * under + white);
        }
    }
    if (mask) {
        uint32_t *tmp = mask + (size_t)cols * rows;
        for (int pass = 0; pass < 3; ++pass) {
            for (int j = 0; j < rows; j++)
                box(mask + j * cols, tmp + j * cols, cols, 1, blur);
            for (int i = 0; i < cols; i++)
                box(tmp + i, mask + i, rows, cols, blur);
        }
        for (int j = 0; j < h; j++)
            for (int i = 0; i < w; i++) {
                unsigned coverage = mask[(j + pad) * cols + i + pad];
                dst[j * w + i] = mix(dst[j * w + i], 0, (coverage + 1) / 2);
            }
        free(mask);
    }
    return true;
}
