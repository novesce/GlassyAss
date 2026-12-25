// SPDX-License-Identifier: GPL-3.0-only
// Pure C23 Vulkan 1.1+ Renderer (dlopen/vkGetInstanceProcAddr) +
// Complete Software Framebuffer Fallback (ANativeWindow_lock & Host RGBA8888).
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "vulkan_renderer.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef __ANDROID__
#define VK_NO_PROTOTYPES 1
#define VK_USE_PLATFORM_ANDROID_KHR 1
#include <android/hardware_buffer.h>
#include <android/native_window.h>
#include <dlfcn.h>
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_android.h>
#endif

// ---------------------------------------------------------------------------
// 1. Pure C23 Capability, Format, and Pre-Transform Helpers
// ---------------------------------------------------------------------------

static bool ga_strcasestr_contains(const char *haystack, const char *needle) {
    if (!haystack || !needle || !needle[0]) return false;
    size_t nlen = strlen(needle);
    for (const char *p = haystack; *p; ++p) {
        size_t i = 0u;
        while (i < nlen && p[i] != '\0' &&
               tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) {
            ++i;
        }
        if (i == nlen) return true;
    }
    return false;
}

GA_NODISCARD bool ga_gfx_is_software_device_name(const char *name) GA_REPRODUCIBLE {
    if (!name) return false;
    return ga_strcasestr_contains(name, "swiftshader")
        || ga_strcasestr_contains(name, "llvmpipe")
        || ga_strcasestr_contains(name, "softpipe")
        || ga_strcasestr_contains(name, "lavapipe")
        || ga_strcasestr_contains(name, "mesa software");
}

GA_NODISCARD enum ga_tex_format ga_gfx_choose_atlas_format(const struct ga_vk_caps *caps) GA_REPRODUCIBLE {
    if (!caps || caps->is_software_gpu) return GA_TEX_RGBA8888;
    if (caps->has_astc_ldr) {
        if (TUNED_ASTC_MODE == 0u) return GA_TEX_ASTC_4x4;
        if (TUNED_ASTC_MODE == 1u) return GA_TEX_ASTC_6x6;
        return GA_TEX_ASTC_8x8;
    }
    if (caps->has_etc2) return GA_TEX_ETC2_RGBA;
    return GA_TEX_RGBA8888;
}

void ga_vk_pretransform_matrix(uint32_t transform_bit, float out_mat2[4]) {
    if (!out_mat2) return;
    // Column-major 2x2 matrix [m00, m10, m01, m11] matching SurfaceFlinger preTransform
    switch (transform_bit) {
    case GA_TRANSFORM_ROTATE_90_BIT:
        out_mat2[0] =  0.0f; out_mat2[1] =  1.0f;
        out_mat2[2] = -1.0f; out_mat2[3] =  0.0f;
        break;
    case GA_TRANSFORM_ROTATE_180_BIT:
        out_mat2[0] = -1.0f; out_mat2[1] =  0.0f;
        out_mat2[2] =  0.0f; out_mat2[3] = -1.0f;
        break;
    case GA_TRANSFORM_ROTATE_270_BIT:
        out_mat2[0] =  0.0f; out_mat2[1] = -1.0f;
        out_mat2[2] =  1.0f; out_mat2[3] =  0.0f;
        break;
    case GA_TRANSFORM_HORIZONTAL_MIRROR_BIT:
        out_mat2[0] = -1.0f; out_mat2[1] =  0.0f;
        out_mat2[2] =  0.0f; out_mat2[3] =  1.0f;
        break;
    case GA_TRANSFORM_HORIZONTAL_MIRROR_ROT_90_BIT:
        out_mat2[0] =  0.0f; out_mat2[1] = -1.0f;
        out_mat2[2] = -1.0f; out_mat2[3] =  0.0f;
        break;
    case GA_TRANSFORM_HORIZONTAL_MIRROR_ROT_180_BIT:
        out_mat2[0] =  1.0f; out_mat2[1] =  0.0f;
        out_mat2[2] =  0.0f; out_mat2[3] = -1.0f;
        break;
    case GA_TRANSFORM_HORIZONTAL_MIRROR_ROT_270_BIT:
        out_mat2[0] =  0.0f; out_mat2[1] =  1.0f;
        out_mat2[2] =  1.0f; out_mat2[3] =  0.0f;
        break;
    case GA_TRANSFORM_IDENTITY_BIT:
    default:
        out_mat2[0] =  1.0f; out_mat2[1] =  0.0f;
        out_mat2[2] =  0.0f; out_mat2[3] =  1.0f;
        break;
    }
}

// ---------------------------------------------------------------------------
// 2. Complete Software Framebuffer Fallback Rasterizer (Zero Allocations!)
// ---------------------------------------------------------------------------

static inline uint32_t ga_blend_over(uint32_t dst, uint8_t sr, uint8_t sg, uint8_t sb, uint8_t sa) {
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

static inline float ga_sdf_rounded_box(float px, float py, float half_w, float half_h, float r) {
    float qx = fabsf(px) - (half_w - r);
    float qy = fabsf(py) - (half_h - r);
    float ox = qx > 0.0f ? qx : 0.0f;
    float oy = qy > 0.0f ? qy : 0.0f;
    float inside = qx > qy ? qx : qy;
    if (inside > 0.0f) inside = 0.0f;
    return sqrtf(ox * ox + oy * oy) + inside - r;
}

static void ga_sw_draw_rect_or_glass(uint32_t *fb, uint32_t fb_w, uint32_t fb_h, uint32_t stride,
                                     const struct ga_draw_quad *q, bool is_glass) {
    int32_t x0 = (int32_t)floorf(q->x);
    int32_t y0 = (int32_t)floorf(q->y);
    int32_t x1 = (int32_t)ceilf(q->x + q->w);
    int32_t y1 = (int32_t)ceilf(q->y + q->h);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > (int32_t)fb_w) x1 = (int32_t)fb_w;
    if (y1 > (int32_t)fb_h) y1 = (int32_t)fb_h;
    if (x0 >= x1 || y0 >= y1) return;

    float hw = q->w * 0.5f;
    float hh = q->h * 0.5f;
    float cx = q->x + hw;
    float cy = q->y + hh;
    float rad = q->radius;
    if (rad > hw) rad = hw;
    if (rad > hh) rad = hh;
    if (rad < 0.0f) rad = 0.0f;

    uint8_t r0 = (uint8_t)(q->color & 0xFFu);
    uint8_t g0 = (uint8_t)((q->color >> 8) & 0xFFu);
    uint8_t b0 = (uint8_t)((q->color >> 16) & 0xFFu);
    uint8_t a0 = (uint8_t)((q->color >> 24) & 0xFFu);

    uint8_t r1 = (uint8_t)(q->color2 & 0xFFu);
    uint8_t g1 = (uint8_t)((q->color2 >> 8) & 0xFFu);
    uint8_t b1 = (uint8_t)((q->color2 >> 16) & 0xFFu);
    uint8_t a1 = (uint8_t)((q->color2 >> 24) & 0xFFu);

    bool grad = (q->flags & GA_QFLAG_GRADIENT_V) != 0u && !is_glass;
    bool rim  = (q->flags & GA_QFLAG_RIM) != 0u;
    int32_t blur_step = (is_glass && q->blur_strength > 0.05f) ? (int32_t)(2.0f + q->blur_strength * 4.0f) : 0;

    // Fast path for opaque full-bleed non-rounded rectangles (wallpapers/backdrops)
    if (!is_glass && rad < 0.5f && !rim && a0 == 255u && (!grad || a1 == 255u)) {
        for (int32_t y = y0; y < y1; ++y) {
            uint32_t col = q->color;
            if (grad && q->h > 1.0f) {
                float t = ((float)y - q->y) / q->h;
                if (t < 0.0f) t = 0.0f;
                if (t > 1.0f) t = 1.0f;
                col = ga_rgba(
                    (uint8_t)((float)r0 + ((float)r1 - (float)r0) * t),
                    (uint8_t)((float)g0 + ((float)g1 - (float)g0) * t),
                    (uint8_t)((float)b0 + ((float)b1 - (float)b0) * t),
                    255u);
            }
            uint32_t *row = fb + (size_t)y * stride;
            for (int32_t x = x0; x < x1; ++x) row[x] = col;
        }
        return;
    }

    for (int32_t y = y0; y < y1; ++y) {
        uint32_t *row = fb + (size_t)y * stride;
        float t = (grad && q->h > 1.0f) ? (((float)y - q->y) / q->h) : 0.0f;
        if (t < 0.0f) t = 0.0f;
        if (t > 1.0f) t = 1.0f;

        uint8_t cr = grad ? (uint8_t)((float)r0 + ((float)r1 - (float)r0) * t) : r0;
        uint8_t cg = grad ? (uint8_t)((float)g0 + ((float)g1 - (float)g0) * t) : g0;
        uint8_t cb = grad ? (uint8_t)((float)b0 + ((float)b1 - (float)b0) * t) : b0;
        uint8_t ca = grad ? (uint8_t)((float)a0 + ((float)a1 - (float)a0) * t) : a0;

        for (int32_t x = x0; x < x1; ++x) {
            float d = (rad > 0.5f || rim)
                    ? ga_sdf_rounded_box((float)x + 0.5f - cx, (float)y + 0.5f - cy, hw, hh, rad)
                    : -10.0f;
            if (d > 0.75f) continue;

            float cov = 1.0f;
            if (d > -0.75f) {
                cov = (0.75f - d) / 1.5f;
                if (cov < 0.0f) cov = 0.0f;
                if (cov > 1.0f) cov = 1.0f;
            }

            uint32_t bg = row[x];
            if (is_glass && blur_step > 0) {
                // Lightweight 5-tap frosted glass backdrop sample (zero allocs)
                int32_t xl = x - blur_step; if (xl < 0) xl = 0;
                int32_t xr = x + blur_step; if (xr >= (int32_t)fb_w) xr = (int32_t)fb_w - 1;
                int32_t yt = y - blur_step; if (yt < 0) yt = 0;
                int32_t yb = y + blur_step; if (yb >= (int32_t)fb_h) yb = (int32_t)fb_h - 1;
                uint32_t s0 = bg;
                uint32_t s1 = fb[(size_t)y * stride + (size_t)xl];
                uint32_t s2 = fb[(size_t)y * stride + (size_t)xr];
                uint32_t s3 = fb[(size_t)yt * stride + (size_t)x];
                uint32_t s4 = fb[(size_t)yb * stride + (size_t)x];
                uint32_t br = ((s0 & 0xFFu) + (s1 & 0xFFu) + (s2 & 0xFFu) + (s3 & 0xFFu) + (s4 & 0xFFu)) / 5u;
                uint32_t bgc = (((s0 >> 8) & 0xFFu) + ((s1 >> 8) & 0xFFu) + ((s2 >> 8) & 0xFFu)
                              + ((s3 >> 8) & 0xFFu) + ((s4 >> 8) & 0xFFu)) / 5u;
                uint32_t bb = (((s0 >> 16) & 0xFFu) + ((s1 >> 16) & 0xFFu) + ((s2 >> 16) & 0xFFu)
                             + ((s3 >> 16) & 0xFFu) + ((s4 >> 16) & 0xFFu)) / 5u;
                bg = ga_rgba((uint8_t)br, (uint8_t)bgc, (uint8_t)bb, 255u);
            }

            uint8_t ea = (uint8_t)((float)ca * cov);
            uint32_t out = ga_blend_over(bg, cr, cg, cb, ea);

            // Specular glass / icon rim highlight
            if (rim && d >= -1.8f && d <= 0.2f) {
                float rim_a = (1.0f - fabsf(d + 0.8f)) * (float)a1 * cov;
                if (rim_a > 0.0f) {
                    if (rim_a > 255.0f) rim_a = 255.0f;
                    out = ga_blend_over(out, r1, g1, b1, (uint8_t)rim_a);
                }
            }
            row[x] = out;
        }
    }
}

static void ga_sw_draw_icon(uint32_t *fb, uint32_t fb_w, uint32_t fb_h, uint32_t stride,
                            const struct ga_draw_quad *q, const struct ga_atlas_packer *atlas) {
    const uint8_t *tex = nullptr;
    uint32_t tex_dim = 0u;
    if (atlas) {
        tex_dim = atlas->dim;
        if (atlas->header.format == GA_TEX_RGBA8888) {
            tex = atlas->tex_data;
        } else if (atlas->rgba_shadow) {
            tex = atlas->rgba_shadow;
        }
    }
    if (!tex || tex_dim == 0u) {
        ga_sw_draw_rect_or_glass(fb, fb_w, fb_h, stride, q, false);
        return;
    }

    int32_t x0 = (int32_t)floorf(q->x);
    int32_t y0 = (int32_t)floorf(q->y);
    int32_t x1 = (int32_t)ceilf(q->x + q->w);
    int32_t y1 = (int32_t)ceilf(q->y + q->h);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > (int32_t)fb_w) x1 = (int32_t)fb_w;
    if (y1 > (int32_t)fb_h) y1 = (int32_t)fb_h;
    if (x0 >= x1 || y0 >= y1) return;

    float hw = q->w * 0.5f, hh = q->h * 0.5f;
    float cx = q->x + hw, cy = q->y + hh;
    float rad = q->radius;
    uint8_t mod_a = (uint8_t)((q->color >> 24) & 0xFFu);

    for (int32_t y = y0; y < y1; ++y) {
        float v = q->v0 + (((float)y + 0.5f - q->y) / q->h) * (q->v1 - q->v0);
        int32_t ty = (int32_t)(v * (float)tex_dim);
        if (ty < 0) ty = 0;
        if (ty >= (int32_t)tex_dim) ty = (int32_t)tex_dim - 1;
        uint32_t *row = fb + (size_t)y * stride;

        for (int32_t x = x0; x < x1; ++x) {
            float d = ga_sdf_rounded_box((float)x + 0.5f - cx, (float)y + 0.5f - cy, hw, hh, rad);
            if (d > 0.75f) continue;
            float cov = (d > -0.75f) ? ((0.75f - d) / 1.5f) : 1.0f;

            float u = q->u0 + (((float)x + 0.5f - q->x) / q->w) * (q->u1 - q->u0);
            int32_t tx = (int32_t)(u * (float)tex_dim);
            if (tx < 0) tx = 0;
            if (tx >= (int32_t)tex_dim) tx = (int32_t)tex_dim - 1;
            const uint8_t *sp = tex + ((size_t)ty * tex_dim + (size_t)tx) * 4u;
            uint8_t sa = (uint8_t)(((uint32_t)sp[3] * mod_a / 255u) * cov);
            row[x] = ga_blend_over(row[x], sp[0], sp[1], sp[2], sa);
        }
    }
}

static void ga_sw_draw_circle(uint32_t *fb, uint32_t fb_w, uint32_t fb_h, uint32_t stride,
                              const struct ga_draw_quad *q) {
    float rad = q->w * 0.5f;
    float cx = q->x + rad;
    float cy = q->y + q->h * 0.5f;
    int32_t x0 = (int32_t)floorf(q->x - 1.0f);
    int32_t y0 = (int32_t)floorf(q->y - 1.0f);
    int32_t x1 = (int32_t)ceilf(q->x + q->w + 1.0f);
    int32_t y1 = (int32_t)ceilf(q->y + q->h + 1.0f);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > (int32_t)fb_w) x1 = (int32_t)fb_w;
    if (y1 > (int32_t)fb_h) y1 = (int32_t)fb_h;

    uint8_t r = (uint8_t)(q->color & 0xFFu);
    uint8_t g = (uint8_t)((q->color >> 8) & 0xFFu);
    uint8_t b = (uint8_t)((q->color >> 16) & 0xFFu);
    uint8_t a = (uint8_t)((q->color >> 24) & 0xFFu);
    bool stroke = (q->flags & GA_QFLAG_STROKE_ONLY) != 0u;
    float half_sw = q->radius * 0.5f;

    for (int32_t y = y0; y < y1; ++y) {
        uint32_t *row = fb + (size_t)y * stride;
        float dy = (float)y + 0.5f - cy;
        for (int32_t x = x0; x < x1; ++x) {
            float dx = (float)x + 0.5f - cx;
            float dist = sqrtf(dx * dx + dy * dy);
            float d = stroke ? (fabsf(dist - (rad - half_sw)) - half_sw) : (dist - rad);
            if (d > 0.75f) continue;
            float cov = (d > -0.75f) ? ((0.75f - d) / 1.5f) : 1.0f;
            row[x] = ga_blend_over(row[x], r, g, b, (uint8_t)((float)a * cov));
        }
    }
}

static void ga_sw_draw_line(uint32_t *fb, uint32_t fb_w, uint32_t fb_h, uint32_t stride,
                            const struct ga_draw_quad *q) {
    float x1 = q->x, y1 = q->y, x2 = q->w, y2 = q->h;
    float half_w = (q->radius > 0.5f ? q->radius : 1.0f) * 0.5f;
    int32_t bx0 = (int32_t)floorf((x1 < x2 ? x1 : x2) - half_w - 1.0f);
    int32_t by0 = (int32_t)floorf((y1 < y2 ? y1 : y2) - half_w - 1.0f);
    int32_t bx1 = (int32_t)ceilf((x1 > x2 ? x1 : x2) + half_w + 1.0f);
    int32_t by1 = (int32_t)ceilf((y1 > y2 ? y1 : y2) + half_w + 1.0f);
    if (bx0 < 0) bx0 = 0;
    if (by0 < 0) by0 = 0;
    if (bx1 > (int32_t)fb_w) bx1 = (int32_t)fb_w;
    if (by1 > (int32_t)fb_h) by1 = (int32_t)fb_h;

    float vx = x2 - x1, vy = y2 - y1;
    float len2 = vx * vx + vy * vy;
    if (len2 < 1e-4f) len2 = 1e-4f;

    uint8_t r = (uint8_t)(q->color & 0xFFu);
    uint8_t g = (uint8_t)((q->color >> 8) & 0xFFu);
    uint8_t b = (uint8_t)((q->color >> 16) & 0xFFu);
    uint8_t a = (uint8_t)((q->color >> 24) & 0xFFu);

    for (int32_t y = by0; y < by1; ++y) {
        uint32_t *row = fb + (size_t)y * stride;
        for (int32_t x = bx0; x < bx1; ++x) {
            float px = (float)x + 0.5f - x1;
            float py = (float)y + 0.5f - y1;
            float t = (px * vx + py * vy) / len2;
            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;
            float dx = px - t * vx;
            float dy = py - t * vy;
            float d = sqrtf(dx * dx + dy * dy) - half_w;
            if (d > 0.75f) continue;
            float cov = (d > -0.75f) ? ((0.75f - d) / 1.5f) : 1.0f;
            row[x] = ga_blend_over(row[x], r, g, b, (uint8_t)((float)a * cov));
        }
    }
}

static void ga_sw_draw_text(uint32_t *fb, uint32_t fb_w, uint32_t fb_h, uint32_t stride,
                            const struct ga_draw_quad *q, const char *text_pool) {
    if (!text_pool || q->text_len == 0u) return;
    const char *str = text_pool + q->text_offset;
    float font_px = q->radius > 6.0f ? q->radius : 12.0f;
    float char_w = font_px * 0.62f;
    float total_w = (float)q->text_len * char_w;

    float start_x = q->x;
    if (q->flags & GA_QFLAG_ALIGN_CENTER) {
        start_x = q->x + (q->w - total_w) * 0.5f;
    } else if (q->flags & GA_QFLAG_ALIGN_RIGHT) {
        start_x = q->x + q->w - total_w;
    }
    float start_y = q->y;

    uint8_t r = (uint8_t)(q->color & 0xFFu);
    uint8_t g = (uint8_t)((q->color >> 8) & 0xFFu);
    uint8_t b = (uint8_t)((q->color >> 16) & 0xFFu);
    uint8_t a = (uint8_t)((q->color >> 24) & 0xFFu);

    int32_t cw_i = (int32_t)ceilf(char_w);
    int32_t ch_i = (int32_t)ceilf(font_px);
    if (cw_i < 1) cw_i = 1;
    if (ch_i < 1) ch_i = 1;

    for (uint16_t ci = 0; ci < q->text_len; ++ci) {
        uint8_t ch = (uint8_t)str[ci];
        float gx = start_x + (float)ci * char_w;
        if (gx + char_w < 0.0f || gx >= (float)fb_w) continue;

        for (int32_t py = 0; py < ch_i; ++py) {
            int32_t dy = (int32_t)start_y + py;
            if (dy < 0 || dy >= (int32_t)fb_h) continue;
            uint32_t brow = (uint32_t)((py * 8) / ch_i);
            uint8_t mask = ga_font8x8_row(ch, brow);
            if (mask == 0u) continue;
            uint32_t *row = fb + (size_t)dy * stride;
            for (int32_t px = 0; px < cw_i; ++px) {
                int32_t dx = (int32_t)gx + px;
                if (dx < 0 || dx >= (int32_t)fb_w) continue;
                uint32_t bcol = (uint32_t)((px * 8) / cw_i);
                if ((mask >> (7u - bcol)) & 1u) {
                    row[dx] = ga_blend_over(row[dx], r, g, b, a);
                }
            }
        }
    }
}

void ga_gfx_render_sw(uint32_t *dst_rgba,
                      uint32_t width,
                      uint32_t height,
                      uint32_t stride_pixels,
                      const struct ga_draw_list *list,
                      const struct ga_atlas_packer *atlas) {
    if (!dst_rgba || !list || width == 0u || height == 0u) return;
    if (stride_pixels < width) stride_pixels = width;

    for (uint32_t i = 0; i < list->quad_count; ++i) {
        const struct ga_draw_quad *q = &list->quads[i];
        switch (q->kind) {
        case GA_QUAD_RECT:
        case GA_QUAD_WIDGET_TEX:
            ga_sw_draw_rect_or_glass(dst_rgba, width, height, stride_pixels, q, false);
            break;
        case GA_QUAD_GLASS:
            ga_sw_draw_rect_or_glass(dst_rgba, width, height, stride_pixels, q, true);
            break;
        case GA_QUAD_ICON:
            ga_sw_draw_icon(dst_rgba, width, height, stride_pixels, q, atlas);
            break;
        case GA_QUAD_CIRCLE:
            ga_sw_draw_circle(dst_rgba, width, height, stride_pixels, q);
            break;
        case GA_QUAD_LINE:
            ga_sw_draw_line(dst_rgba, width, height, stride_pixels, q);
            break;
        case GA_QUAD_TEXT:
            ga_sw_draw_text(dst_rgba, width, height, stride_pixels, q, list->text_pool);
            break;
        default:
            break;
        }
    }
}

// ---------------------------------------------------------------------------
// 3. Android Dynamic Vulkan 1.1+ Backend (dlopen + vkGetInstanceProcAddr)
// ---------------------------------------------------------------------------

#ifdef __ANDROID__

#define GA_VK_LOAD_SYM(dst, handle, name) do { \
    void *sym_ = dlsym((handle), (name)); \
    memcpy(&(dst), &sym_, sizeof(dst)); \
} while (0)

#define GA_VK_LOAD_INST(vk, fn) do { \
    PFN_vkVoidFunction p_ = (vk)->vkGetInstanceProcAddr((vk)->instance, #fn); \
    memcpy(&(vk)->fn, &p_, sizeof((vk)->fn)); \
} while (0)

#define GA_VK_LOAD_DEV(vk, fn) do { \
    PFN_vkVoidFunction p_ = (vk)->vkGetDeviceProcAddr((vk)->device, #fn); \
    memcpy(&(vk)->fn, &p_, sizeof((vk)->fn)); \
} while (0)

enum { GA_VK_MAX_SWAP_IMAGES = 6u };

struct ga_vk_state {
    void                         *libvulkan;
    PFN_vkGetInstanceProcAddr     vkGetInstanceProcAddr;
    PFN_vkCreateInstance          vkCreateInstance;
    PFN_vkDestroyInstance         vkDestroyInstance;
    PFN_vkEnumeratePhysicalDevices vkEnumeratePhysicalDevices;
    PFN_vkGetPhysicalDeviceProperties vkGetPhysicalDeviceProperties;
    PFN_vkGetPhysicalDeviceFeatures vkGetPhysicalDeviceFeatures;
    PFN_vkGetPhysicalDeviceQueueFamilyProperties vkGetPhysicalDeviceQueueFamilyProperties;
    PFN_vkGetPhysicalDeviceMemoryProperties vkGetPhysicalDeviceMemoryProperties;
    PFN_vkEnumerateDeviceExtensionProperties vkEnumerateDeviceExtensionProperties;
    PFN_vkCreateDevice            vkCreateDevice;
    PFN_vkGetDeviceProcAddr       vkGetDeviceProcAddr;
    PFN_vkCreateAndroidSurfaceKHR vkCreateAndroidSurfaceKHR;
    PFN_vkDestroySurfaceKHR       vkDestroySurfaceKHR;
    PFN_vkGetPhysicalDeviceSurfaceSupportKHR vkGetPhysicalDeviceSurfaceSupportKHR;
    PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR vkGetPhysicalDeviceSurfaceCapabilitiesKHR;
    PFN_vkGetPhysicalDeviceSurfaceFormatsKHR vkGetPhysicalDeviceSurfaceFormatsKHR;
    PFN_vkGetPhysicalDeviceSurfacePresentModesKHR vkGetPhysicalDeviceSurfacePresentModesKHR;

    // Device functions
    PFN_vkDestroyDevice           vkDestroyDevice;
    PFN_vkGetDeviceQueue          vkGetDeviceQueue;
    PFN_vkDeviceWaitIdle          vkDeviceWaitIdle;
    PFN_vkCreatePipelineCache     vkCreatePipelineCache;
    PFN_vkDestroyPipelineCache    vkDestroyPipelineCache;
    PFN_vkGetPipelineCacheData    vkGetPipelineCacheData;
    PFN_vkCreateSwapchainKHR      vkCreateSwapchainKHR;
    PFN_vkDestroySwapchainKHR     vkDestroySwapchainKHR;
    PFN_vkGetSwapchainImagesKHR   vkGetSwapchainImagesKHR;
    PFN_vkAcquireNextImageKHR     vkAcquireNextImageKHR;
    PFN_vkQueuePresentKHR         vkQueuePresentKHR;
    PFN_vkCreateCommandPool       vkCreateCommandPool;
    PFN_vkDestroyCommandPool      vkDestroyCommandPool;
    PFN_vkAllocateCommandBuffers  vkAllocateCommandBuffers;
    PFN_vkResetCommandBuffer      vkResetCommandBuffer;
    PFN_vkBeginCommandBuffer      vkBeginCommandBuffer;
    PFN_vkEndCommandBuffer        vkEndCommandBuffer;
    PFN_vkCmdPipelineBarrier      vkCmdPipelineBarrier;
    PFN_vkCmdCopyBufferToImage    vkCmdCopyBufferToImage;
    PFN_vkCmdClearColorImage      vkCmdClearColorImage;
    PFN_vkQueueSubmit             vkQueueSubmit;
    PFN_vkCreateSemaphore         vkCreateSemaphore;
    PFN_vkDestroySemaphore        vkDestroySemaphore;
    PFN_vkCreateFence             vkCreateFence;
    PFN_vkDestroyFence            vkDestroyFence;
    PFN_vkWaitForFences           vkWaitForFences;
    PFN_vkResetFences             vkResetFences;
    PFN_vkCreateBuffer            vkCreateBuffer;
    PFN_vkDestroyBuffer           vkDestroyBuffer;
    PFN_vkGetBufferMemoryRequirements vkGetBufferMemoryRequirements;
    PFN_vkAllocateMemory          vkAllocateMemory;
    PFN_vkFreeMemory              vkFreeMemory;
    PFN_vkBindBufferMemory        vkBindBufferMemory;
    PFN_vkMapMemory               vkMapMemory;
    PFN_vkUnmapMemory             vkUnmapMemory;
    PFN_vkCreateImage             vkCreateImage;
    PFN_vkDestroyImage            vkDestroyImage;
    PFN_vkBindImageMemory         vkBindImageMemory;
    PFN_vkCreateImageView         vkCreateImageView;
    PFN_vkDestroyImageView        vkDestroyImageView;
    PFN_vkGetAndroidHardwareBufferPropertiesANDROID vkGetAndroidHardwareBufferPropertiesANDROID;

    VkInstance       instance;
    VkPhysicalDevice phys;
    VkDevice         device;
    uint32_t         queue_family;
    VkQueue          queue;
    VkPipelineCache  pipeline_cache;
    VkSurfaceKHR     surface;
    VkSwapchainKHR   swapchain;
    VkFormat         swap_format;
    VkExtent2D       swap_extent;
    uint32_t         swap_count;
    VkImage          swap_images[GA_VK_MAX_SWAP_IMAGES];

    VkCommandPool    cmd_pool;
    VkCommandBuffer  cmds[TUNED_SWAPCHAIN_IMAGES];
    VkSemaphore      sem_avail[TUNED_SWAPCHAIN_IMAGES];
    VkSemaphore      sem_done[TUNED_SWAPCHAIN_IMAGES];
    VkFence          fences[TUNED_SWAPCHAIN_IMAGES];

    // Pre-allocated host-visible staging ring buffer for zero-alloc GPU upload
    VkBuffer         upload_buf[TUNED_SWAPCHAIN_IMAGES];
    VkDeviceMemory   upload_mem[TUNED_SWAPCHAIN_IMAGES];
    uint32_t        *upload_mapped[TUNED_SWAPCHAIN_IMAGES];
    size_t           upload_cap_bytes;
};

static uint32_t ga_vk_find_mem_type(struct ga_vk_state *vk, uint32_t type_bits, VkMemoryPropertyFlags props) {
    VkPhysicalDeviceMemoryProperties mp;
    vk->vkGetPhysicalDeviceMemoryProperties(vk->phys, &mp);
    for (uint32_t i = 0; i < mp.memoryTypeCount; ++i) {
        if ((type_bits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & props) == props) {
            return i;
        }
    }
    return UINT32_MAX;
}

static void ga_vk_destroy_upload_ring(struct ga_vk_state *vk) {
    if (!vk || !vk->device) return;
    for (uint32_t i = 0; i < TUNED_SWAPCHAIN_IMAGES; ++i) {
        if (vk->upload_mapped[i] && vk->upload_mem[i]) {
            vk->vkUnmapMemory(vk->device, vk->upload_mem[i]);
            vk->upload_mapped[i] = nullptr;
        }
        if (vk->upload_buf[i]) {
            vk->vkDestroyBuffer(vk->device, vk->upload_buf[i], nullptr);
            vk->upload_buf[i] = VK_NULL_HANDLE;
        }
        if (vk->upload_mem[i]) {
            vk->vkFreeMemory(vk->device, vk->upload_mem[i], nullptr);
            vk->upload_mem[i] = VK_NULL_HANDLE;
        }
    }
    vk->upload_cap_bytes = 0u;
}

static bool ga_vk_ensure_upload_ring(struct ga_vk_state *vk, uint32_t w, uint32_t h) {
    size_t needed = (size_t)w * (size_t)h * 4u;
    if (needed == 0u) return false;
    if (vk->upload_cap_bytes >= needed && vk->upload_mapped[0] != nullptr) return true;

    if (vk->vkDeviceWaitIdle) vk->vkDeviceWaitIdle(vk->device);
    ga_vk_destroy_upload_ring(vk);

    for (uint32_t i = 0; i < TUNED_SWAPCHAIN_IMAGES; ++i) {
        VkBufferCreateInfo bci = {
            .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
            .size = needed,
            .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
            .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        };
        if (vk->vkCreateBuffer(vk->device, &bci, nullptr, &vk->upload_buf[i]) != VK_SUCCESS) {
            ga_vk_destroy_upload_ring(vk);
            return false;
        }
        VkMemoryRequirements mr;
        vk->vkGetBufferMemoryRequirements(vk->device, vk->upload_buf[i], &mr);
        uint32_t mt = ga_vk_find_mem_type(vk, mr.memoryTypeBits,
                                          VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        if (mt == UINT32_MAX) {
            ga_vk_destroy_upload_ring(vk);
            return false;
        }
        VkMemoryAllocateInfo mai = {
            .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
            .allocationSize = mr.size,
            .memoryTypeIndex = mt,
        };
        if (vk->vkAllocateMemory(vk->device, &mai, nullptr, &vk->upload_mem[i]) != VK_SUCCESS ||
            vk->vkBindBufferMemory(vk->device, vk->upload_buf[i], vk->upload_mem[i], 0) != VK_SUCCESS) {
            ga_vk_destroy_upload_ring(vk);
            return false;
        }
        void *mapped = nullptr;
        if (vk->vkMapMemory(vk->device, vk->upload_mem[i], 0, needed, 0, &mapped) != VK_SUCCESS) {
            ga_vk_destroy_upload_ring(vk);
            return false;
        }
        vk->upload_mapped[i] = (uint32_t *)mapped;
    }
    vk->upload_cap_bytes = needed;
    return true;
}

static bool ga_vk_create_swapchain(struct ga_gfx_renderer *r, struct ga_vk_state *vk) {
    if (!vk || !vk->device || !vk->surface) return false;
    vk->vkDeviceWaitIdle(vk->device);

    VkSurfaceCapabilitiesKHR sc;
    if (vk->vkGetPhysicalDeviceSurfaceCapabilitiesKHR(vk->phys, vk->surface, &sc) != VK_SUCCESS) {
        return false;
    }

    uint32_t desired_imgs = TUNED_SWAPCHAIN_IMAGES;
    if (desired_imgs < sc.minImageCount) desired_imgs = sc.minImageCount;
    if (sc.maxImageCount > 0u && desired_imgs > sc.maxImageCount) desired_imgs = sc.maxImageCount;
    if (desired_imgs > GA_VK_MAX_SWAP_IMAGES) desired_imgs = GA_VK_MAX_SWAP_IMAGES;

    VkExtent2D ext = sc.currentExtent;
    if (ext.width == UINT32_MAX || ext.width == 0u) {
        ext.width = r->width ? r->width : 1080u;
        ext.height = r->height ? r->height : 1920u;
    }
    if (ext.width < sc.minImageExtent.width) ext.width = sc.minImageExtent.width;
    if (ext.width > sc.maxImageExtent.width) ext.width = sc.maxImageExtent.width;
    if (ext.height < sc.minImageExtent.height) ext.height = sc.minImageExtent.height;
    if (ext.height > sc.maxImageExtent.height) ext.height = sc.maxImageExtent.height;

    uint32_t fmt_cnt = 0u;
    vk->vkGetPhysicalDeviceSurfaceFormatsKHR(vk->phys, vk->surface, &fmt_cnt, nullptr);
    VkFormat chosen_fmt = VK_FORMAT_R8G8B8A8_UNORM;
    VkColorSpaceKHR chosen_cs = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
    if (fmt_cnt > 0u) {
        if (fmt_cnt > 32u) fmt_cnt = 32u;
        VkSurfaceFormatKHR fmts[32];
        vk->vkGetPhysicalDeviceSurfaceFormatsKHR(vk->phys, vk->surface, &fmt_cnt, fmts);
        chosen_fmt = fmts[0].format;
        chosen_cs = fmts[0].colorSpace;
        for (uint32_t i = 0; i < fmt_cnt; ++i) {
            if (fmts[i].format == VK_FORMAT_R8G8B8A8_UNORM) {
                chosen_fmt = fmts[i].format;
                chosen_cs = fmts[i].colorSpace;
                break;
            }
        }
    }

    VkSwapchainKHR old_swap = vk->swapchain;
    VkSwapchainCreateInfoKHR sci = {
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .surface = vk->surface,
        .minImageCount = desired_imgs,
        .imageFormat = chosen_fmt,
        .imageColorSpace = chosen_cs,
        .imageExtent = ext,
        .imageArrayLayers = 1u,
        .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
        .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .preTransform = sc.currentTransform, // Match SurfaceFlinger preTransform!
        .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        .presentMode = VK_PRESENT_MODE_FIFO_KHR,
        .clipped = VK_TRUE,
        .oldSwapchain = old_swap,
    };

    VkSwapchainKHR new_swap = VK_NULL_HANDLE;
    VkResult res = vk->vkCreateSwapchainKHR(vk->device, &sci, nullptr, &new_swap);
    if (old_swap != VK_NULL_HANDLE) {
        vk->vkDestroySwapchainKHR(vk->device, old_swap, nullptr);
    }
    if (res != VK_SUCCESS) {
        vk->swapchain = VK_NULL_HANDLE;
        return false;
    }

    vk->swapchain = new_swap;
    vk->swap_format = chosen_fmt;
    vk->swap_extent = ext;
    uint32_t img_cnt = GA_VK_MAX_SWAP_IMAGES;
    vk->vkGetSwapchainImagesKHR(vk->device, vk->swapchain, &img_cnt, vk->swap_images);
    vk->swap_count = img_cnt;

    r->width = ext.width;
    r->height = ext.height;
    r->swapchain_image_count = img_cnt;
    r->pre_transform = (uint32_t)sc.currentTransform;
    ga_vk_pretransform_matrix(r->pre_transform, r->pre_transform_mat2);
    r->swapchain_needs_recreate = false;
    r->swapchain_recreations++;

    return ga_vk_ensure_upload_ring(vk, ext.width, ext.height);
}

static bool ga_vk_init_android(struct ga_gfx_renderer *r, void *native_window) {
    struct ga_vk_state *vk = (struct ga_vk_state *)calloc(1u, sizeof(*vk));
    if (!vk) return false;

    vk->libvulkan = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
    if (!vk->libvulkan) {
        free(vk);
        return false;
    }

    GA_VK_LOAD_SYM(vk->vkGetInstanceProcAddr, vk->libvulkan, "vkGetInstanceProcAddr");
    if (!vk->vkGetInstanceProcAddr) goto fail;

    PFN_vkVoidFunction ci_fn = vk->vkGetInstanceProcAddr(VK_NULL_HANDLE, "vkCreateInstance");
    memcpy(&vk->vkCreateInstance, &ci_fn, sizeof(vk->vkCreateInstance));
    if (!vk->vkCreateInstance) goto fail;

    static const char *const k_inst_exts[] = {
        "VK_KHR_surface",
        "VK_KHR_android_surface",
    };
    VkApplicationInfo app_info = {
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "GlassyAss",
        .applicationVersion = VK_MAKE_VERSION(2, 0, 0),
        .pEngineName = "GlassyAssC23",
        .engineVersion = VK_MAKE_VERSION(2, 0, 0),
        .apiVersion = VK_API_VERSION_1_1,
    };
    VkInstanceCreateInfo ici = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &app_info,
        .enabledExtensionCount = 2u,
        .ppEnabledExtensionNames = k_inst_exts,
    };
    if (vk->vkCreateInstance(&ici, nullptr, &vk->instance) != VK_SUCCESS) goto fail;

    GA_VK_LOAD_INST(vk, vkDestroyInstance);
    GA_VK_LOAD_INST(vk, vkEnumeratePhysicalDevices);
    GA_VK_LOAD_INST(vk, vkGetPhysicalDeviceProperties);
    GA_VK_LOAD_INST(vk, vkGetPhysicalDeviceFeatures);
    GA_VK_LOAD_INST(vk, vkGetPhysicalDeviceQueueFamilyProperties);
    GA_VK_LOAD_INST(vk, vkGetPhysicalDeviceMemoryProperties);
    GA_VK_LOAD_INST(vk, vkEnumerateDeviceExtensionProperties);
    GA_VK_LOAD_INST(vk, vkCreateDevice);
    GA_VK_LOAD_INST(vk, vkGetDeviceProcAddr);
    GA_VK_LOAD_INST(vk, vkCreateAndroidSurfaceKHR);
    GA_VK_LOAD_INST(vk, vkDestroySurfaceKHR);
    GA_VK_LOAD_INST(vk, vkGetPhysicalDeviceSurfaceSupportKHR);
    GA_VK_LOAD_INST(vk, vkGetPhysicalDeviceSurfaceCapabilitiesKHR);
    GA_VK_LOAD_INST(vk, vkGetPhysicalDeviceSurfaceFormatsKHR);
    GA_VK_LOAD_INST(vk, vkGetPhysicalDeviceSurfacePresentModesKHR);

    uint32_t dev_cnt = 0u;
    if (vk->vkEnumeratePhysicalDevices(vk->instance, &dev_cnt, nullptr) != VK_SUCCESS || dev_cnt == 0u) {
        goto fail;
    }
    if (dev_cnt > 8u) dev_cnt = 8u;
    VkPhysicalDevice devs[8];
    vk->vkEnumeratePhysicalDevices(vk->instance, &dev_cnt, devs);

    // Pick best non-software physical device; fall back to CPU software backend if only SwiftShader/llvmpipe
    VkPhysicalDevice chosen = devs[0];
    for (uint32_t i = 0; i < dev_cnt; ++i) {
        VkPhysicalDeviceProperties p;
        vk->vkGetPhysicalDeviceProperties(devs[i], &p);
        if (p.deviceType != VK_PHYSICAL_DEVICE_TYPE_CPU && !ga_gfx_is_software_device_name(p.deviceName)) {
            chosen = devs[i];
            break;
        }
    }
    vk->phys = chosen;

    VkPhysicalDeviceProperties props;
    VkPhysicalDeviceFeatures feats;
    vk->vkGetPhysicalDeviceProperties(vk->phys, &props);
    vk->vkGetPhysicalDeviceFeatures(vk->phys, &feats);

    snprintf(r->caps.device_name, sizeof(r->caps.device_name), "%s", props.deviceName);
    r->caps.vendor_id = props.vendorID;
    r->caps.device_id = props.deviceID;
    r->caps.api_version = props.apiVersion;
    r->caps.device_type = (uint32_t)props.deviceType;
    r->caps.max_image_dim_2d = props.limits.maxImageDimension2D;
    r->caps.has_astc_ldr = (feats.textureCompressionASTC_LDR == VK_TRUE);
    r->caps.has_etc2 = (feats.textureCompressionETC2 == VK_TRUE);
    r->caps.is_software_gpu = (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU)
                            || ga_gfx_is_software_device_name(props.deviceName);

    // Probe device extensions
    uint32_t ext_cnt = 0u;
    vk->vkEnumerateDeviceExtensionProperties(vk->phys, nullptr, &ext_cnt, nullptr);
    if (ext_cnt > 0u) {
        VkExtensionProperties *exts = (VkExtensionProperties *)calloc(ext_cnt, sizeof(*exts));
        if (exts) {
            vk->vkEnumerateDeviceExtensionProperties(vk->phys, nullptr, &ext_cnt, exts);
            for (uint32_t i = 0; i < ext_cnt; ++i) {
                const char *en = exts[i].extensionName;
                if (strcmp(en, "VK_KHR_push_descriptor") == 0) r->caps.has_push_descriptor = true;
                else if (strcmp(en, "VK_EXT_descriptor_indexing") == 0) r->caps.has_descriptor_indexing = true;
                else if (strcmp(en, "VK_EXT_descriptor_heap") == 0) r->caps.has_descriptor_heap = true;
                else if (strcmp(en, VK_ANDROID_EXTERNAL_MEMORY_ANDROID_HARDWARE_BUFFER_EXTENSION_NAME) == 0) {
                    r->caps.has_ahb_external_memory = true;
                }
            }
            free(exts);
        }
    }
    if (VK_API_VERSION_MINOR(props.apiVersion) >= 2u) {
        r->caps.has_descriptor_indexing = true;
    }

    // Software rasterizer detected (SwiftShader / llvmpipe / softpipe / Mesa software) -> use CPU software fallback!
    if (r->caps.is_software_gpu) {
        goto fail;
    }

    // Create Android surface if window already supplied
    if (native_window) {
        VkAndroidSurfaceCreateInfoKHR asci = {
            .sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR,
            .window = (ANativeWindow *)native_window,
        };
        if (vk->vkCreateAndroidSurfaceKHR(vk->instance, &asci, nullptr, &vk->surface) != VK_SUCCESS) {
            goto fail;
        }
    }

    // Find graphics + present queue family
    uint32_t qf_cnt = 0u;
    vk->vkGetPhysicalDeviceQueueFamilyProperties(vk->phys, &qf_cnt, nullptr);
    if (qf_cnt > 16u) qf_cnt = 16u;
    VkQueueFamilyProperties qfs[16];
    vk->vkGetPhysicalDeviceQueueFamilyProperties(vk->phys, &qf_cnt, qfs);
    vk->queue_family = UINT32_MAX;
    for (uint32_t i = 0; i < qf_cnt; ++i) {
        if ((qfs[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) == 0u) continue;
        VkBool32 present_ok = VK_TRUE;
        if (vk->surface) {
            vk->vkGetPhysicalDeviceSurfaceSupportKHR(vk->phys, i, vk->surface, &present_ok);
        }
        if (present_ok) {
            vk->queue_family = i;
            break;
        }
    }
    if (vk->queue_family == UINT32_MAX) goto fail;

    const char *dev_exts[4];
    uint32_t dev_ext_cnt = 0u;
    dev_exts[dev_ext_cnt++] = "VK_KHR_swapchain";
    if (r->caps.has_push_descriptor) dev_exts[dev_ext_cnt++] = "VK_KHR_push_descriptor";
    if (r->caps.has_ahb_external_memory) {
        dev_exts[dev_ext_cnt++] = VK_ANDROID_EXTERNAL_MEMORY_ANDROID_HARDWARE_BUFFER_EXTENSION_NAME;
    }

    float qprio = 1.0f;
    VkDeviceQueueCreateInfo qci = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = vk->queue_family,
        .queueCount = 1u,
        .pQueuePriorities = &qprio,
    };
    VkDeviceCreateInfo dci = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .queueCreateInfoCount = 1u,
        .pQueueCreateInfos = &qci,
        .enabledExtensionCount = dev_ext_cnt,
        .ppEnabledExtensionNames = dev_exts,
    };
    if (vk->vkCreateDevice(vk->phys, &dci, nullptr, &vk->device) != VK_SUCCESS) goto fail;

    GA_VK_LOAD_DEV(vk, vkDestroyDevice);
    GA_VK_LOAD_DEV(vk, vkGetDeviceQueue);
    GA_VK_LOAD_DEV(vk, vkDeviceWaitIdle);
    GA_VK_LOAD_DEV(vk, vkCreatePipelineCache);
    GA_VK_LOAD_DEV(vk, vkDestroyPipelineCache);
    GA_VK_LOAD_DEV(vk, vkGetPipelineCacheData);
    GA_VK_LOAD_DEV(vk, vkCreateSwapchainKHR);
    GA_VK_LOAD_DEV(vk, vkDestroySwapchainKHR);
    GA_VK_LOAD_DEV(vk, vkGetSwapchainImagesKHR);
    GA_VK_LOAD_DEV(vk, vkAcquireNextImageKHR);
    GA_VK_LOAD_DEV(vk, vkQueuePresentKHR);
    GA_VK_LOAD_DEV(vk, vkCreateCommandPool);
    GA_VK_LOAD_DEV(vk, vkDestroyCommandPool);
    GA_VK_LOAD_DEV(vk, vkAllocateCommandBuffers);
    GA_VK_LOAD_DEV(vk, vkResetCommandBuffer);
    GA_VK_LOAD_DEV(vk, vkBeginCommandBuffer);
    GA_VK_LOAD_DEV(vk, vkEndCommandBuffer);
    GA_VK_LOAD_DEV(vk, vkCmdPipelineBarrier);
    GA_VK_LOAD_DEV(vk, vkCmdCopyBufferToImage);
    GA_VK_LOAD_DEV(vk, vkCmdClearColorImage);
    GA_VK_LOAD_DEV(vk, vkQueueSubmit);
    GA_VK_LOAD_DEV(vk, vkCreateSemaphore);
    GA_VK_LOAD_DEV(vk, vkDestroySemaphore);
    GA_VK_LOAD_DEV(vk, vkCreateFence);
    GA_VK_LOAD_DEV(vk, vkDestroyFence);
    GA_VK_LOAD_DEV(vk, vkWaitForFences);
    GA_VK_LOAD_DEV(vk, vkResetFences);
    GA_VK_LOAD_DEV(vk, vkCreateBuffer);
    GA_VK_LOAD_DEV(vk, vkDestroyBuffer);
    GA_VK_LOAD_DEV(vk, vkGetBufferMemoryRequirements);
    GA_VK_LOAD_DEV(vk, vkAllocateMemory);
    GA_VK_LOAD_DEV(vk, vkFreeMemory);
    GA_VK_LOAD_DEV(vk, vkBindBufferMemory);
    GA_VK_LOAD_DEV(vk, vkMapMemory);
    GA_VK_LOAD_DEV(vk, vkUnmapMemory);
    GA_VK_LOAD_DEV(vk, vkCreateImage);
    GA_VK_LOAD_DEV(vk, vkDestroyImage);
    GA_VK_LOAD_DEV(vk, vkBindImageMemory);
    GA_VK_LOAD_DEV(vk, vkCreateImageView);
    GA_VK_LOAD_DEV(vk, vkDestroyImageView);
    GA_VK_LOAD_DEV(vk, vkGetAndroidHardwareBufferPropertiesANDROID);

    vk->vkGetDeviceQueue(vk->device, vk->queue_family, 0u, &vk->queue);

    // Load persisted VkPipelineCache from <cache_dir>/vk_pipeline_cache.bin
    void *pc_data = nullptr;
    size_t pc_size = 0u;
    if (r->cache_dir[0] != '\0') {
        char path[384];
        snprintf(path, sizeof(path), "%s/vk_pipeline_cache.bin", r->cache_dir);
        int fd = open(path, O_RDONLY);
        if (fd >= 0) {
            struct stat st;
            if (fstat(fd, &st) == 0 && st.st_size > 0 && st.st_size <= (off_t)(8 * 1024 * 1024)) {
                pc_data = malloc((size_t)st.st_size);
                if (pc_data) {
                    ssize_t rd = read(fd, pc_data, (size_t)st.st_size);
                    if (rd == st.st_size) {
                        pc_size = (size_t)st.st_size;
                        r->pipeline_cache_loaded = true;
                    } else {
                        free(pc_data);
                        pc_data = nullptr;
                    }
                }
            }
            close(fd);
        }
    }
    VkPipelineCacheCreateInfo pcci = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO,
        .initialDataSize = pc_size,
        .pInitialData = pc_data,
    };
    (void)vk->vkCreatePipelineCache(vk->device, &pcci, nullptr, &vk->pipeline_cache);
    free(pc_data);

    // Command pool + per-frame sync primitives
    VkCommandPoolCreateInfo cpci = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
        .queueFamilyIndex = vk->queue_family,
    };
    if (vk->vkCreateCommandPool(vk->device, &cpci, nullptr, &vk->cmd_pool) != VK_SUCCESS) goto fail;

    VkCommandBufferAllocateInfo cbai = {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = vk->cmd_pool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = TUNED_SWAPCHAIN_IMAGES,
    };
    if (vk->vkAllocateCommandBuffers(vk->device, &cbai, vk->cmds) != VK_SUCCESS) goto fail;

    VkSemaphoreCreateInfo smci = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VkFenceCreateInfo fci = {
        .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
        .flags = VK_FENCE_CREATE_SIGNALED_BIT,
    };
    for (uint32_t i = 0; i < TUNED_SWAPCHAIN_IMAGES; ++i) {
        if (vk->vkCreateSemaphore(vk->device, &smci, nullptr, &vk->sem_avail[i]) != VK_SUCCESS ||
            vk->vkCreateSemaphore(vk->device, &smci, nullptr, &vk->sem_done[i]) != VK_SUCCESS ||
            vk->vkCreateFence(vk->device, &fci, nullptr, &vk->fences[i]) != VK_SUCCESS) {
            goto fail;
        }
    }

    r->vk_state = vk;
    if (vk->surface && !ga_vk_create_swapchain(r, vk)) {
        r->vk_state = nullptr;
        goto fail;
    }
    r->surface_valid = (vk->surface != VK_NULL_HANDLE);
    r->backend = GA_GFX_VULKAN;
    return true;

fail:
    if (vk->device) {
        if (vk->vkDeviceWaitIdle) vk->vkDeviceWaitIdle(vk->device);
        ga_vk_destroy_upload_ring(vk);
        for (uint32_t i = 0; i < TUNED_SWAPCHAIN_IMAGES; ++i) {
            if (vk->sem_avail[i]) vk->vkDestroySemaphore(vk->device, vk->sem_avail[i], nullptr);
            if (vk->sem_done[i]) vk->vkDestroySemaphore(vk->device, vk->sem_done[i], nullptr);
            if (vk->fences[i]) vk->vkDestroyFence(vk->device, vk->fences[i], nullptr);
        }
        if (vk->cmd_pool) vk->vkDestroyCommandPool(vk->device, vk->cmd_pool, nullptr);
        if (vk->swapchain) vk->vkDestroySwapchainKHR(vk->device, vk->swapchain, nullptr);
        if (vk->pipeline_cache) vk->vkDestroyPipelineCache(vk->device, vk->pipeline_cache, nullptr);
        if (vk->vkDestroyDevice) vk->vkDestroyDevice(vk->device, nullptr);
    }
    if (vk->surface && vk->vkDestroySurfaceKHR) {
        vk->vkDestroySurfaceKHR(vk->instance, vk->surface, nullptr);
    }
    if (vk->instance && vk->vkDestroyInstance) {
        vk->vkDestroyInstance(vk->instance, nullptr);
    }
    if (vk->libvulkan) dlclose(vk->libvulkan);
    free(vk);
    return false;
}

#endif // __ANDROID__

// ---------------------------------------------------------------------------
// 4. Unified Renderer Lifecycle, Resize, Pipeline Cache, and AHB Import
// ---------------------------------------------------------------------------

static bool ga_gfx_ensure_sw_fb(struct ga_gfx_renderer *r, uint32_t w, uint32_t h) {
    uint32_t pixels = w * h;
    if (pixels == 0u) return false;
    if (r->sw_fb_cap_pixels >= pixels && r->sw_framebuffer) return true;
    uint32_t *nb = (uint32_t *)realloc(r->sw_framebuffer, (size_t)pixels * sizeof(uint32_t));
    if (!nb) return false;
    r->sw_framebuffer = nb;
    r->sw_fb_cap_pixels = pixels;
    return true;
}

GA_NODISCARD bool ga_gfx_init(struct ga_gfx_renderer *r,
                              void *native_window,
                              uint32_t width,
                              uint32_t height,
                              const char *cache_dir,
                              bool force_software) {
    if (!r) return false;
    memset(r, 0, sizeof(*r));

    r->width = width ? width : 1080u;
    r->height = height ? height : 1920u;
    r->native_window = native_window;
    r->pre_transform = GA_TRANSFORM_IDENTITY_BIT;
    ga_vk_pretransform_matrix(r->pre_transform, r->pre_transform_mat2);
    r->swapchain_image_count = TUNED_SWAPCHAIN_IMAGES;

    if (cache_dir && cache_dir[0]) {
        snprintf(r->cache_dir, sizeof(r->cache_dir), "%s", cache_dir);
    }

    // Pre-allocate staging ring buffers (zero hot-path allocations!)
    for (uint32_t i = 0; i < TUNED_SWAPCHAIN_IMAGES; ++i) {
        r->staged_quads[i] = (struct ga_draw_quad *)calloc(GA_UI_MAX_QUADS, sizeof(struct ga_draw_quad));
        if (!r->staged_quads[i]) {
            ga_gfx_destroy(r);
            return false;
        }
    }

#ifdef __ANDROID__
    if (!force_software && ga_vk_init_android(r, native_window)) {
        return true;
    }
#else
    (void)force_software;
#endif

    // Cleanly activate software framebuffer fallback
    r->backend = GA_GFX_SOFTWARE;
    r->surface_valid = true;
    if (!r->caps.device_name[0]) {
        snprintf(r->caps.device_name, sizeof(r->caps.device_name), "GlassyAss-SW-Fallback");
        r->caps.is_software_gpu = true;
    }
    return ga_gfx_ensure_sw_fb(r, r->width, r->height);
}

void ga_gfx_destroy(struct ga_gfx_renderer *r) {
    if (!r) return;
    (void)ga_gfx_save_pipeline_cache(r);

#ifdef __ANDROID__
    if (r->vk_state) {
        struct ga_vk_state *vk = (struct ga_vk_state *)r->vk_state;
        if (vk->device) {
            if (vk->vkDeviceWaitIdle) vk->vkDeviceWaitIdle(vk->device);
            ga_vk_destroy_upload_ring(vk);
            for (uint32_t i = 0; i < TUNED_SWAPCHAIN_IMAGES; ++i) {
                if (vk->sem_avail[i]) vk->vkDestroySemaphore(vk->device, vk->sem_avail[i], nullptr);
                if (vk->sem_done[i]) vk->vkDestroySemaphore(vk->device, vk->sem_done[i], nullptr);
                if (vk->fences[i]) vk->vkDestroyFence(vk->device, vk->fences[i], nullptr);
            }
            if (vk->cmd_pool) vk->vkDestroyCommandPool(vk->device, vk->cmd_pool, nullptr);
            if (vk->swapchain) vk->vkDestroySwapchainKHR(vk->device, vk->swapchain, nullptr);
            if (vk->pipeline_cache) vk->vkDestroyPipelineCache(vk->device, vk->pipeline_cache, nullptr);
            if (vk->vkDestroyDevice) vk->vkDestroyDevice(vk->device, nullptr);
        }
        if (vk->surface && vk->vkDestroySurfaceKHR) {
            vk->vkDestroySurfaceKHR(vk->instance, vk->surface, nullptr);
        }
        if (vk->instance && vk->vkDestroyInstance) {
            vk->vkDestroyInstance(vk->instance, nullptr);
        }
        if (vk->libvulkan) dlclose(vk->libvulkan);
        free(vk);
        r->vk_state = nullptr;
    }
#endif

    for (uint32_t i = 0; i < TUNED_SWAPCHAIN_IMAGES; ++i) {
        free(r->staged_quads[i]);
        r->staged_quads[i] = nullptr;
    }
    free(r->sw_framebuffer);
    r->sw_framebuffer = nullptr;
    memset(r, 0, sizeof(*r));
}

GA_NODISCARD bool ga_gfx_on_window_resized(struct ga_gfx_renderer *r,
                                           uint32_t width,
                                           uint32_t height) {
    if (!r || width == 0u || height == 0u) return false;
    r->width = width;
    r->height = height;
#ifdef __ANDROID__
    if (r->backend == GA_GFX_VULKAN && r->vk_state) {
        struct ga_vk_state *vk = (struct ga_vk_state *)r->vk_state;
        return ga_vk_create_swapchain(r, vk);
    }
#endif
    r->swapchain_recreations++;
    return ga_gfx_ensure_sw_fb(r, width, height);
}

void ga_gfx_on_window_destroyed(struct ga_gfx_renderer *r) {
    if (!r) return;
    r->surface_valid = false;
    r->native_window = nullptr;
    (void)ga_gfx_save_pipeline_cache(r);
#ifdef __ANDROID__
    if (r->backend == GA_GFX_VULKAN && r->vk_state) {
        struct ga_vk_state *vk = (struct ga_vk_state *)r->vk_state;
        if (vk->device && vk->vkDeviceWaitIdle) vk->vkDeviceWaitIdle(vk->device);
        if (vk->swapchain) {
            vk->vkDestroySwapchainKHR(vk->device, vk->swapchain, nullptr);
            vk->swapchain = VK_NULL_HANDLE;
        }
        if (vk->surface) {
            vk->vkDestroySurfaceKHR(vk->instance, vk->surface, nullptr);
            vk->surface = VK_NULL_HANDLE;
        }
    }
#endif
}

GA_NODISCARD bool ga_gfx_on_window_created(struct ga_gfx_renderer *r,
                                           void *native_window,
                                           uint32_t width,
                                           uint32_t height) {
    if (!r || width == 0u || height == 0u) return false;
    r->native_window = native_window;
    r->width = width;
    r->height = height;
#ifdef __ANDROID__
    if (r->backend == GA_GFX_VULKAN && r->vk_state && native_window) {
        struct ga_vk_state *vk = (struct ga_vk_state *)r->vk_state;
        VkAndroidSurfaceCreateInfoKHR asci = {
            .sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR,
            .window = (ANativeWindow *)native_window,
        };
        if (vk->vkCreateAndroidSurfaceKHR(vk->instance, &asci, nullptr, &vk->surface) != VK_SUCCESS) {
            return false;
        }
        r->surface_valid = ga_vk_create_swapchain(r, vk);
        return r->surface_valid;
    }
#endif
    r->surface_valid = true;
    return ga_gfx_ensure_sw_fb(r, width, height);
}

GA_NODISCARD bool ga_gfx_save_pipeline_cache(struct ga_gfx_renderer *r) {
    if (!r || r->cache_dir[0] == '\0') return false;
#ifdef __ANDROID__
    if (r->backend == GA_GFX_VULKAN && r->vk_state) {
        struct ga_vk_state *vk = (struct ga_vk_state *)r->vk_state;
        if (!vk->device || !vk->pipeline_cache || !vk->vkGetPipelineCacheData) return false;
        size_t sz = 0u;
        if (vk->vkGetPipelineCacheData(vk->device, vk->pipeline_cache, &sz, nullptr) != VK_SUCCESS || sz == 0u) {
            return false;
        }
        void *buf = malloc(sz);
        if (!buf) return false;
        bool ok = (vk->vkGetPipelineCacheData(vk->device, vk->pipeline_cache, &sz, buf) == VK_SUCCESS);
        if (ok) {
            char path[384], tmp[400];
            snprintf(path, sizeof(path), "%s/vk_pipeline_cache.bin", r->cache_dir);
            snprintf(tmp, sizeof(tmp), "%s.tmp", path);
            int fd = open(tmp, O_CREAT | O_WRONLY | O_TRUNC, 0644);
            if (fd >= 0) {
                ok = (write(fd, buf, sz) == (ssize_t)sz) && (fsync(fd) == 0);
                close(fd);
                if (ok) ok = (rename(tmp, path) == 0);
                else unlink(tmp);
            } else {
                ok = false;
            }
        }
        free(buf);
        return ok;
    }
#endif
    return true;
}

GA_NODISCARD bool ga_vk_import_ahb(struct ga_gfx_renderer *r,
                                   void *ahb_ptr,
                                   struct ga_vk_ahb_image *out_img) {
    if (out_img) memset(out_img, 0, sizeof(*out_img));
    if (!r || !ahb_ptr || !out_img) return false;

#ifdef __ANDROID__
    if (r->backend != GA_GFX_VULKAN || !r->vk_state || !r->caps.has_ahb_external_memory) {
        return false;
    }
    struct ga_vk_state *vk = (struct ga_vk_state *)r->vk_state;
    if (!vk->vkGetAndroidHardwareBufferPropertiesANDROID) return false;

    AHardwareBuffer *ahb = (AHardwareBuffer *)ahb_ptr;
    AHardwareBuffer_Desc desc;
    AHardwareBuffer_describe(ahb, &desc);

    VkAndroidHardwareBufferFormatPropertiesANDROID fmt_props = {
        .sType = VK_STRUCTURE_TYPE_ANDROID_HARDWARE_BUFFER_FORMAT_PROPERTIES_ANDROID,
    };
    VkAndroidHardwareBufferPropertiesANDROID ahb_props = {
        .sType = VK_STRUCTURE_TYPE_ANDROID_HARDWARE_BUFFER_PROPERTIES_ANDROID,
        .pNext = &fmt_props,
    };
    if (vk->vkGetAndroidHardwareBufferPropertiesANDROID(vk->device, ahb, &ahb_props) != VK_SUCCESS) {
        return false;
    }

    VkExternalFormatANDROID ext_fmt = {
        .sType = VK_STRUCTURE_TYPE_EXTERNAL_FORMAT_ANDROID,
        .externalFormat = (fmt_props.format == VK_FORMAT_UNDEFINED) ? fmt_props.externalFormat : 0ull,
    };
    VkExternalMemoryImageCreateInfo emici = {
        .sType = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO,
        .pNext = &ext_fmt,
        .handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_ANDROID_HARDWARE_BUFFER_BIT_ANDROID,
    };
    VkImageCreateInfo ici = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .pNext = &emici,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = fmt_props.format,
        .extent = {desc.width, desc.height, 1u},
        .mipLevels = 1u,
        .arrayLayers = 1u,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = VK_IMAGE_USAGE_SAMPLED_BIT,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };

    VkImage img = VK_NULL_HANDLE;
    if (vk->vkCreateImage(vk->device, &ici, nullptr, &img) != VK_SUCCESS) return false;

    uint32_t mem_type = ga_vk_find_mem_type(vk, ahb_props.memoryTypeBits, 0u);
    if (mem_type == UINT32_MAX) {
        vk->vkDestroyImage(vk->device, img, nullptr);
        return false;
    }

    VkMemoryDedicatedAllocateInfo mdai = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO,
        .image = img,
    };
    VkImportAndroidHardwareBufferInfoANDROID import_info = {
        .sType = VK_STRUCTURE_TYPE_IMPORT_ANDROID_HARDWARE_BUFFER_INFO_ANDROID,
        .pNext = &mdai,
        .buffer = ahb,
    };
    VkMemoryAllocateInfo mai = {
        .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .pNext = &import_info,
        .allocationSize = ahb_props.allocationSize,
        .memoryTypeIndex = mem_type,
    };
    VkDeviceMemory mem = VK_NULL_HANDLE;
    if (vk->vkAllocateMemory(vk->device, &mai, nullptr, &mem) != VK_SUCCESS ||
        vk->vkBindImageMemory(vk->device, img, mem, 0) != VK_SUCCESS) {
        if (mem) vk->vkFreeMemory(vk->device, mem, nullptr);
        vk->vkDestroyImage(vk->device, img, nullptr);
        return false;
    }

    out_img->image_handle = (uint64_t)img;
    out_img->memory_handle = (uint64_t)mem;
    out_img->width = desc.width;
    out_img->height = desc.height;
    out_img->format = (uint32_t)fmt_props.format;
    out_img->valid = true;
    return true;
#else
    return false;
#endif
}

void ga_vk_release_ahb(struct ga_gfx_renderer *r, struct ga_vk_ahb_image *img) {
    if (!r || !img || !img->valid) return;
#ifdef __ANDROID__
    if (r->backend == GA_GFX_VULKAN && r->vk_state) {
        struct ga_vk_state *vk = (struct ga_vk_state *)r->vk_state;
        if (img->view_handle) vk->vkDestroyImageView(vk->device, (VkImageView)img->view_handle, nullptr);
        if (img->image_handle) vk->vkDestroyImage(vk->device, (VkImage)img->image_handle, nullptr);
        if (img->memory_handle) vk->vkFreeMemory(vk->device, (VkDeviceMemory)img->memory_handle, nullptr);
    }
#endif
    memset(img, 0, sizeof(*img));
}

// ---------------------------------------------------------------------------
// 5. Hot-Path Frame Lifecycle (ZERO malloc/free, ZERO JNI)
// ---------------------------------------------------------------------------

GA_NODISCARD bool ga_gfx_begin_frame(struct ga_gfx_renderer *r) {
    if (!r || !r->surface_valid) return false;
    uint32_t fidx = r->frame_index % TUNED_SWAPCHAIN_IMAGES;
    r->staged_count[fidx] = 0u;

#ifdef __ANDROID__
    if (r->backend == GA_GFX_VULKAN && r->vk_state) {
        struct ga_vk_state *vk = (struct ga_vk_state *)r->vk_state;
        if (!vk->swapchain) return false;
        vk->vkWaitForFences(vk->device, 1u, &vk->fences[fidx], VK_TRUE, UINT64_MAX);
        VkResult res = vk->vkAcquireNextImageKHR(vk->device, vk->swapchain, UINT64_MAX,
                                                 vk->sem_avail[fidx], VK_NULL_HANDLE,
                                                 &r->acquired_image_idx);
        if (res == VK_ERROR_OUT_OF_DATE_KHR) {
            r->swapchain_needs_recreate = true;
            return false;
        }
        if (res == VK_SUBOPTIMAL_KHR) {
            r->swapchain_needs_recreate = true;
        } else if (res != VK_SUCCESS) {
            return false;
        }
        vk->vkResetFences(vk->device, 1u, &vk->fences[fidx]);
        return true;
    }
#endif
    return (r->sw_framebuffer != nullptr);
}

void ga_gfx_submit_quads(struct ga_gfx_renderer *r,
                         const struct ga_draw_list *list,
                         const struct ga_atlas_packer *atlas) {
    (void)atlas;
    if (!r || !list) return;
    uint32_t fidx = r->frame_index % TUNED_SWAPCHAIN_IMAGES;
    uint32_t copy_n = list->quad_count;
    if (copy_n > GA_UI_MAX_QUADS) copy_n = GA_UI_MAX_QUADS;
    if (r->staged_quads[fidx] && copy_n > 0u) {
        memcpy(r->staged_quads[fidx], list->quads, (size_t)copy_n * sizeof(struct ga_draw_quad));
    }
    r->staged_count[fidx] = copy_n;
}

GA_NODISCARD bool ga_gfx_end_frame(struct ga_gfx_renderer *r,
                                   const struct ga_draw_list *list,
                                   const struct ga_atlas_packer *atlas) {
    if (!r || !r->surface_valid || !list) return false;
#ifdef __ANDROID__
    if (r->backend == GA_GFX_VULKAN && r->vk_state) {
        uint32_t fidx = r->frame_index % TUNED_SWAPCHAIN_IMAGES;
        struct ga_vk_state *vk = (struct ga_vk_state *)r->vk_state;
        if (!vk->swapchain || !vk->upload_mapped[fidx]) return false;

        // Render draw list directly into pre-mapped Vulkan host-coherent staging buffer (zero allocs)
        ga_gfx_render_sw(vk->upload_mapped[fidx], vk->swap_extent.width, vk->swap_extent.height,
                         vk->swap_extent.width, list, atlas);

        VkCommandBuffer cmd = vk->cmds[fidx];
        vk->vkResetCommandBuffer(cmd, 0u);
        VkCommandBufferBeginInfo cbbi = {
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
            .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
        };
        vk->vkBeginCommandBuffer(cmd, &cbbi);

        VkImage dst_img = vk->swap_images[r->acquired_image_idx];
        VkImageMemoryBarrier to_dst = {
            .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
            .srcAccessMask = 0u,
            .dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
            .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
            .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image = dst_img,
            .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0u, 1u, 0u, 1u},
        };
        vk->vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                                 VK_PIPELINE_STAGE_TRANSFER_BIT, 0u, 0u, nullptr, 0u, nullptr, 1u, &to_dst);

        VkBufferImageCopy region = {
            .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0u, 0u, 1u},
            .imageExtent = {vk->swap_extent.width, vk->swap_extent.height, 1u},
        };
        vk->vkCmdCopyBufferToImage(cmd, vk->upload_buf[fidx], dst_img,
                                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1u, &region);

        VkImageMemoryBarrier to_pres = {
            .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
            .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
            .dstAccessMask = 0u,
            .oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            .newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image = dst_img,
            .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0u, 1u, 0u, 1u},
        };
        vk->vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
                                 VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0u, 0u, nullptr, 0u, nullptr, 1u, &to_pres);
        vk->vkEndCommandBuffer(cmd);

        VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        VkSubmitInfo si = {
            .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
            .waitSemaphoreCount = 1u,
            .pWaitSemaphores = &vk->sem_avail[fidx],
            .pWaitDstStageMask = &wait_stage,
            .commandBufferCount = 1u,
            .pCommandBuffers = &cmd,
            .signalSemaphoreCount = 1u,
            .pSignalSemaphores = &vk->sem_done[fidx],
        };
        if (vk->vkQueueSubmit(vk->queue, 1u, &si, vk->fences[fidx]) != VK_SUCCESS) return false;

        VkPresentInfoKHR pi = {
            .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
            .waitSemaphoreCount = 1u,
            .pWaitSemaphores = &vk->sem_done[fidx],
            .swapchainCount = 1u,
            .pSwapchains = &vk->swapchain,
            .pImageIndices = &r->acquired_image_idx,
        };
        VkResult pres = vk->vkQueuePresentKHR(vk->queue, &pi);
        if (pres == VK_ERROR_OUT_OF_DATE_KHR || pres == VK_SUBOPTIMAL_KHR) {
            r->swapchain_needs_recreate = true;
        }
        r->frame_index = (r->frame_index + 1u) % TUNED_SWAPCHAIN_IMAGES;
        r->frame_counter++;
        return (pres == VK_SUCCESS || pres == VK_SUBOPTIMAL_KHR);
    }

    // Android CPU Software Framebuffer Fallback via ANativeWindow_lock
    if (r->native_window) {
        ANativeWindow *win = (ANativeWindow *)r->native_window;
        ANativeWindow_Buffer buf;
        if (ANativeWindow_lock(win, &buf, nullptr) == 0) {
            if (buf.bits && buf.width > 0 && buf.height > 0) {
                ga_gfx_render_sw((uint32_t *)buf.bits, (uint32_t)buf.width, (uint32_t)buf.height,
                                 (uint32_t)buf.stride, list, atlas);
            }
            ANativeWindow_unlockAndPost(win);
            r->frame_index = (r->frame_index + 1u) % TUNED_SWAPCHAIN_IMAGES;
            r->frame_counter++;
            return true;
        }
    }
#endif

    // Host / headless software framebuffer render
    if (r->sw_framebuffer) {
        ga_gfx_render_sw(r->sw_framebuffer, r->width, r->height, r->width, list, atlas);
    }
    r->frame_index = (r->frame_index + 1u) % TUNED_SWAPCHAIN_IMAGES;
    r->frame_counter++;
    return true;
}

GA_NODISCARD bool ga_gfx_present_pixels(struct ga_gfx_renderer *r,
                                        const uint32_t *src_rgba,
                                        uint32_t width,
                                        uint32_t height) {
    if (!r || !r->surface_valid || !src_rgba || width == 0u || height == 0u) return false;
#ifdef __ANDROID__
    if (r->backend == GA_GFX_VULKAN && r->vk_state) {
        uint32_t fidx = r->frame_index % TUNED_SWAPCHAIN_IMAGES;
        struct ga_vk_state *vk = (struct ga_vk_state *)r->vk_state;
        if (!vk->swapchain || !vk->upload_mapped[fidx]) return false;

        uint32_t dst_w = vk->swap_extent.width;
        uint32_t dst_h = vk->swap_extent.height;
        uint32_t copy_w = width < dst_w ? width : dst_w;
        uint32_t copy_h = height < dst_h ? height : dst_h;
        uint32_t *dst = vk->upload_mapped[fidx];
        if (copy_w == dst_w && width == dst_w && copy_h == dst_h) {
            memcpy(dst, src_rgba, (size_t)dst_w * (size_t)dst_h * 4u);
        } else {
            for (uint32_t y = 0u; y < copy_h; ++y) {
                memcpy(dst + (size_t)y * dst_w, src_rgba + (size_t)y * width, (size_t)copy_w * 4u);
            }
        }

        VkCommandBuffer cmd = vk->cmds[fidx];
        vk->vkResetCommandBuffer(cmd, 0u);
        VkCommandBufferBeginInfo cbbi = {
            .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
            .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
        };
        vk->vkBeginCommandBuffer(cmd, &cbbi);

        VkImage dst_img = vk->swap_images[r->acquired_image_idx];
        VkImageMemoryBarrier to_dst = {
            .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
            .srcAccessMask = 0u,
            .dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
            .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED,
            .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image = dst_img,
            .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0u, 1u, 0u, 1u},
        };
        vk->vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                                 VK_PIPELINE_STAGE_TRANSFER_BIT, 0u, 0u, nullptr, 0u, nullptr, 1u, &to_dst);

        VkBufferImageCopy region = {
            .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0u, 0u, 1u},
            .imageExtent = {dst_w, dst_h, 1u},
        };
        vk->vkCmdCopyBufferToImage(cmd, vk->upload_buf[fidx], dst_img,
                                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1u, &region);

        VkImageMemoryBarrier to_pres = {
            .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
            .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
            .dstAccessMask = 0u,
            .oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            .newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image = dst_img,
            .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0u, 1u, 0u, 1u},
        };
        vk->vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
                                 VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0u, 0u, nullptr, 0u, nullptr, 1u, &to_pres);
        vk->vkEndCommandBuffer(cmd);

        VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        VkSubmitInfo si = {
            .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
            .waitSemaphoreCount = 1u,
            .pWaitSemaphores = &vk->sem_avail[fidx],
            .pWaitDstStageMask = &wait_stage,
            .commandBufferCount = 1u,
            .pCommandBuffers = &cmd,
            .signalSemaphoreCount = 1u,
            .pSignalSemaphores = &vk->sem_done[fidx],
        };
        if (vk->vkQueueSubmit(vk->queue, 1u, &si, vk->fences[fidx]) != VK_SUCCESS) return false;

        VkPresentInfoKHR pi = {
            .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
            .waitSemaphoreCount = 1u,
            .pWaitSemaphores = &vk->sem_done[fidx],
            .swapchainCount = 1u,
            .pSwapchains = &vk->swapchain,
            .pImageIndices = &r->acquired_image_idx,
        };
        VkResult pres = vk->vkQueuePresentKHR(vk->queue, &pi);
        if (pres == VK_ERROR_OUT_OF_DATE_KHR || pres == VK_SUBOPTIMAL_KHR) {
            r->swapchain_needs_recreate = true;
        }
        r->frame_index = (r->frame_index + 1u) % TUNED_SWAPCHAIN_IMAGES;
        r->frame_counter++;
        return (pres == VK_SUCCESS || pres == VK_SUBOPTIMAL_KHR);
    }

    if (r->native_window) {
        ANativeWindow *win = (ANativeWindow *)r->native_window;
        ANativeWindow_Buffer buf;
        if (ANativeWindow_lock(win, &buf, nullptr) == 0) {
            if (buf.bits && buf.width > 0 && buf.height > 0) {
                uint32_t copy_w = width < (uint32_t)buf.width ? width : (uint32_t)buf.width;
                uint32_t copy_h = height < (uint32_t)buf.height ? height : (uint32_t)buf.height;
                uint32_t *dst = (uint32_t *)buf.bits;
                for (uint32_t y = 0u; y < copy_h; ++y) {
                    memcpy(dst + (size_t)y * (size_t)buf.stride,
                           src_rgba + (size_t)y * width,
                           (size_t)copy_w * 4u);
                }
            }
            ANativeWindow_unlockAndPost(win);
            r->frame_index = (r->frame_index + 1u) % TUNED_SWAPCHAIN_IMAGES;
            r->frame_counter++;
            return true;
        }
    }
#endif
    if (r->sw_framebuffer) {
        uint32_t copy_w = width < r->width ? width : r->width;
        uint32_t copy_h = height < r->height ? height : r->height;
        for (uint32_t y = 0u; y < copy_h; ++y) {
            memcpy(r->sw_framebuffer + (size_t)y * r->width,
                   src_rgba + (size_t)y * width,
                   (size_t)copy_w * 4u);
        }
    }
    r->frame_index = (r->frame_index + 1u) % TUNED_SWAPCHAIN_IMAGES;
    r->frame_counter++;
    return true;
}
