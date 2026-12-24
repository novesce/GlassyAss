// SPDX-License-Identifier: GPL-3.0-only
#include "panels.h"
#include <math.h>
static float unit(float p) { return fmaxf(0, fminf(1, p)); }
static float along(int kind, float x, float y) {
    return kind == PANEL_SEARCH ? y : kind == PANEL_LIBRARY ? -x : x;
}
int panel_pick(float x, float y, int slop, bool first, bool last, int current, float progress) {
    float horizontal = fmaxf(slop, fabsf(y)), vertical = fmaxf(slop, fabsf(x));
    if (current) {
        float distance = along(current, x, y);
        float gate = current == PANEL_SEARCH ? vertical : horizontal;
        return ((progress > 0 && distance <= -gate) || (progress < 1 && distance >= gate)) ? current : PANEL_NONE;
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
    float pos = along(p->kind, x, y);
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

static float span(struct panel_surface s, int kind) {
    return panel_span(kind, s.width, s.height, s.inset, s.cell);
}

static void remember(struct panel_host *p) {
    p->pending[p->next] = p->last;
    p->next = (p->next + 1) % PANEL_HISTORY;
    if (p->count < PANEL_HISTORY)
        ++p->count;
}

static enum panel_action down(struct panel_host *p, struct panel_surface s, struct panel_input in) {
    p->edges = s.edges;
    p->slop = in.slop;
    p->x0 = in.x;
    p->y0 = in.y;
    p->captured = false;
    p->next = p->count = 0;
    p->last.x = p->last.y = 0;
    // DOWN never contributes a velocity sample. Carry the previous MOVE's
    // timestamp across streams, including after programmatic dismissal.
    if (p->last.ms > 0)
        remember(p);
    if (s.edges < 0 || !s.motion)
        return PANEL_BLOCK;
    if (p->animation.curve == PANEL_IDLE)
        return in.veto ? PANEL_BLOCK : PANEL_PASS;

    // Interrupt at the unrounded playhead. Even after reversing on release,
    // measure the drag from the original side and seed it with zero speed.
    p->animation.curve = PANEL_IDLE;
    p->captured = true;
    struct panel_motion *m = s.motion;
    *m = (struct panel_motion){.kind = p->kind, .origin = p->from_panel, .span = span(s, p->kind)};
    float offset = (p->progress - m->origin) * m->span;
    p->last.x = p->kind == PANEL_LIBRARY ? -offset : p->kind == PANEL_ZERO ? offset : 0;
    p->last.y = p->kind == PANEL_SEARCH ? offset : 0;
    p->x0 -= p->last.x;
    p->y0 -= p->last.y;
    panel_move(m, p->last.x, p->last.y, 0);
    if (p->last.ms > 0)
        panel_move(m, p->last.x, p->last.y, p->last.ms);
    return PANEL_RESUME;
}

static enum panel_action drag(struct panel_host *p, struct panel_surface s, struct panel_input in) {
    float dx = in.x - p->x0, dy = in.y - p->y0;
    p->last = (struct panel_sample){dx, dy, in.ms};
    struct panel_motion *m = s.motion;
    if (!m)
        return PANEL_BLOCK;
    bool capture = !p->captured;
    if (capture) {
        int route = panel_pick(dx, dy, p->slop, p->edges & 1, p->edges & 2, p->kind, p->progress);
        // Use the DOWN edges for routing, but yield if Home has since
        // claimed the stream for paging, editing or dragging an icon.
        if (s.edges < 0 && (!route || !p->kind))
            return PANEL_BLOCK;
        if (!route) {
            remember(p);
            return PANEL_PASS;
        }
        p->from_panel = p->kind != PANEL_NONE;
        p->captured = true;
        *m = (struct panel_motion){.kind = route, .origin = p->progress, .span = span(s, route),
                                   .slop = copysignf(p->slop, along(route, dx, dy))};
        if (!p->kind)
            p->span = m->span;
        p->kind = route;
        // Both axes remain candidates until capture. Replay oldest first
        // through the winning filter, then feed the winning MOVE once.
        for (int n = p->count; n > 0; --n) {
            struct panel_sample a = p->pending[(p->next + PANEL_HISTORY - n) % PANEL_HISTORY];
            panel_move(m, a.x, a.y, a.ms);
        }
    }
    if (!m->kind)
        return s.edges < 0 ? PANEL_BLOCK : PANEL_PASS;
    p->progress = p->visible = panel_move(m, dx, dy, in.ms);
    return capture ? PANEL_CAPTURE : PANEL_DRAW;
}

static void settle(struct panel_host *p, bool open, int duration, enum panel_curve curve) {
    p->captured = false;
    p->animation = (struct panel_animation){curve, p->progress, open, p->progress == open ? 0 : duration};
}

static void advance(struct panel_host *p, float fraction) {
    struct panel_animation a = p->animation;
    // Match DecelerateInterpolator's double precision evaluation, then
    // interpolate in float like ValueAnimator. Direct changes stay linear.
    if (a.curve != PANEL_LINEAR)
        fraction = (float)(1.0 - pow(1.0 - fraction, a.curve == PANEL_QUINTIC ? 5 : 3));
    p->progress = a.start + fraction * (a.open - a.start);
    p->visible = p->progress;
    if (a.curve == PANEL_LINEAR)
        return;
    int ticks = (int)fmaxf(1, 2 * p->span);
    float elapsed = p->from_panel ? 1 - p->progress : p->progress;
    float frame = (int)(elapsed * ticks) / (float)ticks;
    p->visible = p->from_panel ? 1 - frame : frame;
}

enum panel_action panel_step(struct panel_host *p, struct panel_surface s, struct panel_input in) {
    switch (in.event) {
    case PANEL_DOWN:
        return down(p, s, in);
    case PANEL_SWITCH:
        // POINTER_UP coordinates may differ from the last MOVE.
        p->x0 = in.x - p->last.x;
        p->y0 = in.y - p->last.y;
        return PANEL_PASS;
    case PANEL_MOVE:
        return drag(p, s, in);
    case PANEL_UP: {
        if (!p->captured)
            return PANEL_PASS;
        // Resizing Home clears its motion. Finish the old stream without
        // projecting from an uninitialized span.
        if (!s.motion || !s.motion->kind) {
            settle(p, false, 0, PANEL_CUBIC);
            return PANEL_SETTLE;
        }
        struct panel_release r = panel_end(s.motion);
        p->progress = p->visible = r.projected;
        settle(p, r.open, r.duration, r.fast ? PANEL_QUINTIC : PANEL_CUBIC);
        return PANEL_SETTLE;
    }
    case PANEL_DIRECT: {
        bool open = in.target != PANEL_NONE;
        if (p->animation.curve != PANEL_IDLE && p->animation.open == open)
            return PANEL_PASS;
        if (!p->kind) {
            if (!open || !s.motion)
                return PANEL_PASS;
            p->kind = in.target;
            p->span = span(s, p->kind);
            *s.motion = (struct panel_motion){.kind = p->kind, .span = p->span};
        }
        p->from_panel = !open;
        settle(p, open, 320, PANEL_LINEAR);
        return PANEL_SETTLE;
    }
    case PANEL_FRAME:
        advance(p, in.x);
        return PANEL_DRAW;
    case PANEL_REST:
        p->animation.curve = PANEL_IDLE;
        p->progress = p->visible = 1;
        return PANEL_DRAW;
    case PANEL_RESET:
        *p = (struct panel_host){.last.ms = p->last.ms};
        return PANEL_DRAW;
    }
    return PANEL_PASS;
}

struct panel_frame panel_transform(int kind, float span, float value, bool reduced) {
    struct panel_frame f = {.scale = 1, .home_alpha = 1 - value};
    if (reduced)
        return f;
    float x = kind == PANEL_LIBRARY ? span : kind == PANEL_ZERO ? -span : 0;
    f.panel_x = f.home_alpha * x;
    f.home_x = -x * value;
    if (kind == PANEL_SEARCH) {
        f.panel_y = -.5f * span * f.home_alpha;
        f.scale -= .05f * value;
    }
    return f;
}

void swipe_begin(struct swipe *s, int page, int scroll, int slop, float x, float y, bool settling) {
    *s = (struct swipe){.start = page, .raw = scroll, .slop = slop, .x0 = x, .y0 = y,
                        .last = x, .active = settling};
}
void swipe_move(struct swipe *s, float x, float y, bool right_only) {
    if (!s->active) {
        float dx = x - s->x0;
        if ((int)fabsf(dx) > s->slop && (!right_only || (dx > 0 && dx > fabsf(y - s->y0)))) {
            s->active = true;
            s->last = x;
            s->travel = fabsf(dx);
        }
        return;
    }
    float delta = s->last + s->residue - x;
    s->travel += fabsf(delta);
    if (fabsf(delta) >= 1) {
        s->raw += (int)delta;
        s->residue = delta - (int)delta;
        s->last = x;
    }
}
struct swipe_distance swipe_distance(const struct swipe *s, float x) {
    return (struct swipe_distance){x - s->x0, s->travel + fabsf(s->last + s->residue - x)};
}
