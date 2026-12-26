// SPDX-License-Identifier: GPL-3.0-only
#include "surface_plan.h"
#include <string.h>
#include "ported.h"

static void widget_batch(float *p, const struct command *c, int kind, int op);

static int replay(const struct dial_buffer *frame, int count, struct surface_backdrop v,
                  float *out, struct dial_row *rows) {
    if (!frame || !out || count < 0 || count >= MAX_COMMANDS ||
        port_invalid_scene(v.width, v.height, v.backdrop_width, v.backdrop_height))
        return 0;

    out[0] = port_scene_x_scale(v.backdrop_width, v.width);
    out[1] = port_scene_y_scale(v.backdrop_height, v.height);
    bool pan = port_scene_has_travel(v.sky_extra);
    out[2] = v.glass && !pan;
    if (pan) {
        float extra = port_sky_inset(v.sky_extra, v.height);
        out[3] = port_sky_start(v.sky_left, v.width);
        out[4] = port_sky_top(extra);
        out[5] = port_sky_end(v.sky_left, v.sky_extra, v.width);
        out[6] = port_sky_bottom(v.height, extra);
    } else {
        out[3] = out[4] = 0;
        out[5] = v.width;
        out[6] = v.height;
    }

    float *next = rows ? rows[MAX_COMMANDS - 1].words + 19 : nullptr;
    int used = REPLAY_HEADER;
    for (int i = 0; port_scene_command(i, count); ++i) {
        const struct command *c = &frame->scene[i];
        // The original visibility test uses width on both axes, even
        // for a rectangular widget. Retained pages still use screen X.
        if (port_scene_culled(c->x, c->w, v.width, c->y, v.height)) continue;
        int kind = (int)c->kind, slot = (int)c->slot;
        float value;
        if (port_scene_item(kind, slot) && slot < v.items)
            value = c->x - frame->draw[i].app.x;
        else if (port_scene_widget(kind) && !(v.hosted & (1u << port_scene_widget_index(kind))))
            value = port_scene_widget_height(c->w, c->h);
        else
            continue;
        if (rows) {
            float *p = rows[i].words;
            *next = port_surface_replay_row(i);
            next = p + 1;
            int op = (int)p[port_surface_replay_opcode(0)];
            if (port_surface_replay_app(kind)) p[29] = value;
            else if (port_surface_widget_hosted(op)) {
                // A provider may have detached since this frame was presented.
                widget_batch(p, c, kind, op);
                p[0] = op & ~DRAW_HOSTED;
            }
        } else {
            out[used] = kind;
            out[used + 1] = i;
            out[used + 2] = value;
        }
        used += REPLAY_STRIDE;
    }
    if (next) *next = -1;
    return used;
}

int surface_replay(const struct dial_buffer *frame, int count, struct surface_backdrop v,
                   float out[REPLAY_FLOATS]) {
    return replay(frame, count, v, out, nullptr);
}

int surface_dial(bool icon, float out[DIAL_PLAN_FLOATS]) {
    float marks[DIAL_FLOATS];
    clock_dial(icon, marks);
    memcpy(out, marks, DIAL_MARKS * sizeof(float));
    out[DIAL_MARKS] = port_dial_bold_weight(icon);
    out[DIAL_MARKS + 1] = port_dial_light_weight(icon);
    out[DIAL_MARKS + 2] = port_dial_text_size(icon, 1.f);
    int step = port_dial_number_step(icon), used = DIAL_DIGITS;
    for (int i = step; port_dial_valid_number(i); i += step) {
        int index = port_dial_number_x(i);
        out[used++] = i;
        out[used++] = marks[index];
        out[used++] = marks[port_dial_number_y(index)];
    }
    return used;
}

int surface_month(int offset, int days, float header, int width, int height,
                  const float date[DIAL_DATE], int32_t ink, int32_t weekend, int32_t today,
                  struct surface_month *out) {
    float centers[MONTH_FLOATS];
    if (!date || !out || !month_layout(offset, days, header, width, height, centers)) return 0;
    int n = 0;
    for (int i = 0; port_is_weekday_index(i); ++i) {
        float *cell = out->cells + MONTH_STRIDE * n;
        cell[0] = centers[port_weekday_x(i)];
        cell[1] = centers[port_weekday_y(i)];
        cell[2] = 0;
        out->colors[n++] = port_weekday_color(i, weekend, ink);
    }
    for (int i = 1; port_is_month_day(i, days); ++i) {
        int role = (int)date[port_date_label(i)];
        int index = port_date_position(i);
        float *cell = out->cells + MONTH_STRIDE * n;
        cell[0] = centers[index];
        cell[1] = centers[port_date_y(index)];
        cell[2] = port_is_today(role) ? centers[MONTH_FLOATS - 1] : 0;
        out->colors[n++] = port_is_today(role) ? today : port_date_ink(role, weekend, ink);
    }
    return n;
}

bool surface_icon(struct icon_fit box, int edge, float out[ICON_CROP_WORDS]) {
    if (edge < 1 || edge > 4096 || box.left < 0 || box.top < 0 ||
        box.right > edge || box.bottom > edge || box.left >= box.right || box.top >= box.bottom)
        return false;
    int w = box.right - box.left, h = box.bottom - box.top;
    float scale = port_icon_extent(box.fill, edge) / gp_max(w, h);
    float l = (edge - scale * w) * .5f, t = (edge - scale * h) * .5f;
    out[0] = box.left;
    out[1] = box.top;
    out[2] = box.right;
    out[3] = box.bottom;
    out[4] = l;
    out[5] = t;
    out[6] = port_icon_right(edge, l);
    out[7] = port_icon_bottom(edge, t);
    return true;
}

// The Android consumer can read these consecutive operands with get().
// Keep exact ARGB bits in the native-order byte view.
static void color(float *dst, int32_t argb) { memcpy(dst, &argb, sizeof argb); }

static void pane_batch(float *p, const struct command *c, int op) {
    // Panes never move and have no labels. Reuse those seven words.
    float x = c->x, y = c->y, w = c->w, h = c->h;
    int at = port_surface_frame_data(0);
    p[2] = port_surface_pane_slot(p[port_surface_pane_size_index(at)] != 0);
    if (!port_surface_pane_original(op)) { p[3] = 0; return; }
    if (port_surface_pane_aero(op)) {
        p[3] = 1;
        p[4] = port_surface_aero_left(x); p[5] = port_surface_aero_top(y);
        p[6] = port_surface_aero_right(x, w); p[7] = port_surface_aero_bottom(y, h);
        return;
    }
    p[4] = port_surface_pane_right(x, w); p[5] = port_surface_pane_bottom(y, h);
    if (port_surface_pane_solid(op)) {
        bool frost = port_surface_pane_frost(op);
        p[3] = frost ? 3 : 2;
        color(p + 6, port_surface_pane_solid_rim(frost));
        return;
    }
    bool lens = port_surface_pane_lens(op), launcher = port_surface_pane_launcher(op);
    p[3] = !lens ? 4 : launcher ? 5 : port_surface_pane_clip(launcher, op) ? 6 : 7;
    color(p + 6, port_surface_pane_rim(port_surface_pane_flat(op)));
    p[7] = port_surface_pane_inset_x(p[port_surface_pane_border(at)]);
    p[8] = port_surface_pane_inset_y(p[port_surface_pane_border(at)]);
}

// Preserve the hosted layout until WidgetSlots.finish. Built-in plates reuse
// its ten operands, leaving twelve for three distinct bitmap destinations.
static void widget_batch(float *p, const struct command *c, int kind, int op) {
    int at = port_surface_clock_data(0);
    float *q = p + at;
    float w = port_surface_widget_side(c->w, c->h), x = p[port_offset_21(at)], y = p[port_offset_22(at)];
    float corner = p[port_surface_widget_corner(at)], edge = p[port_surface_widget_edge(at)];
    q[0] = c->x; q[1] = c->y; q[2] = c->w; q[3] = c->h;
    q[4] = port_surface_plate_right(c->x, c->w); q[5] = port_surface_plate_bottom(c->y, c->h);
    q[6] = corner; q[7] = edge; q[8] = port_surface_plate_slot(kind);
    color(q + 9, port_surface_plate_fill(edge));
    if (!port_surface_widget_clock(kind)) {
        q[10] = 0;
        q[11] = x; q[12] = y; q[13] = port_surface_month_right(x, w); q[14] = port_surface_month_bottom(y, w);
    } else if (port_surface_clock_digital(op)) {
        // Keep the round fallback until Android has formatted the first minute.
        q[10] = -1; q[11] = port_surface_clock_no_seconds(op) ? 2 : 3;
        q[19] = w; q[20] = port_surface_clock_text_size(w);
    } else if (port_surface_clock_bitmap(op)) {
        int layers = port_surface_clock_layers(op);
        q[10] = layers;
        // Base and hour share one rectangle. Read both insets before
        // overwriting the last four words with the seconds rectangle.
        for (int i = 1; port_surface_clock_more(i, layers); ++i) {
            float inset = port_surface_clock_full_size(i) ? 0 : p[port_surface_clock_inset(at, i)];
            float *rect = q + 11 + (i - 1) * 4;
            rect[0] = port_surface_clock_left(x, inset); rect[1] = port_surface_clock_top(y, inset);
            rect[2] = port_surface_clock_right(x, w, inset); rect[3] = port_surface_clock_bottom(y, w, inset);
        }
    } else {
        q[10] = port_surface_clock_bare(op) ? 2 : 1;
        q[11] = port_surface_clock_no_seconds(op) ? 2 : 3;
        // Original radius through tip_y already form a contiguous batch.
    }
}

static void clock_angles(float *meta, const float *a) {
    meta[10] = a[port_surface_hour_angle(0)];
    meta[11] = a[port_surface_minute_angle(0)];
    meta[12] = a[port_surface_second_angle(0)];
    for (int i = 0; i < 4; ++i)
        meta[13 + i] = port_surface_clock_base(i) ? 0 : a[port_surface_clock_angle(0, i)];
}

static void app_batch(float *p, const struct command *c, int op) {
    int at = port_surface_app_data(0);
    float x = p[at], y = p[port_offset_1(at)], w = p[port_offset_2(at)];
    p[23] = c->slot;
    if (port_surface_folder_lens(op)) {
        p[24] = port_surface_folder_left(x); p[25] = port_surface_folder_top(y); p[26] = port_surface_folder_size(w);
    }
    p[27] = port_surface_folder_right(x, w); p[28] = port_surface_folder_bottom(y, w);
    if (port_surface_frame_focus(op) || (op & DRAW_BADGE)) {
        p[29] = c->x; p[30] = c->y; p[31] = c->w;
    }
}

int surface_batch(struct dial_buffer *f, int result, struct surface_view v, const float angles[DIAL_ANGLES]) {
    int count = port_surface_frame_count(result);
    if (!f || !angles || count < 0 || count >= MAX_COMMANDS) return -1;
    const struct command *m = f->scene + MAX_COMMANDS - 1;
    float *meta = f->draw[MAX_COMMANDS - 1].words;
    int wait = port_surface_frame_waiting(count) ? (int)m->flags : 0;
    meta[1] = port_surface_frame_animating(result) || v.editing ? 0 : port_surface_frame_delay(wait);
    meta[2] = port_surface_frame_repeat(result) ? m->kind : 0;
    meta[3] = port_surface_frame_haptic(count) && m->alpha > 0;
    meta[4] = port_surface_frame_no_focus(count) ? -1 : m->slot;
    meta[5] = port_surface_frame_invalidate(v.shade, (int)meta[4]);
    float left = port_surface_frame_no_left(count) ? 0 : m->w, pan = port_surface_frame_no_pan(count) ? 0 : m->h;
    float extra = port_surface_sky_inset(pan, v.height);
    meta[6] = port_surface_sky_left(left, v.width); meta[7] = port_surface_sky_top(extra);
    meta[8] = port_surface_sky_right(left, pan, v.width); meta[9] = port_surface_sky_bottom(v.height, extra);
    clock_angles(meta, angles);
    meta[17] = left; meta[18] = pan;
    float *next = meta;
    for (int i = 0; port_surface_frame_more(i, count); ++i) {
        float *p = f->draw[i].words;
        int op = (int)p[port_surface_frame_opcode(0)];
        if (port_surface_frame_skip(op)) continue;
        *next = port_surface_frame_row(i);
        next = p + 1;
        int kind = port_surface_frame_kind(op);
        if (port_surface_frame_restore(kind)) continue;
        const struct command *c = f->scene + i;
        float *q = p + port_surface_frame_data(0);
        if (port_surface_frame_retained(kind)) {
            int start = port_offset_1(i), run = (int)c->flags;
            if (run < 0 || run > count - start) return -1;
            q[0] = c->slot; q[1] = c->alpha; q[2] = port_surface_retained_row(start);
            for (int k = start; port_surface_retained_more(k, start, run); ++k)
                app_batch(f->draw[k].words, f->scene + k, (int)f->draw[k].op);
            q[3] = port_surface_retained_row(start + run);
            i += run;
        } else if (port_surface_frame_app(kind)) {
            app_batch(p, c, op);
        } else if (port_surface_page_start(kind)) {
            q[1] = port_surface_page_rotate(op) ? 1 : port_surface_page_flip(op) ? 2 : port_surface_page_scale(op) ? 3 : 0;
            q[2] = c->x; q[3] = c->y;
            q[4] = q[1] == 3 ? c->w : c->h;
            if (q[1] == 2) {
                q[4] = port_surface_camera_rotation(c->h); q[5] = port_surface_camera_z(v.density);
                q[6] = port_surface_camera_x(c->x); q[7] = port_surface_camera_y(c->y);
            }
        } else if (kind == CLOCK || kind == MONTH) {
            if (!port_surface_widget_hosted(op)) widget_batch(p, c, kind, op);
        } else if (kind == DOCK || kind == SEARCH) {
            pane_batch(p, c, op);
        } else if (kind == DROP) {
            color(q + 6, port_surface_drop_color(op));
        }
    }
    *next = -1;
    return count;
}

// Replay follows the original screen-space culling, independent of the
// retained-page chain. Only the links and one app translation need updating.
int surface_folder(struct dial_buffer *f, int count, struct surface_backdrop v,
                   const float angles[DIAL_ANGLES]) {
    if (!f || !angles) return 0;
    float *meta = f->draw[MAX_COMMANDS - 1].words;
    int end = replay(f, count, v, meta + 20, f->draw);
    if (!port_surface_empty_replay(end)) clock_angles(meta, angles);
    return end;
}

void surface_layout(int width, int height, float density, bool themed,
                    const int32_t profile[SURFACE_PROFILE], float out[SURFACE_LAYOUT]) {
    int pitch = profile[18], icon = profile[15];
    struct dial_layout l = dial_layout(width, height, density, pitch, icon, profile[14], themed);
    out[0] = l.spacing; out[1] = l.weight; out[2] = l.baseline; out[3] = l.caption_width;
    out[4] = port_surface_rim_size(icon); out[5] = l.folder_unit; out[6] = port_surface_launcher_blur(l.scale);
    out[7] = l.width; out[8] = l.height;
    out[9] = l.small_width; out[10] = l.small_height;
    out[11] = l.control_width; out[12] = l.control_height;
    out[13] = l.shelf_width; out[14] = l.shelf_height;
    out[15] = l.backdrop_width; out[16] = l.backdrop_height;
    for (int i = 0; port_surface_title_more(i); ++i) {
        int span = gp_max(1, profile[port_surface_title_span(i)]);
        out[17 + i] = l.widget_width + port_surface_title_adjustment(span, pitch);
    }
    out[19] = port_surface_fallback_width((int)l.small_width);
    out[20] = port_surface_fallback_height((int)l.small_height);
}
