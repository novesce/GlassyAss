// SPDX-License-Identifier: GPL-3.0-only
#include "panels.h"
#include "ios_spring.h"
#include "ported.h"
#include <math.h>

bool panel_widget_drag(float dx, float dy, int slop) {
    return port_widget_vertical_drag(dy, slop, dx);
}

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
        return fmaxf(1, .20f * height);
    if (kind == PANEL_ZERO)
        inset = (width - 4 * cell) / 2;
    return fmaxf(1, width - inset);
}
static void sample(struct panel_motion *p, float pos, int64_t ms) {
    float dt = (float)(ms - p->time);
    float speed = dt > 0 ? (pos - p->last) / dt : 0;
    if (dt >= 96 || fabsf(p->velocity) < .001f)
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
static float track(struct panel_motion *p, float x, float y, int64_t ms) {
    float pos = along(p->kind, x, y);
    sample(p, pos, ms);
    float delta = (pos - p->slop) * (1.f / p->span);
    p->position = p->origin + delta;
    return delta;
}
float panel_move(struct panel_motion *p, float x, float y, int64_t ms) {
    float delta = track(p, x, y, ms);
    // Play time advances from the starting state, including on a return
    // swipe. Keep unrounded progress for release and interruption.
    float frame = play_time(p->span, p->origin == 1 ? -delta : p->position);
    return p->origin == 1 ? 1 - frame : frame;
}
static bool release_open(const struct panel_motion *p) {
    // Strictly more than halfway from the starting side wins a slow drag.
    return fabsf(p->velocity) > 1 ? p->velocity > 0 :
           (p->position > .5f || (p->position == .5f && p->origin == 1));
}
struct panel_release panel_end(const struct panel_motion *p) {
    float v = p->velocity, pos = p->position;
    bool open = release_open(p);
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
    p->last = (struct panel_sample){.ms = in.ms};
    for (int k = PANEL_LIBRARY; k <= PANEL_ZERO; ++k)
        p->detectors[k] = (struct panel_motion){.time = in.ms};
    if (s.edges < 0 || !s.motion) {
        p->captured = false;
        return PANEL_BLOCK;
    }
    if (!p->animation.running && !p->captured)
        return in.veto ? PANEL_BLOCK : PANEL_PASS;

    // Anchor the new finger to the exact last rendered position. Keep
    // animation velocity separate until we know whether this was a tap.
    if (p->animation.running) {
        p->return_open = p->animation.open;
        p->resumed = true;
        p->animation.running = false;
    }
    p->captured = true;
    *s.motion = (struct panel_motion){.kind = p->kind, .origin = p->progress, .span = p->span,
                                      .time = in.ms, .position = p->progress};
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
        // On MOVE only, target contains the enabled vertical shortcuts.
        // Let the normal pager, widgets and Control Center edge claim first.
        if (!p->kind && !in.veto && (in.target & (dy < 0 ? 1 : 2))
            && fabsf(dy) > fabsf(dx)) {
            if (fabsf(dy) >= fmaxf(3 * p->slop, .28f * s.cell))
                return dy < 0 ? PANEL_SHORTCUT_UP : PANEL_SHORTCUT_DOWN;
            return PANEL_PASS;
        }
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
        p->return_open = p->kind != PANEL_NONE;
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
    if (fabsf(along(p->kind, dx, dy)) > p->slop)
        p->resumed = false;
    track(m, dx, dy, in.ms);
    // The host applies transforms directly. Keep subpixel precision on
    // both sides of the handoff instead of rounding to child play times.
    float progress = unit(m->position);
    if (!capture && p->progress == progress)
        return PANEL_PASS;
    p->progress = progress;
    return capture ? PANEL_CAPTURE : PANEL_DRAW;
}

// App Library, Search and the widget panel have a fixed Android clock.
// u(t) = t / (1 - t²) starts at unit speed and lets a critical spring
// reach rest exactly at the deadline. Carry the derivative across reversals.
static ios_spring panel_at(const struct panel_animation *a) {
    const double t = a->offset + (1. - a->offset) * a->fraction;
    if (t >= 1) return ios_spring_at(a->open);
    const double scale = 1 / (1 - t*t);
    ios_spring s = {a->start, a->slope * (a->open - a->start), a->open};
    s = ios_spring_crisp_at(s, 4.4, t * scale);
    s.velocity *= (1 - a->offset) * (1 + t*t) * scale * scale;
    return s;
}

static enum panel_action settle(struct panel_host *p, bool open, float velocity, bool reduced) {
    float distance = fabsf(open - p->progress);
    float pixels = distance * p->span;
    float speed = open ? velocity : -velocity;
    struct panel_animation a = {.start = p->progress, .open = open, .running = true};
    if (!reduced && p->resumed && open == p->animation.open) {
        // A tap that paused the clock resumes precisely the remaining arc.
        a = p->animation;
        a.duration = (int)roundf(a.duration * (1 - a.fraction));
        a.offset += (1 - a.offset) * a.fraction;
        a.fraction = 0;
        a.running = true;
    } else if (!reduced && pixels >= 1) {
        float ms = 90 + 230 * distance;
        if (speed > 0)
            ms = fminf(ms, 3 * pixels / speed);
        a.duration = (int)fmaxf(80, ms);
        // Retain signed momentum for an interrupted snap. Bound a fresh
        // fling towards the destination to avoid passing the screen edge.
        a.slope = fminf(3, speed * a.duration / pixels);
    }
    p->captured = p->resumed = false;
    p->animation = a;
    return PANEL_SETTLE;
}

static float animation_velocity(const struct panel_host *p) {
    const struct panel_animation *a = &p->animation;
    if (!a->duration) return 0;
    return panel_at(a).velocity * p->span / a->duration;
}

static enum panel_action advance(struct panel_host *p, float fraction) {
    struct panel_animation *a = &p->animation;
    float t = unit(fraction);
    if (!a->running || !a->duration || t <= a->fraction)
        return PANEL_PASS;
    a->fraction = t;
    p->progress = unit(panel_at(a).position);
    return PANEL_DRAW;
}

enum panel_action panel_step(struct panel_host *p, struct panel_surface s, struct panel_input in) {
    struct panel_motion *m = s.motion;
    // A resize can clear Home's motion mid-drag. End ownership now, even
    // if the next event is a MOVE and the host will never see the UP.
    if (p->captured && (in.event == PANEL_MOVE || in.event == PANEL_UP || in.event == PANEL_CANCEL)
        && (!m || m->kind != p->kind))
        return settle(p, false, 0, true);
    switch (in.event) {
    case PANEL_DOWN:
        return down(p, s, in);
    case PANEL_SWITCH:
        // Preserve displacement, but don't fling with the old finger.
        p->x0 = in.x - p->last.x;
        p->y0 = in.y - p->last.y;
        for (int k = PANEL_LIBRARY; k <= PANEL_ZERO; ++k) {
            struct panel_motion *d = &p->detectors[k];
            d->velocity = 0;
            d->time = in.ms;
            d->last = along(k, p->last.x, p->last.y);
        }
        if (p->captured && m) {
            m->velocity = 0;
            m->time = in.ms;
        }
        return PANEL_PASS;
    case PANEL_MOVE:
        return drag(p, s, in);
    case PANEL_CANCEL:
    case PANEL_UP: {
        if (!p->captured)
            return PANEL_PASS;
        // A touch that only paused the clock continues the same motion.
        // Cancellation rolls a drag back, irrespective of fling velocity.
        if (p->resumed || in.event == PANEL_CANCEL)
            return settle(p, p->return_open, p->resumed ? animation_velocity(p) : 0, in.reduced);
        // UP isn't another movement sample. Let a held finger come to rest
        // without penalizing a normal one- or two-frame delivery gap.
        m->velocity *= unit((96 - (float)(in.ms - m->time)) / 64);
        return settle(p, release_open(m), m->velocity, in.reduced);
    }
    case PANEL_DIRECT: {
        bool open = in.target != PANEL_NONE;
        if (open && (in.target < PANEL_LIBRARY || in.target > PANEL_ZERO ||
                     (p->kind && p->kind != in.target)))
            return PANEL_PASS;
        if (p->animation.running && p->animation.open == open)
            return PANEL_PASS;
        if (!p->kind) {
            if (!open || !m)
                return PANEL_PASS;
            p->kind = in.target;
            p->span = span(s, p->kind);
            *m = (struct panel_motion){.kind = p->kind, .span = p->span};
        } else if (!p->captured && !p->animation.running && p->progress == open)
            return PANEL_PASS;
        float velocity = p->captured && m ? m->velocity : 0;
        if (p->animation.running || p->resumed)
            velocity = animation_velocity(p);
        return settle(p, open, velocity, in.reduced);
    }
    case PANEL_FRAME:
        return advance(p, in.x);
    case PANEL_REST:
        if (!p->animation.running || !p->animation.open)
            return PANEL_PASS;
        p->animation.running = false;
        p->progress = 1;
        return PANEL_DRAW;
    case PANEL_RESET:
        *p = (struct panel_host){};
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
