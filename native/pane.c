// SPDX-License-Identifier: GPL-3.0-only
#include "pane.h"
#include "material.h"
#include "gnu23.h"
#include "ported.h"
#include <math.h>

struct pane_style pane_style(uint32_t color, uint32_t wallpaper, float radius, float depth,
                             bool rim, bool source, bool folder, bool nav, int scrim,
                             bool cell, int x, int y, int size) {
    uint32_t fill = !rim || source || port_pane_shallow(depth) || port_pane_deep(depth) || (color >> 24) >= 190
        ? color : wallpaper;
    bool light = (fill >> 24) >= 160 && (fill >> 16 & 255) > 195 && (fill >> 8 & 255) > 195;
    int flags = port_pane_folder_bit(folder) | port_pane_navigation_bit(nav) | (cell ? PANE_CELL : 0) |
        (source ? PANE_SOURCE : 0) | (rim ? PANE_RIM : 0) |
        (port_pane_observe_scroll(scrim,folder) ? 0 : PANE_FIXED) | (port_pane_panel(scrim) ? PANE_PANEL : 0) |
        (port_pane_has_scrim(scrim) && rim ? PANE_SHADED : 0) | (port_pane_frost(depth) ? PANE_FROST : 0) |
        (light ? PANE_LIGHT : 0);
    return (struct pane_style){flags,fill,cell ? port_pane_cell_radius(size) : radius,
                               cell ? port_pane_cell_right(x,size) : 0,cell ? port_pane_cell_bottom(y,size) : 0,
                               port_coats_light_finish(flags)};
}

int pane_paint(const struct pane_style *style) {
    unsigned flags = style->flags;
    int paint = style->light ? PANE_AERO_LIGHT : 0;
    // Static wallpaper panes may bind a completed sample on their first
    // draw. Captures and open folders must retain their own backing.
    if (!(flags & (PANE_SOURCE | PANE_FOLDER | PANE_CELL))) {
        paint |= PANE_FIRST_FRAME;
        if (!(flags & PANE_NAV)) paint |= PANE_CACHEABLE;
    }
    if (flags & (PANE_FOLDER | PANE_CELL)) {
        if (flags & PANE_RIM) paint |= PANE_HOME_RIM;
        paint |= (flags & PANE_FOLDER ? HOME_FOLDER : HOME_CELL) << PANE_TINT_SHIFT;
    }
    return paint;
}

// Android Math.round(float) resolves the half after the multiplication
// has been rounded to float. All extents are nonnegative.
static int px(float f) { return (int)((double)f + .5); }

bool pane_prepare(struct pane_sample *p, int w, int h, float d,
                  unsigned flags, uint32_t fill, int minimum, struct pane_view v) {
    if (!p || w < 2 || h < 2 || !(d > 0 && d <= 128)) return false;
    bool source = flags & PANE_SOURCE, nav = flags & PANE_NAV;
    if (v.full_width <= 0 || v.full_height <= 0 ||
        (!source && (v.image_width <= 0 || v.image_height <= 0))) return false;
    bool folder = flags & PANE_FOLDER, launcher = p->optics[0] == PREFS_LAUNCHER_STYLE;
    if (flags & PANE_CELL)
        p->optics[2] = -1;
    else if (p->optics[18] && h <= px(70*d))
        return false;
    float k = fminf(.65f, (float)sqrt(82000.0 / w / h));
    if (launcher && p->optics[2] > 0)
        p->optics[2] = !source && !folder ? 0 : gnu_max(1, px(15*k));
    p->width = gnu_max(3, px(k*w));
    p->height = gnu_max(3, px(k*h));
    p->pad = gnu_max(3, px(9*d*k));
    p->scale = k;
    p->density = k*d;
    // Navigation diffuses the backdrop before refraction. Never soften the
    // refracted highlights again or reveal the original Home through a folder.
    p->backing = nav && !launcher ? 15*k : 0;
    p->post_blur = source && !nav && !launcher;
    // Contrast-protected menus and confirmations already contain the
    // wallpaper. Mixing Home in again shows crisp text through the lens.
    p->alpha = !minimum && !source && !(flags & PANE_RIM) && !folder ? 200 : 255;
    unsigned strength = gnu_clamp(p->optics[13], 0, 100);
    unsigned alpha = gnu_min(245u, (fill >> 24) * strength / 45);
    if (minimum > (int)alpha) alpha = gnu_min(minimum, 255);
    p->tint = (fill & 0xffffffu) | alpha << 24;

    // The input transform includes the blur guard band. Undo it on the
    // published shader using the rounded, unpadded extents on each axis.
    p->bitmap_width = p->width + port_pane_pad(p->pad);
    p->bitmap_height = p->height + port_pane_pad(p->pad);
    p->capture_fill = port_pane_opaque_fill((int32_t)fill);
    p->tx = port_pane_left(p->pad, k, v.x);
    p->ty = port_pane_top(p->pad, k, v.y);
    p->sx = source ? k : port_pane_width(k, v.full_width) / v.image_width;
    p->sy = source ? k : port_pane_height(k, v.full_height) / v.image_height;
    p->lens_radius = port_pane_radius(k, v.radius);
    p->output_x = port_pane_dest_width(w) / p->width;
    p->output_y = port_pane_dest_height(h) / p->height;
    return true;
}

// Only on a bitmap cache miss. Keep both divisions and sqrt in double.
struct rim_sample pane_rim(int w, int h, float radius, float density, bool moving) {
    if (port_rim_empty(w, h)) return (struct rim_sample){};
    float k = (float)fmin(1., sqrt((moving ? 150000. : 350000.) / w / h));
    return (struct rim_sample){port_rim_width(w, k), port_rim_height(h, k),
                               port_rim_radius(radius, k), port_rim_density(density, k)};
}

struct aero_palette pane_aero(float density) {
    return (struct aero_palette){
        .sky = {0xb5e5fcff, 0x918adcf9, 0x8661c2f5, 0x8646a8e1, 0x81358dca,
                0xb20c5088, 0xb013609e, 0x9c117ab6, 0x8934cfe0, 0xa88effef},
        .pearl = {0xfaffffff, 0xf2ecfbff, 0xf0ddf5ff, 0xf0d0efff, 0xf0c6eaff,
                  0xf09ed6fa, 0xf0a8ddfb, 0xf0b3e6ff, 0xf0c3f6ff, 0xf0e5fffe},
        .stroke = {port_coats_hairline_width(density), port_coats_hairline_color(false), port_coats_hairline_color(true)}
    };
}
