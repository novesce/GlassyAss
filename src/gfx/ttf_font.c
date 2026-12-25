// SPDX-License-Identifier: GPL-3.0-only
// Pure C23 TrueType (.ttf) Parser & Anti-Aliased Scanline Rasterizer for GNU FreeSans.
#include "ttf_font.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

// Big-endian readers
static inline uint16_t be16(const uint8_t *p) {
    return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}
static inline int16_t bes16(const uint8_t *p) {
    return (int16_t)be16(p);
}
static inline uint32_t be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8)  | (uint32_t)p[3];
}

static uint32_t find_table(const uint8_t *data, size_t size, const char tag[4]) {
    if (size < 12u) return 0u;
    uint16_t num_tables = be16(data + 4u);
    if (12u + (size_t)num_tables * 16u > size) return 0u;
    for (uint16_t i = 0u; i < num_tables; ++i) {
        const uint8_t *rec = data + 12u + (size_t)i * 16u;
        if (rec[0] == (uint8_t)tag[0] && rec[1] == (uint8_t)tag[1] &&
            rec[2] == (uint8_t)tag[2] && rec[3] == (uint8_t)tag[3]) {
            uint32_t off = be32(rec + 8u);
            if ((size_t)off < size) return off;
        }
    }
    return 0u;
}

bool ga_ttf_init(struct ga_ttf_font *f, const uint8_t *ttf_bytes, size_t len, bool copy_data) {
    if (!f || !ttf_bytes || len < 64u) return false;
    memset(f, 0, sizeof(*f));

    if (copy_data) {
        uint8_t *copy = (uint8_t *)malloc(len);
        if (!copy) return false;
        memcpy(copy, ttf_bytes, len);
        f->data = copy;
        f->owns_data = true;
    } else {
        f->data = ttf_bytes;
        f->owns_data = false;
    }
    f->size = len;

    f->off_head = find_table(f->data, len, "head");
    f->off_hhea = find_table(f->data, len, "hhea");
    f->off_hmtx = find_table(f->data, len, "hmtx");
    f->off_maxp = find_table(f->data, len, "maxp");
    f->off_loca = find_table(f->data, len, "loca");
    f->off_glyf = find_table(f->data, len, "glyf");
    f->off_cmap = find_table(f->data, len, "cmap");

    if (!f->off_head || !f->off_hhea || !f->off_hmtx || !f->off_maxp ||
        !f->off_loca || !f->off_glyf || !f->off_cmap) {
        ga_ttf_destroy(f);
        return false;
    }

    if ((size_t)f->off_head + 54u > len || (size_t)f->off_hhea + 36u > len ||
        (size_t)f->off_maxp + 6u > len || (size_t)f->off_cmap + 4u > len) {
        ga_ttf_destroy(f);
        return false;
    }

    f->units_per_em = be16(f->data + f->off_head + 18u);
    f->index_to_loc_format = bes16(f->data + f->off_head + 50u);
    f->ascent   = bes16(f->data + f->off_hhea + 4u);
    f->descent  = bes16(f->data + f->off_hhea + 6u);
    f->line_gap = bes16(f->data + f->off_hhea + 8u);
    f->num_hmetrics = be16(f->data + f->off_hhea + 34u);
    f->num_glyphs   = be16(f->data + f->off_maxp + 4u);
    if (f->units_per_em == 0u || f->num_glyphs == 0u) {
        ga_ttf_destroy(f);
        return false;
    }

    // Locate best Unicode cmap subtable (prefer format 12, then format 4)
    uint16_t num_sub = be16(f->data + f->off_cmap + 2u);
    uint32_t best_sub = 0u;
    uint16_t best_fmt = 0u;
    for (uint16_t i = 0u; i < num_sub; ++i) {
        size_t rec = (size_t)f->off_cmap + 4u + (size_t)i * 8u;
        if (rec + 8u > len) break;
        uint16_t pid = be16(f->data + rec);
        uint16_t eid = be16(f->data + rec + 2u);
        uint32_t sub = f->off_cmap + be32(f->data + rec + 4u);
        if ((size_t)sub + 2u > len) continue;
        uint16_t fmt = be16(f->data + sub);
        if ((pid == 3u && (eid == 1u || eid == 10u)) || pid == 0u) {
            if (fmt == 12u || (fmt == 4u && best_fmt != 12u)) {
                best_sub = sub;
                best_fmt = fmt;
            }
        }
    }
    if (!best_sub) {
        ga_ttf_destroy(f);
        return false;
    }
    f->cmap_subtable = best_sub;
    f->cmap_format = best_fmt;

    f->alpha_pool = (uint8_t *)calloc(1u, GA_TTF_POOL_BYTES);
    if (!f->alpha_pool) {
        ga_ttf_destroy(f);
        return false;
    }
    f->loaded = true;
    return true;
}

void ga_ttf_destroy(struct ga_ttf_font *f) {
    if (!f) return;
    if (f->owns_data && f->data) {
        free((void *)f->data);
    }
    free(f->alpha_pool);
    memset(f, 0, sizeof(*f));
}

void ga_ttf_vmetrics(const struct ga_ttf_font *f, float px_size,
                     float *out_ascent, float *out_descent, float *out_line_gap) {
    if (!f || !f->loaded) {
        if (out_ascent) *out_ascent = px_size * 0.8f;
        if (out_descent) *out_descent = -px_size * 0.2f;
        if (out_line_gap) *out_line_gap = 0.0f;
        return;
    }
    float sc = px_size / (float)f->units_per_em;
    if (out_ascent)   *out_ascent   = (float)f->ascent * sc;
    if (out_descent)  *out_descent  = (float)f->descent * sc;
    if (out_line_gap) *out_line_gap = (float)f->line_gap * sc;
}

static uint16_t ttf_find_glyph_index(const struct ga_ttf_font *f, uint32_t cp) {
    const uint8_t *d = f->data;
    uint32_t sub = f->cmap_subtable;
    if (f->cmap_format == 12u) {
        if ((size_t)sub + 16u > f->size) return 0u;
        uint32_t ngroups = be32(d + sub + 12u);
        uint32_t lo = 0u, hi = ngroups;
        while (lo < hi) {
            uint32_t mid = lo + ((hi - lo) >> 1);
            size_t g = (size_t)sub + 16u + (size_t)mid * 12u;
            if (g + 12u > f->size) return 0u;
            uint32_t start = be32(d + g);
            uint32_t end   = be32(d + g + 4u);
            if (cp < start) hi = mid;
            else if (cp > end) lo = mid + 1u;
            else return (uint16_t)(be32(d + g + 8u) + (cp - start));
        }
        return 0u;
    }
    if (f->cmap_format == 4u && cp <= 0xFFFFu) {
        if ((size_t)sub + 14u > f->size) return 0u;
        uint16_t seg_count = be16(d + sub + 6u) >> 1;
        size_t end_off   = (size_t)sub + 14u;
        size_t start_off = end_off + (size_t)seg_count * 2u + 2u;
        size_t delta_off = start_off + (size_t)seg_count * 2u;
        size_t range_off = delta_off + (size_t)seg_count * 2u;
        if (range_off + (size_t)seg_count * 2u > f->size) return 0u;
        for (uint16_t i = 0u; i < seg_count; ++i) {
            uint16_t end_c = be16(d + end_off + (size_t)i * 2u);
            if (cp > end_c) continue;
            uint16_t start_c = be16(d + start_off + (size_t)i * 2u);
            if (cp < start_c) return 0u;
            uint16_t ro = be16(d + range_off + (size_t)i * 2u);
            int16_t delta = bes16(d + delta_off + (size_t)i * 2u);
            if (ro == 0u) {
                return (uint16_t)((cp + (uint32_t)(uint16_t)delta) & 0xFFFFu);
            }
            size_t gid_addr = range_off + (size_t)i * 2u + (size_t)ro + (size_t)(cp - start_c) * 2u;
            if (gid_addr + 2u > f->size) return 0u;
            uint16_t gid = be16(d + gid_addr);
            if (gid == 0u) return 0u;
            return (uint16_t)((gid + (uint16_t)delta) & 0xFFFFu);
        }
    }
    return 0u;
}

static uint16_t ttf_glyph_advance_units(const struct ga_ttf_font *f, uint16_t gid) {
    uint16_t idx = gid < f->num_hmetrics ? gid : (uint16_t)(f->num_hmetrics - 1u);
    size_t off = (size_t)f->off_hmtx + (size_t)idx * 4u;
    if (off + 2u > f->size) return f->units_per_em / 2u;
    return be16(f->data + off);
}

static int32_t ttf_glyph_offset(const struct ga_ttf_font *f, uint16_t gid) {
    if (gid >= f->num_glyphs) return -1;
    uint32_t g0, g1;
    if (f->index_to_loc_format == 0) {
        size_t o = (size_t)f->off_loca + (size_t)gid * 2u;
        if (o + 4u > f->size) return -1;
        g0 = (uint32_t)be16(f->data + o) * 2u;
        g1 = (uint32_t)be16(f->data + o + 2u) * 2u;
    } else {
        size_t o = (size_t)f->off_loca + (size_t)gid * 4u;
        if (o + 8u > f->size) return -1;
        g0 = be32(f->data + o);
        g1 = be32(f->data + o + 4u);
    }
    if (g0 == g1 || (size_t)f->off_glyf + (size_t)g0 + 10u > f->size) return -1;
    return (int32_t)(f->off_glyf + g0);
}

// ---------------------------------------------------------------------------
// Outline Flattening & Analytical Anti-Aliased Scanline Coverage Rasterizer
// ---------------------------------------------------------------------------
enum {
    GA_TTF_MAX_PTS   = 1024u,
    GA_TTF_MAX_EDGES = 4096u,
};

struct ttf_pt {
    float x, y;
    uint8_t on_curve;
};

struct ttf_edge {
    float x0, y0, x1, y1;
    int8_t dir; // +1 downward, -1 upward
};

struct ttf_shape {
    struct ttf_edge edges[GA_TTF_MAX_EDGES];
    uint32_t        edge_count;
};

static void add_edge(struct ttf_shape *sh, float x0, float y0, float x1, float y1) {
    if (sh->edge_count >= GA_TTF_MAX_EDGES) return;
    if (fabsf(y1 - y0) < 1e-5f) return;
    struct ttf_edge *e = &sh->edges[sh->edge_count++];
    if (y0 < y1) {
        e->x0 = x0; e->y0 = y0; e->x1 = x1; e->y1 = y1; e->dir = 1;
    } else {
        e->x0 = x1; e->y0 = y1; e->x1 = x0; e->y1 = y0; e->dir = -1;
    }
}

static void add_quad(struct ttf_shape *sh, float x0, float y0, float cx, float cy, float x1, float y1, int depth) {
    float mx = 0.25f * x0 + 0.5f * cx + 0.25f * x1;
    float my = 0.25f * y0 + 0.5f * cy + 0.25f * y1;
    float lx = 0.5f * (x0 + x1);
    float ly = 0.5f * (y0 + y1);
    float dx = mx - lx, dy = my - ly;
    if (depth >= 5 || (dx * dx + dy * dy) <= 0.04f) {
        add_edge(sh, x0, y0, x1, y1);
        return;
    }
    float x01 = 0.5f * (x0 + cx), y01 = 0.5f * (y0 + cy);
    float x12 = 0.5f * (cx + x1), y12 = 0.5f * (cy + y1);
    add_quad(sh, x0, y0, x01, y01, mx, my, depth + 1);
    add_quad(sh, mx, my, x12, y12, x1, y1, depth + 1);
}

static void extract_glyph_edges(const struct ga_ttf_font *f, uint16_t gid,
                                float m00, float m01, float m10, float m11,
                                float tx, float ty, int depth,
                                struct ttf_shape *sh) {
    if (depth > 4) return;
    int32_t goff = ttf_glyph_offset(f, gid);
    if (goff < 0) return;

    const uint8_t *p = f->data + (uint32_t)goff;
    const uint8_t *end_data = f->data + f->size;
    int16_t num_contours = bes16(p);

    if (num_contours > 0) {
        if (p + 10u + (size_t)num_contours * 2u + 2u > end_data) return;
        const uint8_t *ep_ptr = p + 10u;
        uint16_t last_pt = be16(ep_ptr + (size_t)(num_contours - 1) * 2u);
        uint32_t npts = (uint32_t)last_pt + 1u;
        if (npts > GA_TTF_MAX_PTS) return;

        uint16_t ins_len = be16(ep_ptr + (size_t)num_contours * 2u);
        const uint8_t *cur = ep_ptr + (size_t)num_contours * 2u + 2u + (size_t)ins_len;
        if (cur >= end_data) return;

        uint8_t flags[GA_TTF_MAX_PTS];
        uint32_t fi = 0u;
        while (fi < npts && cur < end_data) {
            uint8_t fl = *cur++;
            flags[fi++] = fl;
            if ((fl & 8u) != 0u && cur < end_data) {
                uint8_t rep = *cur++;
                while (rep-- > 0u && fi < npts) flags[fi++] = fl;
            }
        }
        if (fi < npts) return;

        struct ttf_pt pts[GA_TTF_MAX_PTS];
        int32_t x = 0;
        for (uint32_t i = 0u; i < npts; ++i) {
            uint8_t fl = flags[i];
            if ((fl & 2u) != 0u) {
                if (cur >= end_data) return;
                int32_t dx = *cur++;
                x += (fl & 16u) ? dx : -dx;
            } else if ((fl & 16u) == 0u) {
                if (cur + 2u > end_data) return;
                x += bes16(cur);
                cur += 2u;
            }
            pts[i].x = (float)x;
            pts[i].on_curve = fl & 1u;
        }
        int32_t y = 0;
        for (uint32_t i = 0u; i < npts; ++i) {
            uint8_t fl = flags[i];
            if ((fl & 4u) != 0u) {
                if (cur >= end_data) return;
                int32_t dy = *cur++;
                y += (fl & 32u) ? dy : -dy;
            } else if ((fl & 32u) == 0u) {
                if (cur + 2u > end_data) return;
                y += bes16(cur);
                cur += 2u;
            }
            float fx = pts[i].x, fy = (float)y;
            pts[i].x = fx * m00 + fy * m01 + tx;
            pts[i].y = -(fx * m10 + fy * m11 + ty); // Flip Y to screen-down
        }

        uint32_t start = 0u;
        for (int16_t c = 0; c < num_contours; ++c) {
            uint32_t end = be16(ep_ptr + (size_t)c * 2u);
            if (end >= npts || end < start) break;
            uint32_t count = end - start + 1u;
            if (count < 2u) { start = end + 1u; continue; }

            // Find contour start point (handle all-off-curve contour cleanly)
            float sx, sy;
            uint32_t idx;
            if (pts[start].on_curve) {
                sx = pts[start].x; sy = pts[start].y;
                idx = 1u;
            } else if (pts[end].on_curve) {
                sx = pts[end].x; sy = pts[end].y;
                idx = 0u;
            } else {
                sx = 0.5f * (pts[start].x + pts[end].x);
                sy = 0.5f * (pts[start].y + pts[end].y);
                idx = 0u;
            }

            float cx = sx, cy = sy;
            bool have_ctrl = false;
            float ctrl_x = 0.0f, ctrl_y = 0.0f;

            for (uint32_t k = 0u; k < count; ++k) {
                const struct ttf_pt *pt = &pts[start + ((idx + k) % count)];
                if (pt->on_curve) {
                    if (have_ctrl) {
                        add_quad(sh, cx, cy, ctrl_x, ctrl_y, pt->x, pt->y, 0);
                        have_ctrl = false;
                    } else {
                        add_edge(sh, cx, cy, pt->x, pt->y);
                    }
                    cx = pt->x; cy = pt->y;
                } else {
                    if (have_ctrl) {
                        float mx = 0.5f * (ctrl_x + pt->x);
                        float my = 0.5f * (ctrl_y + pt->y);
                        add_quad(sh, cx, cy, ctrl_x, ctrl_y, mx, my, 0);
                        cx = mx; cy = my;
                    }
                    ctrl_x = pt->x; ctrl_y = pt->y;
                    have_ctrl = true;
                }
            }
            if (have_ctrl) {
                add_quad(sh, cx, cy, ctrl_x, ctrl_y, sx, sy, 0);
            } else {
                add_edge(sh, cx, cy, sx, sy);
            }
            start = end + 1u;
        }
    } else if (num_contours < 0) {
        // Compound glyph
        const uint8_t *cur = p + 10u;
        bool more = true;
        while (more && cur + 4u <= end_data) {
            uint16_t fl = be16(cur);
            uint16_t sub_gid = be16(cur + 2u);
            cur += 4u;
            float dx = 0.0f, dy = 0.0f;
            if ((fl & 1u) != 0u) { // ARG_1_AND_2_ARE_WORDS
                if (cur + 4u > end_data) break;
                dx = (float)bes16(cur); dy = (float)bes16(cur + 2u);
                cur += 4u;
            } else {
                if (cur + 2u > end_data) break;
                dx = (float)(int8_t)cur[0]; dy = (float)(int8_t)cur[1];
                cur += 2u;
            }
            float a = 1.0f, b = 0.0f, c = 0.0f, d = 1.0f;
            if ((fl & 8u) != 0u) { // WE_HAVE_A_SCALE
                if (cur + 2u > end_data) break;
                a = d = (float)bes16(cur) / 16384.0f; cur += 2u;
            } else if ((fl & 64u) != 0u) { // WE_HAVE_AN_X_AND_Y_SCALE
                if (cur + 4u > end_data) break;
                a = (float)bes16(cur) / 16384.0f;
                d = (float)bes16(cur + 2u) / 16384.0f;
                cur += 4u;
            } else if ((fl & 128u) != 0u) { // WE_HAVE_A_TWO_BY_TWO
                if (cur + 8u > end_data) break;
                a = (float)bes16(cur) / 16384.0f;
                b = (float)bes16(cur + 2u) / 16384.0f;
                c = (float)bes16(cur + 4u) / 16384.0f;
                d = (float)bes16(cur + 6u) / 16384.0f;
                cur += 8u;
            }
            if ((fl & 2u) == 0u) { dx = 0.0f; dy = 0.0f; } // ARGS_ARE_XY_VALUES
            extract_glyph_edges(f, sub_gid,
                                m00 * a + m01 * c, m00 * b + m01 * d,
                                m10 * a + m11 * c, m10 * b + m11 * d,
                                tx + m00 * dx + m01 * dy,
                                ty + m10 * dx + m11 * dy,
                                depth + 1, sh);
            more = (fl & 32u) != 0u;
        }
    }
}

// 4x supersampled horizontal scanline winding rasterizer (crisp, zero artifacts)
static void rasterize_shape(const struct ttf_shape *sh, int32_t x0, int32_t y0,
                            uint16_t w, uint16_t h, uint8_t *out_alpha) {
    memset(out_alpha, 0, (size_t)w * (size_t)h);
    if (sh->edge_count == 0u || w == 0u || h == 0u) return;

    // 4 vertical sub-scanlines per pixel row, analytical horizontal coverage accumulation
    float scan[256];
    uint16_t rw = w < 256u ? w : 256u;

    for (uint16_t py = 0u; py < h; ++py) {
        memset(scan, 0, (size_t)rw * sizeof(float));
        for (int sub = 0; sub < 4; ++sub) {
            float sy = (float)(y0 + (int32_t)py) + ((float)sub + 0.5f) * 0.25f;
            for (uint32_t i = 0u; i < sh->edge_count; ++i) {
                const struct ttf_edge *e = &sh->edges[i];
                if (sy < e->y0 || sy >= e->y1) continue;
                float t = (sy - e->y0) / (e->y1 - e->y0);
                float ix = e->x0 + t * (e->x1 - e->x0) - (float)x0;
                int32_t px = (int32_t)floorf(ix);
                float frac = ix - (float)px;
                float wdir = (float)e->dir * 0.25f;
                if (px < 0) {
                    scan[0] += wdir;
                } else if (px < (int32_t)rw) {
                    scan[px] += wdir * (1.0f - frac);
                    if (px + 1 < (int32_t)rw) {
                        scan[px + 1] += wdir * frac;
                    }
                }
            }
        }
        float acc = 0.0f;
        uint8_t *row = out_alpha + (size_t)py * (size_t)w;
        for (uint16_t px = 0u; px < rw; ++px) {
            acc += scan[px];
            float cov = fabsf(acc);
            if (cov > 1.0f) cov = 1.0f;
            row[px] = (uint8_t)(cov * 255.0f + 0.5f);
        }
    }
}

const struct ga_ttf_glyph *ga_ttf_get_glyph(struct ga_ttf_font *f, uint32_t codepoint, float px_size) {
    if (!f || !f->loaded) return nullptr;
    uint16_t qsize = (uint16_t)(px_size < 6.0f ? 6.0f : (px_size > 128.0f ? 128.0f : floorf(px_size + 0.5f)));
    f->use_clock++;

    // Direct lookup in fixed cache
    uint32_t oldest_idx = 0u;
    uint32_t oldest_clk = UINT32_MAX;
    for (uint32_t i = 0u; i < GA_TTF_CACHE_SLOTS; ++i) {
        if (f->cache[i].valid && f->cache[i].codepoint == codepoint && f->cache[i].px_size == qsize) {
            f->cache[i].last_use = f->use_clock;
            return &f->cache[i];
        }
        if (!f->cache[i].valid) {
            oldest_idx = i;
            oldest_clk = 0u;
        } else if (f->cache[i].last_use < oldest_clk) {
            oldest_clk = f->cache[i].last_use;
            oldest_idx = i;
        }
    }

    uint16_t gid = ttf_find_glyph_index(f, codepoint);
    float scale = (float)qsize / (float)f->units_per_em;
    float adv = (float)ttf_glyph_advance_units(f, gid) * scale;

    struct ttf_shape sh;
    sh.edge_count = 0u;
    extract_glyph_edges(f, gid, scale, 0.0f, 0.0f, scale, 0.0f, 0.0f, 0, &sh);

    struct ga_ttf_glyph *g = &f->cache[oldest_idx];
    g->codepoint = codepoint;
    g->px_size = qsize;
    g->advance = adv;
    g->last_use = f->use_clock;
    g->valid = true;

    if (sh.edge_count == 0u) {
        g->w = 0u; g->h = 0u; g->xoff = 0; g->yoff = 0; g->pool_offset = 0u;
        return g;
    }

    float minx = 1e9f, miny = 1e9f, maxx = -1e9f, maxy = -1e9f;
    for (uint32_t i = 0u; i < sh.edge_count; ++i) {
        const struct ttf_edge *e = &sh.edges[i];
        if (e->x0 < minx) minx = e->x0;
        if (e->x1 < minx) minx = e->x1;
        if (e->x0 > maxx) maxx = e->x0;
        if (e->x1 > maxx) maxx = e->x1;
        if (e->y0 < miny) miny = e->y0;
        if (e->y1 < miny) miny = e->y1;
        if (e->y0 > maxy) maxy = e->y0;
        if (e->y1 > maxy) maxy = e->y1;
    }

    int32_t ix0 = (int32_t)floorf(minx) - 1;
    int32_t iy0 = (int32_t)floorf(miny) - 1;
    int32_t ix1 = (int32_t)ceilf(maxx) + 1;
    int32_t iy1 = (int32_t)ceilf(maxy) + 1;
    int32_t gw = ix1 - ix0;
    int32_t gh = iy1 - iy0;
    if (gw <= 0 || gh <= 0 || gw > 192 || gh > 192) {
        g->w = 0u; g->h = 0u; g->xoff = 0; g->yoff = 0; g->pool_offset = 0u;
        return g;
    }

    uint32_t bytes = (uint32_t)(gw * gh);
    if (f->pool_used + bytes > GA_TTF_POOL_BYTES) {
        // Wrap/reset pool cleanly (zero heap allocation!)
        for (uint32_t i = 0u; i < GA_TTF_CACHE_SLOTS; ++i) f->cache[i].valid = false;
        f->pool_used = 0u;
        g = &f->cache[0];
        g->codepoint = codepoint;
        g->px_size = qsize;
        g->advance = adv;
        g->last_use = f->use_clock;
        g->valid = true;
    }

    g->xoff = (int16_t)ix0;
    g->yoff = (int16_t)iy0;
    g->w = (uint16_t)gw;
    g->h = (uint16_t)gh;
    g->pool_offset = f->pool_used;
    f->pool_used += bytes;

    rasterize_shape(&sh, ix0, iy0, g->w, g->h, f->alpha_pool + g->pool_offset);
    return g;
}

static uint32_t next_utf8(const char **p) {
    const uint8_t *s = (const uint8_t *)(*p);
    if (!s || *s == 0u) return 0u;
    uint8_t c = s[0];
    if (c < 0x80u) { (*p) += 1; return c; }
    if ((c & 0xE0u) == 0xC0u && s[1]) {
        (*p) += 2;
        return ((uint32_t)(c & 0x1Fu) << 6) | (uint32_t)(s[1] & 0x3Fu);
    }
    if ((c & 0xF0u) == 0xE0u && s[1] && s[2]) {
        (*p) += 3;
        return ((uint32_t)(c & 0x0Fu) << 12) | ((uint32_t)(s[1] & 0x3Fu) << 6) | (uint32_t)(s[2] & 0x3Fu);
    }
    if ((c & 0xF8u) == 0xF0u && s[1] && s[2] && s[3]) {
        (*p) += 4;
        return ((uint32_t)(c & 0x07u) << 18) | ((uint32_t)(s[1] & 0x3Fu) << 12) |
               ((uint32_t)(s[2] & 0x3Fu) << 6) | (uint32_t)(s[3] & 0x3Fu);
    }
    (*p) += 1;
    return '?';
}

float ga_ttf_measure_utf8(struct ga_ttf_font *f, const char *utf8, float px_size) {
    if (!f || !f->loaded || !utf8) return 0.0f;
    float w = 0.0f;
    const char *p = utf8;
    uint32_t cp;
    while ((cp = next_utf8(&p)) != 0u) {
        const struct ga_ttf_glyph *g = ga_ttf_get_glyph(f, cp, px_size);
        if (g) w += g->advance;
    }
    return w;
}

static inline void blend_pixel_rgba(uint32_t *dst, uint8_t sr, uint8_t sg, uint8_t sb, uint32_t sa) {
    if (sa == 0u) return;
    if (sa >= 255u) {
        *dst = (uint32_t)sr | ((uint32_t)sg << 8) | ((uint32_t)sb << 16) | (0xFFu << 24);
        return;
    }
    uint32_t d = *dst;
    uint32_t dr = d & 0xFFu;
    uint32_t dg = (d >> 8) & 0xFFu;
    uint32_t db = (d >> 16) & 0xFFu;
    uint32_t da = (d >> 24) & 0xFFu;
    uint32_t inv = 255u - sa;
    uint32_t rr = (sr * sa + dr * inv + 127u) / 255u;
    uint32_t rg = (sg * sa + dg * inv + 127u) / 255u;
    uint32_t rb = (sb * sa + db * inv + 127u) / 255u;
    uint32_t ra = sa + (da * inv + 127u) / 255u;
    *dst = rr | (rg << 8) | (rb << 16) | (ra << 24);
}

void ga_ttf_draw_utf8(struct ga_ttf_font *f,
                      uint32_t *fb, uint32_t fb_w, uint32_t fb_h, uint32_t stride_px,
                      float x, float baseline_y, float px_size,
                      uint32_t rgba, int align, float max_width,
                      const char *utf8) {
    if (!f || !f->loaded || !fb || !utf8 || !utf8[0]) return;

    char truncated[128];
    const char *text = utf8;
    float total_w = ga_ttf_measure_utf8(f, utf8, px_size);

    if (max_width > 0.0f && total_w > max_width) {
        float ell_w = ga_ttf_measure_utf8(f, "...", px_size);
        float limit = max_width - ell_w;
        float acc = 0.0f;
        size_t out_n = 0u;
        const char *p = utf8;
        while (*p && out_n + 4u < sizeof(truncated)) {
            const char *prev = p;
            uint32_t cp = next_utf8(&p);
            const struct ga_ttf_glyph *g = ga_ttf_get_glyph(f, cp, px_size);
            float adv = g ? g->advance : 0.0f;
            if (acc + adv > limit && out_n > 0u) break;
            size_t clen = (size_t)(p - prev);
            if (out_n + clen + 4u >= sizeof(truncated)) break;
            memcpy(truncated + out_n, prev, clen);
            out_n += clen;
            acc += adv;
        }
        memcpy(truncated + out_n, "...", 4u);
        text = truncated;
        total_w = acc + ell_w;
    }

    float pen_x = x;
    if (align == 1) pen_x -= total_w * 0.5f;
    else if (align == 2) pen_x -= total_w;

    uint8_t sr = (uint8_t)(rgba & 0xFFu);
    uint8_t sg = (uint8_t)((rgba >> 8) & 0xFFu);
    uint8_t sb = (uint8_t)((rgba >> 16) & 0xFFu);
    uint32_t ca = (rgba >> 24) & 0xFFu;

    const char *p = text;
    uint32_t cp;
    while ((cp = next_utf8(&p)) != 0u) {
        const struct ga_ttf_glyph *g = ga_ttf_get_glyph(f, cp, px_size);
        if (!g) continue;
        if (g->w > 0u && g->h > 0u) {
            int32_t gx0 = (int32_t)floorf(pen_x + 0.5f) + (int32_t)g->xoff;
            int32_t gy0 = (int32_t)floorf(baseline_y + 0.5f) + (int32_t)g->yoff;
            const uint8_t *alpha = f->alpha_pool + g->pool_offset;
            for (uint16_t row = 0u; row < g->h; ++row) {
                int32_t dy = gy0 + (int32_t)row;
                if (dy < 0 || dy >= (int32_t)fb_h) continue;
                uint32_t *dst_row = fb + (size_t)dy * (size_t)stride_px;
                const uint8_t *src_row = alpha + (size_t)row * (size_t)g->w;
                for (uint16_t col = 0u; col < g->w; ++col) {
                    int32_t dx = gx0 + (int32_t)col;
                    if (dx < 0 || dx >= (int32_t)fb_w) continue;
                    uint32_t a = ((uint32_t)src_row[col] * ca + 127u) / 255u;
                    if (a > 0u) blend_pixel_rgba(&dst_row[dx], sr, sg, sb, a);
                }
            }
        }
        pen_x += g->advance;
    }
}

void ga_ttf_draw_utf8_shadow(struct ga_ttf_font *f,
                             uint32_t *fb, uint32_t fb_w, uint32_t fb_h, uint32_t stride_px,
                             float x, float baseline_y, float px_size,
                             uint32_t rgba, uint32_t shadow_rgba, float shadow_dy,
                             int align, float max_width,
                             const char *utf8) {
    if ((shadow_rgba >> 24) > 0u) {
        ga_ttf_draw_utf8(f, fb, fb_w, fb_h, stride_px,
                         x, baseline_y + shadow_dy, px_size,
                         shadow_rgba, align, max_width, utf8);
    }
    ga_ttf_draw_utf8(f, fb, fb_w, fb_h, stride_px,
                     x, baseline_y, px_size,
                     rgba, align, max_width, utf8);
}
