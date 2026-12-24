// SPDX-License-Identifier: GPL-3.0-only
#include "panels.h"
#include <math.h>
static float unit(float p) { return fmaxf(0, fminf(1, p)); }
int panel_pick(float x, float y, int slop, bool first, bool last, int current, float progress) {
    float horizontal = fmaxf(slop, fabsf(y)), vertical = fmaxf(slop, fabsf(x));
    if (current) {
        float along = current == PANEL_SEARCH ? y : current == PANEL_LIBRARY ? -x : x;
        float gate = current == PANEL_SEARCH ? vertical : horizontal;
        return ((progress > 0 && along <= -gate) || (progress < 1 && along >= gate)) ? current : PANEL_NONE;
    }
    if (last && -x >= horizontal)
        return PANEL_LIBRARY;
    if (y >= vertical)
        return PANEL_SEARCH;
    if (first && x >= horizontal)
        return PANEL_ZERO;
    return PANEL_NONE;
}
float panel_span(int kind, int width, int height, int inset, int cell) {
    if (kind == PANEL_SEARCH)
        return .20f * height;
    if (kind == PANEL_ZERO)
        inset = (width - 4 * cell) / 2;
    return fmaxf(1, width - inset);
}
float panel_move(struct panel_motion *p, float x, float y, int64_t ms) {
    float pos = p->kind == PANEL_SEARCH ? y : p->kind == PANEL_LIBRARY ? -x : x;
    float dt = (float)(ms - p->time);
    float speed = dt > 0 ? (pos - p->last) / dt : 0;
    if (fabsf(p->velocity) < .001f)
        p->velocity = speed;
    else if (dt > 0) {
        float weight = dt / (15.915494f + dt);
        p->velocity = weight * speed + (1 - weight) * p->velocity;
    }
    float delta = (pos - p->slop) * (1.f / p->span);
    p->position = p->origin + delta;
    p->last = pos;
    p->time = ms;
    // Play time advances from the starting state, including on a return
    // swipe. Keep unrounded progress for release and interruption.
    int ticks = (int)(2 * p->span);
    float fraction = p->origin == 1 ? -delta : p->position;
    float frame = ticks ? (int)(unit(fraction) * ticks) / (float)ticks : unit(fraction);
    return p->origin == 1 ? 1 - frame : frame;
}
struct panel_release panel_end(const struct panel_motion *p) {
    float v = p->velocity, pos = p->position;
    // Strictly more than halfway from the starting side wins a slow drag.
    bool open = fabsf(v) > 1 ? v > 0 : (pos > .5f || (pos == .5f && p->origin == 1));
    float left = fabsf(open - unit(pos));
    if (left == 0)
        return (struct panel_release){open, open, fabsf(v) > 10, 0};
    int ms = (int)fmaxf(100, 1200 / fmaxf(2, .5f * fabsf(v)) * fmaxf(.2f, left));
    return (struct panel_release){unit(pos + 16 * v / p->span), open, fabsf(v) > 10, ms};
}
