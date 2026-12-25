// SPDX-License-Identifier: GPL-3.0-only
// Pure C23 Full-Screen UI Compositor (Zero Hot-Path Allocations).
#include "ui_renderer.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static const float GA_PI_F = 3.14159265f;

// ---------------------------------------------------------------------------
// Draw List Helpers (Zero Allocations)
// ---------------------------------------------------------------------------

void ga_draw_list_reset(struct ga_draw_list *list, uint32_t w, uint32_t h) {
    if (!list) return;
    list->quad_count = 0u;
    list->text_used = 0u;
    list->screen_w = w;
    list->screen_h = h;
    list->dropped_quads = 0u;
}

static inline struct ga_draw_quad *ga_push_quad(struct ga_draw_list *list) {
    if (!list || list->quad_count >= GA_UI_MAX_QUADS) {
        if (list) list->dropped_quads++;
        return nullptr;
    }
    struct ga_draw_quad *q = &list->quads[list->quad_count++];
    memset(q, 0, sizeof(*q));
    return q;
}

static inline void ga_emit_rect(struct ga_draw_list *list,
                                float x, float y, float w, float h,
                                uint32_t color, uint32_t color2,
                                float radius, uint32_t flags) {
    struct ga_draw_quad *q = ga_push_quad(list);
    if (!q) return;
    q->x = x; q->y = y; q->w = w; q->h = h;
    q->color = color;
    q->color2 = color2;
    q->radius = radius;
    q->kind = GA_QUAD_RECT;
    q->flags = flags;
}

static inline void ga_emit_glass(struct ga_draw_list *list,
                                 const struct ga_ui_snapshot *snap,
                                 float x, float y, float w, float h,
                                 uint32_t tint, float radius, uint32_t flags) {
    struct ga_draw_quad *q = ga_push_quad(list);
    if (!q) return;
    q->x = x; q->y = y; q->w = w; q->h = h;
    q->color = tint;
    q->color2 = snap->dark_mode ? ga_rgba(255, 255, 255, 96) : ga_rgba(255, 255, 255, 168);
    q->radius = radius;
    q->blur_strength = snap->surface_mode == GA_SURFACE_FAST ? 0.0f : snap->glass_blur;
    q->kind = GA_QUAD_GLASS;
    q->surface_mode = (uint8_t)snap->surface_mode;
    q->flags = flags | GA_QFLAG_RIM;
}

static inline void ga_emit_circle(struct ga_draw_list *list,
                                  float cx, float cy, float diameter,
                                  uint32_t color, float stroke_w, uint32_t flags) {
    struct ga_draw_quad *q = ga_push_quad(list);
    if (!q) return;
    q->x = cx - diameter * 0.5f;
    q->y = cy - diameter * 0.5f;
    q->w = diameter;
    q->h = diameter;
    q->color = color;
    q->radius = stroke_w;
    q->kind = GA_QUAD_CIRCLE;
    q->flags = flags;
}

static inline void ga_emit_line(struct ga_draw_list *list,
                                float x1, float y1, float x2, float y2,
                                float thickness, uint32_t color) {
    struct ga_draw_quad *q = ga_push_quad(list);
    if (!q) return;
    q->x = x1; q->y = y1; q->w = x2; q->h = y2;
    q->radius = thickness;
    q->color = color;
    q->kind = GA_QUAD_LINE;
}

static inline void ga_emit_text(struct ga_draw_list *list,
                                float x, float y, float w, float h,
                                const char *str, uint32_t color,
                                float font_px, uint32_t flags) {
    if (!list || !str || str[0] == '\0') return;
    size_t len = strlen(str);
    if (len > 120u) len = 120u;
    if (list->text_used + len + 1u > GA_UI_TEXT_POOL_BYTES) return;

    struct ga_draw_quad *q = ga_push_quad(list);
    if (!q) return;
    uint32_t off = list->text_used;
    memcpy(list->text_pool + off, str, len);
    list->text_pool[off + len] = '\0';
    list->text_used += (uint32_t)(len + 1u);

    q->x = x; q->y = y; q->w = w; q->h = h;
    q->color = color;
    q->radius = font_px;
    q->text_offset = off;
    q->text_len = (uint16_t)len;
    q->kind = GA_QUAD_TEXT;
    q->flags = flags;
}

static inline void ga_emit_icon_tile(struct ga_draw_list *list,
                                     const struct ga_ui_snapshot *snap,
                                     const struct ga_ui_icon_item *item,
                                     float x, float y, float icon_sz,
                                     bool show_label, bool edit_mode,
                                     float alpha_scale) {
    uint8_t a = (uint8_t)(255.0f * (alpha_scale < 0.0f ? 0.0f : (alpha_scale > 1.0f ? 1.0f : alpha_scale)));
    float rad = icon_sz * 0.24f;

    struct ga_draw_quad *q = ga_push_quad(list);
    if (q) {
        q->x = x; q->y = y; q->w = icon_sz; q->h = icon_sz;
        q->radius = rad;
        q->kind = item->has_atlas_uv ? GA_QUAD_ICON : GA_QUAD_RECT;
        q->u0 = item->u0; q->v0 = item->v0; q->u1 = item->u1; q->v1 = item->v1;
        uint32_t base = item->accent_color ? item->accent_color : ga_rgba(74, 144, 226, 255);
        q->color = (base & 0x00FFFFFFu) | ((uint32_t)a << 24);
        q->color2 = ga_rgba(255, 255, 255, (uint8_t)(a / 2u));
        q->flags = GA_QFLAG_SQUIRCLE | GA_QFLAG_RIM | (edit_mode ? GA_QFLAG_EDIT_WIGGLE : 0u);
    }

    // Folder mini 2x2 preview inside folder tile
    if (item->is_folder) {
        float mini = icon_sz * 0.28f;
        float gap = icon_sz * 0.08f;
        float ox = x + (icon_sz - (mini * 2.0f + gap)) * 0.5f;
        float oy = y + (icon_sz - (mini * 2.0f + gap)) * 0.5f;
        uint32_t cols[4] = {
            ga_rgba(255, 108, 108, a), ga_rgba(92, 200, 140, a),
            ga_rgba(92, 168, 255, a),  ga_rgba(250, 198, 72, a),
        };
        for (int i = 0; i < 4; ++i) {
            ga_emit_rect(list, ox + (float)(i & 1) * (mini + gap),
                         oy + (float)(i >> 1) * (mini + gap),
                         mini, mini, cols[i], cols[i], mini * 0.24f, GA_QFLAG_SQUIRCLE);
        }
    }

    // Notification badge (top-right)
    if (item->badge_count > 0u) {
        float bd = icon_sz * 0.30f;
        float bx = x + icon_sz - bd * 0.25f;
        float by = y + bd * 0.25f;
        ga_emit_circle(list, bx, by, bd, ga_rgba(235, 64, 52, a), 0.0f, 0u);
        char btxt[8];
        if (item->badge_count > 99u) {
            snprintf(btxt, sizeof(btxt), "99");
        } else {
            snprintf(btxt, sizeof(btxt), "%u", item->badge_count);
        }
        ga_emit_text(list, bx - bd * 0.5f, by - bd * 0.45f, bd, bd, btxt,
                     ga_rgba(255, 255, 255, a), bd * 0.55f, GA_QFLAG_ALIGN_CENTER);
    }

    // Work-profile badge (bottom-right)
    if (item->is_work_profile) {
        float wd = icon_sz * 0.26f;
        ga_emit_circle(list, x + icon_sz - wd * 0.25f, y + icon_sz - wd * 0.25f,
                       wd, ga_rgba(52, 120, 246, a), 0.0f, GA_QFLAG_WORK_BADGE);
        ga_emit_text(list, x + icon_sz - wd * 0.75f, y + icon_sz - wd * 0.72f, wd, wd,
                     "W", ga_rgba(255, 255, 255, a), wd * 0.55f, GA_QFLAG_ALIGN_CENTER);
    }

    // Edit-mode minus badge (top-left)
    if (edit_mode) {
        float md = icon_sz * 0.28f;
        ga_emit_circle(list, x + md * 0.2f, y + md * 0.2f, md, ga_rgba(220, 224, 232, 235), 0.0f, 0u);
        ga_emit_line(list, x - md * 0.05f, y + md * 0.2f, x + md * 0.45f, y + md * 0.2f,
                     2.0f * snap->density, ga_rgba(40, 44, 52, 255));
    }

    // Label beneath icon
    if (show_label && item->label[0] != '\0') {
        float dp = snap->density > 0.5f ? snap->density : 1.0f;
        float fh = 12.0f * dp;
        ga_emit_text(list, x - icon_sz * 0.15f, y + icon_sz + 4.0f * dp,
                     icon_sz * 1.3f, fh + 4.0f * dp, item->label,
                     ga_rgba(255, 255, 255, a), fh, GA_QFLAG_ALIGN_CENTER);
    }
}

static void ga_emit_wallpaper(struct ga_draw_list *list, const struct ga_ui_snapshot *snap) {
    uint32_t top = snap->wallpaper_top ? snap->wallpaper_top : ga_rgba(20, 32, 68, 255);
    uint32_t bot = snap->wallpaper_bottom ? snap->wallpaper_bottom : ga_rgba(58, 92, 156, 255);
    ga_emit_rect(list, 0.0f, 0.0f, (float)snap->width, (float)snap->height,
                 top, bot, 0.0f, GA_QFLAG_GRADIENT_V);
}

// ---------------------------------------------------------------------------
// Built-in Widgets (Analog Clock, Month Calendar, Photo, Hosted AppWidget)
// ---------------------------------------------------------------------------

static void ga_emit_clock_widget(struct ga_draw_list *list,
                                 const struct ga_ui_snapshot *snap,
                                 float x, float y, float w, float h) {
    float dp = snap->density > 0.5f ? snap->density : 1.0f;
    ga_emit_glass(list, snap, x, y, w, h, snap->glass_tint, 22.0f * dp, GA_QFLAG_SQUIRCLE);

    float diam = (w < h ? w : h) * 0.78f;
    float cx = x + w * 0.5f;
    float cy = y + h * 0.5f;
    float r = diam * 0.5f;

    // Analog dial face
    ga_emit_circle(list, cx, cy, diam, ga_rgba(248, 250, 255, 235), 0.0f, 0u);
    ga_emit_circle(list, cx, cy, diam, ga_rgba(180, 190, 210, 200), 1.5f * dp, GA_QFLAG_STROKE_ONLY);

    // 12 hour tick marks
    for (int i = 0; i < 12; ++i) {
        float ang = (float)i * (GA_PI_F / 6.0f) - GA_PI_F * 0.5f;
        float r0 = (i % 3 == 0) ? r * 0.74f : r * 0.82f;
        float r1 = r * 0.90f;
        ga_emit_line(list,
                     cx + cosf(ang) * r0, cy + sinf(ang) * r0,
                     cx + cosf(ang) * r1, cy + sinf(ang) * r1,
                     (i % 3 == 0 ? 2.4f : 1.3f) * dp,
                     ga_rgba(32, 36, 44, 230));
    }

    // Hour, minute, second hands
    float sec = (float)(snap->clock_sec % 60u);
    float min = (float)(snap->clock_min % 60u) + sec / 60.0f;
    float hr  = (float)(snap->clock_hour % 12u) + min / 60.0f;

    float hr_a  = hr * (GA_PI_F / 6.0f) - GA_PI_F * 0.5f;
    float min_a = min * (GA_PI_F / 30.0f) - GA_PI_F * 0.5f;
    float sec_a = sec * (GA_PI_F / 30.0f) - GA_PI_F * 0.5f;

    ga_emit_line(list, cx, cy, cx + cosf(hr_a) * r * 0.48f, cy + sinf(hr_a) * r * 0.48f,
                 3.6f * dp, ga_rgba(24, 28, 36, 255));
    ga_emit_line(list, cx, cy, cx + cosf(min_a) * r * 0.70f, cy + sinf(min_a) * r * 0.70f,
                 2.4f * dp, ga_rgba(32, 36, 44, 255));
    ga_emit_line(list, cx, cy, cx + cosf(sec_a) * r * 0.78f, cy + sinf(sec_a) * r * 0.78f,
                 1.4f * dp, ga_rgba(235, 72, 48, 255));
    ga_emit_circle(list, cx, cy, 6.0f * dp, ga_rgba(235, 72, 48, 255), 0.0f, 0u);
}

static void ga_emit_calendar_widget(struct ga_draw_list *list,
                                    const struct ga_ui_snapshot *snap,
                                    float x, float y, float w, float h) {
    static const char *const k_months[12] = {
        "JAN","FEB","MAR","APR","MAY","JUN","JUL","AUG","SEP","OCT","NOV","DEC"
    };
    static const char *const k_wk[7] = {"S","M","T","W","T","F","S"};

    float dp = snap->density > 0.5f ? snap->density : 1.0f;
    ga_emit_glass(list, snap, x, y, w, h, snap->glass_tint, 22.0f * dp, GA_QFLAG_SQUIRCLE);

    uint8_t m = (snap->cal_month >= 1u && snap->cal_month <= 12u) ? snap->cal_month : 1u;
    uint8_t days = (snap->cal_days_in_month >= 28u && snap->cal_days_in_month <= 31u) ? snap->cal_days_in_month : 31u;
    uint8_t first_wd = snap->cal_first_weekday % 7u;
    uint8_t today = (snap->cal_day >= 1u && snap->cal_day <= days) ? snap->cal_day : 1u;

    char hdr[24];
    snprintf(hdr, sizeof(hdr), "%s %u", k_months[m - 1u], (unsigned)(snap->cal_year ? snap->cal_year : 2026u));
    float pad = 10.0f * dp;
    ga_emit_text(list, x + pad, y + pad * 0.8f, w - pad * 2.0f, 16.0f * dp,
                 hdr, ga_rgba(255, 92, 82, 255), 13.0f * dp, 0u);

    float gw = (w - pad * 2.0f) / 7.0f;
    float top_y = y + pad + 18.0f * dp;
    float rh = (h - (top_y - y) - pad) / 7.0f;

    for (int i = 0; i < 7; ++i) {
        ga_emit_text(list, x + pad + (float)i * gw, top_y, gw, rh,
                     k_wk[i], ga_rgba(210, 220, 235, 200), 9.0f * dp, GA_QFLAG_ALIGN_CENTER);
    }

    for (uint8_t d = 1u; d <= days; ++d) {
        uint8_t idx = (uint8_t)(first_wd + d - 1u);
        uint8_t col = idx % 7u;
        uint8_t row = 1u + idx / 7u;
        if (row >= 7u) break;
        float dx = x + pad + (float)col * gw;
        float dy = top_y + (float)row * rh;
        if (d == today) {
            float cd = (gw < rh ? gw : rh) * 0.92f;
            ga_emit_circle(list, dx + gw * 0.5f, dy + rh * 0.45f, cd,
                           ga_rgba(235, 72, 64, 255), 0.0f, 0u);
        }
        char dbuf[4];
        snprintf(dbuf, sizeof(dbuf), "%u", (unsigned)d);
        ga_emit_text(list, dx, dy, gw, rh, dbuf, ga_rgba(255, 255, 255, 245),
                     9.0f * dp, GA_QFLAG_ALIGN_CENTER);
    }
}

static void ga_emit_widget(struct ga_draw_list *list,
                           const struct ga_ui_snapshot *snap,
                           const struct ga_ui_widget_slot *ws,
                           float gx, float gy, float cell_w, float cell_h) {
    if (ws->kind == 0u || ws->span_x == 0u || ws->span_y == 0u) return;
    float dp = snap->density > 0.5f ? snap->density : 1.0f;
    float pad = 5.0f * dp;
    float wx = gx + (float)ws->col * cell_w + pad;
    float wy = gy + (float)ws->row * cell_h + pad;
    float ww = (float)ws->span_x * cell_w - pad * 2.0f;
    float wh = (float)ws->span_y * cell_h - pad * 2.0f;

    switch (ws->kind) {
    case 1u:
        ga_emit_clock_widget(list, snap, wx, wy, ww, wh);
        break;
    case 2u:
        ga_emit_calendar_widget(list, snap, wx, wy, ww, wh);
        break;
    case 3u: // Photo widget
        ga_emit_glass(list, snap, wx, wy, ww, wh, ga_rgba(40, 80, 120, 210), 22.0f * dp, GA_QFLAG_SQUIRCLE);
        ga_emit_rect(list, wx + 4.0f * dp, wy + 4.0f * dp, ww - 8.0f * dp, wh - 8.0f * dp,
                     ga_rgba(88, 152, 210, 235), ga_rgba(42, 74, 130, 235), 18.0f * dp,
                     GA_QFLAG_SQUIRCLE | GA_QFLAG_GRADIENT_V);
        ga_emit_text(list, wx + 12.0f * dp, wy + wh - 24.0f * dp, ww - 24.0f * dp, 18.0f * dp,
                     ws->title[0] ? ws->title : "Photos", ga_rgba(255, 255, 255, 235), 12.0f * dp, 0u);
        break;
    case 4u: { // Hosted Android AppWidget
        ga_emit_glass(list, snap, wx, wy, ww, wh, snap->glass_tint, 22.0f * dp, GA_QFLAG_SQUIRCLE);
        struct ga_draw_quad *q = ga_push_quad(list);
        if (q) {
            q->x = wx + 2.0f * dp; q->y = wy + 2.0f * dp;
            q->w = ww - 4.0f * dp; q->h = wh - 4.0f * dp;
            q->u0 = 0.0f; q->v0 = 0.0f; q->u1 = 1.0f; q->v1 = 1.0f;
            q->color = ga_rgba(255, 255, 255, 255);
            q->radius = 20.0f * dp;
            q->kind = GA_QUAD_WIDGET_TEX;
            q->tex_id = ws->tex_id ? ws->tex_id : 1u;
            q->flags = GA_QFLAG_SQUIRCLE;
        }
        break;
    }
    default:
        break;
    }
}

// ---------------------------------------------------------------------------
// Screen Builders (All 12 Launcher Screens + Overlays)
// ---------------------------------------------------------------------------

static void ga_build_home(const struct ga_ui_snapshot *snap, struct ga_draw_list *list) {
    float w = (float)snap->width;
    float h = (float)snap->height;
    float dp = snap->density > 0.5f ? snap->density : 1.0f;
    uint8_t cols = snap->grid_cols >= 3u ? snap->grid_cols : 4u;
    uint8_t rows = snap->grid_rows >= 4u ? snap->grid_rows : 6u;

    ga_emit_wallpaper(list, snap);

    float side_pad = 16.0f * dp + (float)snap->inset_left;
    float top_y = (float)snap->inset_top + 14.0f * dp;
    float dock_h = 82.0f * dp;
    float dock_y = h - (float)snap->inset_bottom - dock_h - 10.0f * dp;
    float pill_h = 30.0f * dp;
    float pill_y = dock_y - pill_h - 12.0f * dp;
    float grid_w = w - side_pad * 2.0f;
    float grid_h = pill_y - top_y - 8.0f * dp;
    if (grid_h < 120.0f * dp) grid_h = 120.0f * dp;

    float cell_w = grid_w / (float)cols;
    float cell_h = grid_h / (float)rows;
    float icon_sz = (cell_w < cell_h ? cell_w : cell_h) * 0.62f;

    // Horizontal page offset for smooth scrolling
    float page_offset_x = ((float)snap->current_page - snap->page_scroll) * w;

    // Built-in & hosted widgets on page 0
    if (snap->current_page == 0u || fabsf(snap->page_scroll) < 0.95f) {
        for (int i = 0; i < 2; ++i) {
            ga_emit_widget(list, snap, &snap->widgets[i], side_pad + page_offset_x, top_y, cell_w, cell_h);
        }
    }

    // Drop target highlight during drag
    if (snap->dragging && snap->drop_target_slot >= 0) {
        uint32_t dslot = (uint32_t)snap->drop_target_slot;
        uint32_t dc = dslot % cols;
        uint32_t dr = (dslot / cols) % rows;
        float dx = side_pad + (float)dc * cell_w + (cell_w - icon_sz) * 0.5f;
        float dy = top_y + (float)dr * cell_h + 6.0f * dp;
        ga_emit_glass(list, snap, dx - 4.0f * dp, dy - 4.0f * dp,
                      icon_sz + 8.0f * dp, icon_sz + 8.0f * dp,
                      ga_rgba(255, 255, 255, 72), icon_sz * 0.26f, GA_QFLAG_SQUIRCLE);
    }

    // Locate spotlight dim scrim
    if (snap->locate_icon_idx >= 0) {
        ga_emit_rect(list, 0.0f, 0.0f, w, h, ga_rgba(0, 0, 0, 128), ga_rgba(0, 0, 0, 128), 0.0f, 0u);
    }

    // Paged Home Icons
    uint32_t per_page = (uint32_t)cols * (uint32_t)rows;
    for (uint16_t i = 0; i < snap->home_icon_count; ++i) {
        const struct ga_ui_icon_item *it = &snap->home_icons[i];
        if (snap->dragging && (int32_t)i == snap->drag_icon_idx) continue;

        float px_off = ((float)it->page - snap->page_scroll) * w;
        if (px_off < -w || px_off > w) continue;

        uint32_t slot = it->slot % per_page;
        uint32_t c = slot % cols;
        uint32_t r = slot / cols;
        float ix = side_pad + px_off + (float)c * cell_w + (cell_w - icon_sz) * 0.5f;
        float iy = top_y + (float)r * cell_h + 6.0f * dp;

        bool is_located = ((int32_t)i == snap->locate_icon_idx);
        if (is_located) {
            float ring = icon_sz * (1.28f + 0.14f * snap->locate_pulse);
            ga_emit_circle(list, ix + icon_sz * 0.5f, iy + icon_sz * 0.5f, ring,
                           ga_rgba(255, 255, 255, 210), 3.0f * dp, GA_QFLAG_STROKE_ONLY);
        }
        ga_emit_icon_tile(list, snap, it, ix, iy, icon_sz, true, snap->edit_mode,
                          (snap->locate_icon_idx >= 0 && !is_located) ? 0.35f : 1.0f);
    }

    // Search Pill & Page Indicator Dots
    float pill_w = 104.0f * dp;
    float pill_x = (w - pill_w) * 0.5f;
    ga_emit_glass(list, snap, pill_x, pill_y, pill_w, pill_h, snap->glass_tint, pill_h * 0.5f, 0u);
    if (snap->dots_alpha < 0.5f) {
        ga_emit_text(list, pill_x, pill_y + 7.0f * dp, pill_w, 16.0f * dp,
                     "Search", ga_rgba(255, 255, 255, 235), 12.0f * dp, GA_QFLAG_ALIGN_CENTER);
    } else {
        uint16_t pages = snap->page_count > 0u ? snap->page_count : 1u;
        uint16_t vis = pages > 5u ? 5u : pages;
        float dot_d = 6.5f * dp;
        float dot_gap = 12.0f * dp;
        float start_x = w * 0.5f - (float)(vis - 1u) * dot_gap * 0.5f;
        for (uint16_t p = 0; p < vis; ++p) {
            bool active = (p == (snap->current_page % vis));
            ga_emit_circle(list, start_x + (float)p * dot_gap, pill_y + pill_h * 0.5f,
                           active ? dot_d * 1.25f : dot_d,
                           active ? ga_rgba(255, 255, 255, 255) : ga_rgba(255, 255, 255, 115),
                           0.0f, 0u);
        }
    }

    // Dock Glass Tray & Pinned Icons
    float dock_w = grid_w;
    ga_emit_glass(list, snap, side_pad, dock_y, dock_w, dock_h, snap->glass_tint, 26.0f * dp, GA_QFLAG_SQUIRCLE);
    uint8_t dcnt = snap->dock_count > GA_MAX_DOCK_PINS ? GA_MAX_DOCK_PINS : snap->dock_count;
    if (dcnt > 0u) {
        float dslot_w = dock_w / (float)dcnt;
        float dicon = icon_sz * 0.96f;
        for (uint8_t i = 0; i < dcnt; ++i) {
            float dx = side_pad + (float)i * dslot_w + (dslot_w - dicon) * 0.5f;
            float dy = dock_y + (dock_h - dicon) * 0.5f;
            ga_emit_icon_tile(list, snap, &snap->dock_icons[i], dx, dy, dicon, false, snap->edit_mode, 1.0f);
        }
    }

    // Drag ghost lifted on top
    if (snap->dragging && snap->drag_icon_idx >= 0 && snap->drag_icon_idx < snap->home_icon_count) {
        float ghost_sz = icon_sz * 1.14f;
        ga_emit_icon_tile(list, snap, &snap->home_icons[snap->drag_icon_idx],
                          snap->drag_x - ghost_sz * 0.5f, snap->drag_y - ghost_sz * 0.5f,
                          ghost_sz, false, false, 0.92f);
    }
}

static void ga_build_folder(const struct ga_ui_snapshot *snap, struct ga_draw_list *list) {
    ga_build_home(snap, list);
    float w = (float)snap->width;
    float h = (float)snap->height;
    float dp = snap->density > 0.5f ? snap->density : 1.0f;

    // Blurred scrim backdrop
    ga_emit_glass(list, snap, 0.0f, 0.0f, w, h, ga_rgba(12, 16, 26, 150), 0.0f, 0u);

    float box_w = w * 0.84f;
    float box_h = box_w * 1.05f;
    if (box_h > h * 0.62f) box_h = h * 0.62f;
    float bx = (w - box_w) * 0.5f;
    float by = (h - box_h) * 0.5f;

    ga_emit_text(list, bx, by - 44.0f * dp, box_w, 32.0f * dp,
                 snap->folder.title[0] ? snap->folder.title : "Folder",
                 ga_rgba(255, 255, 255, 255), 22.0f * dp, GA_QFLAG_ALIGN_CENTER);

    ga_emit_glass(list, snap, bx, by, box_w, box_h, snap->glass_tint, 30.0f * dp, GA_QFLAG_SQUIRCLE);

    uint8_t dim = (snap->folder.grid_dim == 4u) ? 4u : 3u;
    float pad = 16.0f * dp;
    float cw = (box_w - pad * 2.0f) / (float)dim;
    float ch = (box_h - pad * 2.0f) / (float)dim;
    float isz = (cw < ch ? cw : ch) * 0.62f;

    uint16_t max_vis = (uint16_t)(dim * dim);
    uint16_t cnt = snap->folder.item_count < max_vis ? snap->folder.item_count : max_vis;
    for (uint16_t i = 0; i < cnt; ++i) {
        uint16_t c = i % dim;
        uint16_t r = i / dim;
        float ix = bx + pad + (float)c * cw + (cw - isz) * 0.5f;
        float iy = by + pad + (float)r * ch + 4.0f * dp;
        ga_emit_icon_tile(list, snap, &snap->folder.items[i], ix, iy, isz, true, snap->edit_mode, 1.0f);
    }

    // Folder page dots
    uint16_t pc = snap->folder.page_count > 1u ? snap->folder.page_count : 1u;
    float dot_gap = 12.0f * dp;
    float sx = w * 0.5f - (float)(pc - 1u) * dot_gap * 0.5f;
    for (uint16_t p = 0; p < pc && p < 6u; ++p) {
        ga_emit_circle(list, sx + (float)p * dot_gap, by + box_h + 18.0f * dp,
                       (p == snap->folder.page) ? 7.5f * dp : 5.5f * dp,
                       (p == snap->folder.page) ? ga_rgba(255, 255, 255, 255) : ga_rgba(255, 255, 255, 110),
                       0.0f, 0u);
    }
}

static void ga_build_library(const struct ga_ui_snapshot *snap, struct ga_draw_list *list) {
    float w = (float)snap->width;
    float h = (float)snap->height;
    float dp = snap->density > 0.5f ? snap->density : 1.0f;

    ga_emit_wallpaper(list, snap);
    ga_emit_glass(list, snap, 0.0f, 0.0f, w, h, ga_rgba(14, 18, 28, 120), 0.0f, 0u);

    float pad = 16.0f * dp;
    float rail_w = 20.0f * dp;
    float top_y = (float)snap->inset_top + 12.0f * dp;

    // Top search bar
    float bar_h = 44.0f * dp;
    ga_emit_glass(list, snap, pad, top_y, w - pad * 2.0f - rail_w, bar_h, snap->glass_tint, 18.0f * dp, 0u);
    ga_emit_text(list, pad + 14.0f * dp, top_y + 13.0f * dp, w - pad * 2.0f - rail_w - 28.0f * dp, 18.0f * dp,
                 "App Library", ga_rgba(240, 244, 252, 220), 14.0f * dp, 0u);

    // Category cards (2 columns)
    float cur_y = top_y + bar_h + 14.0f * dp;
    float avail_w = w - pad * 2.0f - rail_w;
    float card_gap = 12.0f * dp;
    float card_w = (avail_w - card_gap) * 0.5f;
    float card_h = card_w * 0.92f;
    uint8_t cats = snap->library_cat_count > 0u ? snap->library_cat_count : 4u;
    if (cats > 6u) cats = 6u;

    for (uint8_t i = 0; i < cats; ++i) {
        float cx = pad + (float)(i & 1u) * (card_w + card_gap);
        float cy = cur_y + (float)(i >> 1u) * (card_h + 26.0f * dp);
        if (cy + card_h > h - (float)snap->inset_bottom - 80.0f * dp) break;

        ga_emit_glass(list, snap, cx, cy, card_w, card_h, snap->glass_tint, 24.0f * dp, GA_QFLAG_SQUIRCLE);
        float qpad = 10.0f * dp;
        float qsz = (card_w - qpad * 3.0f) * 0.5f;
        for (int q = 0; q < 4; ++q) {
            uint32_t col = (i < snap->library_cat_count && snap->library_cats[i].card_colors[q])
                         ? snap->library_cats[i].card_colors[q]
                         : ga_rgba((uint8_t)(80 + q * 40), (uint8_t)(120 + i * 20), 210, 240);
            ga_emit_rect(list, cx + qpad + (float)(q & 1) * (qsz + qpad),
                         cy + qpad + (float)(q >> 1) * (qsz + qpad),
                         qsz, qsz, col, col, qsz * 0.24f, GA_QFLAG_SQUIRCLE);
        }
        const char *cname = (i < snap->library_cat_count && snap->library_cats[i].name[0])
                          ? snap->library_cats[i].name : "Category";
        ga_emit_text(list, cx, cy + card_h + 4.0f * dp, card_w, 16.0f * dp,
                     cname, ga_rgba(255, 255, 255, 235), 11.0f * dp, GA_QFLAG_ALIGN_CENTER);
    }

    // A-Z Index Rail on right edge
    float rail_x = w - rail_w - 4.0f * dp;
    float rail_top = top_y + bar_h + 16.0f * dp;
    float rail_h = h - rail_top - (float)snap->inset_bottom - 16.0f * dp;
    float step = rail_h / 26.0f;
    for (int ch = 0; ch < 26; ++ch) {
        char letter[2] = {(char)('A' + ch), '\0'};
        ga_emit_text(list, rail_x, rail_top + (float)ch * step, rail_w, step,
                     letter, ga_rgba(220, 230, 248, 195), 9.0f * dp, GA_QFLAG_ALIGN_CENTER);
    }
}

static void ga_build_search(const struct ga_ui_snapshot *snap, struct ga_draw_list *list) {
    float w = (float)snap->width;
    float h = (float)snap->height;
    float dp = snap->density > 0.5f ? snap->density : 1.0f;

    ga_emit_wallpaper(list, snap);
    ga_emit_glass(list, snap, 0.0f, 0.0f, w, h, ga_rgba(12, 16, 26, 155), 0.0f, 0u);

    float pad = 16.0f * dp;
    float top_y = (float)snap->inset_top + 14.0f * dp;
    float bar_h = 46.0f * dp;
    float qr_w = 46.0f * dp;

    // Input box + QR scan button
    ga_emit_glass(list, snap, pad, top_y, w - pad * 3.0f - qr_w, bar_h, snap->glass_tint, 18.0f * dp, 0u);
    const char *qtxt = snap->search_query[0] ? snap->search_query : "Search apps, settings...";
    ga_emit_text(list, pad + 14.0f * dp, top_y + 14.0f * dp, w - pad * 3.0f - qr_w - 28.0f * dp, 18.0f * dp,
                 qtxt, snap->search_query[0] ? ga_rgba(255, 255, 255, 255) : ga_rgba(210, 220, 236, 175),
                 14.0f * dp, 0u);

    ga_emit_glass(list, snap, w - pad - qr_w, top_y, qr_w, bar_h, snap->glass_tint, 16.0f * dp, 0u);
    ga_emit_text(list, w - pad - qr_w, top_y + 14.0f * dp, qr_w, 18.0f * dp,
                 "QR", ga_rgba(255, 255, 255, 240), 12.0f * dp, GA_QFLAG_ALIGN_CENTER);

    // Ranked Results List
    float row_y = top_y + bar_h + 14.0f * dp;
    float row_h = 56.0f * dp;
    float max_y = h - (float)snap->inset_bottom - (float)snap->ime_bottom - 12.0f * dp;

    for (uint8_t i = 0; i < snap->search_result_count; ++i) {
        if (row_y + row_h > max_y) break;
        const struct ga_ui_search_result *r = &snap->search_results[i];
        ga_emit_glass(list, snap, pad, row_y, w - pad * 2.0f, row_h - 6.0f * dp, snap->glass_tint, 16.0f * dp, 0u);
        float isz = 36.0f * dp;
        uint32_t col = r->accent_color ? r->accent_color : ga_rgba(84, 152, 238, 255);
        ga_emit_rect(list, pad + 10.0f * dp, row_y + 7.0f * dp, isz, isz, col, col, isz * 0.24f, GA_QFLAG_SQUIRCLE);
        ga_emit_text(list, pad + 56.0f * dp, row_y + 8.0f * dp, w - pad * 2.0f - 128.0f * dp, 18.0f * dp,
                     r->label, ga_rgba(255, 255, 255, 250), 13.0f * dp, 0u);
        if (r->subtitle[0]) {
            ga_emit_text(list, pad + 56.0f * dp, row_y + 28.0f * dp, w - pad * 2.0f - 128.0f * dp, 14.0f * dp,
                         r->subtitle, ga_rgba(200, 212, 230, 185), 10.0f * dp, 0u);
        }
        if (r->can_locate) {
            ga_emit_rect(list, w - pad - 64.0f * dp, row_y + 13.0f * dp, 54.0f * dp, 24.0f * dp,
                         ga_rgba(255, 255, 255, 42), ga_rgba(255, 255, 255, 42), 12.0f * dp, 0u);
            ga_emit_text(list, w - pad - 64.0f * dp, row_y + 18.0f * dp, 54.0f * dp, 14.0f * dp,
                         "Find", ga_rgba(255, 255, 255, 235), 10.0f * dp, GA_QFLAG_ALIGN_CENTER);
        }
        row_y += row_h;
    }
}

static void ga_build_control_center(const struct ga_ui_snapshot *snap, struct ga_draw_list *list) {
    ga_build_home(snap, list);
    float w = (float)snap->width;
    float h = (float)snap->height;
    float dp = snap->density > 0.5f ? snap->density : 1.0f;

    // 3-page glass sheet scrim
    ga_emit_glass(list, snap, 0.0f, 0.0f, w, h, ga_rgba(10, 14, 24, 175), 0.0f, 0u);

    float pad = 18.0f * dp;
    float top_y = (float)snap->inset_top + 16.0f * dp;

    // Edge grab handle + page title (0=Controls, 1=Music, 2=Connectivity)
    static const char *const k_cc_titles[3] = {"Controls", "Media", "Connectivity"};
    uint8_t pg = snap->control_center.page % 3u;
    ga_emit_rect(list, w * 0.5f - 22.0f * dp, top_y, 44.0f * dp, 4.0f * dp,
                 ga_rgba(255, 255, 255, 160), ga_rgba(255, 255, 255, 160), 2.0f * dp, 0u);
    ga_emit_text(list, pad, top_y + 12.0f * dp, w - pad * 2.0f, 22.0f * dp,
                 k_cc_titles[pg], ga_rgba(255, 255, 255, 245), 16.0f * dp, GA_QFLAG_ALIGN_CENTER);

    float cur_y = top_y + 44.0f * dp;
    float avail_w = w - pad * 2.0f;
    float gap = 12.0f * dp;

    // Top half: Media Playback Card (left) + Vertical Brightness & Volume Pill Sliders (right)
    float card_h = 152.0f * dp;
    float sliders_w = 112.0f * dp;
    float media_w = avail_w - sliders_w - gap;
    if (media_w < 120.0f * dp) media_w = avail_w * 0.56f;

    // Media card
    ga_emit_glass(list, snap, pad, cur_y, media_w, card_h, snap->glass_tint, 24.0f * dp, GA_QFLAG_SQUIRCLE);
    ga_emit_rect(list, pad + 12.0f * dp, cur_y + 12.0f * dp, 42.0f * dp, 42.0f * dp,
                 ga_rgba(220, 88, 120, 240), ga_rgba(120, 64, 210, 240), 10.0f * dp, GA_QFLAG_GRADIENT_V);
    ga_emit_text(list, pad + 62.0f * dp, cur_y + 16.0f * dp, media_w - 72.0f * dp, 18.0f * dp,
                 snap->control_center.media_title[0] ? snap->control_center.media_title : "Not Playing",
                 ga_rgba(255, 255, 255, 250), 13.0f * dp, 0u);
    ga_emit_text(list, pad + 62.0f * dp, cur_y + 36.0f * dp, media_w - 72.0f * dp, 16.0f * dp,
                 snap->control_center.media_artist[0] ? snap->control_center.media_artist : "Media",
                 ga_rgba(200, 210, 228, 195), 10.0f * dp, 0u);
    // Progress bar + transport controls
    float prog_y = cur_y + 72.0f * dp;
    ga_emit_rect(list, pad + 12.0f * dp, prog_y, media_w - 24.0f * dp, 4.0f * dp,
                 ga_rgba(255, 255, 255, 65), ga_rgba(255, 255, 255, 65), 2.0f * dp, 0u);
    ga_emit_rect(list, pad + 12.0f * dp, prog_y, (media_w - 24.0f * dp) * snap->control_center.media_progress, 4.0f * dp,
                 ga_rgba(255, 255, 255, 235), ga_rgba(255, 255, 255, 235), 2.0f * dp, 0u);
    ga_emit_text(list, pad + 12.0f * dp, cur_y + 98.0f * dp, media_w - 24.0f * dp, 24.0f * dp,
                 snap->control_center.media_playing ? "<<   ||   >>" : "<<    >   >>",
                 ga_rgba(255, 255, 255, 245), 15.0f * dp, GA_QFLAG_ALIGN_CENTER);

    // Brightness & Volume vertical pill sliders
    float sx = pad + media_w + gap;
    float pill_w = (sliders_w - gap) * 0.5f;
    float levels[2] = {snap->control_center.brightness, snap->control_center.volume};
    const char *slabels[2] = {"B", "V"};
    for (int s = 0; s < 2; ++s) {
        float px = sx + (float)s * (pill_w + gap);
        float lvl = levels[s] < 0.0f ? 0.0f : (levels[s] > 1.0f ? 1.0f : levels[s]);
        ga_emit_glass(list, snap, px, cur_y, pill_w, card_h, ga_rgba(30, 36, 48, 175), pill_w * 0.45f, 0u);
        float fill_h = card_h * lvl;
        if (fill_h > 2.0f) {
            ga_emit_rect(list, px, cur_y + card_h - fill_h, pill_w, fill_h,
                         ga_rgba(248, 250, 255, 235), ga_rgba(248, 250, 255, 235), pill_w * 0.45f, 0u);
        }
        ga_emit_text(list, px, cur_y + card_h - 28.0f * dp, pill_w, 18.0f * dp,
                     slabels[s], ga_rgba(40, 44, 54, 240), 12.0f * dp, GA_QFLAG_ALIGN_CENTER);
    }

    // 12 Shortcut Tiles (4x3 grid)
    float tiles_y = cur_y + card_h + 16.0f * dp;
    float tw = (avail_w - gap * 3.0f) / 4.0f;
    float th = 68.0f * dp;
    for (uint32_t i = 0; i < GA_MAX_CC_SHORTCUTS; ++i) {
        uint32_t c = i % 4u;
        uint32_t r = i / 4u;
        float tx = pad + (float)c * (tw + gap);
        float ty = tiles_y + (float)r * (th + gap);
        const struct ga_ui_cc_tile *t = &snap->control_center.tiles[i];
        uint32_t tint = t->active
                      ? (t->accent_color ? t->accent_color : ga_rgba(64, 152, 255, 230))
                      : snap->glass_tint;
        ga_emit_glass(list, snap, tx, ty, tw, th, tint, 20.0f * dp, GA_QFLAG_SQUIRCLE);
        ga_emit_text(list, tx + 4.0f * dp, ty + th * 0.36f, tw - 8.0f * dp, 18.0f * dp,
                     t->label[0] ? t->label : "Tile", ga_rgba(255, 255, 255, 245),
                     10.0f * dp, GA_QFLAG_ALIGN_CENTER);
    }

    // 3-page indicator dots at bottom
    float dot_y = h - (float)snap->inset_bottom - 24.0f * dp;
    for (int p = 0; p < 3; ++p) {
        ga_emit_circle(list, w * 0.5f + (float)(p - 1) * 14.0f * dp, dot_y,
                       (p == pg) ? 8.0f * dp : 6.0f * dp,
                       (p == pg) ? ga_rgba(255, 255, 255, 255) : ga_rgba(255, 255, 255, 110), 0.0f, 0u);
    }
}

static void ga_build_settings(const struct ga_ui_snapshot *snap, struct ga_draw_list *list) {
    float w = (float)snap->width;
    float h = (float)snap->height;
    float dp = snap->density > 0.5f ? snap->density : 1.0f;

    ga_emit_wallpaper(list, snap);
    ga_emit_glass(list, snap, 0.0f, 0.0f, w, h, ga_rgba(14, 18, 28, 185), 0.0f, 0u);

    float pad = 16.0f * dp;
    float top_y = (float)snap->inset_top + 14.0f * dp;
    ga_emit_text(list, pad, top_y, w - pad * 2.0f, 26.0f * dp,
                 "Settings", ga_rgba(255, 255, 255, 255), 20.0f * dp, 0u);

    // 5 Section Tabs
    static const char *const k_tabs[5] = {"Look", "Layout", "Widgets", "System", "Legacy"};
    float tab_y = top_y + 34.0f * dp;
    float tab_h = 34.0f * dp;
    float tab_w = (w - pad * 2.0f - 24.0f * dp) / 5.0f;
    for (uint32_t t = 0u; t < 5u; ++t) {
        bool sel = (t == (snap->settings_tab % 5u));
        float tx = pad + (float)t * (tab_w + 6.0f * dp);
        ga_emit_glass(list, snap, tx, tab_y, tab_w, tab_h,
                      sel ? ga_rgba(72, 148, 255, 225) : snap->glass_tint, 12.0f * dp, 0u);
        ga_emit_text(list, tx, tab_y + 9.0f * dp, tab_w, 16.0f * dp,
                     k_tabs[t], ga_rgba(255, 255, 255, 245), 10.0f * dp, GA_QFLAG_ALIGN_CENTER);
    }

    // Settings Rows
    float row_y = tab_y + tab_h + 14.0f * dp;
    float row_h = 54.0f * dp;
    uint8_t cnt = snap->settings_count;
    for (uint8_t i = 0; i < cnt; ++i) {
        if (row_y + row_h > h - (float)snap->inset_bottom - 12.0f * dp) break;
        const struct ga_ui_setting_item *it = &snap->settings_items[i];
        ga_emit_glass(list, snap, pad, row_y, w - pad * 2.0f, row_h - 6.0f * dp, snap->glass_tint, 16.0f * dp, 0u);
        ga_emit_text(list, pad + 14.0f * dp, row_y + 15.0f * dp, w * 0.55f, 18.0f * dp,
                     it->title, ga_rgba(255, 255, 255, 245), 13.0f * dp, 0u);
        if (it->kind == 0u) { // Toggle switch
            float sw_w = 46.0f * dp, sw_h = 26.0f * dp;
            float sx = w - pad - sw_w - 12.0f * dp;
            float sy = row_y + 11.0f * dp;
            ga_emit_rect(list, sx, sy, sw_w, sw_h,
                         it->toggle_on ? ga_rgba(52, 199, 89, 255) : ga_rgba(110, 118, 134, 210),
                         ga_rgba(0, 0, 0, 0), sw_h * 0.5f, 0u);
            ga_emit_circle(list, sx + (it->toggle_on ? sw_w - sw_h * 0.5f : sw_h * 0.5f),
                           sy + sw_h * 0.5f, sw_h - 4.0f * dp, ga_rgba(255, 255, 255, 255), 0.0f, 0u);
        } else if (it->kind == 1u) { // Slider
            float sl_w = 110.0f * dp;
            float sx = w - pad - sl_w - 14.0f * dp;
            float sy = row_y + 22.0f * dp;
            ga_emit_rect(list, sx, sy, sl_w, 6.0f * dp, ga_rgba(255, 255, 255, 70), 0u, 3.0f * dp, 0u);
            ga_emit_rect(list, sx, sy, sl_w * it->slider_val, 6.0f * dp, ga_rgba(88, 166, 255, 255), 0u, 3.0f * dp, 0u);
        } else {
            ga_emit_text(list, w - pad - 110.0f * dp, row_y + 15.0f * dp, 96.0f * dp, 18.0f * dp,
                         it->value_text[0] ? it->value_text : ">", ga_rgba(210, 222, 240, 210),
                         12.0f * dp, GA_QFLAG_ALIGN_RIGHT);
        }
        row_y += row_h;
    }
}

static void ga_build_look_editor(const struct ga_ui_snapshot *snap, struct ga_draw_list *list) {
    float w = (float)snap->width;
    float h = (float)snap->height;
    float dp = snap->density > 0.5f ? snap->density : 1.0f;

    ga_emit_wallpaper(list, snap);

    float pad = 16.0f * dp;
    float top_y = (float)snap->inset_top + 12.0f * dp;

    // Live mini grid preview pane
    float prev_h = h * 0.28f;
    uint32_t custom_tint = ga_rgba(
        (uint8_t)(snap->look_editor.tint_r * 255.0f),
        (uint8_t)(snap->look_editor.tint_g * 255.0f),
        (uint8_t)(snap->look_editor.tint_b * 255.0f),
        (uint8_t)(snap->look_editor.tint_a * 255.0f));
    ga_emit_glass(list, snap, pad, top_y, w - pad * 2.0f, prev_h, custom_tint, 24.0f * dp, GA_QFLAG_SQUIRCLE);
    float m_isz = 34.0f * dp;
    for (int i = 0; i < 8; ++i) {
        float mx = pad + 24.0f * dp + (float)(i % 4) * ((w - pad * 2.0f - 48.0f * dp - m_isz) / 3.0f);
        float my = top_y + 18.0f * dp + (float)(i / 4) * (m_isz + 18.0f * dp);
        ga_emit_rect(list, mx, my, m_isz, m_isz,
                     ga_rgba((uint8_t)(80 + i * 22), (uint8_t)(190 - i * 14), 235, 245),
                     0u, m_isz * 0.24f, GA_QFLAG_SQUIRCLE | GA_QFLAG_RIM);
    }

    // Bottom glass sheet with Presets (7), Surfaces (4), Textures (13), Sliders, Action Bar
    float sh_y = top_y + prev_h + 12.0f * dp;
    float sh_h = h - sh_y - (float)snap->inset_bottom - 8.0f * dp;
    ga_emit_glass(list, snap, pad * 0.5f, sh_y, w - pad, sh_h, ga_rgba(16, 20, 32, 205), 24.0f * dp, GA_QFLAG_SQUIRCLE);

    float cy = sh_y + 12.0f * dp;
    // 7 Presets strip
    float pw = (w - pad * 2.0f - 36.0f * dp) / (float)GA_UI_LOOK_PRESETS;
    for (uint8_t p = 0; p < GA_UI_LOOK_PRESETS; ++p) {
        float px = pad + (float)p * (pw + 6.0f * dp);
        bool sel = (p == snap->look_editor.preset_idx);
        ga_emit_rect(list, px, cy, pw, 28.0f * dp,
                     sel ? ga_rgba(88, 166, 255, 240) : ga_rgba(255, 255, 255, 42),
                     0u, 10.0f * dp, 0u);
        char lbl[16];
        snprintf(lbl, sizeof(lbl), "P%u", (unsigned)(p + 1u));
        ga_emit_text(list, px, cy + 7.0f * dp, pw, 14.0f * dp, lbl, ga_rgba(255, 255, 255, 245),
                     10.0f * dp, GA_QFLAG_ALIGN_CENTER);
    }
    cy += 38.0f * dp;

    // 4 Surface Modes
    static const char *const k_surf[4] = {"Glass", "Frost", "Aero", "Fast"};
    float sw = (w - pad * 2.0f - 18.0f * dp) / 4.0f;
    for (uint8_t s = 0; s < 4u; ++s) {
        float sx = pad + (float)s * (sw + 6.0f * dp);
        bool sel = (s == snap->look_editor.surface_mode);
        ga_emit_rect(list, sx, cy, sw, 28.0f * dp,
                     sel ? ga_rgba(88, 166, 255, 240) : ga_rgba(255, 255, 255, 36),
                     0u, 10.0f * dp, 0u);
        ga_emit_text(list, sx, cy + 7.0f * dp, sw, 14.0f * dp, k_surf[s], ga_rgba(255, 255, 255, 245),
                     10.0f * dp, GA_QFLAG_ALIGN_CENTER);
    }
    cy += 38.0f * dp;

    // 13 Texture Swatches
    float tw = (w - pad * 2.0f - 12.0f * 3.0f * dp) / (float)GA_UI_LOOK_TEXTURES;
    for (uint8_t t = 0; t < GA_UI_LOOK_TEXTURES; ++t) {
        float tx = pad + (float)t * (tw + 3.0f * dp);
        bool sel = (t == snap->look_editor.texture_idx);
        ga_emit_rect(list, tx, cy, tw, 24.0f * dp,
                     ga_rgba((uint8_t)(60 + t * 14), (uint8_t)(90 + (t * 23) % 140), (uint8_t)(180 - t * 8), 240),
                     0u, 6.0f * dp, sel ? GA_QFLAG_RIM : 0u);
    }
    cy += 34.0f * dp;

    // Color picker sliders (R, G, B, A, Blur)
    float svals[5] = {
        snap->look_editor.tint_r, snap->look_editor.tint_g,
        snap->look_editor.tint_b, snap->look_editor.tint_a,
        snap->look_editor.blur_intensity
    };
    uint32_t scols[5] = {
        ga_rgba(240, 82, 82, 255), ga_rgba(72, 210, 118, 255),
        ga_rgba(82, 152, 250, 255), ga_rgba(220, 224, 236, 255),
        ga_rgba(182, 130, 255, 255)
    };
    const char *snames[5] = {"R", "G", "B", "A", "Blur"};
    for (int i = 0; i < 5; ++i) {
        ga_emit_text(list, pad, cy, 34.0f * dp, 14.0f * dp, snames[i], ga_rgba(230, 236, 246, 225), 10.0f * dp, 0u);
        float bx = pad + 38.0f * dp;
        float bw = w - pad * 2.0f - 40.0f * dp;
        ga_emit_rect(list, bx, cy + 4.0f * dp, bw, 6.0f * dp, ga_rgba(255, 255, 255, 50), 0u, 3.0f * dp, 0u);
        ga_emit_rect(list, bx, cy + 4.0f * dp, bw * svals[i], 6.0f * dp, scols[i], 0u, 3.0f * dp, 0u);
        cy += 22.0f * dp;
    }

    // Action Bar: Undo / Redo / Compare / Apply / Cancel
    static const char *const k_acts[5] = {"Undo", "Redo", "Cmp", "Apply", "Cancel"};
    float act_y = sh_y + sh_h - 44.0f * dp;
    float aw = (w - pad * 2.0f - 24.0f * dp) / 5.0f;
    for (int a = 0; a < 5; ++a) {
        float ax = pad + (float)a * (aw + 6.0f * dp);
        uint32_t bg = (a == 3) ? ga_rgba(52, 178, 108, 240)
                    : (a == 4) ? ga_rgba(220, 74, 74, 225)
                    : ga_rgba(255, 255, 255, 44);
        ga_emit_rect(list, ax, act_y, aw, 34.0f * dp, bg, 0u, 12.0f * dp, 0u);
        ga_emit_text(list, ax, act_y + 10.0f * dp, aw, 16.0f * dp,
                     k_acts[a], ga_rgba(255, 255, 255, 250), 10.0f * dp, GA_QFLAG_ALIGN_CENTER);
    }
}

static void ga_build_mini_calc(const struct ga_ui_snapshot *snap, struct ga_draw_list *list) {
    float w = (float)snap->width;
    float h = (float)snap->height;
    float dp = snap->density > 0.5f ? snap->density : 1.0f;

    ga_emit_wallpaper(list, snap);
    ga_emit_glass(list, snap, 0.0f, 0.0f, w, h, ga_rgba(14, 18, 28, 170), 0.0f, 0u);

    float pad = 16.0f * dp;
    float top_y = (float)snap->inset_top + 16.0f * dp;
    float disp_h = h * 0.24f;

    // Glass Display
    ga_emit_glass(list, snap, pad, top_y, w - pad * 2.0f, disp_h, snap->glass_tint, 24.0f * dp, GA_QFLAG_SQUIRCLE);
    ga_emit_text(list, pad + 16.0f * dp, top_y + 20.0f * dp, w - pad * 2.0f - 32.0f * dp, 20.0f * dp,
                 snap->calc.expression[0] ? snap->calc.expression : "0",
                 ga_rgba(200, 212, 232, 200), 14.0f * dp, GA_QFLAG_ALIGN_RIGHT);
    ga_emit_text(list, pad + 16.0f * dp, top_y + disp_h - 56.0f * dp, w - pad * 2.0f - 32.0f * dp, 42.0f * dp,
                 snap->calc.display[0] ? snap->calc.display : "0",
                 ga_rgba(255, 255, 255, 255), 32.0f * dp, GA_QFLAG_ALIGN_RIGHT);

    // 20-key 4x5 glass keypad
    static const char *const k_keys[20] = {
        "C", "+/-", "%", "/",
        "7", "8",   "9", "x",
        "4", "5",   "6", "-",
        "1", "2",   "3", "+",
        "0", ".",   "<-", "="
    };
    float kp_y = top_y + disp_h + 16.0f * dp;
    float kp_h = h - kp_y - (float)snap->inset_bottom - 16.0f * dp;
    float gap = 10.0f * dp;
    float kw = (w - pad * 2.0f - gap * 3.0f) / 4.0f;
    float kh = (kp_h - gap * 4.0f) / 5.0f;

    for (int i = 0; i < 20; ++i) {
        int c = i % 4;
        int r = i / 4;
        float kx = pad + (float)c * (kw + gap);
        float ky = kp_y + (float)r * (kh + gap);
        bool is_op = (c == 3);
        bool is_top = (r == 0 && c < 3);
        bool pressed = (snap->calc.pressed_key == i);
        uint32_t tint = pressed ? ga_rgba(255, 255, 255, 160)
                      : is_op   ? ga_rgba(246, 152, 42, 235)
                      : is_top  ? ga_rgba(148, 160, 182, 165)
                      : snap->glass_tint;
        ga_emit_glass(list, snap, kx, ky, kw, kh, tint, 20.0f * dp, GA_QFLAG_SQUIRCLE);
        ga_emit_text(list, kx, ky + kh * 0.36f, kw, 24.0f * dp,
                     k_keys[i], ga_rgba(255, 255, 255, 255), 18.0f * dp, GA_QFLAG_ALIGN_CENTER);
    }
}

static void ga_build_mini_gallery(const struct ga_ui_snapshot *snap, struct ga_draw_list *list) {
    float w = (float)snap->width;
    float h = (float)snap->height;
    float dp = snap->density > 0.5f ? snap->density : 1.0f;

    ga_emit_wallpaper(list, snap);
    ga_emit_glass(list, snap, 0.0f, 0.0f, w, h, ga_rgba(12, 16, 24, 185), 0.0f, 0u);

    float pad = 14.0f * dp;
    float top_y = (float)snap->inset_top + 12.0f * dp;
    ga_emit_text(list, pad, top_y, w - pad * 2.0f, 24.0f * dp,
                 "Gallery", ga_rgba(255, 255, 255, 255), 20.0f * dp, 0u);

    // Collection tabs
    static const char *const k_gtabs[4] = {"All", "Recents", "Favorites", "Screens"};
    float tab_y = top_y + 32.0f * dp;
    float tw = (w - pad * 2.0f - 18.0f * dp) / 4.0f;
    for (uint32_t t = 0u; t < 4u; ++t) {
        bool sel = (t == (snap->gallery.active_tab % 4u));
        float tx = pad + (float)t * (tw + 6.0f * dp);
        ga_emit_glass(list, snap, tx, tab_y, tw, 30.0f * dp,
                      sel ? ga_rgba(78, 152, 255, 230) : snap->glass_tint, 12.0f * dp, 0u);
        ga_emit_text(list, tx, tab_y + 8.0f * dp, tw, 16.0f * dp,
                     k_gtabs[t], ga_rgba(255, 255, 255, 245), 10.0f * dp, GA_QFLAG_ALIGN_CENTER);
    }

    // Photo Grid
    uint8_t cols = (snap->gallery.zoom_level == 0u) ? 4u : (snap->gallery.zoom_level == 1u ? 3u : 2u);
    float gap = 6.0f * dp;
    float cell = (w - pad * 2.0f - gap * (float)(cols - 1u)) / (float)cols;
    float gy = tab_y + 42.0f * dp;
    uint16_t cnt = snap->gallery.item_count ? snap->gallery.item_count : 12u;
    if (cnt > GA_UI_MAX_GALLERY_ITEMS) cnt = GA_UI_MAX_GALLERY_ITEMS;

    for (uint16_t i = 0; i < cnt; ++i) {
        uint16_t c = i % cols;
        uint16_t r = i / cols;
        float px = pad + (float)c * (cell + gap);
        float py = gy + (float)r * (cell + gap);
        if (py + cell > h - (float)snap->inset_bottom - 8.0f * dp) break;
        uint32_t col = snap->gallery.item_colors[i]
                     ? snap->gallery.item_colors[i]
                     : ga_rgba((uint8_t)(70 + (i * 29) % 160), (uint8_t)(100 + (i * 19) % 130), 205, 255);
        ga_emit_rect(list, px, py, cell, cell, col, ga_rgba(32, 46, 76, 255), 10.0f * dp, GA_QFLAG_GRADIENT_V);
    }
}

static void ga_build_mini_weather(const struct ga_ui_snapshot *snap, struct ga_draw_list *list) {
    float w = (float)snap->width;
    float h = (float)snap->height;
    float dp = snap->density > 0.5f ? snap->density : 1.0f;

    // Sky gradient matching WMO symbol
    uint32_t sky_top = ga_rgba(36, 108, 212, 255);
    uint32_t sky_bot = ga_rgba(116, 178, 240, 255);
    if (snap->weather.symbol == 1u || snap->weather.symbol == 3u) { // Night
        sky_top = ga_rgba(14, 22, 54, 255);
        sky_bot = ga_rgba(36, 52, 102, 255);
    } else if (snap->weather.symbol == 6u || snap->weather.symbol == 8u) { // Rain/Storm
        sky_top = ga_rgba(44, 56, 74, 255);
        sky_bot = ga_rgba(88, 102, 122, 255);
    }
    ga_emit_rect(list, 0.0f, 0.0f, w, h, sky_top, sky_bot, 0.0f, GA_QFLAG_GRADIENT_V);

    float pad = 16.0f * dp;
    float top_y = (float)snap->inset_top + 18.0f * dp;

    // City + Temp + Symbol
    ga_emit_text(list, pad, top_y, w - pad * 2.0f, 24.0f * dp,
                 snap->weather.city[0] ? snap->weather.city : "San Francisco",
                 ga_rgba(255, 255, 255, 255), 20.0f * dp, GA_QFLAG_ALIGN_CENTER);

    char tbuf[16];
    snprintf(tbuf, sizeof(tbuf), "%d%s", (int)snap->weather.current_temp, snap->weather.fahrenheit ? "F" : "C");
    ga_emit_text(list, pad, top_y + 30.0f * dp, w - pad * 2.0f, 48.0f * dp,
                 tbuf, ga_rgba(255, 255, 255, 255), 40.0f * dp, GA_QFLAG_ALIGN_CENTER);

    // Sun/Moon emblem
    ga_emit_circle(list, w * 0.5f + 78.0f * dp, top_y + 54.0f * dp, 28.0f * dp,
                   (snap->weather.symbol == 1u) ? ga_rgba(230, 236, 252, 240) : ga_rgba(255, 214, 72, 255),
                   0.0f, 0u);

    ga_emit_text(list, pad, top_y + 82.0f * dp, w - pad * 2.0f, 18.0f * dp,
                 snap->weather.condition[0] ? snap->weather.condition : "Clear",
                 ga_rgba(236, 244, 255, 230), 13.0f * dp, GA_QFLAG_ALIGN_CENTER);

    // 24h Horizontal Forecast Strip (display first 8 visible slots)
    float strip_y = top_y + 112.0f * dp;
    float strip_h = 88.0f * dp;
    ga_emit_glass(list, snap, pad, strip_y, w - pad * 2.0f, strip_h, snap->glass_tint, 20.0f * dp, GA_QFLAG_SQUIRCLE);
    float hcol_w = (w - pad * 2.0f - 16.0f * dp) / 8.0f;
    for (int i = 0; i < 8; ++i) {
        float hx = pad + 8.0f * dp + (float)i * hcol_w;
        char hstr[8], dstr[8];
        snprintf(hstr, sizeof(hstr), "%02u", (unsigned)(snap->weather.hourly_hour[i] % 24u));
        snprintf(dstr, sizeof(dstr), "%d", (int)snap->weather.hourly_temp[i]);
        ga_emit_text(list, hx, strip_y + 10.0f * dp, hcol_w, 14.0f * dp, hstr,
                     ga_rgba(220, 232, 248, 215), 10.0f * dp, GA_QFLAG_ALIGN_CENTER);
        ga_emit_circle(list, hx + hcol_w * 0.5f, strip_y + 42.0f * dp, 12.0f * dp,
                       ga_rgba(255, 220, 96, 235), 0.0f, 0u);
        ga_emit_text(list, hx, strip_y + 62.0f * dp, hcol_w, 14.0f * dp, dstr,
                     ga_rgba(255, 255, 255, 250), 11.0f * dp, GA_QFLAG_ALIGN_CENTER);
    }

    // 10-Day Forecast List with Temperature Range Bars
    float list_y = strip_y + strip_h + 12.0f * dp;
    float list_h = h - list_y - (float)snap->inset_bottom - 12.0f * dp;
    ga_emit_glass(list, snap, pad, list_y, w - pad * 2.0f, list_h, snap->glass_tint, 20.0f * dp, GA_QFLAG_SQUIRCLE);

    int16_t min_all = 100, max_all = -100;
    for (int d = 0; d < GA_UI_WEATHER_DAYS; ++d) {
        if (snap->weather.daily_lo[d] < min_all) min_all = snap->weather.daily_lo[d];
        if (snap->weather.daily_hi[d] > max_all) max_all = snap->weather.daily_hi[d];
    }
    if (max_all <= min_all) { min_all = 0; max_all = 30; }
    float span = (float)(max_all - min_all);

    float row_h = (list_h - 16.0f * dp) / (float)GA_UI_WEATHER_DAYS;
    for (int d = 0; d < GA_UI_WEATHER_DAYS; ++d) {
        float ry = list_y + 8.0f * dp + (float)d * row_h;
        const char *dname = snap->weather.daily_name[d][0] ? snap->weather.daily_name[d] : "Day";
        ga_emit_text(list, pad + 12.0f * dp, ry + 4.0f * dp, 44.0f * dp, row_h,
                     dname, ga_rgba(255, 255, 255, 240), 11.0f * dp, 0u);

        char lobuf[8], hibuf[8];
        snprintf(lobuf, sizeof(lobuf), "%d", (int)snap->weather.daily_lo[d]);
        snprintf(hibuf, sizeof(hibuf), "%d", (int)snap->weather.daily_hi[d]);
        float bar_x = pad + 92.0f * dp;
        float bar_w = w - pad * 2.0f - 144.0f * dp;
        ga_emit_text(list, pad + 56.0f * dp, ry + 4.0f * dp, 30.0f * dp, row_h,
                     lobuf, ga_rgba(200, 218, 244, 210), 11.0f * dp, GA_QFLAG_ALIGN_RIGHT);
        ga_emit_rect(list, bar_x, ry + row_h * 0.4f, bar_w, 5.0f * dp, ga_rgba(255, 255, 255, 55), 0u, 2.5f * dp, 0u);
        float f0 = ((float)snap->weather.daily_lo[d] - (float)min_all) / span;
        float f1 = ((float)snap->weather.daily_hi[d] - (float)min_all) / span;
        if (f1 < f0 + 0.08f) f1 = f0 + 0.08f;
        if (f1 > 1.0f) f1 = 1.0f;
        ga_emit_rect(list, bar_x + bar_w * f0, ry + row_h * 0.4f, bar_w * (f1 - f0), 5.0f * dp,
                     ga_rgba(255, 186, 66, 255), 0u, 2.5f * dp, 0u);
        ga_emit_text(list, bar_x + bar_w + 8.0f * dp, ry + 4.0f * dp, 32.0f * dp, row_h,
                     hibuf, ga_rgba(255, 255, 255, 250), 11.0f * dp, 0u);
    }
}

static void ga_build_welcome(const struct ga_ui_snapshot *snap, struct ga_draw_list *list) {
    static const char *const k_titles[GA_UI_WELCOME_PAGES] = {
        "Welcome to GlassyAss",
        "Liquid Glass & Look Editor",
        "Control Center & Gestures",
        "Instant Search & Library",
        "Ready to Launch"
    };
    static const char *const k_tips[GA_UI_WELCOME_PAGES] = {
        "Pure C23 native launcher built for 120Hz speed.",
        "Pick presets, glass optics, and 13 tactile textures.",
        "Pull from the top-right edge for quick controls.",
        "Swipe right to App Library or tap Search anytime.",
        "Set GlassyAss as your default Home to begin."
    };

    float w = (float)snap->width;
    float h = (float)snap->height;
    float dp = snap->density > 0.5f ? snap->density : 1.0f;
    uint8_t pg = snap->welcome_page % GA_UI_WELCOME_PAGES;

    ga_emit_wallpaper(list, snap);
    float pad = 24.0f * dp;
    float card_y = (float)snap->inset_top + h * 0.14f;
    float card_h = h * 0.54f;

    ga_emit_glass(list, snap, pad, card_y, w - pad * 2.0f, card_h, snap->glass_tint, 28.0f * dp, GA_QFLAG_SQUIRCLE);
    ga_emit_circle(list, w * 0.5f, card_y + card_h * 0.30f, 84.0f * dp,
                   ga_rgba(88, 166, 255, 225), 0.0f, 0u);
    ga_emit_text(list, pad + 16.0f * dp, card_y + card_h * 0.56f, w - pad * 2.0f - 32.0f * dp, 26.0f * dp,
                 k_titles[pg], ga_rgba(255, 255, 255, 255), 18.0f * dp, GA_QFLAG_ALIGN_CENTER);
    ga_emit_text(list, pad + 20.0f * dp, card_y + card_h * 0.70f, w - pad * 2.0f - 40.0f * dp, 40.0f * dp,
                 k_tips[pg], ga_rgba(220, 232, 248, 220), 12.0f * dp, GA_QFLAG_ALIGN_CENTER);

    // 5 pagination dots
    float dot_y = card_y + card_h + 26.0f * dp;
    for (uint8_t i = 0; i < GA_UI_WELCOME_PAGES; ++i) {
        ga_emit_circle(list, w * 0.5f + (float)((int)i - 2) * 14.0f * dp, dot_y,
                       (i == pg) ? 8.5f * dp : 6.0f * dp,
                       (i == pg) ? ga_rgba(255, 255, 255, 255) : ga_rgba(255, 255, 255, 110), 0.0f, 0u);
    }

    // Skip & Next/Start buttons
    float btn_y = h - (float)snap->inset_bottom - 66.0f * dp;
    float bw = (w - pad * 2.0f - 12.0f * dp) * 0.5f;
    ga_emit_glass(list, snap, pad, btn_y, bw, 46.0f * dp, snap->glass_tint, 16.0f * dp, 0u);
    ga_emit_text(list, pad, btn_y + 15.0f * dp, bw, 18.0f * dp, "Skip", ga_rgba(255, 255, 255, 220),
                 14.0f * dp, GA_QFLAG_ALIGN_CENTER);
    ga_emit_rect(list, pad + bw + 12.0f * dp, btn_y, bw, 46.0f * dp,
                 ga_rgba(64, 152, 255, 250), 0u, 16.0f * dp, 0u);
    ga_emit_text(list, pad + bw + 12.0f * dp, btn_y + 15.0f * dp, bw, 18.0f * dp,
                 (pg == GA_UI_WELCOME_PAGES - 1u) ? "Get Started" : "Next",
                 ga_rgba(255, 255, 255, 255), 14.0f * dp, GA_QFLAG_ALIGN_CENTER);
}

static void ga_build_legacy_home(const struct ga_ui_snapshot *snap, struct ga_draw_list *list) {
    // 6 classic Legacy Home palettes (bg_top, bg_bot, header, dock, accent)
    static constexpr uint32_t k_palettes[GA_UI_LEGACY_PALETTES][5] = {
        {0xFF3A2418u, 0xFF1A100Cu, 0xCC241812u, 0xDD1A120Eu, 0xFFE6A248u}, // Classic Amber
        {0xFF3C2014u, 0xFF181410u, 0xCC28201Au, 0xDD181614u, 0xFF64B4F6u}, // Slate Blue
        {0xFF223624u, 0xFF101C14u, 0xCC162618u, 0xDD101C12u, 0xFF66CC8Au}, // Forest Green
        {0xFF361C34u, 0xFF180C1Cu, 0xCC241226u, 0xDD180E1Au, 0xFFD07CEEu}, // Royal Plum
        {0xFF282828u, 0xFF121212u, 0xCC1E1E1Eu, 0xDD141414u, 0xFFE0E0E0u}, // Monochrome
        {0xFF163242u, 0xFF0A1A26u, 0xCC0E2432u, 0xDD0A1822u, 0xFF4CD4E8u}, // Ocean Teal
    };

    float w = (float)snap->width;
    float h = (float)snap->height;
    float dp = snap->density > 0.5f ? snap->density : 1.0f;
    uint8_t pal = snap->legacy_palette_idx % GA_UI_LEGACY_PALETTES;

    ga_emit_rect(list, 0.0f, 0.0f, w, h, k_palettes[pal][0], k_palettes[pal][1], 0.0f, GA_QFLAG_GRADIENT_V);

    // Search / Style Header
    float pad = 12.0f * dp;
    float top_y = (float)snap->inset_top + 8.0f * dp;
    float hdr_h = 40.0f * dp;
    ga_emit_rect(list, pad, top_y, w - pad * 2.0f, hdr_h, k_palettes[pal][2], 0u, 10.0f * dp, 0u);
    ga_emit_text(list, pad + 12.0f * dp, top_y + 12.0f * dp, (w - pad * 2.0f) * 0.6f, 18.0f * dp,
                 "Search...", ga_rgba(235, 240, 248, 220), 13.0f * dp, 0u);
    ga_emit_rect(list, w - pad - 72.0f * dp, top_y + 6.0f * dp, 64.0f * dp, 28.0f * dp,
                 k_palettes[pal][4], 0u, 8.0f * dp, 0u);
    ga_emit_text(list, w - pad - 72.0f * dp, top_y + 13.0f * dp, 64.0f * dp, 16.0f * dp,
                 "Style", ga_rgba(20, 24, 30, 255), 11.0f * dp, GA_QFLAG_ALIGN_CENTER);

    // Compact Paged Grid
    float dock_h = 68.0f * dp;
    float dock_y = h - (float)snap->inset_bottom - dock_h - 6.0f * dp;
    float gy = top_y + hdr_h + 10.0f * dp;
    float gh = dock_y - gy - 8.0f * dp;
    uint8_t cols = snap->grid_cols >= 4u ? snap->grid_cols : 4u;
    uint8_t rows = snap->grid_rows >= 4u ? snap->grid_rows : 5u;
    float cw = (w - pad * 2.0f) / (float)cols;
    float ch = gh / (float)rows;
    float isz = (cw < ch ? cw : ch) * 0.58f;
    uint32_t per_page = (uint32_t)cols * (uint32_t)rows;

    for (uint16_t i = 0; i < snap->home_icon_count; ++i) {
        const struct ga_ui_icon_item *it = &snap->home_icons[i];
        if (it->page != snap->current_page) continue;
        uint32_t s = it->slot % per_page;
        float ix = pad + (float)(s % cols) * cw + (cw - isz) * 0.5f;
        float iy = gy + (float)(s / cols) * ch + 4.0f * dp;
        ga_emit_icon_tile(list, snap, it, ix, iy, isz, true, false, 1.0f);
    }

    // Bottom Dock Strip
    ga_emit_rect(list, pad, dock_y, w - pad * 2.0f, dock_h, k_palettes[pal][3], 0u, 12.0f * dp, 0u);
    uint8_t dcnt = snap->dock_count > GA_MAX_DOCK_PINS ? GA_MAX_DOCK_PINS : snap->dock_count;
    if (dcnt > 0u) {
        float dw = (w - pad * 2.0f) / (float)dcnt;
        float disz = isz * 0.92f;
        for (uint8_t i = 0; i < dcnt; ++i) {
            ga_emit_icon_tile(list, snap, &snap->dock_icons[i],
                              pad + (float)i * dw + (dw - disz) * 0.5f,
                              dock_y + (dock_h - disz) * 0.5f, disz, false, false, 1.0f);
        }
    }
}

// ---------------------------------------------------------------------------
// Overlays (Shortcut Context Menu + App Lock PIN)
// ---------------------------------------------------------------------------

static void ga_emit_context_menu(const struct ga_ui_snapshot *snap, struct ga_draw_list *list) {
    if (!snap->context_menu.open) return;
    float w = (float)snap->width;
    float h = (float)snap->height;
    float dp = snap->density > 0.5f ? snap->density : 1.0f;

    uint8_t total_rows = (uint8_t)(snap->context_menu.shortcut_count + 3u); // + App Info, Edit, Uninstall
    float mw = 210.0f * dp;
    float row_h = 38.0f * dp;
    float mh = (float)total_rows * row_h + 12.0f * dp;
    float mx = snap->context_menu.anchor_x;
    float my = snap->context_menu.anchor_y;
    if (mx + mw > w - 12.0f * dp) mx = w - mw - 12.0f * dp;
    if (mx < 12.0f * dp) mx = 12.0f * dp;
    if (my + mh > h - (float)snap->inset_bottom - 12.0f * dp) my = h - mh - (float)snap->inset_bottom - 12.0f * dp;
    if (my < (float)snap->inset_top + 12.0f * dp) my = (float)snap->inset_top + 12.0f * dp;

    ga_emit_glass(list, snap, mx, my, mw, mh, ga_rgba(24, 28, 40, 232), 18.0f * dp, GA_QFLAG_SQUIRCLE);

    float ry = my + 6.0f * dp;
    for (uint8_t i = 0; i < snap->context_menu.shortcut_count && i < GA_MAX_SHORTCUTS; ++i) {
        ga_emit_text(list, mx + 14.0f * dp, ry + 11.0f * dp, mw - 28.0f * dp, 18.0f * dp,
                     snap->context_menu.shortcuts[i], ga_rgba(255, 255, 255, 245), 12.0f * dp, 0u);
        ry += row_h;
    }
    static const char *const k_std[3] = {"App Info", "Edit Home", "Uninstall"};
    for (int i = 0; i < 3; ++i) {
        uint32_t col = (i == 2) ? ga_rgba(255, 96, 92, 250) : ga_rgba(235, 242, 255, 240);
        ga_emit_text(list, mx + 14.0f * dp, ry + 11.0f * dp, mw - 28.0f * dp, 18.0f * dp,
                     k_std[i], col, 12.0f * dp, 0u);
        ry += row_h;
    }
}

static void ga_emit_app_lock(const struct ga_ui_snapshot *snap, struct ga_draw_list *list) {
    if (!snap->app_lock.open) return;
    float w = (float)snap->width;
    float h = (float)snap->height;
    float dp = snap->density > 0.5f ? snap->density : 1.0f;

    ga_emit_glass(list, snap, 0.0f, 0.0f, w, h, ga_rgba(8, 12, 22, 215), 0.0f, 0u);

    float cy = (float)snap->inset_top + h * 0.14f;
    // Padlock badge
    ga_emit_circle(list, w * 0.5f, cy, 48.0f * dp, ga_rgba(72, 148, 255, 230), 0.0f, 0u);
    ga_emit_text(list, w * 0.5f - 24.0f * dp, cy - 10.0f * dp, 48.0f * dp, 20.0f * dp,
                 "LOCK", ga_rgba(255, 255, 255, 255), 11.0f * dp, GA_QFLAG_ALIGN_CENTER);

    ga_emit_text(list, 20.0f * dp, cy + 38.0f * dp, w - 40.0f * dp, 24.0f * dp,
                 snap->app_lock.target_label[0] ? snap->app_lock.target_label : "Unlock App",
                 ga_rgba(255, 255, 255, 255), 16.0f * dp, GA_QFLAG_ALIGN_CENTER);

    // PIN indicator dots
    uint8_t plen = (snap->app_lock.pin_length == 6u) ? 6u : 4u;
    float dot_y = cy + 78.0f * dp;
    float dot_gap = 22.0f * dp;
    float start_x = w * 0.5f - (float)(plen - 1u) * dot_gap * 0.5f + (snap->app_lock.error_shake ? 8.0f * dp : 0.0f);
    for (uint8_t i = 0; i < plen; ++i) {
        bool filled = (i < snap->app_lock.entered_digits);
        ga_emit_circle(list, start_x + (float)i * dot_gap, dot_y, 12.0f * dp,
                       filled ? ga_rgba(255, 255, 255, 255) : ga_rgba(255, 255, 255, 160),
                       filled ? 0.0f : 1.5f * dp, filled ? 0u : GA_QFLAG_STROKE_ONLY);
    }

    // 3x4 numeric PIN keypad
    static const char *const k_pin[12] = {"1","2","3","4","5","6","7","8","9","Bio","0","<-"};
    float key_d = 66.0f * dp;
    float gap = 18.0f * dp;
    float grid_w = key_d * 3.0f + gap * 2.0f;
    float gx = (w - grid_w) * 0.5f;
    float gy = dot_y + 38.0f * dp;
    for (int i = 0; i < 12; ++i) {
        float kx = gx + (float)(i % 3) * (key_d + gap);
        float ky = gy + (float)(i / 3) * (key_d + gap);
        ga_emit_circle(list, kx + key_d * 0.5f, ky + key_d * 0.5f, key_d,
                       ga_rgba(255, 255, 255, 42), 0.0f, 0u);
        ga_emit_text(list, kx, ky + key_d * 0.36f, key_d, 22.0f * dp,
                     k_pin[i], ga_rgba(255, 255, 255, 250), 18.0f * dp, GA_QFLAG_ALIGN_CENTER);
    }
}

void ga_ui_build_draw_list(const struct ga_ui_snapshot *snap, struct ga_draw_list *out_list) {
    if (!snap || !out_list || snap->width == 0u || snap->height == 0u) return;
    ga_draw_list_reset(out_list, snap->width, snap->height);

    switch (snap->screen) {
    case GA_UI_SCREEN_HOME:           ga_build_home(snap, out_list); break;
    case GA_UI_SCREEN_FOLDER:         ga_build_folder(snap, out_list); break;
    case GA_UI_SCREEN_LIBRARY:        ga_build_library(snap, out_list); break;
    case GA_UI_SCREEN_SEARCH:         ga_build_search(snap, out_list); break;
    case GA_UI_SCREEN_CONTROL_CENTER: ga_build_control_center(snap, out_list); break;
    case GA_UI_SCREEN_SETTINGS:       ga_build_settings(snap, out_list); break;
    case GA_UI_SCREEN_LOOK_EDITOR:    ga_build_look_editor(snap, out_list); break;
    case GA_UI_SCREEN_MINI_CALC:      ga_build_mini_calc(snap, out_list); break;
    case GA_UI_SCREEN_MINI_GALLERY:   ga_build_mini_gallery(snap, out_list); break;
    case GA_UI_SCREEN_MINI_WEATHER:   ga_build_mini_weather(snap, out_list); break;
    case GA_UI_SCREEN_WELCOME:        ga_build_welcome(snap, out_list); break;
    case GA_UI_SCREEN_LEGACY_HOME:    ga_build_legacy_home(snap, out_list); break;
    default:                       ga_build_home(snap, out_list); break;
    }

    ga_emit_context_menu(snap, out_list);
    ga_emit_app_lock(snap, out_list);
}
