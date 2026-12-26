// SPDX-License-Identifier: GPL-3.0-only
#include "surface_plan.h"
#include <string.h>
#include "ported.h"

int surface_replay(const struct dial_buffer *frame, int count, struct surface_backdrop v,
                   float out[REPLAY_FLOATS]) {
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
        out[used++] = kind;
        out[used++] = i;
        out[used++] = value;
    }
    return used;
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
