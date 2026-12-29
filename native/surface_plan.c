// SPDX-License-Identifier: GPL-3.0-only
#include "surface_plan.h"
#include "look.h"
#include "material.h"
#include "power.h"
#include <math.h>
#include <string.h>
#include "ported.h"

static void widget_batch(float *p, const struct command *c, int kind, int op);
// The Android consumer can read these consecutive operands with get().
// Keep exact ARGB bits in the native-order byte view.
static void color(float *dst, int32_t argb) { memcpy(dst, &argb, sizeof argb); }

// A backdrop has an opaque plate and no border, even when a hosted view
// detached since presentation. Replaying again leaves this state unchanged.
static void plate(float *p, bool backdrop) {
    int at = port_surface_frame_data(0);
    float edge = p[at + 7];
    if (!port_scene_plate_border(backdrop, edge)) p[at + 7] = edge = 0;
    color(p + port_offset_9(at), port_surface_plate_fill(edge));
}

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
    int deferred_end = 0;
    float offset = 0, unit = 0;
    for (int i = 0; port_scene_command(i, count); ++i) {
        const struct command *c = &frame->scene[i];
        // Read the run before culling. Only materialize visible children,
        // even if a previous frame put completely different rows here.
        if (c->kind == GRID_RUN) {
            const float *p = frame->draw[i].words;
            if (p[0] == GRID_RUN && p[PAGE_PREPARED] && p[PAGE_HIT] >= 0 &&
                c->flags > 0 && c->flags < count - i) {
                deferred_end = i + 1 + (int)c->flags;
                offset = c->alpha;
                unit = p[PAGE_UNIT];
            }
            continue;
        }
        // The original visibility test uses width on both axes, even
        // for a rectangular widget. Retained pages still use screen X.
        if (port_scene_culled(c->x, c->w, v.width, c->y, v.height)) continue;
        int kind = (int)c->kind, slot = (int)c->slot;
        float value;
        if (port_scene_item(kind, slot) && slot < v.items)
            value = i < deferred_end
                ? dial_replay_app(c, offset, unit, rows ? rows + i : nullptr)
                : c->x - frame->draw[i].app.x;
        else if (port_scene_widget(kind) && !(v.hosted & (1u << port_scene_widget_index(kind))))
            value = port_scene_widget_height(c->w, c->h);
        else
            continue;
        if (rows) {
            float *p = rows[i].words;
            *next = port_surface_replay_row(i);
            next = p + port_offset_1(0);
            int op = (int)p[port_surface_replay_opcode(0)];
            if (port_surface_replay_app(kind)) {
                p[port_offset_29(0)] = value;
                rows[i].app.opacity = port_scene_tile_alpha(1.f);
            } else {
                if (port_surface_widget_hosted(op)) {
                    widget_batch(p, c, kind, op);
                    p[0] = op & ~DRAW_HOSTED;
                }
                plate(p, true);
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
        out[used] = i;
        out[port_offset_1(used)] = marks[index];
        out[port_offset_2(used)] = marks[port_dial_number_y(index)];
        used += DIGIT_STRIDE;
    }
    return used;
}

int surface_dial_render(bool icon, const float centers[DIAL_CENTERS], float out[DIAL_RENDER_FLOATS]) {
    int used = surface_dial(icon, out);
    // Normalize once to glyph space. At draw time the face supplies the
    // common translation and scale, including in folder miniatures.
    float scale = out[DIAL_MARKS + 2] / 64.f;
    out[DIAL_MARKS + 2] = scale;
    for (int at = DIAL_DIGITS; at < used; at += DIGIT_STRIDE) {
        int number = (int)out[at], index = 2 * (number - 1);
        out[at] = number + 6; // Surface.dates starts with seven weekdays.
        out[at + 1] = out[at + 1] / scale - centers[index];
        out[at + 2] = out[at + 2] / scale - centers[index + 1];
    }
    if (icon) {
        // Canvas rotates clockwise. Store tail and tip in the same unit
        // space as the hour/minute hands, without rotating the center cap.
        for (int s = 0; s < 60; ++s) {
            double angle = s * (3.14159265358979323846 / 30);
            float x = sin(angle), y = -cos(angle);
            out[used++] = -.066f * x;
            out[used++] = -.066f * y;
            out[used++] = .388f * x;
            out[used++] = .388f * y;
        }
    }
    return used;
}

void surface_faces(const float centers[DIAL_CENTERS], float out[FACE_WORDS]) {
    surface_dial_render(false, centers, out);
    surface_dial_render(true, centers, out + FACE_ICON);
    // Keep the two strokes separate and let Canvas rotate the same local
    // verticals. Pre-rotating the endpoints would change raster rounding.
    const float hands[] = {
        .011f, -.066f, .044f, -.244f,
        .011f, -.066f, .044f, -.344f,
        .0275f, .011f, .0165f
    };
    static_assert(FACE_HANDS + gnu_countof(hands) == FACE_WORDS);
    memcpy(out + FACE_HANDS, hands, sizeof hands);
}

// With a separate ARGB plane, emit the full radius and color per cell.
// Canvas instead uses Look keys and a single radius for the whole month.
static int month_plan(int offset, int days, float header, int width, int height,
                      const float *date, int32_t ink, int32_t weekend, int32_t today,
                      float *cells, int32_t *colors) {
    float centers[MONTH_FLOATS];
    if (!date || !cells || !month_layout(offset, days, header, width, height, centers)) return 0;
    int count = 7 + days;
    bool bold = true; // The month title and weekday headings use the same face.
    if (!colors) cells[CALENDAR_RADIUS] = centers[MONTH_FLOATS - 1];
    for (int cell = 0; port_canvas_cell_more(cell, count); ++cell) {
        int at = port_canvas_cell_offset(cell);
        int day = port_canvas_day_number(cell);
        bool heading = port_canvas_heading(cell);
        int index = heading ? port_weekday_x(cell) : port_date_position(day);
        int role = heading ? 0 : (int)date[port_date_label(day)];
        cells[at] = centers[index];
        cells[port_offset_1(at)] = centers[heading ? port_weekday_y(cell) : port_date_y(index)];
        float radius = port_is_today(role) ? centers[MONTH_FLOATS - 1] : 0;
        int32_t key = heading ? port_weekday_color(cell, weekend, ink)
            : port_is_today(role) ? today : port_date_ink(role, weekend, ink);
        if (colors) {
            colors[cell] = key;
            cells[port_offset_2(at)] = radius;
        } else {
            if (port_draw_month_highlight(radius)) bold = true;
            else if (bold && port_draw_month_day(cell)) {
                key = -key; // Restore the weighted regular face once per run.
                bold = false;
            }
            cells[port_offset_2(at)] = key;
        }
    }
    return count;
}

int surface_month(int offset, int days, float header, int width, int height,
                  const float date[DIAL_DATE], int32_t ink, int32_t weekend, int32_t today,
                  struct surface_month *out) {
    return out ? month_plan(offset, days, header, width, height, date, ink, weekend, today,
                            out->cells, out->colors) : 0;
}

int surface_calendar(int offset, int days, float header, int width, int height,
                     const float date[DIAL_DATE], float data[CALENDAR_WORDS]) {
    return month_plan(offset, days, header, width, height, date, LK_DAY, LK_WEEKEND, LK_TODAY,
                      data, nullptr);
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

// The two source rows at the join are identical. A split must retain the
// original wallpaper crop for the first draw and interpolate in destination
// space in exactly the order RectF.height() used on Android.
static int glass_slice(int offset, int top, int bottom, bool empty,
                       float y, float end, float *lower) {
    if (port_canvas_no_split(offset) || top >= offset) return 0;
    if (bottom <= port_offset_2(offset) || empty) return CANVAS_WALL;
    *lower = y + (end - y) * (offset - top) / (bottom - top);
    return CANVAS_WALL | CANVAS_LOWER;
}

static void pane_batch(float *p, const struct command *c, int op, int offset) {
    float x = c->x, y = c->y, w = c->w, h = c->h;
    int at = port_canvas_pane_data(0);
    p[port_offset_2(0)] = port_surface_pane_slot(p[port_surface_pane_size_index(at)] != 0);
    int mode = !port_surface_pane_original(op) ? 0 : port_surface_pane_aero(op) ? 1 :
        port_surface_pane_solid(op) ? (port_surface_pane_frost(op) ? 3 : 2) :
        !port_surface_pane_lens(op) ? 4 : port_surface_pane_launcher(op) ? 5 :
        port_surface_pane_clip(false, op) ? 6 : 7;
    p[port_offset_3(0)] = mode;
    if (!port_canvas_pane_visible(mode)) return;
    if (port_canvas_aero_mode(mode)) {
        p[port_offset_4(0)] = port_surface_aero_left(x); p[port_offset_5(0)] = port_surface_aero_top(y);
        p[port_offset_6(0)] = port_surface_aero_right(x, w); p[port_offset_7(0)] = port_surface_aero_bottom(y, h);
        return;
    }
    p[port_offset_4(0)] = port_surface_pane_right(x, w);
    p[port_offset_5(0)] = port_surface_pane_bottom(y, h);
    // Pane commands never carry an app badge, focus, hosted view or
    // caption. Reuse those bits for the fill index and the clip operation.
    static_assert((int)BRUSH_FROST <= (int)CANVAS_PAINT_MASK);
    if (port_canvas_solid_mode(mode)) {
        int fill = port_canvas_frost_mode(mode) ? BRUSH_FROST : BRUSH_FAST;
        p[0] = op | (fill << CANVAS_PAINT_SHIFT);
        p[at + 10] = p[at]; // Full-size stroke, no inset.
        color(p + port_offset_6(0), port_surface_pane_solid_rim(port_canvas_frost_mode(mode)));
        return;
    }
    bool flat = port_canvas_flat_ink(op);
    int fill = flat ? BRUSH_FLAT : c->kind == DOCK ? BRUSH_DOCK : BRUSH_SEARCH;
    op |= fill << CANVAS_PAINT_SHIFT;
    color(p + port_offset_6(0), port_surface_pane_rim(flat));
    float border = p[port_canvas_border(at)];
    p[port_offset_7(0)] = port_surface_pane_inset_x(border);
    p[port_offset_8(0)] = port_surface_pane_inset_y(border);
    if (port_canvas_glass_mode(mode)) {
        int top = gp_cast(p[port_offset_2(at)]), bottom = gp_cast(p[port_offset_4(at)]);
        bool empty = p[port_offset_1(at)] >= p[port_offset_3(at)] || top >= bottom;
        int layer = glass_slice(offset, top, bottom, empty, p[port_offset_6(at)], p[port_offset_8(at)], p + 20);
        if (!layer) {
            p[port_offset_2(at)] = top + port_canvas_shift_crop(offset);
            p[port_offset_4(at)] = bottom + port_canvas_shift_crop(offset);
        }
        op |= layer;
        if (mode != 7) op |= CANVAS_MASK_PATH;
    }
    p[0] = op;
}

// Preserve the hosted layout until WidgetSlots.finish. Built-in plates reuse
// its ten operands, leaving twelve for three distinct bitmap destinations.
static void widget_batch(float *p, const struct command *c, int kind, int op) {
    int at = port_canvas_plate_data(0);
    float *q = p + at;
    float w = port_surface_widget_side(c->w, c->h), x = p[port_offset_21(at)], y = p[port_offset_22(at)];
    float corner = p[port_surface_widget_corner(at)], edge = p[port_surface_widget_edge(at)];
    q[0] = c->x; q[1] = c->y; q[2] = c->w; q[3] = c->h;
    q[4] = port_surface_plate_right(c->x, c->w); q[5] = port_surface_plate_bottom(c->y, c->h);
    q[6] = corner; q[7] = edge; q[8] = port_surface_plate_slot(kind);
    plate(p, false);
    int mode = !port_surface_widget_clock(kind) ? 0 : port_surface_clock_digital(op) ? -1 :
        port_surface_clock_bitmap(op) ? port_surface_clock_layers(op) : port_surface_clock_bare(op) ? 2 : 1;
    p[port_offset_10(at)] = mode;
    if (!port_canvas_clock_mode(mode)) {
        float *rect = p + port_offset_11(at);
        rect[0] = x; rect[1] = y;
        rect[2] = port_surface_month_right(x, w); rect[3] = port_surface_month_bottom(y, w);
    } else if (port_canvas_bitmap_mode(mode)) {
        // Base and hour share one rectangle. Read both insets before
        // overwriting the last four words with the seconds rectangle.
        float *rect = p + port_offset_11(at);
        for (int i = 1; port_canvas_face_more(i, mode); ++i, rect += 4) {
            float inset = port_canvas_face_rect(i) ? p[port_surface_clock_inset(at, i)] : 0;
            rect[0] = port_surface_clock_left(x, inset); rect[1] = port_surface_clock_top(y, inset);
            rect[2] = port_surface_clock_right(x, w, inset); rect[3] = port_surface_clock_bottom(y, w, inset);
        }
    } else {
        // Keep the round fallback until Android has formatted the first minute.
        int hands = port_surface_clock_no_seconds(op) ? 2 : 3;
        p[port_offset_11(at)] = hands;
        float ends[] = {q[14], q[15], q[18]}, tail = q[17];
        q[21] = q[13]; q[22] = q[16];
        float *line = p + port_offset_12(at) + 1;
        for (int i = 0; port_canvas_hand_more(i, hands); ++i) {
            *line++ = port_canvas_hand_tail(i) ? tail : p[port_canvas_clock_y(0)];
            *line++ = ends[i];
        }
        if (port_canvas_digital_mode(mode)) {
            p[port_offset_19(at)] = w;
            p[port_offset_20(at)] = port_surface_clock_text_size(w);
        }
    }
}

static void clock_angles(float *meta, const float *a) {
    enum { base = (MAX_COMMANDS - 1) * DIAL_WORDS };
    meta[port_canvas_hand_angle(0) - base] = a[port_surface_hour_angle(0)];
    meta[port_canvas_hand_angle(1) - base] = a[port_surface_minute_angle(0)];
    meta[port_canvas_hand_angle(2) - base] = a[port_surface_second_angle(0)];
    for (int i = 0; i < 4; ++i)
        meta[port_canvas_face_angle(i) - base] = port_surface_clock_base(i) ? 0 : a[port_surface_clock_angle(0, i)];
}

static void app_batch(float *p, const struct command *c, int op, float *meta, const struct command *m) {
    int at = port_canvas_app_data(0);
    if (port_canvas_focused(op)) {
        float *focus = meta + CANVAS_FOCUS;
        focus[0] = c->x; focus[1] = c->y;
        focus[2] = c->x + c->w; focus[3] = c->y + c->h;
        focus[4] = p[port_canvas_focus_rx(at)]; focus[5] = p[port_canvas_focus_ry(at)];
        focus[6] = m->x; focus[7] = p[port_canvas_focus_cx(0)]; focus[8] = p[port_canvas_focus_cy(0)];
        color(focus + 9, (int32_t)((uint32_t)gp_cast(m->y * 255) << 24));
    }
    // After copying the spotlight, its radii are free even when the
    // low-memory folder map is absent and the lens operands are live.
    if (op & DRAW_BADGE) {
        float r = port_canvas_badge_radius(c->w);
        p[19] = r; p[20] = port_canvas_badge_width(c->w);
        p[port_offset_29(0)] = port_canvas_badge_left(c->x, r); p[port_offset_30(0)] = port_canvas_badge_right(c->x, r);
    }
}

int surface_present(struct dial_buffer *f, int result, struct surface_view view, int second, int time) {
    if ((unsigned)second >= 60 || (unsigned)time >= 12 * 60) return INT32_MIN;
    float tick[DIAL_ANGLES];
    dial_tick(time, second, tick);
    int count = surface_batch(f, result, view, tick);
    return port_main_invalid_commands(count) ? INT32_MIN : result;
}

int surface_batch(struct dial_buffer *f, int result, struct surface_view v, const float angles[DIAL_ANGLES]) {
    int count = port_surface_frame_count(result);
    if (!f || !angles || count < 0 || count >= MAX_COMMANDS) return -1;
    const struct command *m = f->scene + MAX_COMMANDS - 1;
    float *meta = f->draw[MAX_COMMANDS - 1].words;
    int wait = port_surface_frame_waiting(count) ? (int)m->flags : 0;
    meta[1] = port_surface_frame_animating(result) || v.editing ? 0 : port_surface_frame_delay(wait);
    meta[2] = port_surface_frame_repeat(result) ? m->kind : 0;
    int signals = port_surface_frame_haptic(count) && m->alpha > 0 ? CANVAS_HAPTIC : 0;
    meta[4] = port_surface_frame_no_focus(count) ? -1 : m->slot;
    meta[5] = port_surface_frame_invalidate(v.shade, (int)meta[4]);
    if (meta[5]) signals |= CANVAS_INVALIDATE_SLOTS;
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
        next = p + port_offset_1(0);
        int kind = port_surface_frame_kind(op);
        if (port_surface_frame_restore(kind)) continue;
        const struct command *c = f->scene + i;
        float *q = p + port_surface_frame_data(0);
        if (port_surface_frame_retained(kind)) {
            int start = port_offset_1(i), run = (int)c->flags;
            if (run < 0 || run > count - start) return -1;
            q[0] = c->slot; q[1] = c->alpha; q[2] = port_surface_retained_row(start);
            q[3] = port_surface_retained_row(start + run);
            if (!p[PAGE_PREPARED])
                dial_page(p, meta + CANVAS_PAGES, (unsigned)gp_cast(c->slot), gp_cast(angles[4]) / 6);
            if (p[PAGE_HIT] > 0) signals |= CANVAS_TICK;
            i += run;
        } else if (port_surface_frame_app(kind)) {
            app_batch(p, c, op, meta, m);
        } else if (port_surface_page_start(kind)) {
            // Emit the final page opcode. A plain page needs only its alpha.
            int transform = port_surface_page_rotate(op) ? 1 : port_surface_page_flip(op) ? 2 :
                            port_surface_page_scale(op) ? 3 : 0;
            if (!transform) continue;
            q[2] = c->x; q[3] = c->y;
            if (port_scene_page_flip(transform)) {
                p[0] = CANVAS_FLIP;
                q[4] = port_surface_camera_rotation(c->h); q[5] = port_surface_camera_z(v.density);
                q[6] = port_surface_camera_x(c->x); q[7] = port_surface_camera_y(c->y);
            } else if (port_scene_page_rotate(transform)) {
                p[0] = CANVAS_ROTATE;
                q[4] = c->h;
            } else if (port_scene_page_scale(transform)) {
                p[0] = CANVAS_SCALE;
                q[4] = c->w;
            }
        } else if (kind == CLOCK || kind == MONTH) {
            if (!port_surface_widget_hosted(op)) {
                widget_batch(p, c, kind, op);
                if (op & DRAW_SECONDS) signals |= CANVAS_TICK;
            }
        } else if (kind == DOCK || kind == SEARCH) {
            pane_batch(p, c, op, gp_cast(meta[CANVAS_SPLIT]));
        } else if (kind == DOT) {
            // One sequential read per primitive. The unused label positions
            // immediately precede the radius or rectangle in the draw row.
            int at = port_scene_primitive_data(0);
            p[7] = p[port_scene_dot_x(0)]; p[8] = p[port_scene_dot_y(0)];
            p[6] = p[port_offset_1(at)];
        } else if (kind == DROP) {
            int at = port_scene_primitive_data(0);
            p[7] = p[port_offset_5(at)]; p[8] = p[port_offset_4(at)];
            color(p + port_offset_6(at), port_surface_drop_color(op));
        }
    }
    *next = -1;
    meta[3] = signals;
    return count;
}

// Replay follows the original screen-space culling, independent of the
// retained-page chain. Reset opacity and plate styles for the backdrop.
int surface_folder(struct dial_buffer *f, int count, struct surface_backdrop v,
                   const float angles[DIAL_ANGLES]) {
    if (!f || !angles) return 0;
    float *meta = f->draw[MAX_COMMANDS - 1].words;
    int end = replay(f, count, v, meta + 20, f->draw);
    if (!port_surface_empty_replay(end)) {
        clock_angles(meta, angles);
        if (meta[22]) {
            int height = gp_cast(meta[CANVAS_HEIGHT]), offset = gp_cast(meta[CANVAS_SPLIT]);
            meta[27] = glass_slice(offset, 0, height, height <= 0, meta[24], meta[26], meta + 28);
        }
    }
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
        out[port_canvas_title_slot(i)] = l.widget_width + port_surface_title_adjustment(span, pitch);
    }
    out[19] = port_surface_fallback_width((int)l.small_width);
    out[20] = port_surface_fallback_height((int)l.small_height);
}

void surface_scene(float density, const int32_t profile[SURFACE_PROFILE], const int32_t *look,
                   struct scene_options s, float out[SCENE_LAYOUT]) {
    surface_layout(profile[0], profile[1], density, s.themed, profile, out);
    int weight = look[LK_WEIGHT];
    // Fixed icon cells share their bottom space with the next touch
    // target. Fit the system scale inside it, retaining the saved font
    // percentage. Scrollable headings and lists scale independently.
    float scale = s.caption_scale > 0 ? fminf(1.35f, s.caption_scale) : 1.f;
    float label = look_label_size(profile[14], look[LK_FONT]);
    float gap = (profile[27] - profile[15]) * .52f;
    out[SCENE_FONT] = fminf(label * scale, fmaxf(label, gap));
    out[SCENE_APP_LABEL] = look_label_size(13 * density, look[LK_FONT]) * scale;
    out[SCENE_FACE] = port_scene_caption_bold(weight) ? 2 : port_scene_caption_regular(weight) ? 1 : 0;
    if (!port_scene_caption_optical(weight)) out[1] = 0;
    out[SCENE_STYLE] = dial_style(look, s.themed, s.labels, s.lite);

    // Downsample only the wallpaper. The blur pyramid and optical radius
    // above still use the full bake dimensions, including on odd sizes.
    int width = gp_cast(out[7]), height = gp_cast(out[8]);
    int shift = s.lite ? wallpaper_shift(width, height, s.tiny) : 0;
    out[7] = width = gp_max(1, width >> shift);
    out[8] = height = gp_max(1, height >> shift);
    out[SCENE_FROST_W] = gp_max(1, width / 3);
    out[SCENE_FROST_H] = gp_max(1, height / 3);
    float radius = port_canvas_badge_radius(profile[15]);
    out[SCENE_BADGE_RADIUS] = radius;
    out[SCENE_BADGE_WIDTH] = port_canvas_badge_width(profile[15]);
    out[SCENE_BADGE_HALF] = port_canvas_badge_right(0, radius);
    bool first = !s.wallpaper_width;
    int flags = port_scene_tablet_motion(profile[8] != 0, profile[9] != 0) ? TABLET_MOTION : 0;
    if (port_scene_layout_unchanged(s.refresh) && (!first || s.baking)) flags |= KEEP_SCENE;
    if (!first && port_scene_palette_match(s.wallpaper_type, s.palette) && port_scene_builtin_sky(s.palette) &&
        s.wallpaper_width == width && s.wallpaper_height == height) flags |= REUSE_SKY;
    if (port_scene_cache_eligible(first, s.lite, s.palette) && s.optics) flags |= COLD_SCENE;
    out[SCENE_FLAGS] = flags;
}

void surface_cover(int width, int height, int sw, int sh, float out[4]) {
    float z = gp_fmax(port_scene_cover_width(width) / sw, port_scene_cover_height(height) / sh);
    float x = (width - z * sw) / 2, y = (height - z * sh) / 2;
    out[0] = x; out[1] = y;
    out[2] = port_scene_cover_right(width, x); out[3] = port_scene_cover_bottom(height, y);
}

void surface_profile(struct surface_screen s, int32_t out[SURFACE_SCREEN]) {
    float search = s.text_width + gp_round(SEARCH_LENS_DP * s.density)
        + gp_round(SEARCH_GAP_DP * s.density);
    int padding = gp_round(SEARCH_INSET_DP * s.density);
    bool tablet = s.smallest_dp >= 500 || s.width_dp >= 600;
    int32_t profile[SURFACE_SCREEN] = {
        s.width, s.height, s.top, s.bottom, s.left, s.right, s.columns,
        (int32_t)((uint32_t)gp_cast(ceilf(search)) + 2u * (uint32_t)padding),
        s.smallest_dp >= 720 ? 2 : tablet, s.hinge, s.rtl,
        !s.labels ? -1 : !s.flexible, s.percent, s.slots, [SURFACE_SEARCH_WIDTH] = gp_bits(search),
        [19] = s.transition, s.paging_slop, s.touch_slop, [28] = s.rows, s.offset
    };
    memcpy(out, profile, sizeof profile);
}

void surface_brushes(const int32_t *v, const int32_t *defaults, const int32_t *base,
                     const int32_t *ink, struct surface_material t, int32_t out[SURFACE_BRUSHES]) {
    out[BRUSH_DOCK] = ink[INK_DOCK];
    out[BRUSH_SEARCH] = ink[INK_PILL];
    out[BRUSH_FLAT] = base[HOME_FLAT];
    out[BRUSH_FAST] = t.night ? (int32_t)0xff263958 : base[HOME_FLAT];
    out[BRUSH_FROST] = base[HOME_FROST];
    out[BRUSH_FOLDER] = t.style & FOLDER_LENS ? base[t.lens ? HOME_CELL : HOME_FLAT] : 0;
    // Original uses the per-row color (different on backdrop replay).
    // Glass draws a translucent base. Other finishes supply their own base.
    for (int i = 0; i < 2; ++i) {
        int mode = look_surface(v, LK_LEFT + i)[LK_MODE];
        out[BRUSH_LEFT + i] = mode == LK_ORIGINAL ? -1 : mode == LK_GLASS ? 0x44282939 : 0;
    }
    out[BRUSH_TITLE] = v[LK_WIDGET_INK] ?: ink[INK_CAPTION];
    out[BRUSH_FACE] = v[LK_FACE] ?: defaults[LK_FACE - LK_INK];
    out[BRUSH_HOUR] = v[LK_CLOCK] ?: defaults[LK_CLOCK - LK_INK];
    out[BRUSH_SECOND] = v[LK_HAND] ?: defaults[LK_HAND - LK_INK];
    out[BRUSH_DIGITAL] = v[LK_CLOCK] ?: -1;
    out[BRUSH_MARK] = v[LK_MARK] ?: defaults[LK_MARK - LK_INK];
    out[BRUSH_NUMBER] = v[LK_MARK] ?: (int32_t)0xff000000;
    uint32_t sky = v[LK_SKY] ?: defaults[LK_SKY - LK_INK];
    unsigned alpha = (unsigned)v[LK_WASH] * 255u / 100u;
    out[BRUSH_WASH] = v[LK_WASH] ? (int32_t)((sky & 0xffffff) | (alpha << 24)) : 0;
    out[BRUSH_BACKGROUND] = t.mode == FAST ? (int32_t)0xff0a142c : (int32_t)0xff1c3460;
    unsigned controls = t.style | ((unsigned)t.mode << MODE_SHIFT);
    if (t.reduced) controls |= REDUCE_TINT;
    if (ink[INK_ACCENT]) controls |= HAS_ACCENT;
    out[BRUSH_CONTROLS] = controls;
    out[BRUSH_RESIZE_LEFT] = controls & ~TITLE_LEFT;
    out[BRUSH_RESIZE_RIGHT] = controls & ~TITLE_RIGHT;
    // Hosted siblings sample the edit clock independently of Home. Keep
    // the same millisecond truncation for both without a JNI call per badge.
    for (int i = 0; i <= BADGE_DURATION; ++i)
        out[BRUSH_BADGE + i] = dial_badge(BADGE_DELAY + i);
}
