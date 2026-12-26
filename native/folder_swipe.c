// SPDX-License-Identifier: GPL-3.0-only
#include "folder.h"
#include "home.h"
#include "panels.h"

// CANCEL settles the displayed page, whereas a lost UP pointer returns
// to the gesture's starting page. Only a tracked UP contributes velocity.
struct folder_snap folder_release(const struct swipe *s, int width, int pages,
        int current, int shown, bool cancel, bool tracked, float x, int speed,
        float density, bool tablet) {
    const struct folder_grid grid = {.width = width, .pages = pages};
    if (cancel) return folder_snap(&grid, current, shown, -1);
    struct release r = {s->start, 270};
    if (tracked && s->active) {
        struct swipe_distance d = swipe_distance(s, x);
        r = page_release(s->start, pages, width, s->raw, d.dx, d.travel, speed, density, s->slop, tablet);
    }
    return folder_snap(&grid, r.target, shown, r.ms);
}
