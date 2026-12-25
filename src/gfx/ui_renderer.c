// SPDX-License-Identifier: GPL-3.0-only
// Pure C23 Pixel-Faithful GlassyAss Renderer wired directly to native/ optics, layout,
// widgets, roles, WhiteSur/Android icons, and GNU FreeSans TTF rasterizer.
// ZERO malloc/free and ZERO JNI calls on active render/scroll/input hot paths.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "ui_renderer.h"
#include "../../native/home.h"
#include "../../native/dialplan.h"
#include "../../native/widgets.h"
#include "../../native/launcher_glass.h"
#include "../../native/mini.h"
#include "../../native/roles.h"
#include "../../native/control_layout.h"
#include "../../native/calculator.h"
#include "../../native/prefsmodel.h"
#include "../../native/power.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static const float GA_PI_F = 3.14159265358979323846f;

static inline float clampf(float v, float lo, float hi) {
    return GA_CLAMP(v, lo, hi);
}

static inline int32_t clampi(int32_t v, int32_t lo, int32_t hi) {
    return GA_CLAMP(v, lo, hi);
}

static inline uint32_t px_blend_over(uint32_t dst, uint8_t sr, uint8_t sg, uint8_t sb, uint8_t sa) {
    if (sa == 0u) return dst;
    if (sa == 255u) return ga_rgba(sr, sg, sb, 255u);
    uint32_t dr = dst & 0xFFu;
    uint32_t dg = (dst >> 8) & 0xFFu;
    uint32_t db = (dst >> 16) & 0xFFu;
    uint32_t inv = 255u - (uint32_t)sa;
    uint32_t r = ((uint32_t)sr * sa + dr * inv + 127u) / 255u;
    uint32_t g = ((uint32_t)sg * sa + dg * inv + 127u) / 255u;
    uint32_t b = ((uint32_t)sb * sa + db * inv + 127u) / 255u;
    return ga_rgba((uint8_t)r, (uint8_t)g, (uint8_t)b, 255u);
}

static inline uint32_t px_blend_rgba(uint32_t dst, uint32_t src, uint8_t extra_a) {
    uint32_t sa = ((src >> 24) * (uint32_t)extra_a + 127u) / 255u;
    if (sa == 0u) return dst;
    return px_blend_over(dst, (uint8_t)(src & 0xFFu), (uint8_t)((src >> 8) & 0xFFu),
                         (uint8_t)((src >> 16) & 0xFFu), (uint8_t)sa);
}

static inline uint32_t px_blend_premul(uint32_t dst, uint32_t src_pm, uint8_t extra_a) {
    uint32_t sa = ((src_pm >> 24) * (uint32_t)extra_a + 127u) / 255u;
    if (sa == 0u) return dst;
    uint32_t sr = ((src_pm & 0xFFu) * (uint32_t)extra_a + 127u) / 255u;
    uint32_t sg = (((src_pm >> 8) & 0xFFu) * (uint32_t)extra_a + 127u) / 255u;
    uint32_t sb = (((src_pm >> 16) & 0xFFu) * (uint32_t)extra_a + 127u) / 255u;
    uint32_t dr = dst & 0xFFu;
    uint32_t dg = (dst >> 8) & 0xFFu;
    uint32_t db = (dst >> 16) & 0xFFu;
    uint32_t inv = 255u - sa;
    uint32_t r = sr + (dr * inv + 127u) / 255u;
    uint32_t g = sg + (dg * inv + 127u) / 255u;
    uint32_t b = sb + (db * inv + 127u) / 255u;
    if (r > 255u) r = 255u;
    if (g > 255u) g = 255u;
    if (b > 255u) b = 255u;
    return ga_rgba((uint8_t)r, (uint8_t)g, (uint8_t)b, 255u);
}

static inline float sdf_rrect(float px, float py, float hw, float hh, float r) {
    float qx = fabsf(px) - (hw - r);
    float qy = fabsf(py) - (hh - r);
    float ox = qx > 0.0f ? qx : 0.0f;
    float oy = qy > 0.0f ? qy : 0.0f;
    float in_d = qx > qy ? qx : qy;
    if (in_d > 0.0f) in_d = 0.0f;
    return sqrtf(ox * ox + oy * oy) + in_d - r;
}

static void draw_rrect_fill(uint32_t *fb, uint32_t W, uint32_t H,
                            float x, float y, float w, float h, float r, uint32_t rgba) {
    if (!fb || w <= 0.0f || h <= 0.0f) return;
    uint8_t sr = (uint8_t)(rgba & 0xFFu);
    uint8_t sg = (uint8_t)((rgba >> 8) & 0xFFu);
    uint8_t sb = (uint8_t)((rgba >> 16) & 0xFFu);
    uint8_t sa = (uint8_t)((rgba >> 24) & 0xFFu);
    if (sa == 0u) return;

    int32_t x0 = clampi((int32_t)floorf(x - 1.0f), 0, (int32_t)W);
    int32_t y0 = clampi((int32_t)floorf(y - 1.0f), 0, (int32_t)H);
    int32_t x1 = clampi((int32_t)ceilf(x + w + 1.0f), 0, (int32_t)W);
    int32_t y1 = clampi((int32_t)ceilf(y + h + 1.0f), 0, (int32_t)H);
    float hw = w * 0.5f, hh = h * 0.5f;
    float cx = x + hw, cy = y + hh;
    float rad = clampf(r, 0.0f, hw < hh ? hw : hh);

    for (int32_t py = y0; py < y1; py++) {
        uint32_t *row = fb + (size_t)py * W;
        float dy = (float)py + 0.5f - cy;
        for (int32_t px = x0; px < x1; px++) {
            float dx = (float)px + 0.5f - cx;
            float d = sdf_rrect(dx, dy, hw, hh, rad);
            if (d >= 0.5f) continue;
            float cov = d <= -0.5f ? 1.0f : (0.5f - d);
            uint8_t eff_a = (uint8_t)((float)sa * cov + 0.5f);
            if (eff_a > 0u) row[px] = px_blend_over(row[px], sr, sg, sb, eff_a);
        }
    }
}

static void draw_rrect_stroke(uint32_t *fb, uint32_t W, uint32_t H,
                              float x, float y, float w, float h, float r,
                              float stroke_w, uint32_t rgba) {
    if (!fb || w <= 0.0f || h <= 0.0f || stroke_w <= 0.0f) return;
    uint8_t sr = (uint8_t)(rgba & 0xFFu);
    uint8_t sg = (uint8_t)((rgba >> 8) & 0xFFu);
    uint8_t sb = (uint8_t)((rgba >> 16) & 0xFFu);
    uint8_t sa = (uint8_t)((rgba >> 24) & 0xFFu);
    if (sa == 0u) return;

    int32_t x0 = clampi((int32_t)floorf(x - stroke_w - 1.0f), 0, (int32_t)W);
    int32_t y0 = clampi((int32_t)floorf(y - stroke_w - 1.0f), 0, (int32_t)H);
    int32_t x1 = clampi((int32_t)ceilf(x + w + stroke_w + 1.0f), 0, (int32_t)W);
    int32_t y1 = clampi((int32_t)ceilf(y + h + stroke_w + 1.0f), 0, (int32_t)H);
    float hw = w * 0.5f, hh = h * 0.5f;
    float cx = x + hw, cy = y + hh;
    float rad = clampf(r, 0.0f, hw < hh ? hw : hh);
    float half_s = stroke_w * 0.5f;

    for (int32_t py = y0; py < y1; py++) {
        uint32_t *row = fb + (size_t)py * W;
        float dy = (float)py + 0.5f - cy;
        for (int32_t px = x0; px < x1; px++) {
            float dx = (float)px + 0.5f - cx;
            float d = fabsf(sdf_rrect(dx, dy, hw, hh, rad)) - half_s;
            if (d >= 0.5f) continue;
            float cov = d <= -0.5f ? 1.0f : (0.5f - d);
            uint8_t eff_a = (uint8_t)((float)sa * cov + 0.5f);
            if (eff_a > 0u) row[px] = px_blend_over(row[px], sr, sg, sb, eff_a);
        }
    }
}

static void draw_circle_fill(uint32_t *fb, uint32_t W, uint32_t H,
                             float cx, float cy, float r, uint32_t rgba) {
    if (!fb || r <= 0.0f) return;
    uint8_t sr = (uint8_t)(rgba & 0xFFu);
    uint8_t sg = (uint8_t)((rgba >> 8) & 0xFFu);
    uint8_t sb = (uint8_t)((rgba >> 16) & 0xFFu);
    uint8_t sa = (uint8_t)((rgba >> 24) & 0xFFu);
    if (sa == 0u) return;

    int32_t x0 = clampi((int32_t)floorf(cx - r - 1.0f), 0, (int32_t)W);
    int32_t y0 = clampi((int32_t)floorf(cy - r - 1.0f), 0, (int32_t)H);
    int32_t x1 = clampi((int32_t)ceilf(cx + r + 1.0f), 0, (int32_t)W);
    int32_t y1 = clampi((int32_t)ceilf(cy + r + 1.0f), 0, (int32_t)H);

    for (int32_t py = y0; py < y1; py++) {
        uint32_t *row = fb + (size_t)py * W;
        float dy = (float)py + 0.5f - cy;
        for (int32_t px = x0; px < x1; px++) {
            float dx = (float)px + 0.5f - cx;
            float d = sqrtf(dx * dx + dy * dy) - r;
            if (d >= 0.5f) continue;
            float cov = d <= -0.5f ? 1.0f : (0.5f - d);
            uint8_t eff_a = (uint8_t)((float)sa * cov + 0.5f);
            if (eff_a > 0u) row[px] = px_blend_over(row[px], sr, sg, sb, eff_a);
        }
    }
}

static void draw_circle_stroke(uint32_t *fb, uint32_t W, uint32_t H,
                               float cx, float cy, float r, float stroke_w, uint32_t rgba) {
    if (!fb || r <= 0.0f || stroke_w <= 0.0f) return;
    uint8_t sr = (uint8_t)(rgba & 0xFFu);
    uint8_t sg = (uint8_t)((rgba >> 8) & 0xFFu);
    uint8_t sb = (uint8_t)((rgba >> 16) & 0xFFu);
    uint8_t sa = (uint8_t)((rgba >> 24) & 0xFFu);
    if (sa == 0u) return;

    float half_s = stroke_w * 0.5f;
    float outer = r + half_s + 1.0f;
    int32_t x0 = clampi((int32_t)floorf(cx - outer), 0, (int32_t)W);
    int32_t y0 = clampi((int32_t)floorf(cy - outer), 0, (int32_t)H);
    int32_t x1 = clampi((int32_t)ceilf(cx + outer), 0, (int32_t)W);
    int32_t y1 = clampi((int32_t)ceilf(cy + outer), 0, (int32_t)H);

    for (int32_t py = y0; py < y1; py++) {
        uint32_t *row = fb + (size_t)py * W;
        float dy = (float)py + 0.5f - cy;
        for (int32_t px = x0; px < x1; px++) {
            float dx = (float)px + 0.5f - cx;
            float d = fabsf(sqrtf(dx * dx + dy * dy) - r) - half_s;
            if (d >= 0.5f) continue;
            float cov = d <= -0.5f ? 1.0f : (0.5f - d);
            uint8_t eff_a = (uint8_t)((float)sa * cov + 0.5f);
            if (eff_a > 0u) row[px] = px_blend_over(row[px], sr, sg, sb, eff_a);
        }
    }
}

static void draw_line_aa(uint32_t *fb, uint32_t W, uint32_t H,
                         float x0, float y0, float x1, float y1,
                         float width, uint32_t rgba) {
    if (!fb || width <= 0.0f) return;
    uint8_t sr = (uint8_t)(rgba & 0xFFu);
    uint8_t sg = (uint8_t)((rgba >> 8) & 0xFFu);
    uint8_t sb = (uint8_t)((rgba >> 16) & 0xFFu);
    uint8_t sa = (uint8_t)((rgba >> 24) & 0xFFu);
    if (sa == 0u) return;

    float hr = width * 0.5f;
    float pad = hr + 1.2f;
    int32_t bx0 = clampi((int32_t)floorf((x0 < x1 ? x0 : x1) - pad), 0, (int32_t)W);
    int32_t by0 = clampi((int32_t)floorf((y0 < y1 ? y0 : y1) - pad), 0, (int32_t)H);
    int32_t bx1 = clampi((int32_t)ceilf((x0 > x1 ? x0 : x1) + pad), 0, (int32_t)W);
    int32_t by1 = clampi((int32_t)ceilf((y0 > y1 ? y0 : y1) + pad), 0, (int32_t)H);

    float vx = x1 - x0, vy = y1 - y0;
    float len2 = vx * vx + vy * vy;
    float inv_len2 = len2 > 1e-6f ? (1.0f / len2) : 0.0f;

    for (int32_t py = by0; py < by1; py++) {
        uint32_t *row = fb + (size_t)py * W;
        float fy = (float)py + 0.5f - y0;
        for (int32_t px = bx0; px < bx1; px++) {
            float fx = (float)px + 0.5f - x0;
            float t = clampf((fx * vx + fy * vy) * inv_len2, 0.0f, 1.0f);
            float dx = fx - vx * t;
            float dy = fy - vy * t;
            float d = sqrtf(dx * dx + dy * dy) - hr;
            if (d >= 0.5f) continue;
            float cov = d <= -0.5f ? 1.0f : (0.5f - d);
            uint8_t eff_a = (uint8_t)((float)sa * cov + 0.5f);
            if (eff_a > 0u) row[px] = px_blend_over(row[px], sr, sg, sb, eff_a);
        }
    }
}

static inline uint32_t sample_bilinear(const uint32_t *src, uint32_t sw, uint32_t sh, float fx, float fy) {
    fx = clampf(fx, 0.0f, (float)sw - 1.001f);
    fy = clampf(fy, 0.0f, (float)sh - 1.001f);
    uint32_t x0 = (uint32_t)fx;
    uint32_t y0 = (uint32_t)fy;
    uint32_t x1 = x0 + 1u < sw ? x0 + 1u : x0;
    uint32_t y1 = y0 + 1u < sh ? y0 + 1u : y0;
    uint32_t wx = (uint32_t)((fx - (float)x0) * 256.0f);
    uint32_t wy = (uint32_t)((fy - (float)y0) * 256.0f);
    uint32_t iwx = 256u - wx;
    uint32_t iwy = 256u - wy;

    uint32_t p00 = src[(size_t)y0 * sw + x0];
    uint32_t p10 = src[(size_t)y0 * sw + x1];
    uint32_t p01 = src[(size_t)y1 * sw + x0];
    uint32_t p11 = src[(size_t)y1 * sw + x1];

    uint32_t w00 = (iwx * iwy) >> 8;
    uint32_t w10 = (wx * iwy) >> 8;
    uint32_t w01 = (iwx * wy) >> 8;
    uint32_t w11 = 256u - w00 - w10 - w01;

    uint32_t r = ((p00 & 0xFFu) * w00 + (p10 & 0xFFu) * w10 + (p01 & 0xFFu) * w01 + (p11 & 0xFFu) * w11) >> 8;
    uint32_t g = (((p00 >> 8) & 0xFFu) * w00 + ((p10 >> 8) & 0xFFu) * w10 + ((p01 >> 8) & 0xFFu) * w01 + ((p11 >> 8) & 0xFFu) * w11) >> 8;
    uint32_t b = (((p00 >> 16) & 0xFFu) * w00 + ((p10 >> 16) & 0xFFu) * w10 + ((p01 >> 16) & 0xFFu) * w01 + ((p11 >> 16) & 0xFFu) * w11) >> 8;
    uint32_t a = (((p00 >> 24) & 0xFFu) * w00 + ((p10 >> 24) & 0xFFu) * w10 + ((p01 >> 24) & 0xFFu) * w01 + ((p11 >> 24) & 0xFFu) * w11) >> 8;
    return ga_rgba((uint8_t)r, (uint8_t)g, (uint8_t)b, (uint8_t)a);
}

static void blit_fullscreen_scaled(uint32_t *fb, uint32_t W, uint32_t H,
                                   const uint32_t *src, uint32_t sw, uint32_t sh) {
    if (!fb || !src || sw == 0u || sh == 0u) return;
    if (sw == W && sh == H) {
        memcpy(fb, src, (size_t)W * (size_t)H * 4u);
        return;
    }
    float sx = (float)sw / (float)W;
    float sy = (float)sh / (float)H;
    for (uint32_t y = 0u; y < H; y++) {
        uint32_t *row = fb + (size_t)y * W;
        float fy = ((float)y + 0.5f) * sy - 0.5f;
        for (uint32_t x = 0u; x < W; x++) {
            float fx = ((float)x + 0.5f) * sx - 0.5f;
            row[x] = sample_bilinear(src, sw, sh, fx, fy);
        }
    }
}

static void blit_rgba_scaled(uint32_t *fb, uint32_t W, uint32_t H,
                             const uint32_t *src, uint32_t sw, uint32_t sh,
                             float dx, float dy, float dw, float dh, uint8_t alpha) {
    if (!fb || !src || sw == 0u || sh == 0u || dw <= 0.0f || dh <= 0.0f || alpha == 0u) return;
    int32_t x0 = clampi((int32_t)floorf(dx), 0, (int32_t)W);
    int32_t y0 = clampi((int32_t)floorf(dy), 0, (int32_t)H);
    int32_t x1 = clampi((int32_t)ceilf(dx + dw), 0, (int32_t)W);
    int32_t y1 = clampi((int32_t)ceilf(dy + dh), 0, (int32_t)H);
    float inv_w = (float)sw / dw;
    float inv_h = (float)sh / dh;
    for (int32_t py = y0; py < y1; py++) {
        uint32_t *row = fb + (size_t)py * W;
        float fy = ((float)py + 0.5f - dy) * inv_h - 0.5f;
        for (int32_t px = x0; px < x1; px++) {
            float fx = ((float)px + 0.5f - dx) * inv_w - 0.5f;
            uint32_t sp = sample_bilinear(src, sw, sh, fx, fy);
            row[px] = px_blend_rgba(row[px], sp, alpha);
        }
    }
}

static void draw_triangle_fill(uint32_t *fb, uint32_t W, uint32_t H,
                               float x0, float y0, float x1, float y1, float x2, float y2, uint32_t rgba) {
    if (!fb) return;
    uint8_t sr = (uint8_t)(rgba & 0xFFu), sg = (uint8_t)((rgba >> 8) & 0xFFu);
    uint8_t sb = (uint8_t)((rgba >> 16) & 0xFFu), sa = (uint8_t)((rgba >> 24) & 0xFFu);
    if (sa == 0u) return;
    float minx = fminf(x0, fminf(x1, x2)), maxx = fmaxf(x0, fmaxf(x1, x2));
    float miny = fminf(y0, fminf(y1, y2)), maxy = fmaxf(y0, fmaxf(y1, y2));
    int32_t bx0 = clampi((int32_t)floorf(minx), 0, (int32_t)W);
    int32_t by0 = clampi((int32_t)floorf(miny), 0, (int32_t)H);
    int32_t bx1 = clampi((int32_t)ceilf(maxx), 0, (int32_t)W);
    int32_t by1 = clampi((int32_t)ceilf(maxy), 0, (int32_t)H);
    float area = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
    if (fabsf(area) < 1e-4f) return;
    float sgn = area > 0.0f ? 1.0f : -1.0f;
    for (int32_t py = by0; py < by1; py++) {
        uint32_t *row = fb + (size_t)py * W;
        float fy = (float)py + 0.5f;
        for (int32_t px = bx0; px < bx1; px++) {
            float fx = (float)px + 0.5f;
            float e0 = ((x1 - x0) * (fy - y0) - (y1 - y0) * (fx - x0)) * sgn;
            float e1 = ((x2 - x1) * (fy - y1) - (y2 - y1) * (fx - x1)) * sgn;
            float e2 = ((x0 - x2) * (fy - y2) - (y0 - y2) * (fx - x2)) * sgn;
            if (e0 >= 0.0f && e1 >= 0.0f && e2 >= 0.0f) {
                row[px] = px_blend_over(row[px], sr, sg, sb, sa);
            }
        }
    }
}

static void draw_arc_stroke(uint32_t *fb, uint32_t W, uint32_t H,
                            float cx, float cy, float r, float a0_deg, float a1_deg,
                            float stroke_w, uint32_t rgba) {
    int segs = 12;
    for (int i = 0; i < segs; i++) {
        float t0 = (a0_deg + (a1_deg - a0_deg) * (float)i / (float)segs) * GA_PI_F / 180.0f;
        float t1 = (a0_deg + (a1_deg - a0_deg) * (float)(i + 1) / (float)segs) * GA_PI_F / 180.0f;
        draw_line_aa(fb, W, H, cx + cosf(t0) * r, cy + sinf(t0) * r,
                     cx + cosf(t1) * r, cy + sinf(t1) * r, stroke_w, rgba);
    }
}

// Exact 10-stop LiteFinish.SKY glossy cyan Aero glass gradient from LiteFinish.java!
static void draw_aero_pane(uint32_t *fb, uint32_t W, uint32_t H,
                           float x, float y, float w, float h, float r, float density) {
    static const uint32_t kSky[10] = {
        0xb5e5fcffu, 0x918adcf9u, 0x8661c2f5u, 0x8646a8e1u, 0x81358dcau,
        0xb20c5088u, 0xb013609eu, 0x9c117ab6u, 0x8934cfe0u, 0xa88effefu
    };
    if (!fb || w <= 0.0f || h <= 0.0f) return;
    int32_t x0 = clampi((int32_t)floorf(x - 1.0f), 0, (int32_t)W);
    int32_t y0 = clampi((int32_t)floorf(y - 1.0f), 0, (int32_t)H);
    int32_t x1 = clampi((int32_t)ceilf(x + w + 1.0f), 0, (int32_t)W);
    int32_t y1 = clampi((int32_t)ceilf(y + h + 1.0f), 0, (int32_t)H);
    float hw = w * 0.5f, hh = h * 0.5f;
    float cx = x + hw, cy = y + hh;
    float rad = clampf(r, 0.0f, hw < hh ? hw : hh);

    for (int32_t py = y0; py < y1; py++) {
        uint32_t *row = fb + (size_t)py * W;
        float dy = (float)py + 0.5f - cy;
        float t = clampf(((float)py + 0.5f - y) / h, 0.0f, 1.0f) * 9.0f;
        int idx = clampi((int)t, 0, 8);
        float frac = t - (float)idx;
        uint32_t c0 = kSky[idx], c1 = kSky[idx + 1];
        uint8_t sa = (uint8_t)((float)((c0 >> 24) & 0xFFu) + ((float)((c1 >> 24) & 0xFFu) - (float)((c0 >> 24) & 0xFFu)) * frac);
        uint8_t sr = (uint8_t)((float)((c0 >> 16) & 0xFFu) + ((float)((c1 >> 16) & 0xFFu) - (float)((c0 >> 16) & 0xFFu)) * frac);
        uint8_t sg = (uint8_t)((float)((c0 >> 8) & 0xFFu) + ((float)((c1 >> 8) & 0xFFu) - (float)((c0 >> 8) & 0xFFu)) * frac);
        uint8_t sb = (uint8_t)((float)(c0 & 0xFFu) + ((float)(c1 & 0xFFu) - (float)(c0 & 0xFFu)) * frac);
        for (int32_t px = x0; px < x1; px++) {
            float dx = (float)px + 0.5f - cx;
            float d = sdf_rrect(dx, dy, hw, hh, rad);
            if (d >= 0.5f) continue;
            float cov = d <= -0.5f ? 1.0f : (0.5f - d);
            uint8_t ea = (uint8_t)((float)sa * cov + 0.5f);
            if (ea > 0u) row[px] = px_blend_over(row[px], sr, sg, sb, ea);
        }
    }
    float sw = fmaxf(1.0f, roundf(0.7f * density));
    draw_rrect_stroke(fb, W, H, x + sw * 0.5f, y + sw * 0.5f, w - sw, h - sw,
                      rad - sw * 0.5f, sw, ga_argb_to_rgba(0x93d7faffu));
}

static uint8_t effective_render_mode(const struct ga_launcher_state *st) {
    if (!st) return GA_RENDER_FULL;
    if (st->settings.render_mode != GA_RENDER_AUTO) return st->settings.render_mode;
    int m = automatic_mode((st->device.flags & 1u) != 0u,
                           st->device.total_ram_bytes,
                           st->device.cpu_count > 0 ? st->device.cpu_count : 4,
                           st->device.heap_class_mb > 0 ? st->device.heap_class_mb : 128,
                           st->device.api_level > 0 ? st->device.api_level : 26);
    return (uint8_t)m; // Matches enum ga_render_mode (1=FULL, 2=FROST, 3=AERO, 4=FAST)
}

static void blit_rect_direct(uint32_t *fb, uint32_t W, uint32_t H,
                             const uint32_t *src, uint32_t sw, uint32_t sh,
                             float sx0, float sy0, float sx1, float sy1,
                             float dx0, float dy0, float dx1, float dy1) {
    if (!fb || !src || dx1 <= dx0 || dy1 <= dy0) return;
    int32_t x0 = clampi((int32_t)floorf(dx0), 0, (int32_t)W);
    int32_t y0 = clampi((int32_t)floorf(dy0), 0, (int32_t)H);
    int32_t x1 = clampi((int32_t)ceilf(dx1), 0, (int32_t)W);
    int32_t y1 = clampi((int32_t)ceilf(dy1), 0, (int32_t)H);
    float cw = sx1 - sx0, ch = sy1 - sy0;
    float dw = dx1 - dx0, dh = dy1 - dy0;
    for (int32_t py = y0; py < y1; py++) {
        uint32_t *row = fb + (size_t)py * W;
        float fy = sy0 + ((float)py + 0.5f - dy0) * (ch / dh) - 0.5f;
        for (int32_t px = x0; px < x1; px++) {
            float fx = sx0 + ((float)px + 0.5f - dx0) * (cw / dw) - 0.5f;
            row[px] = sample_bilinear(src, sw, sh, fx, fy);
        }
    }
}

static void blit_glass_pane(uint32_t *fb, uint32_t W, uint32_t H,
                            const uint32_t *glass, uint32_t gw, uint32_t gh,
                            float x, float y, float w, float h, float r,
                            uint32_t tint_rgba, uint32_t rim_rgba, float rim_w) {
    if (!fb || w <= 0.0f || h <= 0.0f) return;
    int32_t x0 = clampi((int32_t)floorf(x - 1.0f), 0, (int32_t)W);
    int32_t y0 = clampi((int32_t)floorf(y - 1.0f), 0, (int32_t)H);
    int32_t x1 = clampi((int32_t)ceilf(x + w + 1.0f), 0, (int32_t)W);
    int32_t y1 = clampi((int32_t)ceilf(y + h + 1.0f), 0, (int32_t)H);
    float hw = w * 0.5f, hh = h * 0.5f;
    float cx = x + hw, cy = y + hh;
    float rad = clampf(r, 0.0f, hw < hh ? hw : hh);
    float sx_scale = glass ? ((float)gw / (float)W) : 0.0f;
    float sy_scale = glass ? ((float)gh / (float)H) : 0.0f;

    uint8_t tr = (uint8_t)(tint_rgba & 0xFFu);
    uint8_t tg = (uint8_t)((tint_rgba >> 8) & 0xFFu);
    uint8_t tb = (uint8_t)((tint_rgba >> 16) & 0xFFu);
    uint8_t ta = (uint8_t)((tint_rgba >> 24) & 0xFFu);

    for (int32_t py = y0; py < y1; py++) {
        uint32_t *row = fb + (size_t)py * W;
        float dy = (float)py + 0.5f - cy;
        float sy = ((float)py + 0.5f) * sy_scale - 0.5f;
        for (int32_t px = x0; px < x1; px++) {
            float dx = (float)px + 0.5f - cx;
            float d = sdf_rrect(dx, dy, hw, hh, rad);
            if (d >= 0.5f) continue;
            float cov = d <= -0.5f ? 1.0f : (0.5f - d);
            uint32_t base = row[px];
            if (glass) {
                float sx = ((float)px + 0.5f) * sx_scale - 0.5f;
                uint32_t gp = sample_bilinear(glass, gw, gh, sx, sy);
                uint8_t ga = (uint8_t)(cov * 255.0f + 0.5f);
                base = px_blend_over(base, (uint8_t)(gp & 0xFFu), (uint8_t)((gp >> 8) & 0xFFu),
                                     (uint8_t)((gp >> 16) & 0xFFu), ga);
            }
            if (ta > 0u) {
                uint8_t eta = (uint8_t)((float)ta * cov + 0.5f);
                base = px_blend_over(base, tr, tg, tb, eta);
            }
            row[px] = base;
        }
    }
    if ((rim_rgba >> 24) > 0u && rim_w > 0.0f) {
        draw_rrect_stroke(fb, W, H, x + rim_w * 0.5f, y + rim_w * 0.5f,
                          w - rim_w, h - rim_w, rad - rim_w * 0.5f, rim_w, rim_rgba);
    }
}

// Continuous squircle mask matching Artwork.outline (r = 0.299*e, k = 0.092*e -> superellipse n ~= 4.5)
static void apply_squircle_and_rim(uint32_t *rgba, uint32_t edge,
                                   const uint32_t *rim, uint32_t rim_edge) {
    if (!rgba || edge == 0u) return;
    float half = (float)edge * 0.5f;
    float inv_half = 1.0f / half;
    float rad = (float)edge * 0.235f;
    for (uint32_t y = 0u; y < edge; y++) {
        float dy = ((float)y + 0.5f) - half;
        float ny = fabsf(dy) * inv_half;
        float ny4 = ny * ny * ny * ny;
        for (uint32_t x = 0u; x < edge; x++) {
            float dx = ((float)x + 0.5f) - half;
            float nx = fabsf(dx) * inv_half;
            // Blend superellipse n=4.6 with smooth AA edge for true Apple/WhiteSur continuous corners
            float nx4 = nx * nx * nx * nx;
            float se = powf(nx4 * sqrtf(nx) + ny4 * sqrtf(ny), 1.0f / 4.5f);
            float d_px = (se - 1.0f) * half;
            (void)rad;
            float cov = clampf(0.5f - d_px, 0.0f, 1.0f);
            uint32_t p = rgba[(size_t)y * edge + x];
            uint32_t a = (uint32_t)((float)((p >> 24) & 0xFFu) * cov + 0.5f);
            if (a == 0u) {
                rgba[(size_t)y * edge + x] = 0u;
                continue;
            }
            p = (p & 0x00FFFFFFu) | (a << 24);
            if (rim && rim_edge > 0u) {
                float rx = ((float)x + 0.5f) * ((float)rim_edge / (float)edge) - 0.5f;
                float ry = ((float)y + 0.5f) * ((float)rim_edge / (float)edge) - 0.5f;
                uint32_t rp = sample_bilinear(rim, rim_edge, rim_edge, rx, ry);
                uint32_t ra = (rp >> 24) & 0xFFu;
                if (ra > 0u) {
                    uint32_t rr = rp & 0xFFu;
                    uint32_t rg = (rp >> 8) & 0xFFu;
                    uint32_t rb = (rp >> 16) & 0xFFu;
                    uint32_t inv = 255u - ra;
                    uint32_t dr = p & 0xFFu;
                    uint32_t dg = (p >> 8) & 0xFFu;
                    uint32_t db = (p >> 16) & 0xFFu;
                    uint32_t out_r = rr + (dr * inv + 127u) / 255u;
                    uint32_t out_g = rg + (dg * inv + 127u) / 255u;
                    uint32_t out_b = rb + (db * inv + 127u) / 255u;
                    if (out_r > 255u) out_r = 255u;
                    if (out_g > 255u) out_g = 255u;
                    if (out_b > 255u) out_b = 255u;
                    p = ga_rgba((uint8_t)out_r, (uint8_t)out_g, (uint8_t)out_b, (uint8_t)a);
                }
            }
            rgba[(size_t)y * edge + x] = p;
        }
    }
}

static void push_hit(struct ga_scene_engine *se, float x, float y, float w, float h,
                     uint16_t kind, int16_t arg0, int32_t arg1) {
    if (!se || se->hit_count >= GA_UI_MAX_HIT_BOXES) return;
    struct ga_hit_box *hb = &se->hits[se->hit_count++];
    hb->x = x; hb->y = y; hb->w = w; hb->h = h;
    hb->kind = kind; hb->arg0 = arg0; hb->arg1 = arg1;
}

const struct ga_hit_box *ga_scene_hit_test(const struct ga_scene_engine *se, float x, float y) {
    if (!se) return nullptr;
    // Reverse order so top-most overlays win
    for (int32_t i = (int32_t)se->hit_count - 1; i >= 0; i--) {
        const struct ga_hit_box *hb = &se->hits[i];
        if (x >= hb->x && x <= hb->x + hb->w && y >= hb->y && y <= hb->y + hb->h) {
            return hb;
        }
    }
    return nullptr;
}

static struct ga_ttf_font *pick_font(struct ga_scene_engine *se, bool bold) {
    if (bold && se->font_bold.loaded) return &se->font_bold;
    if (se->font_reg.loaded) return &se->font_reg;
    if (se->font_bold.loaded) return &se->font_bold;
    return nullptr;
}

static void draw_text(struct ga_scene_engine *se, bool bold, float x, float baseline_y,
                      float px_size, uint32_t rgba, int align, float max_w, const char *utf8) {
    struct ga_ttf_font *f = pick_font(se, bold);
    if (!f || !utf8 || !utf8[0]) return;
    ga_ttf_draw_utf8(f, se->fb_rgba, se->width, se->height, se->width,
                     x, baseline_y, px_size, rgba, align, max_w, utf8);
}

static void draw_text_shadow(struct ga_scene_engine *se, bool bold, float x, float baseline_y,
                             float px_size, uint32_t rgba, int align, float max_w, const char *utf8) {
    struct ga_ttf_font *f = pick_font(se, bold);
    if (!f || !utf8 || !utf8[0]) return;
    ga_ttf_draw_utf8_shadow(f, se->fb_rgba, se->width, se->height, se->width,
                            x, baseline_y, px_size, rgba, ga_rgba(0, 0, 0, 155),
                            se->density * 0.9f, align, max_w, utf8);
}

// Word-wrapped centered paragraph helper (for Welcome subtitle)
static void draw_wrapped_center(struct ga_scene_engine *se, bool bold, float cx, float top_y,
                                float px_size, float max_w, float line_h, uint32_t rgba, const char *text) {
    struct ga_ttf_font *f = pick_font(se, bold);
    if (!f || !text || !text[0]) return;
    char line[128];
    const char *p = text;
    float y = top_y;
    while (*p) {
        while (*p == ' ') p++;
        if (!*p) break;
        size_t len = 0;
        size_t last_space = 0;
        while (p[len] && len < sizeof(line) - 1u) {
            line[len] = p[len];
            line[len + 1u] = '\0';
            if (p[len] == ' ') last_space = len;
            float w = ga_ttf_measure_utf8(f, line, px_size);
            if (w > max_w && len > 0u) {
                if (last_space > 0u) len = last_space;
                break;
            }
            len++;
        }
        line[len] = '\0';
        draw_text(se, bold, cx, y, px_size, rgba, 1, max_w + 16.0f, line);
        p += len;
        y += line_h;
    }
}

static void update_calendar_clock_time(struct ga_scene_engine *se) {
    time_t now = time(nullptr);
    struct tm tm_buf;
    struct tm *t = localtime_r(&now, &tm_buf);
    if (!t) return;
    static const char *const kMonths[12] = {
        "JANUARY", "FEBRUARY", "MARCH", "APRIL", "MAY", "JUNE",
        "JULY", "AUGUST", "SEPTEMBER", "OCTOBER", "NOVEMBER", "DECEMBER"
    };
    if (t->tm_hour != se->last_hour || t->tm_min != se->last_minute) {
        se->last_hour = t->tm_hour;
        se->last_minute = t->tm_min;
        dial_minute(t->tm_hour, t->tm_min, se->minute_angles);
    }
    if (t->tm_mday != se->today_day || t->tm_mon != se->today_month || t->tm_year != se->today_year) {
        se->today_day = t->tm_mday;
        se->today_month = t->tm_mon;
        se->today_year = t->tm_year;
        int m = clampi(t->tm_mon, 0, 11);
        snprintf(se->month_name, sizeof(se->month_name), "%s", kMonths[m]);
        struct tm first = *t;
        first.tm_mday = 1;
        mktime(&first);
        // Monday=0 .. Sunday=6
        se->month_offset = (first.tm_wday + 6) % 7;
        static const int kDays[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
        int yr = t->tm_year + 1900;
        bool leap = ((yr % 4 == 0) && (yr % 100 != 0)) || (yr % 400 == 0);
        se->month_days = kDays[m] + ((m == 1 && leap) ? 1 : 0);
    }
}

// ---------------------------------------------------------------------------
// Lifecycle & Cold-Path Allocation
// ---------------------------------------------------------------------------
static bool alloc_fb_buffers(struct ga_scene_engine *se, uint32_t w, uint32_t h) {
    if (w == 0u || h == 0u) return false;
    uint32_t pixels = w * h;
    if (pixels > se->fb_cap_pixels || !se->bg_rgba || !se->glass_rgba || !se->fb_rgba) {
        free(se->bg_rgba);
        free(se->glass_rgba);
        free(se->fb_rgba);
        free(se->blur_rgba);
        se->bg_rgba = (uint32_t *)calloc(pixels, sizeof(uint32_t));
        se->glass_rgba = (uint32_t *)calloc(pixels, sizeof(uint32_t));
        se->fb_rgba = (uint32_t *)calloc(pixels, sizeof(uint32_t));
        se->blur_w = w >= 4u ? (w / 4u) : 1u;
        se->blur_h = h >= 4u ? (h / 4u) : 1u;
        se->blur_rgba = (uint32_t *)calloc((size_t)se->blur_w * se->blur_h, sizeof(uint32_t));
        if (!se->bg_rgba || !se->glass_rgba || !se->fb_rgba || !se->blur_rgba) {
            return false;
        }
        se->fb_cap_pixels = pixels;
    }
    se->width = w;
    se->height = h;
    se->scene_baked = false;
    return true;
}

bool ga_scene_init(struct ga_scene_engine *se, uint32_t w, uint32_t h, float density) {
    if (!se) return false;
    memset(se, 0, sizeof(*se));
    se->density = density > 0.5f ? density : 2.0f;
    se->last_hour = -1;
    se->last_minute = -1;
    se->baked_palette = -999;
    se->cc_drag_slider = -1;
    se->cc_timeout_sec = 1800; // 30m default matching ref_control_center.png
    se->lib_expanded_cat = -1;
    se->open_folder_item = -1;
    se->weather_sky_sym = -1;

    // Pre-allocate 8 MiB icon pool (~256 icons @ 88x88 RGBA) once at startup
    se->icon_pool_cap_px = 2u * 1024u * 1024u;
    se->icon_pool = (uint32_t *)calloc(se->icon_pool_cap_px, sizeof(uint32_t));
    if (!se->icon_pool) return false;

    // Seed native Liquid Ass optics defaults
    prefs_edit(&se->glass_prefs, PREFS_RECIPE, 0, -1);
    se->glass_prefs.enabled = true;
    prefs_edit(&se->glass_prefs, PREFS_LOAD, 0, 0);
    struct prefs_material mat = prefs_material(&se->glass_prefs);
    memcpy(se->optics, mat.blurred, sizeof(se->optics));

    // Precompute native clock dials (60 ticks + 12 digit positions)
    clock_dial(false, se->round_dial);
    clock_dial(true, se->icon_dial);
    calculator_reset(&se->calc);
    update_calendar_clock_time(se);

    // Precompute initial grid_profile so native_home.g is always valid before first bake
    struct display init_disp = {
        .top = (int)(24.0f * se->density),
        .bottom = (int)(16.0f * se->density),
        .columns = 4,
        .pill_width = (int)(86.0f * se->density),
    };
    se->native_home.g = grid_profile((int)(w > 0u ? w : 320u), (int)(h > 0u ? h : 640u),
                                     se->density, init_disp, true, 100);
    grid_widgets(&se->native_home.g, BOTH_WIDGETS);

    return alloc_fb_buffers(se, w > 0u ? w : 320u, h > 0u ? h : 640u);
}

void ga_scene_destroy(struct ga_scene_engine *se) {
    if (!se) return;
    ga_ttf_destroy(&se->font_reg);
    ga_ttf_destroy(&se->font_bold);
    free(se->bg_rgba);
    free(se->glass_rgba);
    free(se->blur_rgba);
    free(se->icon_rim_rgba);
    free(se->fb_rgba);
    free(se->icon_pool);
    free(se->weather_sky_rgba);
    memset(se, 0, sizeof(*se));
}

void ga_scene_resize(struct ga_scene_engine *se, uint32_t w, uint32_t h, float density,
                     int32_t top, int32_t bottom, int32_t left, int32_t right) {
    if (!se || w == 0u || h == 0u) return;
    if (density > 0.5f) se->density = density;
    se->inset_top = top;
    se->inset_bottom = bottom;
    se->inset_left = left;
    se->inset_right = right;
    if (w != se->width || h != se->height) {
        alloc_fb_buffers(se, w, h);
    }
    se->scene_baked = false;
}

bool ga_scene_load_font(struct ga_scene_engine *se, bool bold, const uint8_t *ttf, size_t len) {
    if (!se || !ttf || len < 64u) return false;
    struct ga_ttf_font *target = bold ? &se->font_bold : &se->font_reg;
    return ga_ttf_init(target, ttf, len, true);
}

void ga_scene_set_default_handlers(struct ga_scene_engine *se, const char handlers[ROLE_HANDLERS][64]) {
    if (!se || !handlers) return;
    memcpy(se->default_handlers, handlers, sizeof(se->default_handlers));
    se->workspace_dirty = true;
}

static struct ga_icon_slot *find_icon_slot(struct ga_scene_engine *se, uint64_t app_id) {
    for (uint32_t i = 0u; i < GA_UI_MAX_ICONS; i++) {
        if (se->icons[i].app_id == app_id && (se->icons[i].valid || se->icons[i].requested)) {
            return &se->icons[i];
        }
    }
    return nullptr;
}

static struct ga_icon_slot *alloc_icon_slot(struct ga_scene_engine *se, uint64_t app_id) {
    struct ga_icon_slot *existing = find_icon_slot(se, app_id);
    if (existing) return existing;
    for (uint32_t i = 0u; i < GA_UI_MAX_ICONS; i++) {
        if (!se->icons[i].valid && !se->icons[i].requested) {
            se->icons[i].app_id = app_id;
            return &se->icons[i];
        }
    }
    return nullptr;
}

bool ga_scene_ingest_icon_rgba(struct ga_scene_engine *se, uint64_t app_id,
                               const uint32_t *src_rgba, uint32_t edge, bool is_whitesur) {
    if (!se || !src_rgba || edge == 0u || edge > 192u || !se->icon_pool) return false;
    struct ga_icon_slot *slot = alloc_icon_slot(se, app_id);
    if (!slot) return false;

    uint32_t px_count = edge * edge;
    uint32_t pool_off = slot->pool_offset;
    if (!slot->valid || slot->edge != edge) {
        if (se->icon_pool_used_px + px_count > se->icon_pool_cap_px) return false;
        pool_off = se->icon_pool_used_px;
        se->icon_pool_used_px += px_count;
    }
    uint32_t *dst = se->icon_pool + pool_off;

    if (is_whitesur) {
        memcpy(dst, src_rgba, (size_t)px_count * 4u);
    } else {
        // Exact Artwork.drawSource + native/icon.c icon_fit() crop onto white tile!
        struct icon_fit fit = icon_fit((const uint8_t *)src_rgba, (int)edge * 4, (int)edge);
        int fw = fit.right - fit.left;
        int fh = fit.bottom - fit.top;
        for (uint32_t i = 0u; i < px_count; i++) dst[i] = 0xFFFFFFFFu;
        if (fw > 0 && fh > 0) {
            float target_span = (fit.fill ? 1.0f : 0.73f) * (float)edge;
            float max_dim = (float)(fw > fh ? fw : fh);
            float scale = target_span / max_dim;
            float dw = (float)fw * scale;
            float dh = (float)fh * scale;
            float ox = ((float)edge - dw) * 0.5f;
            float oy = ((float)edge - dh) * 0.5f;
            for (uint32_t y = 0u; y < edge; y++) {
                float sy = ((float)y + 0.5f - oy) / scale + (float)fit.top - 0.5f;
                if (sy < (float)fit.top - 0.5f || sy > (float)fit.bottom - 0.5f) continue;
                for (uint32_t x = 0u; x < edge; x++) {
                    float sx = ((float)x + 0.5f - ox) / scale + (float)fit.left - 0.5f;
                    if (sx < (float)fit.left - 0.5f || sx > (float)fit.right - 0.5f) continue;
                    uint32_t sp = sample_bilinear(src_rgba, edge, edge, sx, sy);
                    dst[(size_t)y * edge + x] = px_blend_rgba(dst[(size_t)y * edge + x], sp, 255u);
                }
            }
        } else {
            for (uint32_t i = 0u; i < px_count; i++) {
                dst[i] = px_blend_rgba(0xFFFFFFFFu, src_rgba[i], 255u);
            }
        }
    }

    apply_squircle_and_rim(dst, edge, se->icon_rim_rgba, se->icon_rim_edge);
    slot->app_id = app_id;
    slot->edge = edge;
    slot->pool_offset = pool_off;
    slot->valid = 1u;
    return true;
}

static uint64_t fnv1a_str(const char *s) {
    uint64_t h = 0xcbf29ce484222325ULL;
    if (!s) return h;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        h ^= (uint64_t)*p;
        h *= 0x100000001b3ULL;
    }
    return h;
}

// Built-in Mini Apps mapped 1:1 to native/roles.c role_shortcuts[]!
static int16_t mini_id_for_shortcut(const char *id) {
    if (!id) return 0;
    if (strcmp(id, "HomeSettings") == 0) return 1;
    if (strcmp(id, "Forecast") == 0)     return 2;
    if (strcmp(id, "Gallery") == 0)      return 3;
    if (strcmp(id, "Calculator") == 0)   return 4;
    if (strcmp(id, "Themes") == 0)       return 5;
    if (strcmp(id, "Security") == 0)     return 6;
    if (strcmp(id, "GamePicks") == 0)    return 7;
    if (strcmp(id, "Controls") == 0)     return 8;
    if (strcmp(id, "Library") == 0)      return 9;
    return 0;
}

static const char *display_label_for_shortcut(const struct role_shortcut *sc) {
    if (strcmp(sc->id, "HomeSettings") == 0) return "Home Settings";
    return sc->label;
}

void ga_scene_rebuild_workspace(struct ga_scene_engine *se, const struct ga_launcher_state *st) {
    if (!se || !st) return;

    const char *handlers[ROLE_HANDLERS] = {
        se->default_handlers[0][0] ? se->default_handlers[0] : "",
        se->default_handlers[1][0] ? se->default_handlers[1] : "",
        se->default_handlers[2][0] ? se->default_handlers[2] : "",
        se->default_handlers[3][0] ? se->default_handlers[3] : "",
    };

    struct ga_home_item raw[256];
    struct role_info rinfo[256];
    struct role_placement places[256];
    uint8_t games[256];
    int32_t raw_n = 0;

    // 1. Add scanned Android apps
    uint32_t cat_n = st->catalog.count;
    bool use_ws = (st->settings.icon_pack_mode == GA_ICON_PACK_WHITESUR);
    for (uint32_t i = 0u; i < cat_n && raw_n < 240; i++) {
        const char *comp = st->catalog.comp_arena + st->catalog.comp_off[i];
        const char *label = st->catalog.display_arena + st->catalog.display_off[i];
        if (!comp || !comp[0]) continue;
        char pkg[128] = {0};
        const char *slash = strchr(comp, '/');
        const char *cls = slash ? slash + 1 : "";
        size_t plen = slash ? (size_t)(slash - comp) : strlen(comp);
        if (plen >= sizeof(pkg)) plen = sizeof(pkg) - 1u;
        memcpy(pkg, comp, plen);
        pkg[plen] = '\0';

        struct role_info ri = role_classify(pkg, cls, handlers);
        struct ga_home_item *it = &raw[raw_n];
        memset(it, 0, sizeof(*it));
        it->app_id = st->catalog.app_id[i];
        it->catalog_idx = (int32_t)i;
        it->mini_id = 0;
        snprintf(it->label, sizeof(it->label), "%.95s", label[0] ? label : pkg);
        snprintf(it->component, sizeof(it->component), "%.191s", comp);
        it->placement = ri.placement;

        const char *ws = use_ws ? whitesur_icon(pkg, cls, ri.placement.style) : nullptr;
        if (ws && ws[0]) {
            // Exact Home.java:704 live WhiteSur plate swap for Calendar & Clock!
            if (strcmp(ws, "ws:calendar") == 0) {
                snprintf(it->icon_spec, sizeof(it->icon_spec), "ws-live:date-plate");
                it->is_live_date = 1u;
            } else if (strcmp(ws, "ws:preferences-system-time") == 0) {
                snprintf(it->icon_spec, sizeof(it->icon_spec), "ws-live:clock-plate");
                it->is_live_clock = 1u;
            } else {
                snprintf(it->icon_spec, sizeof(it->icon_spec), "%s", ws);
            }
        } else {
            snprintf(it->icon_spec, sizeof(it->icon_spec), "%s", comp);
        }
        rinfo[raw_n] = ri;
        places[raw_n] = ri.placement;
        games[raw_n] = (st->catalog.flags[i] & GA_APP_FLAG_GAME) ? 1u : 0u;
        raw_n++;
    }

    // 2. Append all native/roles.c role_shortcuts[] so roles_choose() picks the EXACT 1:1 set!
    int32_t sc_base = raw_n;
    uint32_t icon_edge = (uint32_t)clampi((int32_t)(se->native_home.g.icon > 24.0f ? se->native_home.g.icon : 64.0f), 48, 128);
    for (int m = 0; m < role_shortcut_count && raw_n < 254; m++) {
        const struct role_shortcut *sc = &role_shortcuts[m];
        struct role_info ri = role_classify("org.glassyass.launcher", sc->id, handlers);
        struct ga_home_item *it = &raw[raw_n];
        memset(it, 0, sizeof(*it));
        it->app_id = fnv1a_str(sc->id);
        it->catalog_idx = -(int32_t)(m + 1);
        it->mini_id = mini_id_for_shortcut(sc->id);
        snprintf(it->label, sizeof(it->label), "%.95s", display_label_for_shortcut(sc));
        snprintf(it->component, sizeof(it->component), "org.glassyass.launcher/%.160s", sc->id);
        it->placement = ri.placement;

        const char *style_name = role_style_name(sc->icon);
        const char *ws = use_ws ? whitesur_icon("org.glassyass.launcher", sc->id, sc->icon) : nullptr;
        if (ws && ws[0]) {
            snprintf(it->icon_spec, sizeof(it->icon_spec), "%s", ws);
        } else if (style_name && style_name[0]) {
            snprintf(it->icon_spec, sizeof(it->icon_spec), "setting:%s", style_name);
        }

        // Synthesize crisp native/mini.c setting_icon immediately as instant fallback!
        if (!find_icon_slot(se, it->app_id) && style_name && style_name[0]) {
            uint32_t tmp[128 * 128];
            if (icon_edge <= 128u && setting_icon(tmp, (int)icon_edge, (int)icon_edge, style_name)) {
                ga_scene_ingest_icon_rgba(se, it->app_id, tmp, icon_edge, true);
            }
        }
        rinfo[raw_n] = ri;
        places[raw_n] = ri.placement;
        games[raw_n] = 0u;
        raw_n++;
    }

    if (raw_n > 0) {
        int include_mask = roles_choose(rinfo, raw_n, true);
        // Filter out non-included FALLBACK / OPT_IN shortcuts (e.g. duplicate Calculator when AOSP Calc exists)
        struct ga_home_item kept[256];
        struct role_placement kept_places[256];
        uint8_t kept_games[256];
        int32_t kept_n = 0;
        for (int32_t i = 0; i < raw_n; i++) {
            if (i >= sc_base) {
                int sidx = i - sc_base;
                if ((include_mask & (1 << sidx)) == 0) continue;
            }
            kept[kept_n] = raw[i];
            kept_places[kept_n] = places[i];
            kept_games[kept_n] = games[i];
            kept_n++;
        }

        int32_t layout_out[264];
        int cols = se->native_home.g.cols > 0 ? se->native_home.g.cols : 4;
        int dock_n = se->native_home.g.dock_count > 0 ? se->native_home.g.dock_count : 4;
        int out_n = roles_layout(kept_places, kept_games, kept_n, cols, dock_n, layout_out);

        se->item_count = 0;
        memset(se->folder_flags, 0, sizeof(se->folder_flags));
        if (out_n > 2) {
            int g_cnt = layout_out[0];
            int gm_cnt = layout_out[1];
            int pos = 2 + g_cnt + gm_cnt;
            for (int i = pos; i < out_n && se->item_count < 250; i++) {
                int idx = layout_out[i];
                if (idx >= 0 && idx < kept_n) {
                    se->items[se->item_count++] = kept[idx];
                } else if (idx == ROLE_GOOGLE_FOLDER && g_cnt > 0) {
                    struct ga_home_item *f = &se->items[se->item_count];
                    memset(f, 0, sizeof(*f));
                    f->app_id = fnv1a_str("folder:google");
                    f->is_folder = 1u;
                    snprintf(f->label, sizeof(f->label), "Google");
                    f->folder_count = (uint8_t)(g_cnt < 16 ? g_cnt : 16);
                    for (int k = 0; k < f->folder_count; k++) f->folder_members[k] = (int16_t)layout_out[2 + k];
                    se->folder_flags[se->item_count] = 1u;
                    se->item_count++;
                } else if (idx == ROLE_GAMES_FOLDER && gm_cnt > 0) {
                    struct ga_home_item *f = &se->items[se->item_count];
                    memset(f, 0, sizeof(*f));
                    f->app_id = fnv1a_str("folder:games");
                    f->is_folder = 1u;
                    snprintf(f->label, sizeof(f->label), "Games");
                    f->folder_count = (uint8_t)(gm_cnt < 16 ? gm_cnt : 16);
                    for (int k = 0; k < f->folder_count; k++) f->folder_members[k] = (int16_t)layout_out[2 + g_cnt + k];
                    se->folder_flags[se->item_count] = 1u;
                    se->item_count++;
                }
            }
        } else {
            for (int i = 0; i < kept_n && se->item_count < 250; i++) {
                se->items[se->item_count++] = kept[i];
            }
        }
    }

    se->dock_count = se->native_home.g.dock_count > 0 ? se->native_home.g.dock_count : 4;
    if (se->dock_count > se->item_count) se->dock_count = se->item_count;
    se->native_home.folders = se->folder_flags;
    if (se->native_home.g.capacity > 0) {
        home_resize(&se->native_home, se->native_home.g, se->item_count, false);
    }
    se->workspace_dirty = false;
}

static int32_t hash_optics(const int32_t optics[PREFS_OPTICS]) {
    uint32_t h = 2166136261u;
    for (int i = 0; i < PREFS_OPTICS; i++) {
        h ^= (uint32_t)optics[i];
        h *= 16777619u;
    }
    return (int32_t)h;
}

void ga_scene_bake_if_needed(struct ga_scene_engine *se, const struct ga_launcher_state *st) {
    if (!se || !st || se->width == 0u || se->height == 0u) return;

    // Keep authentic native/prefsmodel.c optics (never let invalid style=18 break compose_glass!)
    if (se->optics[0] < 2 || se->optics[0] > LAUNCHER_GLASS) {
        prefs_edit(&se->glass_prefs, PREFS_RECIPE, 0, -1);
        se->glass_prefs.enabled = true;
        prefs_edit(&se->glass_prefs, PREFS_LOAD, 0, 0);
        struct prefs_material mat = prefs_material(&se->glass_prefs);
        memcpy(se->optics, mat.blurred, sizeof(se->optics));
    }
    int32_t pal = (int32_t)st->look.current.active_preset;
    if (pal < 0 || pal > 4) pal = 4; // Night default matching Home.java:341!
    int32_t ohash = hash_optics(se->optics);

    if (se->scene_baked && se->baked_w == se->width && se->baked_h == se->height
        && se->baked_palette == pal && se->baked_optics_hash == ohash) {
        return;
    }

    // Build exact native/home.c grid_profile matching Surface.java!
    struct display disp = {
        .top = se->inset_top > 0 ? se->inset_top : (int)(24.0f * se->density),
        .bottom = se->inset_bottom > 0 ? se->inset_bottom : (int)(16.0f * se->density),
        .left = se->inset_left,
        .right = se->inset_right,
        .columns = st->settings.grid_cols > 0 ? (int)st->settings.grid_cols : 4,
        .pill_width = (int)(86.0f * se->density),
        .tablet = ((float)se->width / se->density) >= 600.0f,
        .folded_out = false,
        .rtl = false,
        .fixed_labels = false,
        .hide_labels = st->settings.hide_labels != 0u,
        .large_tablet = ((float)se->width / se->density) >= 840.0f,
    };
    struct grid g = grid_profile((int)se->width, (int)se->height, se->density, disp, true, 100);
    unsigned wmask = 0u;
    if (st->widgets.slots[0].kind != GA_WIDGET_NONE) wmask |= LEFT_WIDGET;
    if (st->widgets.slots[1].kind != GA_WIDGET_NONE) wmask |= RIGHT_WIDGET;
    grid_widgets(&g, wmask);

    se->native_home.g = g;
    se->native_home.folders = se->folder_flags;
    se->native_home.touch_slop = (int)(8.0f * se->density);
    se->native_home.slop = (int)(8.0f * se->density);
    se->dock_count = g.dock_count;
    home_resize(&se->native_home, g, se->item_count > 0 ? se->item_count : 16, false);

    // Bake REAL Tide/Dusk/Jade/Iris/Night silk wallpaper + refracted Liquid Glass dock & search pane!
    if (!paint_scene(&se->native_home.g, se->bg_rgba, se->glass_rgba, pal, se->optics)) {
        paint_art(se->bg_rgba, (int)se->width, (int)se->height, pal);
        memcpy(se->glass_rgba, se->bg_rgba, (size_t)se->width * (size_t)se->height * 4u);
    }

    // Bake 1/4-res blurred wallpaper pyramid via native/art.c panel_blur()!
    uint32_t bw = se->blur_w, bh = se->blur_h;
    float sx = (float)se->width / (float)bw;
    float sy = (float)se->height / (float)bh;
    for (uint32_t y = 0u; y < bh; y++) {
        float fy = ((float)y + 0.5f) * sy - 0.5f;
        for (uint32_t x = 0u; x < bw; x++) {
            float fx = ((float)x + 0.5f) * sx - 0.5f;
            se->blur_rgba[(size_t)y * bw + x] = sample_bilinear(se->bg_rgba, se->width, se->height, fx, fy);
        }
    }
    (void)panel_blur(se->blur_rgba, (int)bw, (int)bh);

    // Bake directional Liquid Glass icon rim via native/launcher_glass.c paint_icon_rim()!
    uint32_t rim_edge = (uint32_t)clampi((int32_t)(g.icon + 0.5f), 40, 144);
    if (rim_edge != se->icon_rim_edge || !se->icon_rim_rgba) {
        free(se->icon_rim_rgba);
        se->icon_rim_rgba = (uint32_t *)calloc((size_t)rim_edge * rim_edge, sizeof(uint32_t));
        se->icon_rim_edge = rim_edge;
    }
    if (se->icon_rim_rgba) {
        (void)paint_icon_rim(se->icon_rim_rgba, (int)rim_edge, se->density, se->optics);
    }

    se->baked_w = se->width;
    se->baked_h = se->height;
    se->baked_palette = pal;
    se->baked_optics_hash = ohash;
    se->scene_baked = true;
}

// ---------------------------------------------------------------------------
// Real Widget, Icon & Screen Renderers (ZERO malloc/free, ZERO JNI!)
// ---------------------------------------------------------------------------
static void draw_home_icon_tile(struct ga_scene_engine *se, const struct ga_home_item *it,
                                float x, float y, float w, uint8_t alpha) {
    if (!it || w <= 1.0f) return;
    struct ga_icon_slot *slot = find_icon_slot(se, it->app_id);
    if (slot && slot->valid && slot->edge > 0u) {
        blit_rgba_scaled(se->fb_rgba, se->width, se->height,
                         se->icon_pool + slot->pool_offset, slot->edge, slot->edge,
                         x, y, w, w, alpha);
        if (it->is_live_date) {
            char day_str[16];
            snprintf(day_str, sizeof(day_str), "%d", clampi(se->today_day > 0 ? se->today_day : 25, 1, 31));
            draw_text(se, true, x + w * 0.5f, y + w * 0.68f, w * 0.44f,
                      ga_rgba(230, 67, 47, alpha), 1, w * 0.9f, day_str);
        } else if (it->is_live_clock) {
            float cx = x + w * 0.5f, cy = y + w * 0.5f;
            int sec = (int)(time(nullptr) % 60);
            int tick = sec * DIAL_ANGLES;
            float ha = se->minute_angles[tick + 2] * GA_PI_F / 180.0f;
            float ma = se->minute_angles[tick + 3] * GA_PI_F / 180.0f;
            float sa = se->minute_angles[tick + 4] * GA_PI_F / 180.0f;
            draw_line_aa(se->fb_rgba, se->width, se->height, cx, cy,
                         cx + sinf(ha) * w * 0.23f, cy - cosf(ha) * w * 0.23f, w * 0.044f, ga_rgba(255,255,255,alpha));
            draw_line_aa(se->fb_rgba, se->width, se->height, cx, cy,
                         cx + sinf(ma) * w * 0.32f, cy - cosf(ma) * w * 0.32f, w * 0.036f, ga_rgba(255,255,255,alpha));
            draw_line_aa(se->fb_rgba, se->width, se->height, cx, cy,
                         cx + sinf(sa) * w * 0.33f, cy - cosf(sa) * w * 0.33f, w * 0.015f, ga_rgba(211,95,95,alpha));
            draw_circle_fill(se->fb_rgba, se->width, se->height, cx, cy, w * 0.025f, ga_rgba(211,95,95,alpha));
        }
        return;
    }

    // Crisp squircle fallback tile while icon is decoding
    uint32_t h = (uint32_t)(it->app_id ^ (it->app_id >> 32));
    uint8_t r = (uint8_t)(65u + (h & 0x7Fu));
    uint8_t g = (uint8_t)(85u + ((h >> 8) & 0x7Fu));
    uint8_t b = (uint8_t)(135u + ((h >> 16) & 0x70u));
    draw_rrect_fill(se->fb_rgba, se->width, se->height, x, y, w, w, w * 0.235f, ga_rgba(r, g, b, alpha));
    char init[2] = { (char)toupper((unsigned char)(it->label[0] ? it->label[0] : 'A')), '\0' };
    draw_text(se, true, x + w * 0.5f, y + w * 0.66f, w * 0.48f, ga_rgba(255, 255, 255, alpha), 1, w, init);
}

static void draw_clock_widget(struct ga_scene_engine *se, const struct dial_row *row,
                              float x, float y, float w, float h) {
    float side = w < h ? w : h;
    float corner = side * 0.19f;
    // Dark squircle widget plate matching 02_home.png
    draw_rrect_fill(se->fb_rgba, se->width, se->height, x, y, w, h, corner, ga_rgba(29, 29, 31, 240));
    draw_rrect_stroke(se->fb_rgba, se->width, se->height, x + 0.5f, y + 0.5f, w - 1.0f, h - 1.0f,
                      corner, 1.0f, ga_rgba(255, 255, 255, 76));

    float cx = x + w * 0.5f;
    float cy = y + h * 0.5f;
    float rad = row->widget.radius > 4.0f ? row->widget.radius : (side * 0.44f);
    // Crisp white clock face
    draw_circle_fill(se->fb_rgba, se->width, se->height, cx, cy, rad, ga_rgba(255, 255, 255, 255));

    // 12 major ticks + 48 minor ticks from native/widgets.c clock_dial(false)
    for (int i = 0; i < 12; i++) {
        float x0 = cx + se->round_dial[i * 4 + 0] * rad;
        float y0 = cy + se->round_dial[i * 4 + 1] * rad;
        float x1 = cx + se->round_dial[i * 4 + 2] * rad;
        float y1 = cy + se->round_dial[i * 4 + 3] * rad;
        draw_line_aa(se->fb_rgba, se->width, se->height, x0, y0, x1, y1,
                     clampf(rad * 0.022f, 1.0f, 3.0f), ga_rgba(34, 34, 37, 255));
    }
    for (int i = 12; i < 60; i++) {
        float x0 = cx + se->round_dial[i * 4 + 0] * rad;
        float y0 = cy + se->round_dial[i * 4 + 1] * rad;
        float x1 = cx + se->round_dial[i * 4 + 2] * rad;
        float y1 = cy + se->round_dial[i * 4 + 3] * rad;
        draw_line_aa(se->fb_rgba, se->width, se->height, x0, y0, x1, y1,
                     clampf(rad * 0.015f, 0.8f, 2.0f), ga_rgba(168, 168, 172, 255));
    }

    // 12 GNU FreeSans Bold clock numerals (exact Surface.java:1134 sizing: 0.21f * rad)
    float num_px = clampf(rad * 0.21f, 8.0f, 26.0f);
    for (int i = 1; i <= 12; i++) {
        int idx = 240 + (i - 1) * 2;
        float nx = cx + se->round_dial[idx] * rad;
        float ny = cy + se->round_dial[idx + 1] * rad + num_px * 0.35f;
        char buf[16];
        snprintf(buf, sizeof(buf), "%d", i);
        draw_text(se, true, nx, ny, num_px, ga_rgba(20, 20, 22, 255), 1, rad * 0.5f, buf);
    }

    // Live hands from native/dialplan.c dial_minute()
    int sec = (int)(time(nullptr) % 60);
    int tick = sec * DIAL_ANGLES;
    float ha = se->minute_angles[tick + 0] * GA_PI_F / 180.0f;
    float ma = se->minute_angles[tick + 1] * GA_PI_F / 180.0f;
    float sa = se->minute_angles[tick + 4] * GA_PI_F / 180.0f;
    float hw = clampf(rad * 0.055f, 1.8f, 5.5f);
    draw_line_aa(se->fb_rgba, se->width, se->height, cx, cy,
                 cx + sinf(ha) * rad * 0.52f, cy - cosf(ha) * rad * 0.52f, hw, ga_rgba(18, 18, 20, 255));
    draw_line_aa(se->fb_rgba, se->width, se->height, cx, cy,
                 cx + sinf(ma) * rad * 0.74f, cy - cosf(ma) * rad * 0.74f, hw * 0.85f, ga_rgba(18, 18, 20, 255));
    draw_line_aa(se->fb_rgba, se->width, se->height,
                 cx - sinf(sa) * rad * 0.14f, cy + cosf(sa) * rad * 0.14f,
                 cx + sinf(sa) * rad * 0.82f, cy - cosf(sa) * rad * 0.82f,
                 clampf(rad * 0.022f, 1.0f, 2.2f), ga_rgba(255, 146, 0, 255));
    draw_circle_fill(se->fb_rgba, se->width, se->height, cx, cy, clampf(rad * 0.048f, 1.8f, 4.0f),
                     ga_rgba(255, 146, 0, 255));
}

static void draw_calendar_widget(struct ga_scene_engine *se, float x, float y, float w, float h) {
    float side = w < h ? w : h;
    float corner = side * 0.19f;
    draw_rrect_fill(se->fb_rgba, se->width, se->height, x, y, w, h, corner, ga_rgba(29, 29, 31, 240));
    draw_rrect_stroke(se->fb_rgba, se->width, se->height, x + 0.5f, y + 0.5f, w - 1.0f, h - 1.0f,
                      corner, 1.0f, ga_rgba(255, 255, 255, 76));

    float scale = side / 512.0f;
    float ox = x + (w - side) * 0.5f;
    float oy = y + (h - side) * 0.5f;
    float header_512 = 96.0f;
    // Red uppercase month name ("DECEMBER") matching 02_home.png
    draw_text(se, true, ox + 55.0f * scale, oy + header_512 * scale,
              clampf(42.0f * scale, 8.0f, 24.0f), ga_rgba(255, 69, 58, 255), 0, side * 0.82f,
              se->month_name[0] ? se->month_name : "DECEMBER");

    float centers[MONTH_FLOATS];
    if (!month_layout(se->month_offset, se->month_days > 0 ? se->month_days : 31,
                      header_512, 26, 24, centers)) {
        return;
    }
    static const char *const kWeek[7] = {"M", "T", "W", "T", "F", "S", "S"};
    float wk_px = clampf(31.0f * scale, 7.0f, 16.0f);
    for (int i = 0; i < 7; i++) {
        float cx = ox + centers[2 * i] * scale;
        float cy = oy + centers[2 * i + 1] * scale + wk_px * 0.35f;
        uint32_t col = i >= 5 ? ga_rgba(142, 142, 147, 255) : ga_rgba(242, 242, 247, 255);
        draw_text(se, true, cx, cy, wk_px, col, 1, side * 0.2f, kWeek[i]);
    }
    float day_px = clampf(33.0f * scale, 7.0f, 17.0f);
    float hi_r = centers[MONTH_FLOATS - 1] * scale;
    int days_n = se->month_days > 0 ? se->month_days : 31;
    for (int d = 1; d <= days_n; d++) {
        int idx = (d + 6) * 2;
        float cx = ox + centers[idx] * scale;
        float cy = oy + centers[idx + 1] * scale;
        int dow = (se->month_offset + d - 1) % 7;
        bool is_today = (d == se->today_day);
        if (is_today) {
            draw_circle_fill(se->fb_rgba, se->width, se->height, cx, cy, hi_r, ga_rgba(255, 69, 58, 255));
        }
        char dbuf[16];
        snprintf(dbuf, sizeof(dbuf), "%d", d);
        uint32_t col = is_today ? ga_rgba(255, 255, 255, 255)
                       : (dow >= 5 ? ga_rgba(142, 142, 147, 255) : ga_rgba(242, 242, 247, 255));
        draw_text(se, is_today, cx, cy + day_px * 0.36f, day_px, col, 1, side * 0.2f, dbuf);
    }
}

static void render_home_screen(struct ga_scene_engine *se, const struct ga_launcher_state *st,
                               uint64_t now_ns, bool register_hits) {
    // 1. Blit real native/art.c silk wallpaper
    blit_fullscreen_scaled(se->fb_rgba, se->width, se->height, se->bg_rgba, se->width, se->height);

    // 2. Drive real native/home.c render() + native/dialplan.c dial_frame()
    int n = render(&se->native_home, se->home_cmds, (int64_t)now_ns);
    se->home_cmd_count = n;
    struct ga_ttf_font *freg = pick_font(se, false);
    float search_px = clampf(12.5f * se->density, 10.0f, 22.0f);
    float search_w = freg ? ga_ttf_measure_utf8(freg, "Search", search_px) : (36.0f * se->density);
    float label_px = clampf(se->native_home.g.label > 6.0f ? se->native_home.g.label : (10.5f * se->density), 8.0f, 18.0f);
    struct dial_view dv = {
        .width = (int)se->width,
        .height = (int)se->height,
        .glass_width = (int)se->width,
        .glass_height = (int)se->height,
        .density = se->density,
        .baseline = label_px * 0.85f,
        .folder_unit = 0.08f,
        .search_width = search_w,
        .search_baseline = search_px * 0.34f,
        .roundness = se->optics[3],
        .seed = 0,
        .elapsed = -1,
        .retained = false,
        .launcher = (se->optics[0] == LAUNCHER_GLASS),
        .folders = se->folder_flags,
        .item_count = se->item_count,
    };
    (void)dial_frame(&dv, se->home_cmds, n, se->home_rows);

    for (int i = 0; i < n; i++) {
        const struct command *c = &se->home_cmds[i];
        const struct dial_row *r = &se->home_rows[i];
        int kind = (int)c->kind;
        int slot = (int)c->slot;
        if (kind == PAGE_START || kind == PAGE_END || kind == GRID_RUN) continue;
        if (r->visible == 0.0f && kind != CLOCK && kind != MONTH && kind != DOCK && kind != SEARCH && kind != DOT) continue;

        if (kind == DOCK || kind == SEARCH) {
            float rad = r->pane.radius > 1.0f ? r->pane.radius : (c->h * 0.5f);
            uint8_t rmode = effective_render_mode(st);
            if (rmode == GA_RENDER_FAST) {
                draw_rrect_fill(se->fb_rgba, se->width, se->height, c->x, c->y, c->w, c->h, rad, ga_argb_to_rgba(0xff263958u));
                draw_rrect_stroke(se->fb_rgba, se->width, se->height, c->x, c->y, c->w, c->h, rad, 1.0f, ga_argb_to_rgba(0x60cceaffu));
            } else if (rmode == GA_RENDER_AERO) {
                draw_aero_pane(se->fb_rgba, se->width, se->height, c->x, c->y, c->w, c->h, rad, se->density);
            } else if (rmode == GA_RENDER_FROST) {
                blit_glass_pane(se->fb_rgba, se->width, se->height, se->blur_rgba, se->blur_w, se->blur_h,
                                c->x, c->y, c->w, c->h, rad, ga_argb_to_rgba(0x783b4050u),
                                ga_argb_to_rgba(0x55ffffffu), 1.0f);
            } else {
                // FULL Liquid Glass: exact Surface.java:1022-1044
                if (r->pane.target[2] > r->pane.target[0] && r->pane.target[3] > r->pane.target[1]) {
                    blit_rect_direct(se->fb_rgba, se->width, se->height,
                                     se->glass_rgba, se->width, se->height,
                                     r->pane.crop[0], r->pane.crop[1], r->pane.crop[2], r->pane.crop[3],
                                     r->pane.target[0], r->pane.target[1], r->pane.target[2], r->pane.target[3]);
                }
                uint32_t base_a = (kind == SEARCH ? 0x3du : 0x2cu) * (uint32_t)se->optics[13] / 45u;
                if (base_a > 245u) base_a = 245u;
                uint32_t tint = kind == SEARCH ? ga_rgba(0x85, 0x85, 0x88, (uint8_t)base_a)
                                               : ga_rgba(0x8a, 0x87, 0x89, (uint8_t)base_a);
                draw_rrect_fill(se->fb_rgba, se->width, se->height, c->x, c->y, c->w, c->h, rad, tint);
                if (se->optics[17] != 0) {
                    int pal = st->look.current.active_preset;
                    uint8_t ar = pal == 1 ? 0xff : pal == 2 ? 0x68 : pal == 3 ? 0xe5 : 0x84;
                    uint8_t ag = pal == 1 ? 0x96 : pal == 2 ? 0xde : pal == 3 ? 0x99 : 0xac;
                    uint8_t ab = pal == 1 ? 0x52 : pal == 2 ? 0xac : pal == 3 ? 0xff : 0xff;
                    draw_rrect_fill(se->fb_rgba, se->width, se->height, c->x, c->y, c->w, c->h, rad,
                                    ga_rgba(ar, ag, ab, (uint8_t)clampi(se->optics[17], 0, 255)));
                }
                float bdr = r->pane.border > 0.5f ? r->pane.border : 1.0f;
                float inn = r->pane.inner > 0.5f ? r->pane.inner : (rad - bdr * 0.5f);
                draw_rrect_stroke(se->fb_rgba, se->width, se->height,
                                  c->x + bdr * 0.5f, c->y + bdr * 0.5f, c->w - bdr, c->h - bdr,
                                  inn, bdr, ga_rgba(255, 255, 255, 0x40));
            }

            if (kind == SEARCH) {
                float sx = r->pane.x > 0.0f ? r->pane.x : (c->x + c->w * 0.28f);
                float sy = r->pane.y > 0.0f ? r->pane.y : (c->y + c->h * 0.5f);
                float lr = r->pane.lens > 1.0f ? r->pane.lens : (c->h * 0.19f);
                float sw = r->pane.stroke > 0.5f ? r->pane.stroke : clampf(se->density * 1.25f, 1.2f, 2.4f);
                uint8_t sa = (uint8_t)clampf(r->pane.alpha > 1.0f ? r->pane.alpha : 235.0f, 0.0f, 255.0f);
                draw_circle_stroke(se->fb_rgba, se->width, se->height, sx, sy, lr, sw, ga_rgba(248, 250, 255, sa));
                draw_line_aa(se->fb_rgba, se->width, se->height,
                             r->pane.x0 > 0.0f ? r->pane.x0 : (sx + lr * 0.72f),
                             r->pane.y0 > 0.0f ? r->pane.y0 : (sy + lr * 0.72f),
                             r->pane.x1 > 0.0f ? r->pane.x1 : (sx + lr * 1.48f),
                             r->pane.y1 > 0.0f ? r->pane.y1 : (sy + lr * 1.48f),
                             sw, ga_rgba(248, 250, 255, sa));
                float tx = r->pane.text_x > 0.0f ? r->pane.text_x : (sx + lr * 2.0f);
                float ty = r->pane.text_y > 0.0f ? r->pane.text_y : (c->y + c->h * 0.5f + search_px * 0.35f);
                draw_text(se, false, tx, ty, search_px, ga_rgba(248, 250, 255, sa), 0, c->w * 0.7f, "Search");
                if (register_hits) push_hit(se, c->x, c->y, c->w, c->h, GA_HIT_OPEN_SEARCH, 0, 0);
            }
        } else if (kind == CLOCK) {
            draw_clock_widget(se, r, c->x, c->y, c->w, c->h);
            if (!st->settings.hide_labels) {
                float cx_lbl = r->caption_x > 0.0f ? r->caption_x : (c->x + c->w * 0.5f);
                float cy_lbl = r->caption_y > 0.0f ? r->caption_y : (c->y + c->h + label_px * 1.15f);
                draw_text_shadow(se, false, cx_lbl, cy_lbl, label_px, ga_rgba(248, 250, 255, 255), 1, c->w, "Clock");
            }
            if (register_hits) push_hit(se, c->x, c->y, c->w, c->h, GA_HIT_CLOCK_WIDGET, 0, 0);
        } else if (kind == MONTH) {
            draw_calendar_widget(se, c->x, c->y, c->w, c->h);
            if (!st->settings.hide_labels) {
                float cx_lbl = r->caption_x > 0.0f ? r->caption_x : (c->x + c->w * 0.5f);
                float cy_lbl = r->caption_y > 0.0f ? r->caption_y : (c->y + c->h + label_px * 1.15f);
                draw_text_shadow(se, false, cx_lbl, cy_lbl, label_px, ga_rgba(248, 250, 255, 255), 1, c->w, "Calendar");
            }
            if (register_hits) push_hit(se, c->x, c->y, c->w, c->h, GA_HIT_MONTH_WIDGET, 0, 0);
        } else if (kind == ICON && slot >= 0 && slot < se->item_count) {
            const struct ga_home_item *it = &se->items[slot];
            uint8_t alpha = (uint8_t)clampf(c->alpha * 255.0f, 0.0f, 255.0f);
            float ix = c->x, iy = c->y, iw = c->w;
            if (it->is_folder) {
                blit_glass_pane(se->fb_rgba, se->width, se->height, se->glass_rgba, se->width, se->height,
                                ix, iy, iw, iw, iw * 0.235f, ga_rgba(44, 46, 58, 145),
                                ga_rgba(255, 255, 255, 72), 1.0f);
                float pad = iw * 0.11f;
                float mini = (iw - pad * 4.0f) / 3.0f;
                for (int m = 0; m < it->folder_count && m < 9; m++) {
                    int mslot = it->folder_members[m];
                    if (mslot >= 0 && mslot < se->item_count) {
                        float mx = ix + pad + (float)(m % 3) * (mini + pad * 0.5f);
                        float my = iy + pad + (float)(m / 3) * (mini + pad * 0.5f);
                        draw_home_icon_tile(se, &se->items[mslot], mx, my, mini, alpha);
                    }
                }
                if (register_hits) push_hit(se, ix, iy, iw, iw, GA_HIT_FOLDER_OPEN, (int16_t)slot, 0);
            } else {
                draw_home_icon_tile(se, it, ix, iy, iw, alpha);
                if (register_hits) push_hit(se, ix, iy, iw, iw + (slot >= se->dock_count ? label_px * 1.4f : 0.0f),
                                            GA_HIT_APP_LAUNCH, (int16_t)slot, 0);
            }
            if (slot >= se->dock_count && !st->settings.hide_labels) {
                float lx = ix + iw * 0.5f;
                float ly = iy + iw + label_px * 1.12f;
                float max_lbl = se->native_home.g.cell_w > iw ? (se->native_home.g.cell_w - 4.0f) : (iw * 1.15f);
                draw_text_shadow(se, false, lx, ly, label_px, ga_rgba(255, 255, 255, alpha), 1, max_lbl, it->label);
            }
        } else if (kind == DOT) {
            uint8_t da = (uint8_t)clampf(c->alpha * 255.0f, 35.0f, 255.0f);
            float dr = clampf(c->w * 0.5f, 2.0f, 5.0f);
            draw_circle_fill(se->fb_rgba, se->width, se->height, c->x + dr, c->y + dr, dr, ga_rgba(255, 255, 255, da));
        }
    }

    // 3. Top-right Control Center HORIZONTAL white pill handle (exact match to baseline_shots/02_home.png!)
    if (st->cc.handle_enabled && !st->cc.handle_hidden) {
        float hw = clampf(36.0f * se->density, 28.0f, 64.0f);
        float hh = clampf(2.6f * se->density, 2.2f, 4.5f);
        float hx = (float)se->width - hw - 44.0f * se->density;
        float hy = (float)(se->inset_top > 0 ? se->inset_top : (int)(24.0f * se->density)) + 4.0f * se->density;
        draw_rrect_fill(se->fb_rgba, se->width, se->height, hx, hy, hw, hh, hh * 0.5f, ga_rgba(255, 255, 255, 200));
        if (register_hits) {
            push_hit(se, hx - 16.0f * se->density, hy - 14.0f * se->density,
                     hw + 48.0f * se->density, 32.0f * se->density, GA_HIT_HOME_CC_HANDLE, 0, 0);
        }
    }
}

static void render_welcome_overlay(struct ga_scene_engine *se, const struct ga_launcher_state *st, uint64_t now_ns) {
    // Live Home screen underneath, exact match to 01_welcome_or_home.png!
    render_home_screen(se, st, now_ns, false);

    // Smooth vertical dark gradient scrim (0x40000000 -> 0xff060710) matching Welcome.java
    for (uint32_t y = 0u; y < se->height; y++) {
        float t = (float)y / (float)(se->height > 1u ? se->height - 1u : 1u);
        float a;
        if (t < 0.35f) a = 0.25f - t * 0.28f;
        else if (t < 0.55f) a = 0.15f + (t - 0.35f) * 1.4f;
        else a = clampf(0.43f + (t - 0.55f) * 1.45f, 0.43f, 0.99f);
        uint8_t sa = (uint8_t)(a * 255.0f);
        uint32_t *row = se->fb_rgba + (size_t)y * se->width;
        for (uint32_t x = 0u; x < se->width; x++) {
            row[x] = px_blend_over(row[x], 6, 7, 16, sa);
        }
    }

    static const char *const kTitles[5] = {
        "Welcome to GlassyAss", "App Library", "Find an app", "Control Center", "Your Home screen"
    };
    static const char *const kNotes[5] = {
        "Hold an empty spot to move apps or add widgets. Open Liquid Ass in Settings to tune the glass.",
        "Swipe left past your last Home page. Tap a group of small icons to see the rest of that category.",
        "Swipe down in the middle of Home or tap Search. Type the first letters of an app's name to open it.",
        "Set up the edge swipe for brightness, volume and music.",
        "Choose GlassyAss as your Home app to see this layout whenever you go Home."
    };
    int pg = clampi((int)st->settings.welcome_page, 0, 4);
    float d = se->density;
    float W = (float)se->width, H = (float)se->height;
    float top_bar = (float)(se->inset_top > 0 ? se->inset_top : (int)(20.0f * d));
    float bot_bar = (float)(se->inset_bottom > 0 ? se->inset_bottom : (int)(16.0f * d));

    // Top-right "Skip" capsule
    float sw = 64.0f * d, sh = 36.0f * d;
    float sx = W - sw - 12.0f * d, sy = top_bar + 10.0f * d;
    draw_rrect_fill(se->fb_rgba, se->width, se->height, sx, sy, sw, sh, sh * 0.5f, ga_rgba(35, 36, 43, 232));
    draw_text(se, true, sx + sw * 0.5f, sy + sh * 0.63f, 14.0f * d, ga_rgba(255, 255, 255, 255), 1, sw, "Skip");
    push_hit(se, sx - 6.0f, sy - 6.0f, sw + 12.0f, sh + 12.0f, GA_HIT_WELCOME_SKIP, 0, 0);

    // Bottom button "Continue" / "Done"
    float bw = W - 48.0f * d, bh = 46.0f * d;
    float bx = 24.0f * d, by = H - bot_bar - bh - 20.0f * d;
    draw_rrect_fill(se->fb_rgba, se->width, se->height, bx, by, bw, bh, bh * 0.5f, ga_rgba(255, 255, 255, 255));
    draw_text(se, true, W * 0.5f, by + bh * 0.63f, 15.5f * d, ga_rgba(16, 17, 22, 255), 1, bw,
              pg == 4 ? "Get Started" : "Continue");
    push_hit(se, bx, by, bw, bh, GA_HIT_WELCOME_NEXT, (int16_t)pg, 0);

    // 5 progress dashes
    float dash_w = 22.0f * d, dash_h = 3.5f * d, dash_gap = 5.0f * d;
    float rail_w = 5.0f * dash_w + 4.0f * dash_gap;
    float rx = (W - rail_w) * 0.5f;
    float ry = by - 22.0f * d;
    for (int i = 0; i < 5; i++) {
        draw_rrect_fill(se->fb_rgba, se->width, se->height, rx + (float)i * (dash_w + dash_gap), ry,
                        dash_w, dash_h, dash_h * 0.5f,
                        i == pg ? ga_rgba(255, 255, 255, 255) : ga_rgba(255, 255, 255, 76));
    }

    // Subtitle & bold white title above dashes
    float note_px = clampf(14.5f * d, 11.0f, 22.0f);
    float title_px = clampf(25.0f * d, 18.0f, 40.0f);
    float note_y = ry - 66.0f * d;
    float title_y = note_y - 24.0f * d;
    draw_text(se, true, W * 0.5f, title_y, title_px, ga_rgba(255, 255, 255, 255), 1, W - 32.0f * d, kTitles[pg]);
    draw_wrapped_center(se, false, W * 0.5f, note_y, note_px, W - 44.0f * d, note_px * 1.32f,
                        ga_rgba(220, 224, 236, 235), kNotes[pg]);
}

static void render_library_screen(struct ga_scene_engine *se, const struct ga_launcher_state *st) {
    uint8_t rmode = effective_render_mode(st);
    blit_fullscreen_scaled(se->fb_rgba, se->width, se->height,
                           rmode == GA_RENDER_AERO ? se->bg_rgba : se->blur_rgba,
                           rmode == GA_RENDER_AERO ? se->width : se->blur_w,
                           rmode == GA_RENDER_AERO ? se->height : se->blur_h);
    draw_rrect_fill(se->fb_rgba, se->width, se->height, 0, 0, (float)se->width, (float)se->height, 0,
                    ga_rgba(12, 16, 30, rmode == GA_RENDER_AERO ? 58 : 88));

    float d = se->density;
    float W = (float)se->width, H = (float)se->height;
    float top_y = (float)(se->inset_top > 0 ? se->inset_top : (int)(20.0f * d)) + 8.0f * d;

    // Top refracted "Q App Library" search capsule matching ref_library.png
    float sb_x = 14.0f * d, sb_w = W - 28.0f * d, sb_h = 42.0f * d;
    if (rmode == GA_RENDER_AERO) {
        draw_aero_pane(se->fb_rgba, se->width, se->height, sb_x, top_y, sb_w, sb_h, sb_h * 0.5f, d);
    } else {
        blit_glass_pane(se->fb_rgba, se->width, se->height, se->blur_rgba, se->blur_w, se->blur_h,
                        sb_x, top_y, sb_w, sb_h, sb_h * 0.5f, ga_rgba(32, 38, 56, 130),
                        ga_rgba(255, 255, 255, 76), 1.0f);
    }
    float mag_x = W * 0.5f - 48.0f * d, mag_y = top_y + sb_h * 0.5f, mag_r = 6.0f * d;
    draw_circle_stroke(se->fb_rgba, se->width, se->height, mag_x, mag_y, mag_r, 1.5f * d, ga_rgba(235, 240, 255, 220));
    draw_line_aa(se->fb_rgba, se->width, se->height, mag_x + mag_r * 0.72f, mag_y + mag_r * 0.72f,
                 mag_x + mag_r * 1.45f, mag_y + mag_r * 1.45f, 1.5f * d, ga_rgba(235, 240, 255, 220));
    draw_text(se, false, W * 0.5f + 8.0f * d, top_y + sb_h * 0.62f, 14.5f * d,
              ga_rgba(240, 244, 255, 235), 1, sb_w * 0.7f, "App Library");
    push_hit(se, sb_x, top_y, sb_w, sb_h, GA_HIT_OPEN_SEARCH, 0, 0);

    // Back pill at bottom
    float back_w = 88.0f * d, back_h = 34.0f * d;
    float back_x = (W - back_w) * 0.5f, back_y = H - (float)(se->inset_bottom > 0 ? se->inset_bottom : (int)(14.0f * d)) - back_h - 6.0f * d;
    draw_rrect_fill(se->fb_rgba, se->width, se->height, back_x, back_y, back_w, back_h, back_h * 0.5f, ga_rgba(255, 255, 255, 36));
    draw_text(se, true, W * 0.5f, back_y + back_h * 0.65f, 12.5f * d, ga_rgba(255, 255, 255, 240), 1, back_w, "Home");
    push_hit(se, back_x, back_y, back_w, back_h, GA_HIT_BACK_HOME, 0, 0);

    // Build 5 category buckets matching ref_library.png
    static const char *const kCats[5] = { "Suggestions", "Recently Added", "Mini Apps", "Utilities", "Other" };
    int16_t cat_items[5][24];
    int32_t cat_cnt[5] = {0};
    for (int i = 0; i < se->item_count; i++) {
        const struct ga_home_item *it = &se->items[i];
        if (it->is_folder) continue;
        if (cat_cnt[0] < 7) cat_items[0][cat_cnt[0]++] = (int16_t)i;
        if (cat_cnt[1] < 7 && i >= 2) cat_items[1][cat_cnt[1]++] = (int16_t)i;
        if (it->mini_id > 0) {
            if (cat_cnt[2] < 24) cat_items[2][cat_cnt[2]++] = (int16_t)i;
        } else if (i % 2 == 0) {
            if (cat_cnt[3] < 24) cat_items[3][cat_cnt[3]++] = (int16_t)i;
        } else {
            if (cat_cnt[4] < 24) cat_items[4][cat_cnt[4]++] = (int16_t)i;
        }
    }

    if (se->lib_expanded_cat >= 0 && se->lib_expanded_cat < 5) {
        int c = se->lib_expanded_cat;
        float cy = top_y + sb_h + 18.0f * d;
        draw_text(se, true, 18.0f * d, cy + 16.0f * d, 20.0f * d, ga_rgba(255, 255, 255, 255), 0, W - 36.0f * d, kCats[c]);
        float cell = (W - 32.0f * d) / 4.0f;
        float isz = cell * 0.68f;
        for (int k = 0; k < cat_cnt[c]; k++) {
            int col = k % 4, row = k / 4;
            float ix = 16.0f * d + (float)col * cell + (cell - isz) * 0.5f;
            float iy = cy + 32.0f * d + (float)row * (isz + 28.0f * d);
            if (iy + isz > back_y - 8.0f) break;
            const struct ga_home_item *it = &se->items[cat_items[c][k]];
            draw_home_icon_tile(se, it, ix, iy, isz, 255u);
            draw_text_shadow(se, false, ix + isz * 0.5f, iy + isz + 13.0f * d, 10.5f * d,
                             ga_rgba(255, 255, 255, 240), 1, cell - 4.0f, it->label);
            push_hit(se, ix, iy, isz, isz + 18.0f * d, GA_HIT_APP_LAUNCH, cat_items[c][k], 0);
        }
        return;
    }

    // 2-column Liquid Glass category cards (matching ref_library.png)
    float gap = 14.0f * d;
    float side = 16.0f * d;
    float card = (W - 2.0f * side - gap) * 0.5f;
    float start_y = top_y + sb_h + 16.0f * d;
    for (int c = 0; c < 5; c++) {
        if (cat_cnt[c] == 0) continue;
        int col = c % 2, row = c / 2;
        float cx = side + (float)col * (card + gap);
        float cy = start_y + (float)row * (card + 28.0f * d);
        if (cy + card > back_y - 6.0f) break;
        if (rmode == GA_RENDER_AERO) {
            draw_aero_pane(se->fb_rgba, se->width, se->height, cx, cy, card, card, card * 0.22f, d);
        } else {
            blit_glass_pane(se->fb_rgba, se->width, se->height, se->blur_rgba, se->blur_w, se->blur_h,
                            cx, cy, card, card, card * 0.22f, ga_rgba(38, 44, 62, 118),
                            ga_rgba(255, 255, 255, 70), 1.0f);
        }
        float pad = card * 0.11f;
        float igap = card * 0.08f;
        float big = (card - 2.0f * pad - igap) * 0.5f;
        for (int q = 0; q < 3 && q < cat_cnt[c]; q++) {
            float ix = cx + pad + (float)(q % 2) * (big + igap);
            float iy = cy + pad + (float)(q / 2) * (big + igap);
            draw_home_icon_tile(se, &se->items[cat_items[c][q]], ix, iy, big, 255u);
            push_hit(se, ix, iy, big, big, GA_HIT_APP_LAUNCH, cat_items[c][q], 0);
        }
        // Bottom-right 2x2 mini-icon cluster (tap to expand category)
        float qx = cx + pad + big + igap;
        float qy = cy + pad + big + igap;
        float mgap = big * 0.10f;
        float mini = (big - mgap) * 0.5f;
        for (int m = 0; m < 4 && (3 + m) < cat_cnt[c]; m++) {
            float mx = qx + (float)(m % 2) * (mini + mgap);
            float my = qy + (float)(m / 2) * (mini + mgap);
            draw_home_icon_tile(se, &se->items[cat_items[c][3 + m]], mx, my, mini, 255u);
        }
        push_hit(se, qx, qy, big, big, GA_HIT_LIB_CATEGORY, (int16_t)c, 0);
        draw_text_shadow(se, false, cx + card * 0.5f, cy + card + 15.0f * d, 11.5f * d,
                         ga_rgba(255, 255, 255, 240), 1, card, kCats[c]);
    }
}

static void render_search_screen(struct ga_scene_engine *se, const struct ga_launcher_state *st) {
    blit_fullscreen_scaled(se->fb_rgba, se->width, se->height, se->blur_rgba, se->blur_w, se->blur_h);
    draw_rrect_fill(se->fb_rgba, se->width, se->height, 0, 0, (float)se->width, (float)se->height, 0,
                    ga_rgba(10, 14, 24, 155));

    float d = se->density;
    float W = (float)se->width, H = (float)se->height;
    float top_y = (float)(se->inset_top > 0 ? se->inset_top : (int)(20.0f * d)) + 10.0f * d;

    // Floating Liquid Glass search bar + Cancel button
    float cancel_w = 56.0f * d;
    float sb_x = 14.0f * d, sb_w = W - 28.0f * d - cancel_w - 8.0f * d, sb_h = 42.0f * d;
    blit_glass_pane(se->fb_rgba, se->width, se->height, se->blur_rgba, se->blur_w, se->blur_h,
                    sb_x, top_y, sb_w, sb_h, sb_h * 0.5f, ga_rgba(40, 46, 66, 175),
                    ga_rgba(255, 255, 255, 88), 1.0f);
    float mag_x = sb_x + 18.0f * d, mag_y = top_y + sb_h * 0.5f, mag_r = 5.5f * d;
    draw_circle_stroke(se->fb_rgba, se->width, se->height, mag_x, mag_y, mag_r, 1.4f * d, ga_rgba(220, 228, 245, 220));
    draw_line_aa(se->fb_rgba, se->width, se->height, mag_x + mag_r * 0.7f, mag_y + mag_r * 0.7f,
                 mag_x + mag_r * 1.4f, mag_y + mag_r * 1.4f, 1.4f * d, ga_rgba(220, 228, 245, 220));
    if (st->search_query[0]) {
        char qbuf[112];
        snprintf(qbuf, sizeof(qbuf), "%s|", st->search_query);
        draw_text(se, false, sb_x + 34.0f * d, top_y + sb_h * 0.62f, 14.5f * d,
                  ga_rgba(255, 255, 255, 255), 0, sb_w - 60.0f * d, qbuf);
        // Clear 'x' circle
        float cx = sb_x + sb_w - 18.0f * d, cy = top_y + sb_h * 0.5f;
        draw_circle_fill(se->fb_rgba, se->width, se->height, cx, cy, 9.0f * d, ga_rgba(255, 255, 255, 55));
        draw_text(se, true, cx, cy + 4.0f * d, 11.0f * d, ga_rgba(255, 255, 255, 240), 1, 18.0f * d, "x");
        push_hit(se, cx - 14.0f * d, top_y, 28.0f * d, sb_h, GA_HIT_SEARCH_CLEAR, 0, 0);
    } else {
        draw_text(se, false, sb_x + 34.0f * d, top_y + sb_h * 0.62f, 14.5f * d,
                  ga_rgba(195, 205, 225, 195), 0, sb_w - 44.0f * d, "Search apps...");
    }
    push_hit(se, sb_x, top_y, sb_w - 28.0f * d, sb_h, GA_HIT_SEARCH_BAR, 0, 0);

    draw_text(se, false, sb_x + sb_w + 10.0f * d, top_y + sb_h * 0.62f, 14.0f * d,
              ga_rgba(110, 180, 255, 255), 0, cancel_w, "Cancel");
    push_hit(se, sb_x + sb_w + 4.0f * d, top_y, cancel_w + 8.0f * d, sb_h, GA_HIT_BACK_HOME, 0, 0);

    // Filter workspace items (case-insensitive substring + prefix priority)
    float ry = top_y + sb_h + 14.0f * d;
    float row_h = 54.0f * d;
    float isz = 38.0f * d;
    int shown = 0;
    for (int pass = 0; pass < 2 && shown < 10; pass++) {
        for (int i = 0; i < se->item_count && shown < 10; i++) {
            const struct ga_home_item *it = &se->items[i];
            if (it->is_folder) continue;
            if (st->search_query[0]) {
                // Match check
                const char *q = st->search_query;
                size_t qlen = strlen(q);
                bool prefix = strncasecmp(it->label, q, qlen) == 0;
                bool sub = false;
                if (!prefix) {
                    for (const char *p = it->label; *p; p++) {
                        if (strncasecmp(p, q, qlen) == 0) { sub = true; break; }
                    }
                }
                if (pass == 0 && !prefix) continue;
                if (pass == 1 && (prefix || !sub)) continue;
            } else if (pass == 1) {
                break;
            }
            if (ry + row_h > H - 20.0f * d) break;
            draw_rrect_fill(se->fb_rgba, se->width, se->height, 14.0f * d, ry, W - 28.0f * d, row_h - 6.0f * d,
                            14.0f * d, ga_rgba(255, 255, 255, 22));
            draw_home_icon_tile(se, it, 22.0f * d, ry + (row_h - 6.0f * d - isz) * 0.5f, isz, 255u);
            draw_text(se, false, 22.0f * d + isz + 12.0f * d, ry + (row_h - 6.0f * d) * 0.62f,
                      14.5f * d, ga_rgba(255, 255, 255, 245), 0, W - 110.0f * d, it->label);
            push_hit(se, 14.0f * d, ry, W - 28.0f * d, row_h - 6.0f * d, GA_HIT_APP_LAUNCH, (int16_t)i, 0);
            ry += row_h;
            shown++;
        }
    }
    if (shown == 0) {
        draw_text(se, false, W * 0.5f, ry + 32.0f * d, 14.5f * d, ga_rgba(200, 208, 224, 185), 1, W - 32.0f * d,
                  "No matching apps");
    }
}

static void draw_cc_vector_icon(uint32_t *fb, uint32_t W, uint32_t H,
                                float cx, float cy, float r, int kind, uint32_t col) {
    float sw = clampf(r * 0.14f, 1.3f, 3.0f);
    switch (kind) {
    case 0: // Airplane
        draw_line_aa(fb, W, H, cx - r * 0.55f, cy, cx + r * 0.55f, cy, sw * 1.1f, col);
        draw_line_aa(fb, W, H, cx - r * 0.05f, cy, cx - r * 0.25f, cy - r * 0.55f, sw * 1.1f, col);
        draw_line_aa(fb, W, H, cx - r * 0.05f, cy, cx - r * 0.25f, cy + r * 0.55f, sw * 1.1f, col);
        draw_line_aa(fb, W, H, cx - r * 0.45f, cy, cx - r * 0.55f, cy - r * 0.25f, sw * 0.9f, col);
        draw_line_aa(fb, W, H, cx - r * 0.45f, cy, cx - r * 0.55f, cy + r * 0.25f, sw * 0.9f, col);
        break;
    case 1: // Cellular antenna
        draw_circle_fill(fb, W, H, cx, cy - r * 0.12f, r * 0.14f, col);
        draw_line_aa(fb, W, H, cx, cy - r * 0.05f, cx, cy + r * 0.52f, sw, col);
        draw_arc_stroke(fb, W, H, cx, cy - r * 0.12f, r * 0.34f, -45, 45, sw * 0.85f, col);
        draw_arc_stroke(fb, W, H, cx, cy - r * 0.12f, r * 0.34f, 135, 225, sw * 0.85f, col);
        draw_arc_stroke(fb, W, H, cx, cy - r * 0.12f, r * 0.56f, -45, 45, sw * 0.85f, col);
        draw_arc_stroke(fb, W, H, cx, cy - r * 0.12f, r * 0.56f, 135, 225, sw * 0.85f, col);
        break;
    case 2: // Wi-Fi arcs
        draw_circle_fill(fb, W, H, cx, cy + r * 0.36f, r * 0.12f, col);
        draw_arc_stroke(fb, W, H, cx, cy + r * 0.36f, r * 0.34f, -135, -45, sw, col);
        draw_arc_stroke(fb, W, H, cx, cy + r * 0.36f, r * 0.58f, -135, -45, sw, col);
        draw_arc_stroke(fb, W, H, cx, cy + r * 0.36f, r * 0.82f, -135, -45, sw, col);
        break;
    case 3: // Rotation lock (ring + padlock)
        draw_arc_stroke(fb, W, H, cx, cy, r * 0.52f, -210, 80, sw, col);
        draw_rrect_fill(fb, W, H, cx - r * 0.22f, cy - r * 0.05f, r * 0.44f, r * 0.34f, r * 0.08f, col);
        draw_arc_stroke(fb, W, H, cx, cy - r * 0.05f, r * 0.15f, -180, 0, sw * 0.85f, col);
        break;
    case 4: // Silent bell + slash
        draw_arc_stroke(fb, W, H, cx, cy - r * 0.06f, r * 0.34f, -180, 0, sw * 1.4f, col);
        draw_rrect_fill(fb, W, H, cx - r * 0.34f, cy - r * 0.08f, r * 0.68f, r * 0.34f, r * 0.10f, col);
        draw_circle_fill(fb, W, H, cx, cy + r * 0.36f, r * 0.11f, col);
        draw_line_aa(fb, W, H, cx - r * 0.48f, cy - r * 0.44f, cx + r * 0.48f, cy + r * 0.44f, sw * 1.1f, col);
        break;
    case 5: // Yellow Sun (Brightness)
        draw_circle_fill(fb, W, H, cx, cy, r * 0.34f, col);
        for (int a = 0; a < 8; a++) {
            float rad = (float)a * GA_PI_F * 0.25f;
            draw_line_aa(fb, W, H, cx + cosf(rad) * r * 0.48f, cy + sinf(rad) * r * 0.48f,
                         cx + cosf(rad) * r * 0.68f, cy + sinf(rad) * r * 0.68f, sw, col);
        }
        break;
    case 6: // Blue Speaker (Volume)
        draw_rrect_fill(fb, W, H, cx - r * 0.50f, cy - r * 0.18f, r * 0.28f, r * 0.36f, r * 0.06f, col);
        draw_triangle_fill(fb, W, H, cx - r * 0.28f, cy, cx + r * 0.08f, cy - r * 0.42f, cx + r * 0.08f, cy + r * 0.42f, col);
        draw_arc_stroke(fb, W, H, cx + r * 0.10f, cy, r * 0.26f, -50, 50, sw * 0.9f, col);
        draw_arc_stroke(fb, W, H, cx + r * 0.10f, cy, r * 0.46f, -50, 50, sw * 0.9f, col);
        break;
    case 10: // Flashlight (Torch)
        draw_rrect_fill(fb, W, H, cx - r * 0.15f, cy - r * 0.10f, r * 0.30f, r * 0.62f, r * 0.06f, col);
        draw_rrect_fill(fb, W, H, cx - r * 0.26f, cy - r * 0.48f, r * 0.52f, r * 0.26f, r * 0.08f, col);
        draw_line_aa(fb, W, H, cx - r * 0.26f, cy - r * 0.54f, cx + r * 0.26f, cy - r * 0.54f, sw, col);
        break;
    case 11: // Timer / Stopwatch
        draw_circle_stroke(fb, W, H, cx, cy + r * 0.08f, r * 0.44f, sw, col);
        draw_line_aa(fb, W, H, cx, cy + r * 0.08f, cx + r * 0.22f, cy - r * 0.14f, sw, col);
        draw_line_aa(fb, W, H, cx - r * 0.16f, cy - r * 0.48f, cx + r * 0.16f, cy - r * 0.48f, sw, col);
        break;
    case 12: // Calculator
        draw_rrect_stroke(fb, W, H, cx - r * 0.36f, cy - r * 0.46f, r * 0.72f, r * 0.92f, r * 0.12f, sw, col);
        draw_rrect_fill(fb, W, H, cx - r * 0.24f, cy - r * 0.34f, r * 0.48f, r * 0.20f, r * 0.04f, col);
        for (int gy = 0; gy < 2; gy++) for (int gx = 0; gx < 3; gx++)
            draw_circle_fill(fb, W, H, cx - r * 0.18f + gx * r * 0.18f, cy + r * 0.05f + gy * r * 0.20f, r * 0.06f, col);
        break;
    case 13: // Camera
        draw_rrect_fill(fb, W, H, cx - r * 0.46f, cy - r * 0.26f, r * 0.92f, r * 0.62f, r * 0.14f, col);
        draw_rrect_fill(fb, W, H, cx - r * 0.18f, cy - r * 0.40f, r * 0.36f, r * 0.18f, r * 0.06f, col);
        draw_circle_fill(fb, W, H, cx, cy + r * 0.05f, r * 0.20f, ga_rgba(32, 36, 48, 255));
        break;
    case 14: // Record
        draw_circle_stroke(fb, W, H, cx, cy, r * 0.46f, sw, col);
        draw_circle_fill(fb, W, H, cx, cy, r * 0.30f, col);
        break;
    case 15: // Dark Mode (half circle)
        draw_circle_stroke(fb, W, H, cx, cy, r * 0.42f, sw, col);
        draw_rrect_fill(fb, W, H, cx - r * 0.42f, cy - r * 0.38f, r * 0.42f, r * 0.76f, r * 0.20f, col);
        break;
    case 16: // Battery
        draw_rrect_stroke(fb, W, H, cx - r * 0.46f, cy - r * 0.24f, r * 0.82f, r * 0.48f, r * 0.10f, sw, col);
        draw_rrect_fill(fb, W, H, cx - r * 0.36f, cy - r * 0.14f, r * 0.62f, r * 0.28f, r * 0.05f, col);
        draw_rrect_fill(fb, W, H, cx + r * 0.38f, cy - r * 0.10f, r * 0.12f, r * 0.20f, r * 0.04f, col);
        break;
    case 17: // Microphone
        draw_rrect_fill(fb, W, H, cx - r * 0.16f, cy - r * 0.44f, r * 0.32f, r * 0.50f, r * 0.16f, col);
        draw_arc_stroke(fb, W, H, cx, cy - r * 0.04f, r * 0.30f, 0, 180, sw, col);
        draw_line_aa(fb, W, H, cx, cy + r * 0.26f, cx, cy + r * 0.46f, sw, col);
        draw_line_aa(fb, W, H, cx - r * 0.20f, cy + r * 0.46f, cx + r * 0.20f, cy + r * 0.46f, sw, col);
        break;
    case 18: // Gear (Settings)
        draw_circle_stroke(fb, W, H, cx, cy, r * 0.26f, sw * 1.4f, col);
        for (int a = 0; a < 8; a++) {
            float rad = (float)a * GA_PI_F * 0.25f;
            draw_line_aa(fb, W, H, cx + cosf(rad) * r * 0.32f, cy + sinf(rad) * r * 0.32f,
                         cx + cosf(rad) * r * 0.48f, cy + sinf(rad) * r * 0.48f, sw * 1.3f, col);
        }
        break;
    default:
        break;
    }
}

static void render_control_center(struct ga_scene_engine *se, const struct ga_launcher_state *st) {
    blit_fullscreen_scaled(se->fb_rgba, se->width, se->height, se->blur_rgba, se->blur_w, se->blur_h);
    draw_rrect_fill(se->fb_rgba, se->width, se->height, 0, 0, (float)se->width, (float)se->height, 0,
                    ga_rgba(8, 10, 18, 118));

    float d = se->density;
    float W = (float)se->width, H = (float)se->height;
    float y_off = (float)(se->inset_top > 0 ? se->inset_top : (int)(22.0f * d));
    bool tablet = (W / d) >= 600.0f;
    struct control_grid cg = control_grid((int)se->width, (int)(se->height - (uint32_t)y_off), tablet, 9);

    // 1. Clean top bar below system bar + '+' edit button matching ref_control_center.png
    struct control_rect r_ed = control_rect(&cg, CC_EDIT);
    float er = (float)r_ed.w * 0.5f;
    float ey = (float)r_ed.y + y_off;
    draw_circle_fill(se->fb_rgba, se->width, se->height, (float)r_ed.x + er, ey + er, er, ga_rgba(32, 34, 42, 175));
    draw_circle_stroke(se->fb_rgba, se->width, se->height, (float)r_ed.x + er, ey + er, er, 1.0f, ga_rgba(255, 255, 255, 76));
    draw_line_aa(se->fb_rgba, se->width, se->height, (float)r_ed.x + er - er * 0.45f, ey + er,
                 (float)r_ed.x + er + er * 0.45f, ey + er, 1.6f * d, ga_rgba(255, 255, 255, 240));
    draw_line_aa(se->fb_rgba, se->width, se->height, (float)r_ed.x + er, ey + er - er * 0.45f,
                 (float)r_ed.x + er, ey + er + er * 0.45f, 1.6f * d, ga_rgba(255, 255, 255, 240));
    push_hit(se, (float)r_ed.x, ey, (float)r_ed.w, (float)r_ed.h, GA_HIT_OPEN_SETTINGS, 0, 0);

    // 2. Connectivity 2x2 glass card (Airplane, Cellular green, Wi-Fi blue, mini BT/Sync/Link cluster)
    struct control_rect r_net = control_rect(&cg, CC_NETWORK);
    r_net.y += (int)y_off;
    float cr = (float)cg.small * 0.44f;
    blit_glass_pane(se->fb_rgba, se->width, se->height, se->blur_rgba, se->blur_w, se->blur_h,
                    (float)r_net.x, (float)r_net.y, (float)r_net.w, (float)r_net.h, cr,
                    ga_rgba(28, 30, 38, 165), ga_rgba(255, 255, 255, 76), 1.0f);
    float qsz = (float)r_net.w * 0.36f;
    float qpad = (float)r_net.w * 0.10f;
    float qr = qsz * 0.5f;
    float ax = (float)r_net.x + qpad + qr, ay = (float)r_net.y + qpad + qr;
    draw_circle_fill(se->fb_rgba, se->width, se->height, ax, ay, qr, ga_rgba(255, 255, 255, 42));
    draw_cc_vector_icon(se->fb_rgba, se->width, se->height, ax, ay, qr * 0.72f, 0, ga_rgba(255, 255, 255, 245));
    push_hit(se, ax - qr, ay - qr, qsz, qsz, GA_HIT_CC_TOGGLE, 0, 0);

    float cx2 = (float)(r_net.x + r_net.w) - qpad - qr;
    draw_circle_fill(se->fb_rgba, se->width, se->height, cx2, ay, qr, ga_rgba(40, 148, 58, 255));
    draw_cc_vector_icon(se->fb_rgba, se->width, se->height, cx2, ay, qr * 0.72f, 1, ga_rgba(255, 255, 255, 255));
    push_hit(se, cx2 - qr, ay - qr, qsz, qsz, GA_HIT_CC_TOGGLE, 1, 0);

    float wy = (float)(r_net.y + r_net.h) - qpad - qr;
    draw_circle_fill(se->fb_rgba, se->width, se->height, ax, wy, qr,
                     st->cc.wifi ? ga_rgba(0, 88, 224, 255) : ga_rgba(255, 255, 255, 42));
    draw_cc_vector_icon(se->fb_rgba, se->width, se->height, ax, wy, qr * 0.72f, 2, ga_rgba(255, 255, 255, 255));
    push_hit(se, ax - qr, wy - qr, qsz, qsz, GA_HIT_CC_TOGGLE, 2, 0);

    // Mini 3-circle cluster (Blue BT, Green Sync, Gray Link) matching ref_control_center.png
    float mr = qr * 0.44f;
    draw_circle_fill(se->fb_rgba, se->width, se->height, cx2 - mr * 1.15f, wy - mr * 1.10f, mr, ga_rgba(0, 88, 224, 255));
    draw_circle_fill(se->fb_rgba, se->width, se->height, cx2 + mr * 1.15f, wy - mr * 1.10f, mr, ga_rgba(40, 148, 58, 255));
    draw_circle_fill(se->fb_rgba, se->width, se->height, cx2 - mr * 1.15f, wy + mr * 1.15f, mr, ga_rgba(88, 92, 102, 235));
    push_hit(se, cx2 - qr, wy - qr, qsz, qsz, GA_HIT_CC_TOGGLE, 3, 0);

    // 3. Media Player 2x2 glass card ("Not Playing" + crisp filled << > >> triangles)
    struct control_rect r_mus = control_rect(&cg, CC_MUSIC);
    r_mus.y += (int)y_off;
    blit_glass_pane(se->fb_rgba, se->width, se->height, se->blur_rgba, se->blur_w, se->blur_h,
                    (float)r_mus.x, (float)r_mus.y, (float)r_mus.w, (float)r_mus.h, cr,
                    ga_rgba(28, 30, 38, 165), ga_rgba(255, 255, 255, 76), 1.0f);
    const char *mtitle = st->cc.media.title[0] ? st->cc.media.title : "Not Playing";
    draw_text(se, false, (float)r_mus.x + (float)r_mus.w * 0.5f, (float)r_mus.y + (float)r_mus.h * 0.42f,
              12.5f * d, ga_rgba(255, 255, 255, 245), 1, (float)r_mus.w - 16.0f * d, mtitle);
    float my_c = (float)r_mus.y + (float)r_mus.h * 0.72f;
    float bw3 = (float)r_mus.w / 3.0f;
    float tr = 6.5f * d;
    uint32_t wcol = ga_rgba(255, 255, 255, 245);
    // Prev <<
    float px0 = (float)r_mus.x + bw3 * 0.55f;
    draw_triangle_fill(se->fb_rgba, se->width, se->height, px0 - tr, my_c, px0, my_c - tr * 0.75f, px0, my_c + tr * 0.75f, wcol);
    draw_triangle_fill(se->fb_rgba, se->width, se->height, px0, my_c, px0 + tr, my_c - tr * 0.75f, px0 + tr, my_c + tr * 0.75f, wcol);
    // Play > or Pause ||
    float px1 = (float)r_mus.x + bw3 * 1.5f;
    if (st->cc.media.playing) {
        draw_rrect_fill(se->fb_rgba, se->width, se->height, px1 - tr * 0.7f, my_c - tr, tr * 0.45f, tr * 2.0f, 1.5f, wcol);
        draw_rrect_fill(se->fb_rgba, se->width, se->height, px1 + tr * 0.25f, my_c - tr, tr * 0.45f, tr * 2.0f, 1.5f, wcol);
    } else {
        draw_triangle_fill(se->fb_rgba, se->width, se->height, px1 - tr * 0.7f, my_c - tr, px1 - tr * 0.7f, my_c + tr, px1 + tr * 0.9f, my_c, wcol);
    }
    // Next >>
    float px2 = (float)r_mus.x + bw3 * 2.45f;
    draw_triangle_fill(se->fb_rgba, se->width, se->height, px2 - tr, my_c - tr * 0.75f, px2 - tr, my_c + tr * 0.75f, px2, my_c, wcol);
    draw_triangle_fill(se->fb_rgba, se->width, se->height, px2, my_c - tr * 0.75f, px2, my_c + tr * 0.75f, px2 + tr, my_c, wcol);
    push_hit(se, (float)r_mus.x, (float)r_mus.y + (float)r_mus.h * 0.55f, bw3, (float)r_mus.h * 0.45f, GA_HIT_CC_MEDIA, 0, 0);
    push_hit(se, (float)r_mus.x + bw3, (float)r_mus.y + (float)r_mus.h * 0.55f, bw3, (float)r_mus.h * 0.45f, GA_HIT_CC_MEDIA, 1, 0);
    push_hit(se, (float)r_mus.x + bw3 * 2.0f, (float)r_mus.y + (float)r_mus.h * 0.55f, bw3, (float)r_mus.h * 0.45f, GA_HIT_CC_MEDIA, 2, 0);

    // 4. Rotation Lock & Silent Mode circular tiles with crisp vector icons
    struct control_rect r_rot = control_rect(&cg, CC_ROTATION);
    r_rot.y += (int)y_off;
    blit_glass_pane(se->fb_rgba, se->width, se->height, se->blur_rgba, se->blur_w, se->blur_h,
                    (float)r_rot.x, (float)r_rot.y, (float)r_rot.w, (float)r_rot.h, (float)r_rot.w * 0.5f,
                    st->cc.auto_rotate ? ga_rgba(255, 255, 255, 235) : ga_rgba(28, 30, 38, 165),
                    ga_rgba(255, 255, 255, 76), 1.0f);
    draw_cc_vector_icon(se->fb_rgba, se->width, se->height, (float)r_rot.x + (float)r_rot.w * 0.5f,
                        (float)r_rot.y + (float)r_rot.h * 0.5f, (float)r_rot.w * 0.42f, 3,
                        st->cc.auto_rotate ? ga_rgba(255, 69, 58, 255) : wcol);
    push_hit(se, (float)r_rot.x, (float)r_rot.y, (float)r_rot.w, (float)r_rot.h, GA_HIT_CC_TOGGLE, 4, 0);

    struct control_rect r_sil = control_rect(&cg, CC_SILENT);
    r_sil.y += (int)y_off;
    blit_glass_pane(se->fb_rgba, se->width, se->height, se->blur_rgba, se->blur_w, se->blur_h,
                    (float)r_sil.x, (float)r_sil.y, (float)r_sil.w, (float)r_sil.h, (float)r_sil.w * 0.5f,
                    st->cc.silent_mode ? ga_rgba(255, 69, 58, 225) : ga_rgba(28, 30, 38, 165),
                    ga_rgba(255, 255, 255, 76), 1.0f);
    draw_cc_vector_icon(se->fb_rgba, se->width, se->height, (float)r_sil.x + (float)r_sil.w * 0.5f,
                        (float)r_sil.y + (float)r_sil.h * 0.5f, (float)r_sil.w * 0.42f, 4, wcol);
    push_hit(se, (float)r_sil.x, (float)r_sil.y, (float)r_sil.w, (float)r_sil.h, GA_HIT_CC_TOGGLE, 5, 0);

    // 5. Screen Timeout capsule ("30m" circle + "Screen\nTimeout") matching ref_control_center.png
    struct control_rect r_to = control_rect(&cg, CC_TIMEOUT);
    r_to.y += (int)y_off;
    blit_glass_pane(se->fb_rgba, se->width, se->height, se->blur_rgba, se->blur_w, se->blur_h,
                    (float)r_to.x, (float)r_to.y, (float)r_to.w, (float)r_to.h, (float)r_to.h * 0.5f,
                    ga_rgba(28, 30, 38, 165), ga_rgba(255, 255, 255, 76), 1.0f);
    float tc_r = (float)r_to.h * 0.36f;
    float tc_x = (float)r_to.x + (float)r_to.h * 0.5f, tc_y = (float)r_to.y + (float)r_to.h * 0.5f;
    draw_circle_fill(se->fb_rgba, se->width, se->height, tc_x, tc_y, tc_r, ga_rgba(255, 255, 255, 42));
    char tbuf[20];
    int sec_val = clampi(se->cc_timeout_sec, 1, 86400);
    if (sec_val >= 60) snprintf(tbuf, sizeof(tbuf), "%dm", sec_val / 60);
    else snprintf(tbuf, sizeof(tbuf), "%ds", sec_val);
    draw_text(se, true, tc_x, tc_y + 4.0f * d, 11.0f * d, wcol, 1, tc_r * 2.0f, tbuf);
    draw_text(se, false, (float)r_to.x + (float)r_to.h * 0.96f, tc_y - 2.0f * d, 11.5f * d, wcol, 0, (float)r_to.w * 0.6f, "Screen");
    draw_text(se, false, (float)r_to.x + (float)r_to.h * 0.96f, tc_y + 12.0f * d, 11.5f * d, wcol, 0, (float)r_to.w * 0.6f, "Timeout");
    push_hit(se, (float)r_to.x, (float)r_to.y, (float)r_to.w, (float)r_to.h, GA_HIT_CC_TOGGLE, 6, 0);

    // 6. Vertical Brightness (yellow sun) & Volume (blue speaker) sliders
    struct control_rect sliders[2] = { control_rect(&cg, CC_LIGHT), control_rect(&cg, CC_AUDIO) };
    sliders[0].y += (int)y_off;
    sliders[1].y += (int)y_off;
    const float vals[2] = { clampf(st->cc.brightness, 0.05f, 1.0f), clampf(st->cc.volume, 0.0f, 1.0f) };
    const uint32_t icols[2] = { ga_rgba(255, 204, 0, 255), ga_rgba(90, 200, 250, 255) };
    for (int s = 0; s < 2; s++) {
        struct control_rect sr = sliders[s];
        float srad = (float)sr.w * 0.44f;
        blit_glass_pane(se->fb_rgba, se->width, se->height, se->blur_rgba, se->blur_w, se->blur_h,
                        (float)sr.x, (float)sr.y, (float)sr.w, (float)sr.h, srad,
                        ga_rgba(24, 26, 34, 185), ga_rgba(255, 255, 255, 80), 1.0f);
        float fill_h = (float)sr.h * vals[s];
        if (fill_h > 4.0f) {
            draw_rrect_fill(se->fb_rgba, se->width, se->height,
                            (float)sr.x + 1.5f, (float)(sr.y + sr.h) - fill_h,
                            (float)sr.w - 3.0f, fill_h - 1.5f, srad * 0.72f, ga_rgba(232, 234, 238, 245));
        }
        draw_cc_vector_icon(se->fb_rgba, se->width, se->height, (float)sr.x + (float)sr.w * 0.5f,
                            (float)(sr.y + sr.h) - (float)sr.w * 0.45f, (float)sr.w * 0.34f, 5 + s, icols[s]);
        push_hit(se, (float)sr.x, (float)sr.y, (float)sr.w, (float)sr.h, GA_HIT_CC_SLIDER, (int16_t)s, 0);
    }

    // 7. 9 circular shortcut toggles with crisp vector icons matching ref_control_center.png!
    for (int k = 0; k < 9; k++) {
        struct control_rect rk = control_rect(&cg, CC_SHORTCUT + k);
        rk.y += (int)y_off;
        bool on = (k == 0 && st->cc.torch);
        blit_glass_pane(se->fb_rgba, se->width, se->height, se->blur_rgba, se->blur_w, se->blur_h,
                        (float)rk.x, (float)rk.y, (float)rk.w, (float)rk.h, (float)rk.w * 0.5f,
                        on ? ga_rgba(255, 255, 255, 240) : ga_rgba(28, 30, 38, 165),
                        ga_rgba(255, 255, 255, 76), 1.0f);
        draw_cc_vector_icon(se->fb_rgba, se->width, se->height, (float)rk.x + (float)rk.w * 0.5f,
                            (float)rk.y + (float)rk.h * 0.5f, (float)rk.w * 0.42f, 10 + k,
                            on ? ga_rgba(20, 24, 34, 255) : wcol);
        push_hit(se, (float)rk.x, (float)rk.y, (float)rk.w, (float)rk.h, GA_HIT_CC_SHORTCUT, (int16_t)k, 0);
    }

    // 8. Right-side 3-page rail indicators (matching ref_control_center.png)
    float rx = W - 12.0f * d;
    float ry0 = H * 0.44f;
    for (int p = 0; p < 3; p++) {
        bool sel = (st->cc.page == (enum ga_cc_page)p);
        draw_circle_fill(se->fb_rgba, se->width, se->height, rx, ry0 + (float)p * 32.0f * d,
                         sel ? 4.5f * d : 3.0f * d, sel ? wcol : ga_rgba(255, 255, 255, 110));
    }

    // Bottom dismiss hit area (invisible swipe/tap zone + subtle home indicator bar)
    float bar_w = 100.0f * d, bar_h = 4.0f * d;
    float bar_x = (W - bar_w) * 0.5f, bar_y = H - 12.0f * d;
    draw_rrect_fill(se->fb_rgba, se->width, se->height, bar_x, bar_y, bar_w, bar_h, bar_h * 0.5f, ga_rgba(255, 255, 255, 165));
    push_hit(se, bar_x - 30.0f * d, bar_y - 26.0f * d, bar_w + 60.0f * d, 38.0f * d, GA_HIT_BACK_HOME, 0, 0);
}

static void render_calculator_screen(struct ga_scene_engine *se) {
    // Pure dark glass calculator matching ref_calculator.png using native/mini.c keypad_layout()!
    draw_rrect_fill(se->fb_rgba, se->width, se->height, 0, 0, (float)se->width, (float)se->height, 0,
                    ga_rgba(14, 15, 19, 255));
    float d = se->density;
    int top_pad = se->inset_top > 0 ? se->inset_top : (int)(20.0f * d);
    int bot_pad = se->inset_bottom > 0 ? se->inset_bottom : (int)(12.0f * d);
    int boxes[MINI_BOXES][4];
    int avail_h = (int)se->height - top_pad - bot_pad;
    if (!keypad_layout((int)se->width, avail_h > 60 ? avail_h : (int)se->height, d, boxes)) return;

    // Toolbar with Back button
    int *tb = boxes[21];
    float tx = (float)tb[0], ty = (float)(tb[1] + top_pad), th = (float)tb[3];
    draw_rrect_fill(se->fb_rgba, se->width, se->height, tx, ty + th * 0.15f, 64.0f * d, th * 0.7f,
                    th * 0.35f, ga_rgba(255, 255, 255, 28));
    draw_text(se, true, tx + 32.0f * d, ty + th * 0.62f, 13.0f * d, ga_rgba(255, 255, 255, 240), 1, 60.0f * d, "Home");
    push_hit(se, tx, ty, 72.0f * d, th, GA_HIT_BACK_HOME, 0, 0);

    // Expression & large display
    int *disp = boxes[20];
    float dx = (float)disp[0], dy = (float)(disp[1] + top_pad), dw = (float)disp[2], dh = (float)disp[3];
    if (se->calc.expression[0]) {
        draw_text(se, false, dx + dw - 4.0f * d, dy + dh * 0.36f, clampf(18.0f * d, 12.0f, 28.0f),
                  ga_rgba(165, 170, 182, 230), 2, dw, se->calc.expression);
    }
    const char *val = se->calc.display[0] ? se->calc.display : "0";
    float val_px = clampf(44.0f * d, 24.0f, 64.0f);
    if (strlen(val) > 8u) val_px *= 0.72f;
    draw_text(se, true, dx + dw - 4.0f * d, dy + dh * 0.88f, val_px, ga_rgba(255, 255, 255, 255), 2, dw, val);

    // 20 circular keys matching Calculator.java & native/calculator.c
    static const char *const kLabels[MINI_KEYS] = {
        "C", "+/-", "%", "/",
        "7", "8", "9", "x",
        "4", "5", "6", "-",
        "1", "2", "3", "+",
        "00", "0", ".", "="
    };
    static const int kCodes[MINI_KEYS] = {
        CALC_CLEAR, CALC_SIGN, '%', '/',
        '7', '8', '9', '*',
        '4', '5', '6', '-',
        '1', '2', '3', '+',
        CALC_DOUBLE_ZERO, '0', '.', '='
    };
    for (int i = 0; i < MINI_KEYS; i++) {
        float kx = (float)boxes[i][0];
        float ky = (float)(boxes[i][1] + top_pad);
        float kw = (float)boxes[i][2];
        float kh = (float)boxes[i][3];
        bool is_op = (i % 4 == 3);
        bool is_top = (i < 3);
        uint32_t bg = is_op ? ga_rgba(255, 159, 10, 255)
                      : is_top ? ga_rgba(165, 165, 172, 255) : ga_rgba(51, 51, 56, 255);
        uint32_t fg = is_top ? ga_rgba(16, 16, 20, 255) : ga_rgba(255, 255, 255, 255);
        draw_rrect_fill(se->fb_rgba, se->width, se->height, kx, ky, kw, kh, kw * 0.5f, bg);
        draw_text(se, true, kx + kw * 0.5f, ky + kh * 0.62f, clampf(kw * 0.38f, 12.0f, 34.0f),
                  fg, 1, kw, kLabels[i]);
        push_hit(se, kx, ky, kw, kh, GA_HIT_CALC_KEY, (int16_t)kCodes[i], 0);
    }
}

static void render_weather_screen(struct ga_scene_engine *se, const struct ga_launcher_state *st) {
    uint32_t cidx = st->weather.active_city < GA_MAX_WEATHER_CITIES ? st->weather.active_city : 0u;
    const struct ga_weather_city *c = &st->weather.cities[cidx];
    int sym = weather_symbol(c->wmo_code, true);
    if (!se->weather_sky_rgba || se->weather_sky_w != se->width || se->weather_sky_h != se->height
        || se->weather_sky_sym != sym) {
        free(se->weather_sky_rgba);
        se->weather_sky_rgba = (uint32_t *)calloc((size_t)se->width * se->height, sizeof(uint32_t));
        if (se->weather_sky_rgba) {
            weather_sky(se->weather_sky_rgba, (int)se->width, (int)se->height, (int)se->width, sym);
            se->weather_sky_w = se->width;
            se->weather_sky_h = se->height;
            se->weather_sky_sym = sym;
        }
    }
    if (se->weather_sky_rgba) {
        memcpy(se->fb_rgba, se->weather_sky_rgba, (size_t)se->width * se->height * 4u);
    }
    float d = se->density, W = (float)se->width;
    float top_y = (float)(se->inset_top > 0 ? se->inset_top : (int)(20.0f * d)) + 8.0f * d;

    // Back & Unit toggle
    draw_rrect_fill(se->fb_rgba, se->width, se->height, 14.0f * d, top_y, 64.0f * d, 32.0f * d, 16.0f * d, ga_rgba(0, 0, 0, 75));
    draw_text(se, true, 46.0f * d, top_y + 21.0f * d, 12.5f * d, ga_rgba(255, 255, 255, 245), 1, 60.0f * d, "Home");
    push_hit(se, 14.0f * d, top_y, 64.0f * d, 32.0f * d, GA_HIT_BACK_HOME, 0, 0);

    draw_rrect_fill(se->fb_rgba, se->width, se->height, W - 64.0f * d, top_y, 50.0f * d, 32.0f * d, 16.0f * d, ga_rgba(0, 0, 0, 75));
    draw_text(se, true, W - 39.0f * d, top_y + 21.0f * d, 12.5f * d, ga_rgba(255, 255, 255, 245), 1, 46.0f * d,
              st->weather.fahrenheit ? "F" : "C");
    push_hit(se, W - 64.0f * d, top_y, 50.0f * d, 32.0f * d, GA_HIT_WEATHER_UNIT, 0, 0);

    float base_c = c->current_temp_c != 0.0f ? c->current_temp_c : 21.0f;
    float temp = st->weather.fahrenheit ? (base_c * 1.8f + 32.0f) : base_c;
    draw_text(se, true, W * 0.5f, top_y + 68.0f * d, 22.0f * d, ga_rgba(255, 255, 255, 255), 1, W - 32.0f * d,
              c->name[0] ? c->name : "San Francisco");
    char tbuf[16];
    snprintf(tbuf, sizeof(tbuf), "%.0f%s", (double)temp, st->weather.fahrenheit ? "F" : "C");
    draw_text(se, true, W * 0.5f, top_y + 132.0f * d, 52.0f * d, ga_rgba(255, 255, 255, 255), 1, W - 32.0f * d, tbuf);
    draw_text(se, false, W * 0.5f, top_y + 158.0f * d, 15.0f * d, ga_rgba(240, 246, 255, 235), 1, W - 32.0f * d,
              weather_name(c->wmo_code, true));

    // Glass 10-day forecast card
    float cy = top_y + 186.0f * d;
    float ch = (float)se->height - cy - 28.0f * d;
    draw_rrect_fill(se->fb_rgba, se->width, se->height, 14.0f * d, cy, W - 28.0f * d, ch, 18.0f * d, ga_rgba(12, 24, 48, 125));
    draw_rrect_stroke(se->fb_rgba, se->width, se->height, 14.0f * d, cy, W - 28.0f * d, ch, 18.0f * d, 1.0f, ga_rgba(255, 255, 255, 70));
    draw_text(se, true, 26.0f * d, cy + 24.0f * d, 12.5f * d, ga_rgba(220, 232, 255, 220), 0, W - 52.0f * d, "10-DAY FORECAST");
    static const char *const kDow[7] = {"Today", "Sat", "Sun", "Mon", "Tue", "Wed", "Thu"};
    for (int i = 0; i < 7; i++) {
        float ry = cy + 48.0f * d + (float)i * 32.0f * d;
        if (ry > cy + ch - 12.0f * d) break;
        float lo = st->weather.fahrenheit ? ((base_c - 4.0f + (float)(i % 3)) * 1.8f + 32.0f) : (base_c - 4.0f + (float)(i % 3));
        float hi = st->weather.fahrenheit ? ((base_c + 5.0f - (float)(i % 2)) * 1.8f + 32.0f) : (base_c + 5.0f - (float)(i % 2));
        char rbuf[32];
        snprintf(rbuf, sizeof(rbuf), "%.0f / %.0f", (double)lo, (double)hi);
        draw_text(se, false, 26.0f * d, ry, 13.5f * d, ga_rgba(255, 255, 255, 245), 0, 90.0f * d, kDow[i]);
        draw_text(se, true, W - 26.0f * d, ry, 13.5f * d, ga_rgba(255, 255, 255, 245), 2, 110.0f * d, rbuf);
    }
}

static void render_settings_screen(struct ga_scene_engine *se, const struct ga_launcher_state *st) {
    blit_fullscreen_scaled(se->fb_rgba, se->width, se->height, se->blur_rgba, se->blur_w, se->blur_h);
    draw_rrect_fill(se->fb_rgba, se->width, se->height, 0, 0, (float)se->width, (float)se->height, 0,
                    ga_rgba(14, 16, 24, 195));

    float d = se->density, W = (float)se->width, H = (float)se->height;
    float top_y = (float)(se->inset_top > 0 ? se->inset_top : (int)(20.0f * d)) + 8.0f * d;

    // Header bar
    draw_rrect_fill(se->fb_rgba, se->width, se->height, 14.0f * d, top_y, 62.0f * d, 32.0f * d, 16.0f * d, ga_rgba(255, 255, 255, 32));
    draw_text(se, true, 45.0f * d, top_y + 21.0f * d, 12.5f * d, ga_rgba(255, 255, 255, 250), 1, 58.0f * d, "Home");
    push_hit(se, 14.0f * d, top_y, 62.0f * d, 32.0f * d, GA_HIT_BACK_HOME, 0, 0);
    draw_text(se, true, W * 0.5f, top_y + 22.0f * d, 16.5f * d, ga_rgba(255, 255, 255, 255), 1, W - 150.0f * d, "GlassyAss Settings");

    float y = top_y + 48.0f * d;
    // 1. Wallpaper Palettes (live re-bake!)
    draw_text(se, true, 16.0f * d, y + 12.0f * d, 12.0f * d, ga_rgba(165, 180, 210, 235), 0, W - 32.0f * d, "WALLPAPER PALETTE");
    y += 20.0f * d;
    static const char *const kPalNames[5] = { "Tide", "Dusk", "Jade", "Iris", "Night" };
    static const uint32_t kPalCols[5] = {
        0xFFBB7238u, 0xFF654BC5u, 0xFF808415u, 0xFFBF5075u, 0xFF2A1E1Du
    };
    float pw = (W - 32.0f * d - 4.0f * 6.0f * d) / 5.0f;
    for (int i = 0; i < 5; i++) {
        float px = 16.0f * d + (float)i * (pw + 6.0f * d);
        bool sel = (st->look.current.active_preset == (uint8_t)i);
        draw_rrect_fill(se->fb_rgba, se->width, se->height, px, y, pw, 34.0f * d, 10.0f * d, kPalCols[i]);
        if (sel) draw_rrect_stroke(se->fb_rgba, se->width, se->height, px, y, pw, 34.0f * d, 10.0f * d, 2.0f * d, ga_rgba(255, 255, 255, 255));
        draw_text(se, true, px + pw * 0.5f, y + 21.0f * d, 11.0f * d, ga_rgba(255, 255, 255, 255), 1, pw, kPalNames[i]);
        push_hit(se, px, y, pw, 34.0f * d, GA_HIT_SETTINGS_ITEM, 100 + (int16_t)i, 0);
    }
    y += 46.0f * d;

    // 2. Liquid Ass Optics Recipes
    draw_text(se, true, 16.0f * d, y + 12.0f * d, 12.0f * d, ga_rgba(165, 180, 210, 235), 0, W - 32.0f * d, "LIQUID ASS OPTICS");
    y += 20.0f * d;
    static const char *const kRec[6] = { "Apple 26", "Liquid", "Glass", "Clear Ice", "Prism", "Cider" };
    float rw = (W - 32.0f * d - 2.0f * 6.0f * d) / 3.0f;
    for (int i = 0; i < 6; i++) {
        int c = i % 3, r = i / 3;
        float rx = 16.0f * d + (float)c * (rw + 6.0f * d);
        float ry = y + (float)r * 36.0f * d;
        bool sel = (se->glass_prefs.preset == i);
        draw_rrect_fill(se->fb_rgba, se->width, se->height, rx, ry, rw, 30.0f * d, 10.0f * d,
                        sel ? ga_rgba(10, 132, 255, 235) : ga_rgba(255, 255, 255, 26));
        draw_text(se, true, rx + rw * 0.5f, ry + 19.0f * d, 11.0f * d, ga_rgba(255, 255, 255, 250), 1, rw, kRec[i]);
        push_hit(se, rx, ry, rw, 30.0f * d, GA_HIT_SETTINGS_ITEM, 200 + (int16_t)i, 0);
    }
    y += 80.0f * d;

    // 3. Interactive Toggle / Action Rows
    static const char *const kRModes[5] = { "AUTO", "FULL", "FROST", "AERO", "FAST" };
    struct { const char *title; const char *val; int16_t id; } rows[9] = {
        { "Render Mode",          kRModes[st->settings.render_mode < 5 ? st->settings.render_mode : 0], 9 },
        { "WhiteSur Icons",       st->settings.icon_pack_mode == GA_ICON_PACK_WHITESUR ? "ON" : "OFF", 1 },
        { "Show App Labels",      st->settings.hide_labels == 0u ? "ON" : "OFF",                       2 },
        { "Clock & Calendar",     st->widgets.slots[0].kind != GA_WIDGET_NONE ? "ON" : "OFF",          3 },
        { "Grid Columns",         st->settings.grid_cols == 5 ? "5" : (st->settings.grid_cols == 6 ? "6" : "4"), 4 },
        { "Embedded Legacy Home", "OPEN",                                                              5 },
        { "Set Default Home",     "SYSTEM",                                                            6 },
        { "Launcher Updates",     "CHECK",                                                             7 },
        { "Welcome Guide",        "REPLAY",                                                            8 },
    };
    float row_h = 37.0f * d;
    for (int i = 0; i < 9; i++) {
        if (y + row_h > H - 14.0f * d) break;
        draw_rrect_fill(se->fb_rgba, se->width, se->height, 14.0f * d, y, W - 28.0f * d, row_h - 4.0f * d,
                        12.0f * d, ga_rgba(255, 255, 255, 22));
        draw_text(se, false, 26.0f * d, y + (row_h - 4.0f * d) * 0.63f, 13.5f * d,
                  ga_rgba(255, 255, 255, 245), 0, W - 120.0f * d, rows[i].title);
        draw_text(se, true, W - 26.0f * d, y + (row_h - 4.0f * d) * 0.63f, 12.0f * d,
                  ga_rgba(110, 185, 255, 255), 2, 80.0f * d, rows[i].val);
        push_hit(se, 14.0f * d, y, W - 28.0f * d, row_h - 4.0f * d, GA_HIT_SETTINGS_ITEM, rows[i].id, 0);
        y += row_h;
    }
}

static void render_folder_overlay(struct ga_scene_engine *se, const struct ga_launcher_state *st, uint64_t now_ns) {
    render_home_screen(se, st, now_ns, false);
    draw_rrect_fill(se->fb_rgba, se->width, se->height, 0, 0, (float)se->width, (float)se->height, 0, ga_rgba(8, 10, 18, 165));
    float d = se->density, W = (float)se->width, H = (float)se->height;
    push_hit(se, 0, 0, W, H, GA_HIT_BACK_HOME, 0, 0);

    int fidx = se->open_folder_item;
    if (fidx < 0 || fidx >= se->item_count || !se->items[fidx].is_folder) return;
    const struct ga_home_item *f = &se->items[fidx];

    float box = W * 0.84f;
    float bx = (W - box) * 0.5f, by = (H - box) * 0.5f;
    draw_text(se, true, W * 0.5f, by - 16.0f * d, 22.0f * d, ga_rgba(255, 255, 255, 255), 1, box, f->label);
    blit_glass_pane(se->fb_rgba, se->width, se->height, se->blur_rgba, se->blur_w, se->blur_h,
                    bx, by, box, box, 28.0f * d, ga_rgba(36, 42, 58, 165), ga_rgba(255, 255, 255, 86), 1.0f);
    float cell = (box - 24.0f * d) / 3.0f;
    float isz = cell * 0.62f;
    for (int i = 0; i < f->folder_count && i < 9; i++) {
        int slot = f->folder_members[i];
        if (slot < 0 || slot >= se->item_count) continue;
        float ix = bx + 12.0f * d + (float)(i % 3) * cell + (cell - isz) * 0.5f;
        float iy = by + 16.0f * d + (float)(i / 3) * cell;
        draw_home_icon_tile(se, &se->items[slot], ix, iy, isz, 255u);
        draw_text_shadow(se, false, ix + isz * 0.5f, iy + isz + 13.0f * d, 10.5f * d,
                         ga_rgba(255, 255, 255, 240), 1, cell - 4.0f, se->items[slot].label);
        push_hit(se, ix, iy, isz, isz + 18.0f * d, GA_HIT_APP_LAUNCH, (int16_t)slot, 0);
    }
}

static void render_legacy_home(struct ga_scene_engine *se, const struct ga_legacy_state *legacy) {
    struct ga_legacy_palette pal = ga_legacy_palette_get(legacy ? legacy->palette : 0);
    uint32_t bg = ga_argb_to_rgba(pal.base_argb);
    uint32_t tile = ga_argb_to_rgba(pal.light_argb);
    uint32_t dock_c = ga_rgba(18, 22, 34, 215);
    uint32_t acc = ga_rgba(125, 210, 255, 255);
    uint32_t txt = ga_rgba(245, 248, 255, 255);

    draw_rrect_fill(se->fb_rgba, se->width, se->height, 0, 0, (float)se->width, (float)se->height, 0, bg);
    float d = se->density, W = (float)se->width, H = (float)se->height;
    float top_y = (float)(se->inset_top > 0 ? se->inset_top : (int)(20.0f * d)) + 8.0f * d;

    // Header: Embedded Legacy Home + Regular Home switch + Palette cycle
    draw_text(se, true, 14.0f * d, top_y + 20.0f * d, 15.0f * d, txt, 0, W * 0.5f, "Legacy Home");
    draw_rrect_fill(se->fb_rgba, se->width, se->height, W - 154.0f * d, top_y, 64.0f * d, 28.0f * d, 14.0f * d, tile);
    draw_text(se, true, W - 122.0f * d, top_y + 18.0f * d, 10.5f * d, acc, 1, 60.0f * d, pal.name);
    push_hit(se, W - 154.0f * d, top_y, 64.0f * d, 28.0f * d, GA_HIT_LEGACY_PALETTE, 0, 0);

    draw_rrect_fill(se->fb_rgba, se->width, se->height, W - 84.0f * d, top_y, 70.0f * d, 28.0f * d, 14.0f * d, acc);
    draw_text(se, true, W - 49.0f * d, top_y + 18.0f * d, 10.5f * d, ga_rgba(12, 14, 20, 255), 1, 66.0f * d, "Regular");
    push_hit(se, W - 84.0f * d, top_y, 70.0f * d, 28.0f * d, GA_HIT_LEGACY_EXIT, 0, 0);

    // 4x4 grid of real icons
    float dock_h = 72.0f * d;
    float dock_y = H - (float)(se->inset_bottom > 0 ? se->inset_bottom : (int)(12.0f * d)) - dock_h - 8.0f * d;
    float cell_w = (W - 24.0f * d) / 4.0f;
    float isz = clampf(cell_w * 0.62f, 34.0f, 64.0f * d);
    int page = legacy ? legacy->current_page : 0;
    int start = se->dock_count + page * 16;
    for (int i = 0; i < 16 && (start + i) < se->item_count; i++) {
        int col = i % 4, row = i / 4;
        float ix = 12.0f * d + (float)col * cell_w + (cell_w - isz) * 0.5f;
        float iy = top_y + 44.0f * d + (float)row * (isz + 28.0f * d);
        if (iy + isz > dock_y - 12.0f * d) break;
        draw_home_icon_tile(se, &se->items[start + i], ix, iy, isz, 255u);
        draw_text(se, false, ix + isz * 0.5f, iy + isz + 13.0f * d, 10.5f * d, txt, 1, cell_w - 4.0f, se->items[start + i].label);
        push_hit(se, ix, iy, isz, isz + 18.0f * d, GA_HIT_APP_LAUNCH, (int16_t)(start + i), 0);
    }

    // 4-pin Legacy Dock
    draw_rrect_fill(se->fb_rgba, se->width, se->height, 12.0f * d, dock_y, W - 24.0f * d, dock_h, 20.0f * d, dock_c);
    for (int i = 0; i < se->dock_count && i < 4 && i < se->item_count; i++) {
        float ix = 12.0f * d + (float)i * cell_w + (cell_w - isz) * 0.5f;
        float iy = dock_y + (dock_h - isz) * 0.5f;
        draw_home_icon_tile(se, &se->items[i], ix, iy, isz, 255u);
        push_hit(se, ix, iy, isz, isz, GA_HIT_APP_LAUNCH, (int16_t)i, 0);
    }
}

static void render_gallery_screen(struct ga_scene_engine *se, const struct ga_launcher_state *st) {
    draw_rrect_fill(se->fb_rgba, se->width, se->height, 0, 0, (float)se->width, (float)se->height, 0, ga_rgba(14, 15, 20, 255));
    float d = se->density, W = (float)se->width, H = (float)se->height;
    float top_y = (float)(se->inset_top > 0 ? se->inset_top : (int)(20.0f * d)) + 8.0f * d;

    draw_rrect_fill(se->fb_rgba, se->width, se->height, 14.0f * d, top_y, 62.0f * d, 32.0f * d, 16.0f * d, ga_rgba(255, 255, 255, 32));
    draw_text(se, true, 45.0f * d, top_y + 21.0f * d, 12.5f * d, ga_rgba(255, 255, 255, 250), 1, 58.0f * d, "Home");
    push_hit(se, 14.0f * d, top_y, 62.0f * d, 32.0f * d, GA_HIT_BACK_HOME, 0, 0);
    draw_text(se, true, W * 0.5f, top_y + 22.0f * d, 16.5f * d, ga_rgba(255, 255, 255, 255), 1, W - 150.0f * d, "Gallery");

    draw_rrect_fill(se->fb_rgba, se->width, se->height, W - 66.0f * d, top_y, 52.0f * d, 32.0f * d, 16.0f * d, ga_rgba(255, 255, 255, 32));
    draw_text(se, true, W - 40.0f * d, top_y + 21.0f * d, 11.5f * d, ga_rgba(255, 255, 255, 250), 1, 48.0f * d, "Zoom");
    push_hit(se, W - 66.0f * d, top_y, 52.0f * d, 32.0f * d, GA_HIT_GALLERY_ZOOM, 0, 0);

    int zoom_arg = st->gallery.zoom_level == 0 ? 0 : (st->gallery.zoom_level == 1 ? -1 : 1);
    int cols = gallery_columns((int)se->width, d, zoom_arg);
    if (cols < 2) cols = 2;
    if (cols > 6) cols = 6;
    float gap = 4.0f * d;
    float side = (W - 24.0f * d - (float)(cols - 1) * gap) / (float)cols;
    float start_y = top_y + 46.0f * d;
    uint32_t n = st->gallery.photo_count > 0u ? st->gallery.photo_count : 12u;
    for (uint32_t i = 0u; i < n; i++) {
        int col = (int)(i % (uint32_t)cols), row = (int)(i / (uint32_t)cols);
        float px = 12.0f * d + (float)col * (side + gap);
        float py = start_y + (float)row * (side + gap);
        if (py + side > H - 12.0f * d) break;
        uint32_t c0 = ga_rgba((uint8_t)(38u + (i * 29u) % 90u), (uint8_t)(54u + (i * 41u) % 110u),
                              (uint8_t)(92u + (i * 53u) % 120u), 255u);
        draw_rrect_fill(se->fb_rgba, se->width, se->height, px, py, side, side, 8.0f * d, c0);
        char lbl[16];
        snprintf(lbl, sizeof(lbl), "IMG_%02u", i + 1u);
        draw_text(se, false, px + side * 0.5f, py + side - 8.0f * d, 9.5f * d, ga_rgba(255, 255, 255, 210), 1, side, lbl);
    }
}

static void render_app_lock_screen(struct ga_scene_engine *se, const struct ga_launcher_state *st) {
    blit_fullscreen_scaled(se->fb_rgba, se->width, se->height, se->blur_rgba, se->blur_w, se->blur_h);
    draw_rrect_fill(se->fb_rgba, se->width, se->height, 0, 0, (float)se->width, (float)se->height, 0, ga_rgba(14, 16, 24, 200));
    float d = se->density, W = (float)se->width, H = (float)se->height;
    float top_y = (float)(se->inset_top > 0 ? se->inset_top : (int)(20.0f * d)) + 8.0f * d;

    draw_rrect_fill(se->fb_rgba, se->width, se->height, 14.0f * d, top_y, 62.0f * d, 32.0f * d, 16.0f * d, ga_rgba(255, 255, 255, 32));
    draw_text(se, true, 45.0f * d, top_y + 21.0f * d, 12.5f * d, ga_rgba(255, 255, 255, 250), 1, 58.0f * d, "Home");
    push_hit(se, 14.0f * d, top_y, 62.0f * d, 32.0f * d, GA_HIT_BACK_HOME, 0, 0);
    draw_text(se, true, W * 0.5f, top_y + 22.0f * d, 16.5f * d, ga_rgba(255, 255, 255, 255), 1, W - 150.0f * d, "App Lock");

    float y = top_y + 48.0f * d;
    float row_h = 48.0f * d, isz = 32.0f * d;
    for (int i = 0; i < se->item_count; i++) {
        const struct ga_home_item *it = &se->items[i];
        if (it->is_folder || it->mini_id > 0) continue;
        if (y + row_h > H - 14.0f * d) break;
        bool locked = (it->catalog_idx >= 0) && ga_catalog_is_locked(&st->catalog, (uint32_t)it->catalog_idx);
        draw_rrect_fill(se->fb_rgba, se->width, se->height, 14.0f * d, y, W - 28.0f * d, row_h - 6.0f * d,
                        12.0f * d, ga_rgba(255, 255, 255, 22));
        draw_home_icon_tile(se, it, 22.0f * d, y + (row_h - 6.0f * d - isz) * 0.5f, isz, 255u);
        draw_text(se, false, 22.0f * d + isz + 10.0f * d, y + (row_h - 6.0f * d) * 0.62f, 13.5f * d,
                  ga_rgba(255, 255, 255, 245), 0, W - 135.0f * d, it->label);
        draw_text(se, true, W - 26.0f * d, y + (row_h - 6.0f * d) * 0.62f, 11.5f * d,
                  locked ? ga_rgba(255, 100, 90, 255) : ga_rgba(140, 165, 195, 220), 2, 70.0f * d,
                  locked ? "LOCKED" : "OPEN");
        push_hit(se, 14.0f * d, y, W - 28.0f * d, row_h - 6.0f * d, GA_HIT_APPLOCK_TOGGLE, (int16_t)i, 0);
        y += row_h;
    }
}

void ga_scene_render_frame(struct ga_scene_engine *se,
                           const struct ga_launcher_state *st,
                           const struct ga_legacy_state *legacy,
                           uint64_t now_ns) {
    if (!se || !st || !se->fb_rgba || se->width == 0u || se->height == 0u) return;
    se->hit_count = 0u;
    update_calendar_clock_time(se);

    switch (st->screen) {
    case GA_SCREEN_WELCOME:
        render_welcome_overlay(se, st, now_ns);
        break;
    case GA_SCREEN_LIBRARY:
        render_library_screen(se, st);
        break;
    case GA_SCREEN_SEARCH:
        render_search_screen(se, st);
        break;
    case GA_SCREEN_CONTROL_CENTER:
        render_control_center(se, st);
        break;
    case GA_SCREEN_CALCULATOR:
        render_calculator_screen(se);
        break;
    case GA_SCREEN_WEATHER:
        render_weather_screen(se, st);
        break;
    case GA_SCREEN_SETTINGS:
    case GA_SCREEN_CUSTOMIZE:
        render_settings_screen(se, st);
        break;
    case GA_SCREEN_FOLDER:
        render_folder_overlay(se, st, now_ns);
        break;
    case GA_SCREEN_LEGACY_HOME:
        render_legacy_home(se, legacy);
        break;
    case GA_SCREEN_GALLERY:
        render_gallery_screen(se, st);
        break;
    case GA_SCREEN_APP_LOCK:
        render_app_lock_screen(se, st);
        break;
    case GA_SCREEN_HOME:
    default:
        render_home_screen(se, st, now_ns, true);
        break;
    }
}

// ---------------------------------------------------------------------------
// Legacy Draw-List Compatibility Helpers (for unit tests)
// ---------------------------------------------------------------------------
void ga_draw_list_reset(struct ga_draw_list *list, uint32_t w, uint32_t h, uint32_t bg_rgba) {
    if (!list) return;
    list->quad_count = 0u;
    list->text_count = 0u;
    list->text_pool_used = 0u;
    list->viewport_w = w;
    list->viewport_h = h;
    list->bg_color = bg_rgba;
}

static struct ga_draw_quad *push_quad_raw(struct ga_draw_list *list) {
    if (!list || list->quad_count >= GA_UI_MAX_QUADS) return nullptr;
    struct ga_draw_quad *q = &list->quads[list->quad_count++];
    memset(q, 0, sizeof(*q));
    return q;
}

void ga_draw_push_rect(struct ga_draw_list *list, float x, float y, float w, float h, uint32_t color, float radius) {
    struct ga_draw_quad *q = push_quad_raw(list);
    if (!q) return;
    q->x = x; q->y = y; q->w = w; q->h = h;
    q->color = color; q->radius = radius; q->kind = GA_QUAD_RECT;
}

void ga_draw_push_rect_grad(struct ga_draw_list *list, float x, float y, float w, float h,
                            uint32_t top_color, uint32_t bot_color, float radius) {
    struct ga_draw_quad *q = push_quad_raw(list);
    if (!q) return;
    q->x = x; q->y = y; q->w = w; q->h = h;
    q->color = top_color; q->color2 = bot_color; q->radius = radius;
    q->kind = GA_QUAD_RECT; q->flags = GA_QFLAG_GRADIENT_V;
}

void ga_draw_push_glass(struct ga_draw_list *list, float x, float y, float w, float h,
                        uint32_t tint_rgba, float radius, float blur_strength, bool rim) {
    struct ga_draw_quad *q = push_quad_raw(list);
    if (!q) return;
    q->x = x; q->y = y; q->w = w; q->h = h;
    q->color = tint_rgba; q->radius = radius; q->blur_strength = blur_strength;
    q->kind = GA_QUAD_GLASS; q->flags = rim ? GA_QFLAG_RIM : GA_QFLAG_NONE;
}

void ga_draw_push_icon(struct ga_draw_list *list, float x, float y, float w, float h,
                       const struct ga_atlas_uv *uv, float radius, uint32_t tint_rgba) {
    struct ga_draw_quad *q = push_quad_raw(list);
    if (!q || !uv) return;
    q->x = x; q->y = y; q->w = w; q->h = h;
    q->u0 = uv->u0; q->v0 = uv->v0; q->u1 = uv->u1; q->v1 = uv->v1;
    q->color = tint_rgba; q->radius = radius; q->kind = GA_QUAD_ATLAS_ICON;
}

void ga_draw_push_text(struct ga_draw_list *list, float x, float y, float w, float h,
                       const char *utf8, float scale, uint32_t color_rgba, uint8_t align) {
    if (!list || !utf8 || list->text_count >= GA_UI_MAX_TEXT_RUNS) return;
    struct ga_draw_quad *q = push_quad_raw(list);
    if (!q) return;
    uint16_t tid = (uint16_t)list->text_count++;
    struct ga_text_run *tr = &list->texts[tid];
    memset(tr, 0, sizeof(*tr));
    snprintf(tr->text, sizeof(tr->text), "%s", utf8);
    tr->scale = scale; tr->align = align;
    size_t slen = strlen(utf8);
    if (list->text_pool_used + slen + 1u <= GA_UI_TEXT_POOL_BYTES) {
        q->text_offset = (uint16_t)list->text_pool_used;
        q->text_len = (uint16_t)slen;
        memcpy(list->text_pool + list->text_pool_used, utf8, slen + 1u);
        list->text_pool_used += (uint32_t)(slen + 1u);
    }
    q->x = x; q->y = y; q->w = w; q->h = h;
    q->color = color_rgba; q->text_idx = tid; q->kind = GA_QUAD_GLYPH_RUN;
    q->radius = scale;
    if (align == 1u) q->flags |= GA_QFLAG_ALIGN_CENTER;
    else if (align == 2u) q->flags |= GA_QFLAG_ALIGN_RIGHT;
}

void ga_draw_push_circle(struct ga_draw_list *list, float cx, float cy, float r, uint32_t color_rgba) {
    struct ga_draw_quad *q = push_quad_raw(list);
    if (!q) return;
    q->x = cx - r; q->y = cy - r; q->w = r * 2.0f; q->h = r * 2.0f;
    q->color = color_rgba; q->radius = r; q->kind = GA_QUAD_CIRCLE;
}

void ga_draw_push_line(struct ga_draw_list *list, float x0, float y0, float x1, float y1,
                       float thickness, uint32_t color_rgba) {
    struct ga_draw_quad *q = push_quad_raw(list);
    if (!q) return;
    q->x = x0; q->y = y0; q->w = x1; q->h = y1;
    q->radius = thickness; q->color = color_rgba; q->kind = GA_QUAD_LINE;
}

void ga_ui_build_frame(struct ga_draw_list *list,
                       const struct ga_launcher_state *state,
                       const struct ga_atlas_packer *atlas,
                       const struct ga_legacy_state *legacy,
                       uint32_t width, uint32_t height, uint64_t now_ns) {
    (void)atlas; (void)legacy; (void)now_ns;
    ga_draw_list_reset(list, width, height, ga_rgba(12, 24, 58, 255));
    if (!state || width == 0u || height == 0u) return;
    ga_draw_push_rect_grad(list, 0.0f, 0.0f, (float)width, (float)height,
                           ga_rgba(10, 20, 56, 255), ga_rgba(32, 84, 152, 255), 0.0f);
    ga_draw_push_glass(list, 16.0f, (float)height - 96.0f, (float)width - 32.0f, 80.0f,
                       ga_rgba(255, 255, 255, 48), 28.0f, 0.8f, true);
    ga_draw_push_text(list, 0.0f, 40.0f, (float)width, 28.0f, "GlassyAss", 1.5f, ga_rgba(255, 255, 255, 255), 1u);
}
