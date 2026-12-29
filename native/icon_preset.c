// SPDX-License-Identifier: GPL-3.0-only
#include "icon_preset.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

// All compositing and filtering is in premultiplied sRGB, including the
// intermediate glyph. Model colors arrive in Java ARGB order.
typedef struct {
    float r, g, b, a;
} color;
typedef struct {
    float x, y;
} point;
typedef struct {
    unsigned char r, g, b, a;
} pixel;
static_assert(sizeof(pixel) == 4);

static inline float sat(float x) {
    return gnu_clamp(x, 0.f, 1.f);
}
static inline float q(int v) {
    return v * .001f;
}
static inline float square(float v) {
    return v * v;
}
static inline float smooth(float v) {
    v = sat(v);
    return v * v * (3 - 2 * v);
}
static inline color mul(color c, float w) {
    return (color){c.r * w, c.g * w, c.b * w, c.a * w};
}
static inline color add(color a, color b) {
    return (color){a.r + b.r, a.g + b.g, a.b + b.b, a.a + b.a};
}
static inline color mix(color a, color b, float t) {
    return add(mul(a, 1 - t), mul(b, t));
}
static inline color over(color dst, color src) {
    return add(src, mul(dst, 1 - src.a));
}
static inline color paint(uint32_t argb, int opacity) {
    float a = (argb >> 24) * sat(q(opacity)) / 255.f;
    return (color){((argb >> 16) & 255) * a / 255, ((argb >> 8) & 255) * a / 255,
                   (argb & 255) * a / 255, a};
}
static inline color read_pixel(const unsigned char *p) {
    return mul((color){p[0], p[1], p[2], p[3]}, 1.f / 255);
}
static inline pixel encode(color c) {
    float a = sat(c.a);
    return (pixel){gnu_clamp(c.r, 0.f, a) * 255 + .5f, gnu_clamp(c.g, 0.f, a) * 255 + .5f,
                   gnu_clamp(c.b, 0.f, a) * 255 + .5f, a * 255 + .5f};
}
static inline point direction(int degrees) {
    float r = (degrees % 360) * .01745329252f;
    return (point){cosf(r), sinf(r)};
}
static inline point inverse(point v, point d) {
    return (point){d.x * v.x + d.y * v.y, d.x * v.y - d.y * v.x};
}
static inline float distance_rgb(color p, color bg) {
    return gnu_max(fabsf(p.r - bg.r * p.a),
                   fmaxf(fabsf(p.g - bg.g * p.a), fabsf(p.b - bg.b * p.a)));
}

struct bin {
    color sum;
    unsigned count;
};
struct bounds {
    int left, top, right, bottom;
};

// Ignore the faint baked-in shadow and transparent padding on pack images.
static struct bounds opaque_bounds(const unsigned char *src, int w, int h, size_t stride) {
    struct bounds b = {w, h, -1, -1};
    for (int y = 0; y < h; ++y) {
        const unsigned char *row = src + y * stride;
        int l = 0, r = w - 1;
        while (l < w && row[4 * l + 3] < 192)
            ++l;
        if (l == w)
            continue;
        while (r > l && row[4 * r + 3] < 192)
            --r;
        b.left = gnu_min(b.left, l);
        b.right = gnu_max(b.right, r);
        b.top = gnu_min(b.top, y);
        b.bottom = y;
    }
    return b.right >= b.left ? b : (struct bounds){0, 0, w - 1, h - 1};
}

// Artwork.render supplies a flattened tile. Estimate the matte on a ring
// inside its clipped corners. Prefer saturated colors for APP_COLOR when
// the matte is near white. Work on a bounded sample even on large inputs.
static color palette(const unsigned char *src, int width, int height, size_t stride, color *matte,
                     bool *separate) {
    struct bounds b = opaque_bounds(src, width, height, stride);
    unsigned w = b.right - b.left + 1, h = b.bottom - b.top + 1;
    src += b.top * stride + 4 * b.left;
    struct bin bins[512] = {};
    unsigned best = 0, total = 0, visible = 0;
    float weight = 0;
    color accent = {};
    unsigned step = gnu_max(1u, gnu_min(w, h) / 64);
    for (unsigned y = 0; y < h; y += step) {
        for (unsigned x = 0; x < w; x += step) {
            const unsigned char *p = src + y * stride + x * 4;
            float r = fmaxf(fabsf((2 * x + 1.f) / w - 1), fabsf((2 * y + 1.f) / h - 1));
            if (r > .965f)
                continue;
            ++total;
            if (p[3] < 192)
                continue;
            ++visible;
            color c = read_pixel(p);
            float chroma = fmaxf(c.r, fmaxf(c.g, c.b)) - fminf(c.r, fminf(c.g, c.b));
            float score = .01f + chroma * chroma;
            accent = add(accent, mul(c, score));
            weight += score * c.a;
            if (r < .85f)
                continue;
            unsigned k = (p[0] >> 5) * 64 + (p[1] >> 5) * 8 + (p[2] >> 5);
            bins[k].sum = add(bins[k].sum, c);
            if (++bins[k].count > bins[best].count)
                best = k;
        }
    }
    *matte = bins[best].count ? mul(bins[best].sum, 1 / bins[best].sum.a) : (color){};
    *separate = bins[best].count && visible > total * .76f && w * 2u >= (unsigned)width &&
                h * 2u >= (unsigned)height;
    color app = weight ? mul(accent, 1 / weight) : (color){.25f, .35f, .5f, 1};
    if (*separate && distance_rgb(*matte, (color){1, 1, 1, 1}) > .27f)
        app = *matte;
    return app;
}

// Adapt to vertical gradients when opposite edges agree. Reject rows
// crossing unrelated artwork or fully transparent corners.
static color row_matte(const unsigned char *row, int w, color fallback) {
    int l = 0, r = w - 1;
    while (l < w && row[4 * l + 3] < 244)
        ++l;
    while (r > l && row[4 * r + 3] < 244)
        --r;
    if (r - l < w / 3 || l >= w)
        return fallback;
    int inset = (r - l) / 40;
    color a = read_pixel(row + 4 * (l + inset)), b = read_pixel(row + 4 * (r - inset));
    if (a.a < .95f || b.a < .95f)
        return fallback;
    a = mul(a, 1 / a.a);
    b = mul(b, 1 / b.a);
    color avg = mix(a, b, .5f);
    return distance_rgb(a, b) < .12f && distance_rgb(avg, fallback) < .35f ? avg : fallback;
}

static inline float mask(color c, color matte) {
    // Suppress the dark translucent fringe of a flattened tile.
    return smooth((c.a - .84f) * 7) * smooth((distance_rgb(c, matte) - .065f * c.a) * 3.6f);
}

static inline color sample(const unsigned char *src, int w, int h, size_t stride, float x,
                           float y) {
    int ix = (int)floorf(x), iy = (int)floorf(y);
    int left = gnu_max(ix, 0), right = gnu_min(ix + 1, w - 1);
    const unsigned char *a = src + gnu_max(iy, 0) * stride;
    const unsigned char *b = src + gnu_min(iy + 1, h - 1) * stride;
    float edge = sat(fminf(x + 1, w - x)) * sat(fminf(y + 1, h - y));
    return mul(mix(mix(read_pixel(a + left * 4), read_pixel(a + right * 4), x - ix),
                   mix(read_pixel(b + left * 4), read_pixel(b + right * 4), x - ix), y - iy),
               edge);
}

struct geometry {
    point rotation, tilt;
    float size, round, sx, sy;
    int shape;
};

// Coordinates are in half-edges. Invert a perspective projection of a
// rotated plane once per sample, then apply independent layer rotations.
static inline point project(const struct geometry *g, float x, float y) {
    float z = g->size / (1 + (x * g->tilt.x + y * g->tilt.y) * .22f);
    return (point){x * z * g->sx, y * z * g->sy};
}

static inline float boundary(const struct geometry *g, point pos) {
    point p = inverse(pos, g->rotation);
    float x = fabsf(p.x), y = fabsf(p.y);
    if (g->shape == PRESET_OVAL)
        return sqrtf(x * x + y * y) - 1;
    if (g->shape == PRESET_SQUARE) {
        x += g->round - 1;
        y += g->round - 1;
        return sqrtf(square(fmaxf(x, 0)) + square(fmaxf(y, 0))) + fminf(fmaxf(x, y), 0) - g->round;
    }
    // Fourth- and eighth-power superellipses blended toward a square.
    float d = gnu_max(x, y);
    float t = square(square(x)) + square(square(y));
    if (g->shape == PRESET_IOS) {
        float high = square(square(square(x))) + square(square(square(y)));
        t = .42f * t + .58f * sqrtf(high);
    }
    return d + (sqrtf(sqrtf(t)) - d) * g->round - 1;
}

// For rotated superellipses the diagonals project past the original
// half-edge. Sample the support along one axis (fourfold symmetry).
static float rotation_fit(const struct geometry *g) {
    if (g->shape == PRESET_OVAL || !g->rotation.y)
        return 1;
    float c = fabsf(g->rotation.x), s = fabsf(g->rotation.y);
    if (g->shape == PRESET_SQUARE)
        return (c + s) * (1 - g->round) + g->round;
    float fit = 1;
    struct geometry local = *g;
    local.rotation = (point){1, 0};
    for (int i = 1; i < 32; ++i) {
        point ray = {i / 32.f, 1 - i / 32.f};
        fit = fmaxf(fit, (c * ray.x + s * ray.y) / (1 + boundary(&local, ray)));
    }
    return fit;
}

static float shadow_alpha(const struct geometry *g, point p, const struct preset_shadow *s,
                          float aa) {
    p.x -= q(s->x);
    p.y -= q(s->y);
    return smooth(.5f - .5f * boundary(g, p) / (q(s->radius) + aa));
}

// T identifiers in the model have no image payload. Use fixed, deterministic
// procedural masks in tile space so previews and cached icons agree.
static inline float noise(int x, int y) {
    uint32_t v = (uint32_t)x * 0x9e3779b1u ^ (uint32_t)y * 0x85ebca77u;
    v = (v ^ (v >> 16)) * 0x7feb352du;
    v = (v ^ (v >> 15)) * 0x846ca68bu;
    return (v ^ (v >> 16)) * (1.f / 4294967296.f);
}
static inline float pattern(int type, point p, float scale) {
    float x = p.x * scale, y = p.y * scale;
    int i = (int)floorf(x), j = (int)floorf(y);
    float u = x - i - .5f, v = y - j - .5f;
    float n = noise(i, j);
    switch (type) {
    case 1:
        return sat((.11f - u * u - v * v) * 20) * n;
    case 2:
        return .6f * sat(1 - fabsf(u + v) * 6);
    case 3:
        return sat((.24f - sqrtf(u * u + v * v)) * 12) * (.2f + .8f * n);
    case 4:
        return sat(1 - fabsf(fabsf(u) + fabsf(v) - .38f) * 10);
    case 5:
        return sat(1 - fminf(fabsf(u), fabsf(v)) * 14);
    case 7:
        return .18f * noise((int)(x * 7), (int)(y * 7)) + .48f * noise(i, (int)(y * 10));
    case 8:
        return noise((int)(x * 8), (int)(y * 8));
    case 9:
        return sat((n - .55f) * 4) * sat(1 - fabsf(u * v) * 72);
    case 12:
        return sat(1 - fabsf(u * u + v * v - .1f) * 24);
    case 14:
        return sat(1 - fabsf(v + .2f * sinf(x * 4)) * 10);
    case 15:
        return sat((noise((int)(x * 5), (int)(y * 5)) - .75f) * 5);
    default:
        return 0;
    }
}

static color resolve(struct preset_paint p, color app) {
    return p.app ? mul(app, sat(q(p.opacity))) : paint(p.color, p.opacity);
}

// Render the transformed glyph before writing any destination pixels. This
// also supplies the alpha plane for the directional long shadow.
static void glyph(const struct icon_preset *m, const struct geometry *g, const unsigned char *src,
                  int w, int h, size_t stride, color matte, bool separate, color ink, pixel *out,
                  color *rows) {
    bool whole = m->style == PRESET_NON_ADAPTIVE;
    int left = w, top = h, right = -1, bottom = -1;
    if (!whole) {
        for (int y = 0; y < h; ++y) {
            rows[y] = separate ? row_matte(src + y * stride, w, matte) : matte;
            for (int x = 0; x < w; ++x) {
                color c = read_pixel(src + y * stride + x * 4);
                if ((separate ? mask(c, rows[y]) : c.a) < .22f)
                    continue;
                left = gnu_min(left, x);
                right = gnu_max(right, x);
                top = gnu_min(top, y);
                bottom = gnu_max(bottom, y);
            }
        }
    }
    if (whole || right < left || bottom < top) {
        separate = false;
        left = top = 0;
        right = w - 1;
        bottom = h - 1;
    }
    bool keep_color = whole || (m->style == PRESET_ADAPTIVE && m->background.app);
    float extent = whole ? .81f : m->style == PRESET_ADAPTIVE ? .65f : .52f;
    float factor = gnu_max(right - left + 1, bottom - top + 1) / (2 * extent * q(m->zoom));
    float cx = (left + right) * .5f, cy = (top + bottom) * .5f;
    point rotation = direction(m->angle);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            point p = project(g, (2 * x + 1.f) / w - 1, (2 * y + 1.f) / h - 1);
            p.x -= q(m->x);
            p.y -= q(m->y);
            point uv = inverse(p, rotation);
            float sx = cx + uv.x * factor, sy = cy + uv.y * factor;
            if (sx <= left - 1 || sx >= right + 1 || sy <= top - 1 || sy >= bottom + 1) {
                out[y * w + x] = (pixel){};
                continue;
            }
            color c = sample(src, w, h, stride, sx, sy);
            if (separate)
                matte = rows[(int)gnu_clamp(sy + .5f, 0.f, h - 1.f)];
            if (keep_color) {
                if (separate)
                    c = mul(c, mask(c, matte));
            } else {
                // TEXTURE has no app label in a bitmap-only request.
                c = mul(ink, separate ? mask(c, matte) : c.a);
            }
            out[y * w + x] = encode(c);
        }
    }
}

// The pack uses horizontal and 45 degree sweeps. A sliding maximum along
// each ray reproduces a solid extrusion without repeatedly painting glyphs.
static void extrude(const pixel *glyphs, unsigned char *trail, int w, int h, int length,
                    bool diagonal, int *queue) {
    for (int start = diagonal ? 1 - w : 0; start < h; ++start) {
        int head = 0, tail = 0;
        for (int x = gnu_max(-start, 0); x < w; ++x) {
            int y = diagonal ? start + x : start;
            if (y >= h)
                break;
            int at = y * w + x, step = diagonal ? w + 1 : 1;
            while (head < tail && at - queue[head] > length * step)
                ++head;
            while (head < tail && glyphs[queue[tail - 1]].a <= glyphs[at].a)
                --tail;
            queue[tail++] = at;
            trail[at] = glyphs[queue[head]].a;
        }
    }
}

bool icon_preset_apply(const struct icon_preset *m, void *rgba, unsigned width, unsigned height,
                       size_t stride) {
    if (!m || !rgba || !width || !height || width > 2048 || height > 2048 || stride < width * 4 ||
        stride > SIZE_MAX / height || m->scale < 10 || m->zoom < 10 || m->light_radius < 0 ||
        (m->opacity && m->repeat < 10))
        return false;
    int w = width, h = height, count = w * h;
    bool has_trail = m->trail_length > 0 && m->trail_opacity > 0;
    // One per-call allocation. The row colors and extrusion queue are
    // needed in disjoint phases. Dimensions above bound all products.
    size_t scratch = sizeof(color) * h;
    if (has_trail)
        scratch = gnu_max(scratch, sizeof(int) * w);
    unsigned char *work = malloc(scratch + count * (sizeof(pixel) + has_trail));
    if (!work)
        return false;
    pixel *glyphs = (pixel *)(work + scratch);
    unsigned char *trail = has_trail ? (unsigned char *)(glyphs + count) : nullptr;

    color matte;
    bool separate;
    color app = palette(rgba, w, h, stride, &matte, &separate);
    color bg = resolve(m->background, app), fg = resolve(m->foreground, app);
    if (m->background.app && !m->foreground.app && distance_rgb(bg, fg) < .25f)
        bg = mul((color){app.r * .58f, app.g * .58f, app.b * .58f, 1}, bg.a);
    // Strokes in this pack all say APP_COLOR but carry individual border
    // colors, e.g. coordinated contrasting rims on fixed-color themes.
    color border = paint(m->stroke.color, m->stroke.opacity);
    color outer = paint(m->shadow.color, m->shadow.opacity);
    color inner = paint(m->inner.color, m->inner.opacity);
    color extrusion = paint(m->trail_color, m->trail_opacity);
    color tint = paint(m->tint, m->opacity);
    point horizontal = direction(m->horizontal), vertical = direction(m->vertical);
    point light = direction(m->light_angle), gloss = direction(m->gloss_angle);
    point texture = direction(m->turn);
    float pad =
        m->shadow.radius > 0 && outer.a
            ? fminf(.18f, q(m->shadow.radius) + fmaxf(fabsf(q(m->shadow.x)), fabsf(q(m->shadow.y))))
            : 0;
    struct geometry g = {.rotation = direction(m->rotation),
                         .tilt = {horizontal.y, vertical.y},
                         .size = (1 + pad + .2f * (fabsf(horizontal.y) + fabsf(vertical.y))) /
                                 q(m->scale),
                         .round = sat(q(m->radius)) * (m->shape == PRESET_SQUARE ? .24f : 1),
                         .sx = 1 / fmaxf(.2f, horizontal.x),
                         .sy = 1 / fmaxf(.2f, vertical.x),
                         .shape = m->shape};
    if (m->rotation)
        g.size *= rotation_fit(&g);
    float aa = g.size / gnu_min(w, h), tex_scale = 8 / fmaxf(.01f, q(m->repeat));
    if (m->style == PRESET_TEXTURE)
        memset(glyphs, 0, count * sizeof(pixel)); // Textual uses the Android-shaped app name.
    else
        glyph(m, &g, rgba, w, h, stride, matte, separate, fg, glyphs, (color *)work);
    if (has_trail) {
        bool diagonal = m->trail_angle == 45;
        int len = (int)(sat(q(m->trail_length)) * gnu_min(w, h) * (diagonal ? .7071f : 1) + .5f);
        extrude(glyphs, trail, w, h, len, diagonal, (int *)work);
    }

    for (int y = 0; y < h; ++y) {
        unsigned char *row = (unsigned char *)rgba + y * stride;
        for (int x = 0; x < w; ++x) {
            int at = y * w + x;
            point p = project(&g, (2 * x + 1.f) / w - 1, (2 * y + 1.f) / h - 1);
            float d = boundary(&g, p);
            float coverage = sat(.5f - .5f * d / aa);
            color result = {};
            if (m->shadow.radius > 0 && outer.a && coverage * bg.a < 1)
                result = mul(outer, shadow_alpha(&g, p, &m->shadow, aa));
            if (coverage > 0) {
                color c = bg;
                if (m->inner.radius > 0 && inner.a)
                    c = over(c, mul(inner, 1 - shadow_alpha(&g, p, &m->inner, aa)));
                if (tint.a)
                    c = over(c, mul(tint, pattern(m->texture, inverse(p, texture), tex_scale)));
                if (m->intensity) {
                    float r = q(m->light_radius);
                    float k =
                        m->linear
                            ? sat(.5f + .5f * (p.x * light.x + p.y * light.y) / (1 + r))
                            : sat(1 - (square(p.x - light.x * r) + square(p.y - light.y * r)) /
                                          square(1 + r));
                    c = over(c, mul((color){1, 1, 1, 1}, k * q(m->intensity)));
                }
                if (trail)
                    c = over(c, mul(extrusion, trail[at] / 255.f));
                c = over(c, read_pixel((const unsigned char *)&glyphs[at]));
                if (m->gloss) {
                    float k = p.x * gloss.x + p.y * gloss.y;
                    float v = k + q(m->gloss_radius) + .22f * (1 - p.x * p.x - p.y * p.y);
                    c = over(c, mul((color){1, 1, 1, 1}, smooth(.5f + .5f * v / aa) * q(m->gloss)));
                }
                if (m->width > 0)
                    c = over(c, mul(border, sat(.5f + .5f * (d + q(m->width)) / aa)));
                result = over(result, mul(c, coverage));
            }
            pixel value = encode(result);
            row[4 * x] = value.r;
            row[4 * x + 1] = value.g;
            row[4 * x + 2] = value.b;
            row[4 * x + 3] = value.a;
        }
    }
    free(work);
    return true;
}
