// SPDX-License-Identifier: GPL-3.0-only
// Pure C23 Zero-Dependency TrueType (.ttf) Parser & Anti-Aliased Scanline Rasterizer.
// Directly rasterizes GNU FreeSans Regular & Bold from APK res/font/freesans*.ttf.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    GA_TTF_CACHE_SLOTS  = 512u,
    GA_TTF_POOL_BYTES   = (512u * 1024u), // 512 KiB pre-allocated glyph alpha pool (zero hot-path alloc)
};

struct ga_ttf_glyph {
    uint32_t codepoint;
    uint16_t px_size;       // Quantized pixel size
    int16_t  xoff;          // Bearing X in pixels
    int16_t  yoff;          // Offset from baseline to top of bitmap (negative = above baseline)
    uint16_t w;
    uint16_t h;
    float    advance;       // Horizontal advance in pixels
    uint32_t pool_offset;   // Offset into font->alpha_pool
    uint32_t last_use;
    bool     valid;
};

struct ga_ttf_font {
    const uint8_t *data;
    size_t         size;
    bool           owns_data;

    // Parsed TTF table offsets
    uint32_t off_head;
    uint32_t off_hhea;
    uint32_t off_hmtx;
    uint32_t off_maxp;
    uint32_t off_loca;
    uint32_t off_glyf;
    uint32_t off_cmap;
    uint32_t cmap_subtable;
    uint16_t cmap_format;

    uint16_t units_per_em;
    int16_t  ascent;
    int16_t  descent;
    int16_t  line_gap;
    uint16_t num_glyphs;
    uint16_t num_hmetrics;
    int16_t  index_to_loc_format; // 0 = short (16-bit/2), 1 = long (32-bit)
    bool     loaded;

    // Pre-allocated glyph cache (zero heap allocations on hot paths)
    struct ga_ttf_glyph cache[GA_TTF_CACHE_SLOTS];
    uint8_t            *alpha_pool;
    uint32_t            pool_used;
    uint32_t            use_clock;
};

// Initialize from TTF bytes (if copy_data=true, allocates internal copy once at startup).
bool ga_ttf_init(struct ga_ttf_font *f, const uint8_t *ttf_bytes, size_t len, bool copy_data);
void ga_ttf_destroy(struct ga_ttf_font *f);

// Vertical metrics in pixels at given pixel height.
void ga_ttf_vmetrics(const struct ga_ttf_font *f, float px_size,
                     float *out_ascent, float *out_descent, float *out_line_gap);

// Fetch/rasterize a single Unicode codepoint into the pre-allocated alpha cache.
const struct ga_ttf_glyph *ga_ttf_get_glyph(struct ga_ttf_font *f, uint32_t codepoint, float px_size);

// Measure UTF-8 string width in pixels.
float ga_ttf_measure_utf8(struct ga_ttf_font *f, const char *utf8, float px_size);

// Draw anti-aliased UTF-8 text into RGBA8888 framebuffer (little-endian R,G,B,A).
// x is left (align=0), center (align=1), or right (align=2); baseline_y is text baseline.
void ga_ttf_draw_utf8(struct ga_ttf_font *f,
                      uint32_t *fb, uint32_t fb_w, uint32_t fb_h, uint32_t stride_px,
                      float x, float baseline_y, float px_size,
                      uint32_t rgba, int align, float max_width,
                      const char *utf8);

// Draw with soft drop shadow (matching Home icon labels).
void ga_ttf_draw_utf8_shadow(struct ga_ttf_font *f,
                             uint32_t *fb, uint32_t fb_w, uint32_t fb_h, uint32_t stride_px,
                             float x, float baseline_y, float px_size,
                             uint32_t rgba, uint32_t shadow_rgba, float shadow_dy,
                             int align, float max_width,
                             const char *utf8);
