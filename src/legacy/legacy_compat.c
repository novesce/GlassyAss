// SPDX-License-Identifier: GPL-3.0-only
#include "legacy_compat.h"

#include <dlfcn.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifdef __ANDROID__
#include <android/api-level.h>
#endif

int32_t ga_compat_api_level(void) {
#ifdef __ANDROID__
    int level = android_get_device_api_level();
    return level > 0 ? (int32_t)level : 26;
#else
    return 36;
#endif
}

static void *ga_load_sym(void *handle, const char *name) {
    if (handle == nullptr || name == nullptr) {
        return nullptr;
    }
    return dlsym(handle, name);
}

void ga_compat_init(struct ga_compat_table *tbl) {
    if (tbl == nullptr) {
        return;
    }
    memset(tbl, 0, sizeof(*tbl));
    tbl->api_level = ga_compat_api_level();

    tbl->lib_android = dlopen("libandroid.so", RTLD_NOW | RTLD_LOCAL);
    if (tbl->lib_android != nullptr) {
        tbl->choreographer_post_frame_callback64 =
            (ga_pfn_choreographer_post64)ga_load_sym(tbl->lib_android, "AChoreographer_postFrameCallback64");
        tbl->perf_hint_get_manager =
            (ga_pfn_perf_get_manager)ga_load_sym(tbl->lib_android, "APerformanceHint_getManager");
        tbl->perf_hint_create_session =
            (ga_pfn_perf_create_session)ga_load_sym(tbl->lib_android, "APerformanceHint_createSession");
        tbl->perf_hint_update_target_work_duration =
            (ga_pfn_perf_update_target)ga_load_sym(tbl->lib_android, "APerformanceHint_updateTargetWorkDuration");
        tbl->perf_hint_report_actual_work_duration =
            (ga_pfn_perf_report_actual)ga_load_sym(tbl->lib_android, "APerformanceHint_reportActualWorkDuration");
        tbl->perf_hint_close_session =
            (ga_pfn_perf_close_session)ga_load_sym(tbl->lib_android, "APerformanceHint_closeSession");
        tbl->ahb_allocate =
            (ga_pfn_ahb_allocate)ga_load_sym(tbl->lib_android, "AHardwareBuffer_allocate");
        tbl->ahb_release =
            (ga_pfn_ahb_release)ga_load_sym(tbl->lib_android, "AHardwareBuffer_release");
        tbl->ahb_describe =
            (ga_pfn_ahb_describe)ga_load_sym(tbl->lib_android, "AHardwareBuffer_describe");
        tbl->window_set_frame_rate =
            (ga_pfn_window_set_frame_rate)ga_load_sym(tbl->lib_android, "ANativeWindow_setFrameRate");
        tbl->trace_begin_section =
            (ga_pfn_trace_begin)ga_load_sym(tbl->lib_android, "ATrace_beginSection");
        tbl->trace_end_section =
            (ga_pfn_trace_end)ga_load_sym(tbl->lib_android, "ATrace_endSection");
        tbl->trace_is_enabled =
            (ga_pfn_trace_is_enabled)ga_load_sym(tbl->lib_android, "ATrace_isEnabled");
    }

    tbl->lib_vulkan = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
    if (tbl->lib_vulkan == nullptr) {
        tbl->lib_vulkan = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
    }
    if (tbl->lib_vulkan != nullptr) {
        tbl->vk_get_instance_proc_addr =
            (ga_pfn_vk_get_instance_proc_addr)ga_load_sym(tbl->lib_vulkan, "vkGetInstanceProcAddr");
    }

    tbl->lib_log = dlopen("liblog.so", RTLD_NOW | RTLD_LOCAL);
    if (tbl->lib_log != nullptr) {
        tbl->android_log_write =
            (ga_pfn_android_log_write)ga_load_sym(tbl->lib_log, "__android_log_write");
    }
}

void ga_compat_shutdown(struct ga_compat_table *tbl) {
    if (tbl == nullptr) {
        return;
    }
    if (tbl->lib_log != nullptr) {
        dlclose(tbl->lib_log);
    }
    if (tbl->lib_vulkan != nullptr) {
        dlclose(tbl->lib_vulkan);
    }
    if (tbl->lib_android != nullptr) {
        dlclose(tbl->lib_android);
    }
    memset(tbl, 0, sizeof(*tbl));
}

void ga_compat_trace_begin(const struct ga_compat_table *tbl, const char *section_name) {
    if (tbl != nullptr && tbl->trace_begin_section != nullptr && section_name != nullptr) {
        tbl->trace_begin_section(section_name);
    }
}

void ga_compat_trace_end(const struct ga_compat_table *tbl) {
    if (tbl != nullptr && tbl->trace_end_section != nullptr) {
        tbl->trace_end_section();
    }
}

bool ga_compat_trace_enabled(const struct ga_compat_table *tbl) {
    if (tbl != nullptr && tbl->trace_is_enabled != nullptr) {
        return tbl->trace_is_enabled();
    }
    return false;
}

int ga_compat_log_write(const struct ga_compat_table *tbl, int prio, const char *tag, const char *text) {
    if (tbl != nullptr && tbl->android_log_write != nullptr && tag != nullptr && text != nullptr) {
        return tbl->android_log_write(prio, tag, text);
    }
    return 0;
}

int32_t ga_compat_set_frame_rate(const struct ga_compat_table *tbl, void *window, float hz, int8_t compat) {
    if (tbl != nullptr && tbl->window_set_frame_rate != nullptr && window != nullptr) {
        return tbl->window_set_frame_rate(window, hz, compat);
    }
    return 0;
}

// ---------------------------------------------------------------------------
// Pure C23 Rounded Tile & Badge RGBA8888 Compositing (Zero Allocations)
// ---------------------------------------------------------------------------

static inline float ga_clampf(float v, float lo, float hi) GA_UNSEQUENCED {
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline uint8_t ga_float_to_u8(float v) GA_UNSEQUENCED {
    float c = ga_clampf(v, 0.0f, 1.0f);
    return (uint8_t)(c * 255.0f + 0.5f);
}

static inline float ga_sdf_round_rect(float px, float py, float half_w, float half_h, float r) GA_UNSEQUENCED {
    float qx = fabsf(px) - (half_w - r);
    float qy = fabsf(py) - (half_h - r);
    float ox = qx > 0.0f ? qx : 0.0f;
    float oy = qy > 0.0f ? qy : 0.0f;
    float inner = qx > qy ? qx : qy;
    if (inner > 0.0f) {
        inner = 0.0f;
    }
    return sqrtf(ox * ox + oy * oy) + inner - r;
}

static void ga_sample_bilinear_rgba(
    const uint8_t *src,
    int32_t src_w,
    int32_t src_h,
    int32_t stride,
    float u,
    float v,
    float out_rgba[4]) {
    float fx = u * (float)src_w - 0.5f;
    float fy = v * (float)src_h - 0.5f;
    int32_t x0 = (int32_t)floorf(fx);
    int32_t y0 = (int32_t)floorf(fy);
    float tx = fx - (float)x0;
    float ty = fy - (float)y0;

    int32_t x1 = x0 + 1;
    int32_t y1 = y0 + 1;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x0 >= src_w) x0 = src_w - 1;
    if (y0 >= src_h) y0 = src_h - 1;
    if (x1 < 0) x1 = 0;
    if (y1 < 0) y1 = 0;
    if (x1 >= src_w) x1 = src_w - 1;
    if (y1 >= src_h) y1 = src_h - 1;

    const uint8_t *p00 = src + (size_t)y0 * (size_t)stride + (size_t)x0 * 4u;
    const uint8_t *p10 = src + (size_t)y0 * (size_t)stride + (size_t)x1 * 4u;
    const uint8_t *p01 = src + (size_t)y1 * (size_t)stride + (size_t)x0 * 4u;
    const uint8_t *p11 = src + (size_t)y1 * (size_t)stride + (size_t)x1 * 4u;

    float w00 = (1.0f - tx) * (1.0f - ty);
    float w10 = tx * (1.0f - ty);
    float w01 = (1.0f - tx) * ty;
    float w11 = tx * ty;

    constexpr float inv255 = 1.0f / 255.0f;
    for (int c = 0; c < 4; ++c) {
        float val = (float)p00[c] * w00 + (float)p10[c] * w10 +
                    (float)p01[c] * w01 + (float)p11[c] * w11;
        out_rgba[c] = val * inv255;
    }
}

void ga_legacy_round_tile_rgba(
    uint8_t *dst_rgba,
    int32_t tile_size,
    const uint8_t *src_rgba,
    int32_t src_w,
    int32_t src_h,
    int32_t src_stride_bytes) {
    if (dst_rgba == nullptr || tile_size <= 0) {
        return;
    }
    if (src_stride_bytes <= 0 && src_w > 0) {
        src_stride_bytes = src_w * 4;
    }

    // Backing plate 0xfff4f8ff (R=0xf4, G=0xf8, B=0xff, A=0xff), radius 23%, inset gap 10%.
    constexpr float plate_r = 244.0f / 255.0f;
    constexpr float plate_g = 248.0f / 255.0f;
    constexpr float plate_b = 255.0f / 255.0f;

    float half = (float)tile_size * 0.5f;
    float radius = (float)tile_size * 0.23f;
    int32_t gap = tile_size / 10;
    int32_t inner = tile_size - 2 * gap;
    bool has_src = (src_rgba != nullptr && src_w > 0 && src_h > 0 && inner > 0);

    for (int32_t y = 0; y < tile_size; ++y) {
        float py = ((float)y + 0.5f) - half;
        uint8_t *row = dst_rgba + (size_t)y * (size_t)tile_size * 4u;
        for (int32_t x = 0; x < tile_size; ++x) {
            float px = ((float)x + 0.5f) - half;
            float d = ga_sdf_round_rect(px, py, half, half, radius);
            float mask_a = ga_clampf(0.5f - d, 0.0f, 1.0f);
            if (mask_a <= 0.0f) {
                row[x * 4 + 0] = 0;
                row[x * 4 + 1] = 0;
                row[x * 4 + 2] = 0;
                row[x * 4 + 3] = 0;
                continue;
            }

            float out_r = plate_r;
            float out_g = plate_g;
            float out_b = plate_b;

            if (has_src && x >= gap && x < tile_size - gap && y >= gap && y < tile_size - gap) {
                float u = ((float)(x - gap) + 0.5f) / (float)inner;
                float v = ((float)(y - gap) + 0.5f) / (float)inner;
                float s[4];
                ga_sample_bilinear_rgba(src_rgba, src_w, src_h, src_stride_bytes, u, v, s);
                float sa = s[3];
                float inv_sa = 1.0f - sa;
                out_r = s[0] * sa + out_r * inv_sa;
                out_g = s[1] * sa + out_g * inv_sa;
                out_b = s[2] * sa + out_b * inv_sa;
            }

            row[x * 4 + 0] = ga_float_to_u8(out_r);
            row[x * 4 + 1] = ga_float_to_u8(out_g);
            row[x * 4 + 2] = ga_float_to_u8(out_b);
            row[x * 4 + 3] = ga_float_to_u8(mask_a);
        }
    }
}

static inline void ga_blend_over(uint8_t *px, float sr, float sg, float sb, float sa) {
    if (sa <= 0.0f) {
        return;
    }
    constexpr float inv255 = 1.0f / 255.0f;
    float dr = (float)px[0] * inv255;
    float dg = (float)px[1] * inv255;
    float db = (float)px[2] * inv255;
    float da = (float)px[3] * inv255;

    float out_a = sa + da * (1.0f - sa);
    if (out_a <= 1e-6f) {
        px[0] = px[1] = px[2] = px[3] = 0;
        return;
    }
    float out_r = (sr * sa + dr * da * (1.0f - sa)) / out_a;
    float out_g = (sg * sa + dg * da * (1.0f - sa)) / out_a;
    float out_b = (sb * sa + db * da * (1.0f - sa)) / out_a;
    px[0] = ga_float_to_u8(out_r);
    px[1] = ga_float_to_u8(out_g);
    px[2] = ga_float_to_u8(out_b);
    px[3] = ga_float_to_u8(out_a);
}

// Compact 3x5 bitmap font for digits '0'..'9' and '+' (row-major 3 bits per row).
static const uint16_t GA_MINI_GLYPHS[11] = {
    0b111101101101111u, // 0
    0b010110010010111u, // 1
    0b111001111100111u, // 2
    0b111001111001111u, // 3
    0b101101111001001u, // 4
    0b111100111001111u, // 5
    0b111100111101111u, // 6
    0b111001001001001u, // 7
    0b111101111101111u, // 8
    0b111101111001111u, // 9
    0b000010111010000u, // +
};

static void ga_draw_mini_glyph(
    uint8_t *rgba,
    int32_t size,
    int32_t stride,
    int32_t ox,
    int32_t oy,
    int32_t scale,
    uint32_t glyph_idx) {
    if (glyph_idx >= 11u || scale < 1) {
        return;
    }
    uint16_t bits = GA_MINI_GLYPHS[glyph_idx];
    for (int32_t r = 0; r < 5; ++r) {
        for (int32_t c = 0; c < 3; ++c) {
            int shift = (4 - r) * 3 + (2 - c);
            if (((bits >> shift) & 1u) == 0u) {
                continue;
            }
            for (int32_t sy = 0; sy < scale; ++sy) {
                int32_t py = oy + r * scale + sy;
                if (py < 0 || py >= size) continue;
                for (int32_t sx = 0; sx < scale; ++sx) {
                    int32_t px = ox + c * scale + sx;
                    if (px < 0 || px >= size) continue;
                    uint8_t *dst = rgba + (size_t)py * (size_t)stride + (size_t)px * 4u;
                    ga_blend_over(dst, 1.0f, 1.0f, 1.0f, 1.0f);
                }
            }
        }
    }
}

void ga_legacy_compose_badge_rgba(
    uint8_t *rgba,
    int32_t size,
    int32_t stride_bytes,
    bool work_profile,
    uint32_t badge_count) {
    if (rgba == nullptr || size < 8) {
        return;
    }
    if (stride_bytes <= 0) {
        stride_bytes = size * 4;
    }

    // 1. Work-profile briefcase badge in bottom-right corner.
    if (work_profile) {
        float outer_r = (float)size * 0.19f;
        if (outer_r < 3.5f) outer_r = 3.5f;
        float inner_r = outer_r * 0.80f;
        float cx = (float)size - outer_r - (float)size * 0.03f;
        float cy = (float)size - outer_r - (float)size * 0.03f;

        int32_t x0 = (int32_t)floorf(cx - outer_r - 1.5f);
        int32_t x1 = (int32_t)ceilf(cx + outer_r + 1.5f);
        int32_t y0 = (int32_t)floorf(cy - outer_r - 1.5f);
        int32_t y1 = (int32_t)ceilf(cy + outer_r + 1.5f);
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 >= size) x1 = size - 1;
        if (y1 >= size) y1 = size - 1;

        for (int32_t y = y0; y <= y1; ++y) {
            float dy = ((float)y + 0.5f) - cy;
            uint8_t *row = rgba + (size_t)y * (size_t)stride_bytes;
            for (int32_t x = x0; x <= x1; ++x) {
                float dx = ((float)x + 0.5f) - cx;
                float dist = sqrtf(dx * dx + dy * dy);
                float halo_a = ga_clampf(outer_r - dist + 0.5f, 0.0f, 1.0f);
                if (halo_a <= 0.0f) continue;

                // White circular halo.
                ga_blend_over(row + (size_t)x * 4u, 1.0f, 1.0f, 1.0f, halo_a);

                // Android work-profile blue disc (#1A73E8).
                float disc_a = ga_clampf(inner_r - dist + 0.5f, 0.0f, 1.0f);
                if (disc_a > 0.0f) {
                    ga_blend_over(row + (size_t)x * 4u, 26.0f / 255.0f, 115.0f / 255.0f, 232.0f / 255.0f, disc_a);
                }

                // White briefcase glyph centered inside disc.
                float nx = dx / inner_r;
                float ny = dy / inner_r;
                bool body = (fabsf(nx) <= 0.54f && ny >= -0.18f && ny <= 0.46f);
                bool handle_outer = (fabsf(nx) <= 0.28f && ny >= -0.44f && ny <= -0.14f);
                bool handle_inner = (fabsf(nx) <= 0.14f && ny >= -0.32f && ny <= -0.14f);
                if (body || (handle_outer && !handle_inner)) {
                    ga_blend_over(row + (size_t)x * 4u, 1.0f, 1.0f, 1.0f, disc_a);
                }
            }
        }
    }

    // 2. Notification count badge dot in top-right corner.
    if (badge_count > 0u) {
        float outer_r = (float)size * 0.17f;
        if (outer_r < 3.0f) outer_r = 3.0f;
        float inner_r = outer_r * 0.80f;
        float cx = (float)size - outer_r - (float)size * 0.03f;
        float cy = outer_r + (float)size * 0.03f;

        int32_t x0 = (int32_t)floorf(cx - outer_r - 1.5f);
        int32_t x1 = (int32_t)ceilf(cx + outer_r + 1.5f);
        int32_t y0 = (int32_t)floorf(cy - outer_r - 1.5f);
        int32_t y1 = (int32_t)ceilf(cy + outer_r + 1.5f);
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 >= size) x1 = size - 1;
        if (y1 >= size) y1 = size - 1;

        for (int32_t y = y0; y <= y1; ++y) {
            float dy = ((float)y + 0.5f) - cy;
            uint8_t *row = rgba + (size_t)y * (size_t)stride_bytes;
            for (int32_t x = x0; x <= x1; ++x) {
                float dx = ((float)x + 0.5f) - cx;
                float dist = sqrtf(dx * dx + dy * dy);
                float halo_a = ga_clampf(outer_r - dist + 0.5f, 0.0f, 1.0f);
                if (halo_a <= 0.0f) continue;

                ga_blend_over(row + (size_t)x * 4u, 1.0f, 1.0f, 1.0f, halo_a);

                float dot_a = ga_clampf(inner_r - dist + 0.5f, 0.0f, 1.0f);
                if (dot_a > 0.0f) {
                    // Coral-red notification badge (#FF3B30).
                    ga_blend_over(row + (size_t)x * 4u, 1.0f, 59.0f / 255.0f, 48.0f / 255.0f, dot_a);
                }
            }
        }

        if (size >= 36) {
            int32_t gscale = size >= 72 ? 2 : 1;
            uint32_t glyph = badge_count <= 9u ? badge_count : 10u; // '1'..'9' or '+'
            int32_t gx = (int32_t)floorf(cx - (1.5f * (float)gscale));
            int32_t gy = (int32_t)floorf(cy - (2.5f * (float)gscale));
            ga_draw_mini_glyph(rgba, size, stride_bytes, gx, gy, gscale, glyph);
        }
    }
}

// ---------------------------------------------------------------------------
// Zero-Allocation Android SharedPreferences XML Parser & Migrator
// ---------------------------------------------------------------------------

void ga_legacy_prefs_defaults(struct ga_legacy_prefs *out) {
    if (out == nullptr) {
        return;
    }
    memset(out, 0, sizeof(*out));
    out->palette = 0;
    out->labels = true;
    out->columns = 0;
    out->scale = 100;
    out->has_pins = false;
    out->pin_count = 0;
    out->dark_mode = false;
    out->legacy_mode = false;
    out->grid_cols = 4;
    out->grid_rows = 5;
    out->icon_size_dp = 52;
    out->dock_count = 4;
}

static bool ga_xml_attr(
    const char *tag,
    size_t tag_len,
    const char *attr_name,
    const char **out_val,
    size_t *out_len) {
    size_t name_len = strlen(attr_name);
    for (size_t i = 0; i + name_len + 2u < tag_len; ++i) {
        if (i > 0u) {
            char prev = tag[i - 1u];
            if (prev != ' ' && prev != '\t' && prev != '\n' && prev != '\r') {
                continue;
            }
        }
        if (memcmp(tag + i, attr_name, name_len) != 0) {
            continue;
        }
        size_t pos = i + name_len;
        while (pos < tag_len && (tag[pos] == ' ' || tag[pos] == '\t')) ++pos;
        if (pos >= tag_len || tag[pos] != '=') continue;
        ++pos;
        while (pos < tag_len && (tag[pos] == ' ' || tag[pos] == '\t')) ++pos;
        if (pos >= tag_len || (tag[pos] != '"' && tag[pos] != '\'')) continue;
        char quote = tag[pos++];
        size_t start = pos;
        while (pos < tag_len && tag[pos] != quote) ++pos;
        if (pos >= tag_len) return false;
        *out_val = tag + start;
        *out_len = pos - start;
        return true;
    }
    return false;
}

static size_t ga_xml_unescape(const char *src, size_t len, char *dst, size_t dst_cap) {
    if (dst_cap == 0u) return 0u;
    size_t out = 0u;
    for (size_t i = 0; i < len && out + 1u < dst_cap; ) {
        if (src[i] == '&') {
            size_t semi = i + 1u;
            while (semi < len && src[semi] != ';' && semi - i <= 8u) ++semi;
            if (semi < len && src[semi] == ';') {
                size_t elen = semi - (i + 1u);
                const char *ent = src + i + 1u;
                char ch = 0;
                if (elen == 3u && memcmp(ent, "amp", 3u) == 0) ch = '&';
                else if (elen == 2u && memcmp(ent, "lt", 2u) == 0) ch = '<';
                else if (elen == 2u && memcmp(ent, "gt", 2u) == 0) ch = '>';
                else if (elen == 4u && memcmp(ent, "quot", 4u) == 0) ch = '"';
                else if (elen == 4u && memcmp(ent, "apos", 4u) == 0) ch = '\'';
                else if (elen >= 2u && ent[0] == '#') {
                    long code = (ent[1] == 'x' || ent[1] == 'X')
                        ? strtol(ent + 2, nullptr, 16)
                        : strtol(ent + 1, nullptr, 10);
                    if (code > 0 && code < 128) ch = (char)code;
                }
                if (ch != 0) {
                    dst[out++] = ch;
                    i = semi + 1u;
                    continue;
                }
            }
        }
        dst[out++] = src[i++];
    }
    dst[out] = '\0';
    return out;
}

static bool ga_streq_n(const char *s, size_t len, const char *lit) {
    size_t llen = strlen(lit);
    return len == llen && memcmp(s, lit, llen) == 0;
}

static int32_t ga_parse_i32(const char *s, size_t len, int32_t fallback) {
    if (len == 0u || len >= 32u) return fallback;
    char buf[32];
    memcpy(buf, s, len);
    buf[len] = '\0';
    char *end = nullptr;
    long v = strtol(buf, &end, 10);
    if (end == buf) return fallback;
    return (int32_t)v;
}

static bool ga_parse_bool(const char *s, size_t len, bool fallback) {
    if (ga_streq_n(s, len, "true") || ga_streq_n(s, len, "1")) return true;
    if (ga_streq_n(s, len, "false") || ga_streq_n(s, len, "0")) return false;
    return fallback;
}

static void ga_parse_pins_blob(const char *blob, size_t len, struct ga_legacy_prefs *out) {
    out->has_pins = true;
    out->pin_count = 0u;
    size_t i = 0u;
    while (i < len && out->pin_count < GA_LEGACY_MAX_PINS) {
        size_t start = i;
        while (i < len && blob[i] != '\n' && blob[i] != '\r') ++i;
        size_t seg_len = i - start;
        if (seg_len > 0u) {
            size_t copy = seg_len < (GA_MAX_COMPONENT_BYTES - 1u)
                ? seg_len : (GA_MAX_COMPONENT_BYTES - 1u);
            memcpy(out->pins[out->pin_count], blob + start, copy);
            out->pins[out->pin_count][copy] = '\0';
            out->pin_count++;
        }
        while (i < len && (blob[i] == '\n' || blob[i] == '\r')) ++i;
    }
}

uint32_t ga_legacy_migrate_prefs(
    const char *xml,
    size_t xml_len,
    struct ga_legacy_prefs *out) {
    if (out == nullptr) {
        return 0u;
    }
    ga_legacy_prefs_defaults(out);
    if (xml == nullptr || xml_len == 0u) {
        return 0u;
    }

    bool seen_palette_legacy = false;
    bool seen_labels_legacy = false;
    bool seen_columns_legacy = false;
    bool seen_scale_legacy = false;

    size_t pos = 0u;
    while (pos < xml_len) {
        const char *lt = memchr(xml + pos, '<', xml_len - pos);
        if (lt == nullptr) break;
        size_t tag_start = (size_t)(lt - xml) + 1u;
        if (tag_start >= xml_len) break;

        // Skip XML comments <!-- ... -->
        if (tag_start + 3u <= xml_len && memcmp(xml + tag_start, "!--", 3u) == 0) {
            size_t p = tag_start + 3u;
            while (p + 2u < xml_len && !(xml[p] == '-' && xml[p + 1u] == '-' && xml[p + 2u] == '>')) ++p;
            pos = (p + 2u < xml_len) ? (p + 3u) : xml_len;
            continue;
        }

        const char *gt = memchr(xml + tag_start, '>', xml_len - tag_start);
        if (gt == nullptr) break;
        size_t tag_end = (size_t)(gt - xml);
        pos = tag_end + 1u;

        // Ignore closing tags and processing instructions.
        if (xml[tag_start] == '/' || xml[tag_start] == '?' || xml[tag_start] == '!') {
            continue;
        }

        const char *tag = xml + tag_start;
        size_t tag_len = tag_end - tag_start;
        bool self_closing = (tag_len > 0u && tag[tag_len - 1u] == '/');

        size_t tname_len = 0u;
        while (tname_len < tag_len && tag[tname_len] != ' ' && tag[tname_len] != '\t' &&
               tag[tname_len] != '\n' && tag[tname_len] != '\r' && tag[tname_len] != '/') {
            ++tname_len;
        }

        const char *kname = nullptr;
        size_t kname_len = 0u;
        if (!ga_xml_attr(tag, tag_len, "name", &kname, &kname_len)) {
            continue;
        }

        if (ga_streq_n(tag, tname_len, "int") || ga_streq_n(tag, tname_len, "long")) {
            const char *val = nullptr;
            size_t val_len = 0u;
            if (!ga_xml_attr(tag, tag_len, "value", &val, &val_len)) continue;
            int32_t iv = ga_parse_i32(val, val_len, 0);

            if (ga_streq_n(kname, kname_len, "paletteLegacy")) {
                out->palette = iv < 0 ? 0 : (iv > 5 ? 5 : iv);
                seen_palette_legacy = true;
                out->parsed_key_count++;
            } else if (ga_streq_n(kname, kname_len, "palette") && !seen_palette_legacy) {
                out->palette = iv < 0 ? 0 : (iv > 5 ? 5 : iv);
                out->parsed_key_count++;
            } else if (ga_streq_n(kname, kname_len, "columnsLegacy")) {
                out->columns = iv < 0 ? 0 : (iv > 8 ? 8 : iv);
                seen_columns_legacy = true;
                out->parsed_key_count++;
            } else if (ga_streq_n(kname, kname_len, "columns") && !seen_columns_legacy) {
                out->columns = iv < 0 ? 0 : (iv > 8 ? 8 : iv);
                out->parsed_key_count++;
            } else if (ga_streq_n(kname, kname_len, "scaleLegacy")) {
                out->scale = iv < 50 ? 50 : (iv > 150 ? 150 : iv);
                seen_scale_legacy = true;
                out->parsed_key_count++;
            } else if (ga_streq_n(kname, kname_len, "scale") && !seen_scale_legacy) {
                out->scale = iv < 50 ? 50 : (iv > 150 ? 150 : iv);
                out->parsed_key_count++;
            } else if (ga_streq_n(kname, kname_len, "gridCols")) {
                out->grid_cols = iv < 2 ? 2 : (iv > 8 ? 8 : iv);
                out->parsed_key_count++;
            } else if (ga_streq_n(kname, kname_len, "gridRows")) {
                out->grid_rows = iv < 2 ? 2 : (iv > 8 ? 8 : iv);
                out->parsed_key_count++;
            } else if (ga_streq_n(kname, kname_len, "iconSizeDp")) {
                out->icon_size_dp = iv < 24 ? 24 : (iv > 96 ? 96 : iv);
                out->parsed_key_count++;
            } else if (ga_streq_n(kname, kname_len, "dockCount")) {
                out->dock_count = iv < 0 ? 0 : (iv > (int32_t)GA_MAX_DOCK_PINS ? (int32_t)GA_MAX_DOCK_PINS : iv);
                out->parsed_key_count++;
            }
        } else if (ga_streq_n(tag, tname_len, "boolean")) {
            const char *val = nullptr;
            size_t val_len = 0u;
            if (!ga_xml_attr(tag, tag_len, "value", &val, &val_len)) continue;
            bool bv = ga_parse_bool(val, val_len, false);

            if (ga_streq_n(kname, kname_len, "labelsLegacy")) {
                out->labels = bv;
                seen_labels_legacy = true;
                out->parsed_key_count++;
            } else if (ga_streq_n(kname, kname_len, "labels") && !seen_labels_legacy) {
                out->labels = bv;
                out->parsed_key_count++;
            } else if (ga_streq_n(kname, kname_len, "darkMode")) {
                out->dark_mode = bv;
                out->parsed_key_count++;
            } else if (ga_streq_n(kname, kname_len, "legacyMode")) {
                out->legacy_mode = bv;
                out->parsed_key_count++;
            }
        } else if (ga_streq_n(tag, tname_len, "string")) {
            const char *body = xml + pos;
            size_t body_len = 0u;
            if (!self_closing) {
                // Find matching </string>
                const char *close_tag = "</string>";
                size_t scan = pos;
                bool found = false;
                while (scan + 9u <= xml_len) {
                    if (memcmp(xml + scan, close_tag, 9u) == 0) {
                        body_len = scan - pos;
                        pos = scan + 9u;
                        found = true;
                        break;
                    }
                    ++scan;
                }
                if (!found) {
                    body_len = xml_len - pos;
                    pos = xml_len;
                }
            }

            if (ga_streq_n(kname, kname_len, "pins")) {
                char decoded[GA_LEGACY_MAX_PINS * GA_MAX_COMPONENT_BYTES + 16u];
                size_t dlen = ga_xml_unescape(body, body_len, decoded, sizeof(decoded));
                ga_parse_pins_blob(decoded, dlen, out);
                out->parsed_key_count++;
            }
        }
    }

    return out->parsed_key_count;
}
