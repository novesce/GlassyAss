// SPDX-License-Identifier: GPL-3.0-only
#include "dialplan.h"
#include "ported.h"
#include "look.h"
#include "widgets.h"
#include "power.h"
#include <math.h>
#include <stddef.h>
#include <string.h>

// Java Math.round(float) breaks ties toward positive infinity. Promote before
// adding the half so a float just below a tie cannot round up prematurely.
static float pixel(float x) {
    return (float)floor((double)x + .5);
}

static inline void hands(int hour, int minute, int s, float *out) {
    float h = hour + minute / 60.f;
    out[0] = h * 30;
    out[1] = minute * 6;
    out[2] = (h + s / 3600.f) * 30;
    out[3] = minute * 6 + s * .1f;
    out[4] = s * 6;
}

void dial_tick(int time, int second, float out[DIAL_ANGLES]) {
    hands(time / 60, time % 60, second, out);
}

void dial_minute(int hour, int minute, float out[DIAL_MINUTE]) {
    for (int s = 0; s < 60; ++s)
        hands(hour, minute, s, out + port_surface_clock_tick(s));
}

// Produce only the lanes used by the caller. Inlining hands lets GCC
// discard the sweeping hour and stepped minute without a 300-float scratch.
static inline int icon_angles(int hour, int minute, float *out, float *seconds) {
    for (int s = 0; s < 60; ++s) {
        float angles[DIAL_ANGLES];
        hands(hour, minute, s, angles);
        if (!s) out[0] = angles[port_scene_icon_hour(0)];
        out[1 + s] = angles[port_scene_icon_minute(0)];
        if (seconds) seconds[s] = angles[port_scene_icon_second(0)];
    }
    return hour * 60 + minute;
}

int dial_icon_minute(int hour, int minute, float out[DIAL_ICON]) {
    return icon_angles(hour, minute, out, out + DIAL_SWEEP);
}

int dial_live(int hour, int minute, const float *centers, float out[DIAL_SWEEP + DIAL_ORIGINS]) {
    if (centers) {
        static constexpr float anchors[DIAL_ORIGINS] = {128, 58, 130, 151};
        for (int i = 0; i < DIAL_ORIGINS; ++i) out[DIAL_SWEEP + i] = anchors[i] - centers[i];
    }
    return icon_angles(hour, minute, out, nullptr);
}

int dial_badge(int64_t elapsed) {
    float alpha = elapsed < 0 || elapsed >= BADGE_DELAY + BADGE_DURATION ? 1.f :
                  elapsed <= BADGE_DELAY ? 0.f : (elapsed - BADGE_DELAY) / (float)BADGE_DURATION;
    return port_canvas_badge_fill(alpha) | (port_canvas_badge_line(alpha) << 8);
}

static float fit(float measured, float size, float limit) {
    return measured > limit ? size * limit / measured : size;
}

void dial_date(float weekday, float day, float month, int offset, int today, float out[DIAL_DATE]) {
    out[0] = fit(weekday, 38, 208);
    out[1] = fit(day, 166, 222);
    out[2] = fit(month, 36, 402);
    for (int i = 1; port_canvas_valid_day(i); ++i)
        out[2 + i] = i == today ? 2 : (i - 1 + offset) % 7 >= 5;
}

static float downscale(float w, float h, double limit) {
    return (float)fmin(1, sqrt(limit / w / h));
}

struct dial_layout dial_layout(int width, int height, float d, int pitch, int icon, int label,
                               bool themed) {
    bool small = label < 10 * d;
    float available = fmaxf(1, pitch - 2 * pixel(4 * d));
    float k = downscale(width, height, 1250000);
    float w = fmaxf(1, pixel(width * k)), h = fmaxf(1, pixel(height * k));
    float shelf = downscale(w, h, 480000);
    // One backdrop for the entire folder session. Limit samples per dp
    // as well as total memory, including on high density displays.
    float backdrop = fminf(downscale(width, height, 90000), .6f / d);
    int divisor = (int)fmaxf(1, pixel(14 * d));
    return (struct dial_layout){
        .spacing = small ? .018f : .011f, .weight = small ? .018f : .012f,
        // Stay inside home.c's existing caption hit area, including descenders.
        .baseline = pixel(label * .43f),
        .caption_width = themed ? fminf(available, fmaxf(1, icon + pixel(16 * d))) : available,
        // Both insets are integer divisions, including on odd cell pitches.
        .widget_width = 2.f * pitch - 2.f * ((pitch - icon) / 2),
        .folder_unit = fminf(2, pitch / fmaxf(1, icon)),
        .scale = k, .width = w, .height = h,
        .small_width = fmaxf(1, width / divisor), .small_height = fmaxf(1, height / divisor),
        .control_width = fmaxf(1, pixel(width * .2f)), .control_height = fmaxf(1, pixel(height * .2f)),
        .shelf_width = fmaxf(1, pixel(w * shelf)), .shelf_height = fmaxf(1, pixel(h * shelf)),
        .backdrop_width = fmaxf(1, floorf(width * backdrop)),
        .backdrop_height = fmaxf(1, floorf(height * backdrop))
    };
}

// Match Coating.replaces() after resolving links to the global surface.
static bool replaces(const int32_t *look, unsigned area) {
    int mode = look_surface(look, area)[LK_MODE];
    return mode != LK_ORIGINAL && mode != LK_GLASS;
}

unsigned dial_style(const int32_t *look, bool themed, bool labels, bool lite) {
    unsigned style = labels ? SHOW_LABELS : 0;
    if (!replaces(look, LK_FOLDERS)) style |= FOLDER_LENS;
    if (replaces(look, LK_DOCK)) style |= REPLACE_DOCK;
    if (replaces(look, LK_SEARCH)) style |= REPLACE_PILL;
    if (labels && look[LK_CAPTIONS]) style |= TITLE_LEFT | TITLE_RIGHT;
    if (look[LK_DIAL] == 2) return style | DIGITAL_DIAL;
    if (!lite && look[LK_SECONDS]) style |= LIVE_SECONDS;
    if (look[LK_DIAL] == 1) style |= BARE_DIAL;
    else if (themed && !look[LK_DIAL] && !look[LK_HAND] && !look[LK_CLOCK] &&
             !look[LK_FACE] && !look[LK_MARK]) style |= BITMAP_DIAL;
    return style;
}

static unsigned app_plan(const struct dial_view *v, const struct command *c, float x, struct dial_row *p) {
    float y = c->y, w = c->w;
    unsigned op = ICON;
    if (v->focus && c->slot == v->focus - 1) op |= DRAW_FOCUS;
    if (c->flags) op |= DRAW_DRAG;
    bool placed = !c->flags || (op & DRAW_FOCUS);
    if (placed && (v->controls & SHOW_LABELS) &&
        c->slot >= (v->controls >> DOCK_SHIFT)) op |= DRAW_TITLE;
    // Bitmap alpha truncates, rim and placeholder alpha round. Pack all
    // three in one exactly representable word, shared by folder children.
    int at = port_canvas_app_data(0);
    p->words[port_canvas_app_opacity(at)] = port_surface_tile_opacity(c->alpha < 1 ? fmaxf(0, c->alpha) : 1);
    if (c->alpha < 1) op |= DRAW_DIMMED;
    p->app.spot_x = .24f * w;
    p->app.spot_y = .24f * c->h;
    if (c->flags || c->alpha < 1) {
        float inset = w * (c->flags ? -.06f : .035f);
        x += inset;
        y += inset;
        w -= 2 * inset;
    }
    // Finish the retained-page operands here, while x is still page-local.
    // The presentation pass can now skip an entire cached grid in one step.
    p->words[at] = x;
    p->words[port_offset_1(at)] = y;
    p->words[port_offset_2(at)] = w;
    p->words[port_offset_23(0)] = c->slot;
    p->words[port_offset_27(0)] = port_canvas_tile_right(x, w);
    p->words[port_offset_28(0)] = port_canvas_tile_bottom(y, w);
    p->words[port_canvas_caption_x(0)] = port_canvas_icon_center_x(x, w);
    p->words[port_canvas_caption_y(0)] = port_canvas_tile_bottom(y, w) + v->baseline;
    // The ordinary icon path consumes no miniature geometry. If the
    // optional folder map is missing, always prepare the complete row.
    bool known = v->folders && c->slot >= 0 && c->slot < v->item_count;
    bool folder = known && v->folders[(int)c->slot];
    if (!c->flags && !folder && (v->controls & EDIT_BADGES)) op |= DRAW_BADGE;
    if (known && !folder) return op;
    if ((v->controls & FOLDER_LENS) && v->glass_width && placed && c->alpha == 1 &&
        x >= 0 && x + w <= v->width) {
        op |= DRAW_FOLDER_GLASS;
        p->words[port_offset_24(0)] = port_surface_folder_left(x);
        p->words[port_offset_25(0)] = port_surface_folder_top(y);
        p->words[port_offset_26(0)] = port_surface_folder_size(w);
    }
    p->words[port_offset_3(at)] = w * .25f;
    float unit = port_canvas_folder_unit(v->folder_unit, w);
    float tile = (w - .20f * unit) / 3;
    float cell = tile + unit * .025f;
    for (int i = 0; i < 3; ++i) {
        p->words[port_canvas_miniature_x(at, i)] = x + unit * .075f + i * cell;
        p->words[port_canvas_miniature_y(at, 3 * i)] = y + unit * .075f + i * cell;
    }
    p->words[port_canvas_miniature_size(at)] = tile;
    return op;
}

static void widget_plan(const struct dial_view *v, const struct command *c,
                        const struct command *page, struct dial_row *p) {
    float d = v->density, w = c->w, h = c->h;
    p->caption_x = p->cx;
    p->caption_y = c->y + h + v->baseline;
    p->widget.width = pixel(w);
    p->widget.height = pixel(h);
    p->widget.dp_width = pixel(p->widget.width / d);
    p->widget.dp_height = pixel(p->widget.height / d);
    p->widget.pivot_x = (page ? page->x : 0) - c->x;
    p->widget.pivot_y = (page ? page->y : 0) - c->y;
    p->widget.rotation = page && page->flags == 2 ? page->h : 0;
    p->widget.rotation_y = page && page->flags == 3 ? page->h : 0;
    p->widget.scale = page ? page->w : 1;
    p->widget.alpha = page ? page->alpha : 1;
    float edge = fminf(w, h);
    p->widget.left = c->x + (w - edge) * .5f;
    p->widget.top = c->y + (h - edge) * .5f;
    p->widget.corner = edge * .19f;
    p->widget.stroke = fmaxf(1, d * .5f);
    float r = edge * .45f;
    p->widget.radius = r;
    p->widget.hand_width = .05f * r;
    p->widget.hour_y = p->cy - r * .5f;
    p->widget.minute_y = p->cy - r * .87f;
    p->widget.second_width = .017f * r;
    p->widget.tail_y = p->cy + .12f * r;
    p->widget.tip_y = p->cy - .95f * r;
    p->widget.minute_inset = pixel(3 * d);
    p->widget.second_inset = pixel(5 * d);
}

static void pane_plan(const struct dial_view *v, const struct command *c, struct dial_row *p) {
    float x = c->x, y = c->y, w = c->w, h = c->h, d = v->density;
    float edge = fminf(w, h);
    float r = c->kind == DOCK ? edge * .35f : h * .5f;
    p->pane.radius = fminf(edge * .5f, r * (.30f + .014f * v->roundness));
    p->pane.border = fmaxf(1, pixel(d));
    p->pane.inner = fmaxf(0, p->pane.radius - p->pane.border * .5f);
    p->pane.small = h < 35 * d;
    // Aero and Frost draw directly into the pane bounds.
    if (v->glass_width > 0 && v->glass_height > 0) {
        float inset = v->launcher ? 0 : fminf(PANE_INSET_DP * d, fminf(y, v->height - y - h));
        float sx = (float)v->glass_width / v->width, sy = (float)v->glass_height / v->height;
        p->pane.target[0] = x - inset;
        p->pane.target[1] = y - inset;
        p->pane.target[2] = x + w + inset;
        p->pane.target[3] = y + h + inset;
        for (int i = 0; i < 4; ++i)
            p->pane.crop[i] = pixel(p->pane.target[i] * (i % 2 ? sy : sx));
    }
    if (c->kind == SEARCH) {
        float icon = pixel(SEARCH_LENS_DP * d), gap = pixel(SEARCH_GAP_DP * d);
        float left = x + (w - v->search_width) * .5f;
        float cx = left + icon * .405f, cy = p->cy - icon * .095f;
        p->pane.alpha = pixel(c->alpha * 255);
        p->pane.stroke = icon * .11f;
        p->pane.x = cx;
        p->pane.y = cy;
        p->pane.lens = icon * .35f;
        p->pane.x0 = cx + .255f * icon;
        p->pane.y0 = cy + .255f * icon;
        p->pane.x1 = cx + .535f * icon;
        p->pane.y1 = cy + .535f * icon;
        p->pane.text_x = left + icon + gap;
        p->pane.text_y = p->cy + v->search_baseline;
    }
}

// The lens always draws before the tint. A moving backdrop clips away
// its stationary border. Launcher glass supplies its own rim instead.
static unsigned pane_layers(const struct dial_view *v, bool small) {
    if (v->controls & (small ? REPLACE_PILL : REPLACE_DOCK)) return DRAW_COATING_ONLY;
    switch ((v->controls >> MODE_SHIFT) & MODE_MASK) {
        case FAST: return DRAW_FAST;
        case AERO: return DRAW_AERO;
        case FROST: return DRAW_FROST;
    }
    if (!v->glass_width || !v->glass_height) return DRAW_FLAT;
    unsigned layers = DRAW_LENS;
    if (v->controls & PAN_SKY) layers |= DRAW_CLIP;
    if (v->launcher) return layers | DRAW_LAUNCHER;
    if (small && (v->controls & REDUCE_TINT)) return layers | DRAW_FLAT;
    return layers | ((v->controls & HAS_ACCENT) ? DRAW_ACCENT : 0);
}

// render() emits at most two adjacent grids, so page parity identifies
// the node. Store the page pair plus a static (0) or live (1..60) stamp.
// Very large page numbers always record and invalidate the previous tag.
void dial_page(float *p, const float *tags, unsigned page, int second) {
    unsigned slot = page & 1, pair = page >> 1;
    uint16_t tag;
    memcpy(&tag, (const unsigned char *)tags + slot * sizeof tag, sizeof tag);
    bool fits = pair <= (UINT16_MAX >> 6);
    unsigned fixed = fits ? pair << 6 : UINT16_MAX;
    unsigned live = fits ? fixed + 1 + second : UINT16_MAX;
    p[PAGE_NODE] = slot;
    p[PAGE_HIT] = !fits ? -1 : tag == fixed ? 0 : tag == live ? 1 : -1;
    p[PAGE_STATIC_TAG] = fixed;
    p[PAGE_CLOCK_TAG] = live;
}

// A retained grid contains only unpressed icons. Folder replay uses
// drawApp(op=0), so it needs the rounded local tile and miniature geometry,
// but no labels, glass requests, edit state or live folder-map pointer.
float dial_replay_app(const struct command *c, float offset, float unit, struct dial_row *out) {
    float x = pixel(c->x - offset);
    if (!out && !c->flags && c->alpha == 1) return c->x - x;
    // A read-only caller may also supply a dimmed or dragged test row.
    // Use the same inset arithmetic without mutating the source buffer.
    struct dial_row scratch;
    if (!out) out = &scratch;
    const struct dial_view replay = {.folder_unit = unit};
    out->op = app_plan(&replay, c, x, out);
    return c->x - out->app.x;
}

bool dial_frame(const struct dial_view *v, const struct command *scene, int count, struct dial_row *rows) {
    if (!v || !scene || !rows || count < 0 || count >= MAX_COMMANDS ||
        v->width <= 0 || v->height <= 0 || !(v->density > 0))
        return false;
    const struct command *page = nullptr;
    int run_end = 0;
    float offset = 0;
    int badge = v->controls & EDIT_BADGES ? dial_badge(v->elapsed) : 0;
    for (int i = 0; i < count; ++i) {
        const struct command *c = scene + i;
        struct dial_row *p = rows + i;
        int kind = (int)c->kind;
        p->op = DRAW_NONE;
        p->moving = 0;
        if (kind == PAGE_START) {
            unsigned transform = c->flags == 2 ? DRAW_ROTATE : c->flags == 3 ? DRAW_FLIP :
                                 c->flags == 4 ? DRAW_SCALE : 0;
            p->op = PAGE_START | transform;
            p->page.alpha = c->alpha < 1 ? pixel(c->alpha * 255) : -1;
            page = c;
            continue;
        }
        if (kind == PAGE_END) {
            p->op = PAGE_END;
            page = nullptr;
            continue;
        }
        if (kind == GRID_RUN) {
            if (v->retained && c->flags > 0 && c->flags < count - i) {
                p->op = GRID_RUN;
                run_end = i + 1 + (int)c->flags;
                offset = c->alpha;
                p->words[PAGE_PREPARED] = v->page_tags != nullptr;
                if (v->page_tags) {
                    dial_page(p->words, v->page_tags, (unsigned)gp_cast(c->slot), v->second);
                    if (p->words[PAGE_HIT] >= 0) {
                        // Keep the screen-space commands for touches and replay.
                        // No draw rows inside this run are read by Canvas.
                        p->words[PAGE_UNIT] = v->folder_unit;
                        i = run_end - 1;
                    }
                }
            }
            continue;
        }
        float x = c->x, y = c->y, w = c->w, h = c->h;
        float pad = kind == ICON ? w * .5f : 0;
        if (!page && i >= run_end && (x + w + pad < 0 || x - pad > v->width))
            continue;
        unsigned op = kind;
        p->cx = x + w * .5f;
        p->cy = y + h * .5f;
        bool widget = kind == CLOCK || kind == MONTH;
        p->moving = v->elapsed >= 0 && (widget || (kind == ICON && !c->flags));
        if (p->moving || widget)
            edit_pose((int)c->slot ^ v->seed, widget, v->elapsed, p->pose);
        if (kind == ICON) {
            op = app_plan(v, c, i < run_end ? pixel(x - offset) : x, p);
            if (op & DRAW_BADGE) p->words[port_offset_31(0)] = badge;
        } else if (widget) {
            widget_plan(v, c, page, p);
            int slot = kind - CLOCK;
            if (!slot) {
                if (v->controls & DIGITAL_DIAL) op |= DRAW_DIGITAL;
                if (v->controls & BITMAP_DIAL) op |= DRAW_FACE;
                if (v->controls & BARE_DIAL) op |= DRAW_BARE;
            }
            if (v->controls & (HAS_LEFT << slot)) op |= DRAW_HOSTED;
            else {
                if (v->controls & EDIT_BADGES) op |= DRAW_BADGE;
                if (!slot && (v->controls & LIVE_SECONDS)) op |= DRAW_SECONDS;
            }
            if (v->controls & (TITLE_LEFT << slot)) op |= DRAW_TITLE;
        } else if (kind == SEARCH || kind == DOCK) {
            pane_plan(v, c, p);
            op |= pane_layers(v, p->pane.small != 0);
            if (kind == SEARCH && c->alpha > 0) op |= DRAW_SEARCH;
        } else if (kind == DOT) {
            p->dot.radius = w * .5f;
            p->dot.alpha = (int)(c->alpha * 255);
        } else if (kind == DROP) {
            float gap = 4 * v->density;
            p->drop.left = x - gap;
            p->drop.top = y - gap;
            p->drop.right = x + w + gap;
            p->drop.bottom = y + h + gap;
            p->drop.radius = w * .26f;
            p->drop.stroke = c->flags ? 3 * v->density : v->density;
            if (c->flags) op |= DRAW_GROUP;
        }
        p->op = op | (p->moving ? DRAW_MOVE : 0);
    }
    return true;
}
