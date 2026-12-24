// SPDX-License-Identifier: GPL-3.0-only
#include "launch.h"
#include <limits.h>
#include <math.h>

static bool source(const struct command *c, int slot) {
    if (c->slot != slot || !(c->alpha > 0))
        return false;
    if (slot >= 0)
        return c->kind == ICON && !c->flags; // Ignore the drag copy.
    return (slot == OPEN_CLOCK && c->kind == CLOCK) || (slot == OPEN_MONTH && c->kind == MONTH);
}

static int pixel(float value, int limit) {
    return value <= 0 ? 0 : value >= limit ? limit : (int)floorf(value + .5f);
}

struct launch_plan launch_plan(const struct command *scene, int count, int slot,
                               int width, int height, int screen_x, int screen_y,
                               bool reduced, bool animate) {
    struct launch_plan p = {.mode = reduced || !animate ? LAUNCH_INSTANT : LAUNCH_DEFAULT};
    if (width <= 0 || height <= 0 || count < 0 || count >= MAX_COMMANDS ||
        screen_x > INT_MAX - width || screen_y > INT_MAX - height)
        return p;
    int l = 0, t = 0, r = width, b = height;
    if (scene) {
        // The recorded icon already includes the cell inset and top padding.
        // Looking it up here also follows the dock and retained pages.
        int i = 0;
        while (i < count && !source(scene + i, slot))
            ++i;
        if (i == count)
            return p;
        const struct command *c = scene + i;
        if (!isfinite(c->x) || !isfinite(c->y) || !isfinite(c->w) || !isfinite(c->h))
            return p;
        l = pixel(c->x, width);
        t = pixel(c->y, height);
        r = pixel(c->x + c->w, width);
        b = pixel(c->y + c->h, height);
        if (r <= l || b <= t)
            return p;
    } else if (count || slot != NONE)
        return p;
    // A regular Android source is the icon View itself, excluding any label.
    return (struct launch_plan){p.mode == LAUNCH_INSTANT ? LAUNCH_INSTANT : LAUNCH_REVEAL,
                                screen_x + l, screen_y + t, screen_x + r, screen_y + b, l, t};
}

int badge_at(const struct home *s, const struct command *scene, int count, float x, float y) {
    if (!s || !scene || count >= MAX_COMMANDS || !isfinite(x) || !isfinite(y))
        return NONE;
    for (int i = 0; i < count; i++) {
        const struct command *c = scene + i;
        if (!(c->slot >= OPEN_MONTH && c->slot < s->count) || !source(c, (int)c->slot))
            continue;
        float dx = x - c->x, dy = y - c->y;
        float radius = (c->kind == ICON ? c->w : s->g.icon) * .235f;
        if (dx * dx + dy * dy <= radius * radius) {
            int slot = (int)c->slot;
            if (slot < 0 || (s->folders && !s->folders[slot]))
                return slot;
        }
    }
    return NONE;
}
