// SPDX-License-Identifier: GPL-3.0-only
#include "pane.h"
#include "gnu23.h"
#include <math.h>

// Android Math.round(float) resolves the half after the multiplication
// has been rounded to float. All extents are nonnegative.
static int px(float f) { return (int)((double)f + .5); }

bool pane_prepare(struct pane_sample *p, int w, int h, float d,
                  unsigned flags, uint32_t fill, int minimum) {
    if (!p || w < 2 || h < 2 || !(d > 0 && d <= 128)) return false;
    bool source = flags & PANE_SOURCE, nav = flags & PANE_NAV;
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
    p->alpha = !source && !(flags & PANE_RIM) && !folder ? 200 : 255;
    unsigned strength = gnu_clamp(p->optics[13], 0, 100);
    unsigned alpha = gnu_min(245u, (fill >> 24) * strength / 45);
    if (minimum > (int)alpha) alpha = gnu_min(minimum, 255);
    p->tint = (fill & 0xffffffu) | alpha << 24;
    return true;
}
