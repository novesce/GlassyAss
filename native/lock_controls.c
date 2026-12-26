// SPDX-License-Identifier: GPL-3.0-only
#include "lock_controls.h"
#include "control_edge.h"
#include "ported.h"

int background_preview(int32_t *out, int count, int height, float density) {
    if (count < 0 || count > CONTROL_SLOTS) return 0;
    int width = gp_min(port_dp(170, density), gp_max(port_dp(106, density), height / 5));
    int32_t grid[] = {8, 35, 18, 40, 4, width, port_background_preview_height(width)};
    memcpy(out, grid, sizeof grid);
    for (int i = 0; i < count; i++) {
        int x = port_background_icon_x(i), y = port_background_icon_y(i);
        int at = port_controls_preview_slot(i);
        out[at++] = x; out[at++] = y;
        out[at++] = port_offset_8(x); out[at++] = port_offset_8(y);
        out[at] = port_background_center_x(i); out[port_offset_1(at)] = port_background_center_y(i);
    }
    return port_controls_preview_slot(count);
}

void background_crop(float *out, int w, int ht, int sw, int sh) {
    float scale = gp_fmax(port_background_width(w) / sw, port_background_height(ht) / sh);
    float x = (w - sw * scale) * .5f, y = (ht - sh * scale) * .5f;
    out[0] = x; out[1] = y;
    out[2] = port_background_right(w, x); out[3] = port_background_bottom(ht, y);
}

// A positive side keeps tracking. Zero cancels and -1 requests opening.
int overlay_drag(int side, float x, float y, float down_x, float down_y, int slop) {
    int decision = cc_direction(side, x - down_x, y - down_y, slop);
    return port_overlay_drag_decided(decision) ? (port_overlay_drag_open(decision) ? -1 : 0) : side;
}
