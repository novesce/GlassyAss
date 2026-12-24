// SPDX-License-Identifier: GPL-3.0-only
#include "control_layout.h"
#include <math.h>

static int max(int a, int b) { return a > b ? a : b; }
static int min(int a, int b) { return a < b ? a : b; }

struct control_grid control_grid(int width, int height, bool tablet, int count) {
    int w = max(1, width), h = max(1, height);
    int base = min(w, h) / (tablet ? 2 : 1);
    bool wide = w > h;
    int rows = (count + 3) / 4;
    // Preserve the full short-edge proportions unless a short window
    // would clip the last row. Reserve space beside the vertical indicators.
    if (!wide)
        base = min(base, (h * 100) / (123 + 22 * rows));
    base = max(1, base);
    int small = max(1, base * 18 / 100), gap = base / 25, big = max(1, base * 2 / 5);
    int span = big * 2 + gap;
    int x = (w - span) / 2, y = base / 10 + 4 * gap + small / 2;
    int extent = w;
    if (wide) {
        int strip = span + (2 + (count + 2) / 3) * (small + gap);
        x = max(3 * gap, (w - strip) / 2);
        y = (h - big - gap - small) / 2;
        extent = max(w, x + strip + 2 * gap);
    }
    return (struct control_grid){w, h, base, gap, small, big, extent, x, y, wide};
}

struct control_rect control_rect(const struct control_grid *g, int slot) {
    int x = g->x, y = g->y, b = g->big, s = g->small, gap = g->gap, step = s + gap;
    int right = x + b + gap, below = y + b + gap;
    bool wide = g->landscape;
    switch (slot) {
    case CC_STATUS: {
        int w = wide ? g->width - 2 * (s + gap) : g->base - 2 * gap;
        return (struct control_rect){(g->width - w) / 2, 0, w, g->base * 2 / 15};
    }
    case CC_EDIT:
        return (struct control_rect){wide ? g->width - s : right + b - s / 2,
                                     wide ? gap / 2 : y - 2 * gap - s / 2, s / 2, s / 2};
    case CC_NETWORK: return (struct control_rect){x, y, b, b};
    case CC_MUSIC: return (struct control_rect){right, y, b, b};
    case CC_ROTATION: return (struct control_rect){x, below, s, s};
    case CC_SILENT: return (struct control_rect){x + b - s, below, s, s};
    case CC_TIMEOUT: return (struct control_rect){wide ? right : x, wide ? below : below + step, b, s};
    case CC_LIGHT:
    case CC_AUDIO:
        return (struct control_rect){right + (wide ? b + gap : 0) + (slot - CC_LIGHT) * step,
                                     wide ? y : below, s, wide ? b + step : b};
    default: {
        int n = slot - CC_SHORTCUT;
        if (wide)
            return (struct control_rect){right + b + gap + (2 + n / 3) * step, y + n % 3 * step, s, s};
        return (struct control_rect){x + n % 4 * step, below + (2 + n / 4) * step, s, s};
    }
    }
}

int control_level(int initial, float dy, int height) {
    float value = initial - 100.f * dy / max(1, height);
    return (int)fmaxf(0, fminf(100, value));
}

int control_timeout(int seconds) {
    static const int limits[] = {20, 40, 70, 150, 350, 650};
    static const int times[] = {15, 30, 60, 120, 300, 600, 1800};
    int n = 0;
    while (n < 6 && seconds >= limits[n]) ++n;
    return times[n];
}

// The vertical pager interchanges touch axes. Drag distance and velocity
// are measured in widths, while page transforms cover a full height.
struct control_motion control_drag(float start, float dy, int width) {
    float page = start - dy / max(1, width);
    float bounded = fminf(2, fmaxf(0, page));
    return (struct control_motion){bounded, (bounded - page) * width / 3};
}

struct control_snap control_snap(float page, int start, float dy, int velocity, int width, float density) {
    int target = (int)page;
    float speed = fabsf((float)velocity);
    if (fabsf(dy) > (int)(25 * density) && speed > (int)(400 * density))
        target += velocity < 0;
    else
        target += page - target >= (target >= start ? .6f : .4f);
    target = min(2, max(0, target));
    float left = fabsf(target - page);
    float arc = sinf((fminf(left, 1) - .5f) * .47123892f);
    int duration = speed > 0 ? 4 * (int)roundf(1000 * (width / 2) * (1 + arc) / speed)
                             : (int)((1 + left) * 100);
    return (struct control_snap){target, min(duration, 600)};
}
