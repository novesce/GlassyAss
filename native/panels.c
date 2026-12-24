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
static void sample(struct panel_motion *p, float pos, int64_t ms) {
    float dt = (float)(ms - p->time);
    float speed = dt > 0 ? (pos - p->last) / dt : 0;
    if (fabsf(p->velocity) < .001f)
        p->velocity = speed;
    else if (dt > 0) {
        float weight = dt / (15.915494f + dt);
        p->velocity = weight * speed + (1 - weight) * p->velocity;
    }
    p->last = pos;
    p->time = ms;
}
static float play_time(float span, float fraction) {
    int ticks = (int)(2 * span);
    return ticks ? (int)(unit(fraction) * ticks) / (float)ticks : unit(fraction);
}
float panel_move(struct panel_motion *p, float x, float y, int64_t ms) {
    float pos = along(p->kind, x, y);
    sample(p, pos, ms);
    float delta = (pos - p->slop) * (1.f / p->span);
    p->position = p->origin + delta;
    // Play time advances from the starting state, including on a return
    // swipe. Keep unrounded progress for release and interruption.
    float frame = play_time(p->span, p->origin == 1 ? -delta : p->position);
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
    return (struct panel_release){unit(pos + 16 * v * (1.f / p->span)), open, fabsf(v) > 10, ms};
}

static float span(struct panel_surface s, int kind) {
    return panel_span(kind, s.width, s.height, s.inset, s.cell);
}

static enum panel_action down(struct panel_host *p, struct panel_surface s, struct panel_input in) {
    p->edges = s.edges;
    p->slop = in.slop;
    p->x0 = in.x;
    p->y0 = in.y;
    p->captured = false;
    p->last.x = p->last.y = 0;
    // DOWN resets velocity but does not replace the previous MOVE time.
    for (int k = PANEL_LIBRARY; k <= PANEL_ZERO; ++k)
        p->detectors[k] = (struct panel_motion){.time = p->detectors[k].time};
    if (s.edges < 0 || !s.motion)
        return PANEL_BLOCK;
    if (p->animation.curve == PANEL_IDLE)
        return in.veto ? PANEL_BLOCK : PANEL_PASS;

    // Interrupt at the unrounded playhead. Even after reversing on release,
    // measure the drag from the original side and seed it with zero speed.
    p->animation.curve = PANEL_IDLE;
    p->captured = true;
    struct panel_motion *m = s.motion;
    *m = (struct panel_motion){.kind = p->kind, .origin = p->from_panel, .span = p->span,
                               .time = p->detectors[p->kind].time, .position = p->progress};
    float offset = (p->progress - m->origin) * m->span;
    p->last.x = p->kind == PANEL_LIBRARY ? -offset : p->kind == PANEL_ZERO ? offset : 0;
    p->last.y = p->kind == PANEL_SEARCH ? offset : 0;
    p->x0 -= p->last.x;
    p->y0 -= p->last.y;
    m->last = offset;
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
        int route = in.veto ? PANEL_NONE
                            : panel_pick(dx, dy, p->slop, p->edges & 1, p->edges & 2, p->kind, p->progress);
        // Use the DOWN edges for routing, but yield if Home has since
        // claimed the stream for paging, editing or dragging an icon.
        if (s.edges < 0 && (!route || !p->kind))
            return PANEL_BLOCK;
        // The dispatch order is Library, Search, Today. Controllers after
        // the winner never receive that MOVE. No finite replay window.
        for (int k = PANEL_LIBRARY; k <= PANEL_ZERO && k != route; ++k) {
            bool eligible = p->kind ? p->kind == k : k == PANEL_SEARCH ||
                            (p->edges & (k == PANEL_LIBRARY ? 2 : 1));
            if (eligible)
                sample(&p->detectors[k], along(k, dx, dy), in.ms);
        }
        if (!route)
            return PANEL_PASS;
        p->from_panel = p->kind != PANEL_NONE;
        p->captured = true;
        if (!p->kind)
            p->span = span(s, route);
        p->kind = route;
        *m = p->detectors[route];
        m->kind = route;
        m->origin = p->progress;
        m->span = p->span;
        m->slop = copysignf(p->slop, along(route, dx, dy));
    }
    if (!m->kind)
        return s.edges < 0 ? PANEL_BLOCK : PANEL_PASS;
    p->visible = panel_move(m, dx, dy, in.ms);
    p->progress = unit(m->position);
    p->detectors[m->kind].time = m->time;
    return capture ? PANEL_CAPTURE : PANEL_DRAW;
}

static void settle(struct panel_host *p, bool open, int duration, enum panel_curve curve) {
    p->captured = false;
    p->animation = (struct panel_animation){curve, p->progress, open, duration};
}

static void advance(struct panel_host *p, float fraction) {
    struct panel_animation a = p->animation;
    // The release interpolators multiply in float. A one-ulp difference
    // can change the integer play time sent to every child animator.
    if (a.curve != PANEL_LINEAR) {
        float u = fraction - 1, power = u * u;
        if (a.curve == PANEL_QUINTIC)
            power = power * u * u;
        fraction = 1 + power * u;
    }
    float start = p->from_panel ? 1 - a.start : a.start;
    float target = p->from_panel ? !a.open : a.open;
    float elapsed = start + fraction * (target - start);
    p->progress = p->from_panel ? 1 - elapsed : elapsed;
    float frame = a.curve == PANEL_LINEAR ? elapsed : play_time(p->span, elapsed);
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
        p->progress = r.projected;
        settle(p, r.open, r.duration, r.fast ? PANEL_QUINTIC : PANEL_CUBIC);
        advance(p, 0);
        return PANEL_SETTLE;
    }
    case PANEL_DIRECT: {
        bool open = in.target != PANEL_NONE;
        if (p->animation.curve != PANEL_IDLE && p->animation.open == open)
            return PANEL_PASS;
        if (!p->kind) {
            if (!open || !s.motion || in.target < PANEL_LIBRARY || in.target > PANEL_ZERO)
                return PANEL_PASS;
            p->kind = in.target;
            p->span = span(s, p->kind);
            *s.motion = (struct panel_motion){.kind = p->kind, .span = p->span};
        }
        p->from_panel = !open;
        settle(p, open, p->progress == open ? 0 : 320, PANEL_LINEAR);
        return PANEL_SETTLE;
    }
    case PANEL_FRAME:
        advance(p, in.x);
        return PANEL_DRAW;
    case PANEL_REST:
        p->animation.curve = PANEL_IDLE;
        p->progress = p->visible = 1;
        return PANEL_DRAW;
    case PANEL_RESET: {
        struct panel_host fresh = {.last.ms = p->last.ms};
        for (int k = PANEL_LIBRARY; k <= PANEL_ZERO; ++k)
            fresh.detectors[k].time = p->detectors[k].time;
        *p = fresh;
        return PANEL_DRAW;
    }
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
