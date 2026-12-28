// SPDX-License-Identifier: GPL-3.0-only
#include "panels.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static struct panel_surface surface(struct panel_motion *motion) {
    return (struct panel_surface){.motion = motion, .edges = 3, .width = 1080, .height = 2340,
                                  .inset = 80, .cell = 251};
}
static struct panel_input touch(enum panel_event event, float x, float y, int64_t ms) {
    return (struct panel_input){.event = event, .x = x, .y = y, .ms = ms, .slop = 23};
}
static struct panel_input direct(int target) {
    return (struct panel_input){.event = PANEL_DIRECT, .target = target};
}

static void routing(void) {
    struct panel_motion m = {};
    struct panel_surface s = surface(&m);
    struct panel_host p = {};
    struct panel_input start = touch(PANEL_DOWN, 100, 200, 0);
    start.veto = true;
    assert(panel_step(&p, s, start) == PANEL_BLOCK);
    start.veto = false;
    s.edges = -1;
    assert(panel_step(&p, s, start) == PANEL_BLOCK);
    s.edges = 1;
    assert(panel_step(&p, s, start) == PANEL_PASS);
    s.edges = 3;
    assert(panel_step(&p, s, touch(PANEL_MOVE, 50, 200, 1000000)) == PANEL_PASS);
    s.edges = -1;
    assert(panel_step(&p, s, touch(PANEL_MOVE, 150, 200, 1000010)) == PANEL_BLOCK);
    s.edges = 3;
    assert(panel_step(&p, s, start) == PANEL_PASS);
    assert(!p.detectors[PANEL_SEARCH].time && !p.detectors[PANEL_SEARCH].velocity);
    assert(panel_step(&p, s, touch(PANEL_MOVE, 77, 223, 1001010)) == PANEL_CAPTURE);
    assert(p.kind == PANEL_LIBRARY && p.span == 1000 && m.slop == 23);
    panel_step(&p, s, touch(PANEL_SWITCH, 800, 300, 0));
    assert(panel_step(&p, s, touch(PANEL_MOVE, 300, 310, 1002010)) == PANEL_DRAW);
    assert(p.last.x == -523 && p.last.y == 33 && p.progress == .5f);
    struct panel_frame f = panel_transform(p.kind, p.span, p.progress, false);
    assert(f.panel_x == 500 && f.home_x == -500 && f.scale == 1 && f.home_alpha == .5f);
    assert(panel_step(&p, s, touch(PANEL_UP, 0, 0, 1003000)) == PANEL_SETTLE);
    assert(!p.animation.open && p.animation.duration < 320 && m.time == 1002010);
    panel_step(&p, s, touch(PANEL_RESET, 0, 0, 0));
    assert(!p.kind && !p.captured && !p.last.ms && !p.progress);
}

static void history(void) {
    struct panel_motion m = {}, reference = {.kind = PANEL_SEARCH, .slop = 23, .span = 468};
    struct panel_surface s = surface(&m);
    struct panel_host p = {};
    panel_step(&p, s, touch(PANEL_DOWN, 0, 0, 0));
    for (int i = 1; i <= 21; ++i) {
        int y = i % 2 ? i : -i;
        assert(panel_step(&p, s, touch(PANEL_MOVE, 5, y, 1000000 + i * 10)) == PANEL_PASS);
        panel_move(&reference, 5, y, 1000000 + i * 10);
    }
    assert(p.detectors[PANEL_SEARCH].velocity == reference.velocity);
    assert(panel_step(&p, s, touch(PANEL_MOVE, 12, 80, 1000220)) == PANEL_CAPTURE);
    panel_move(&reference, 12, 80, 1000220);
    assert(p.progress == reference.position);
    assert(p.kind == PANEL_SEARCH && m.velocity == reference.velocity);
    assert(p.detectors[PANEL_LIBRARY].time == 1000220);
    assert(p.detectors[PANEL_ZERO].time == 1000210);
    struct panel_frame f = panel_transform(p.kind, p.span, p.progress, false);
    assert(f.panel_y == -234 * (1 - p.progress) && f.scale == 1 - .05f * p.progress);
    f = panel_transform(p.kind, p.span, p.progress, true);
    assert(f.scale == 1 && !f.home_x && !f.panel_y && f.home_alpha == 1 - p.progress);
}

static void home_gestures(void) {
    struct panel_motion m = {};
    struct panel_surface s = surface(&m);
    struct panel_host p = {};
    struct panel_input down = touch(PANEL_DOWN, 500, 500, 0);
    s.edges = 0;
    assert(panel_step(&p, s, down) == PANEL_PASS);
    assert(panel_step(&p, s, touch(PANEL_MOVE, 310, 475, 100000)) == PANEL_PASS);
    s.edges = -1; // A live page turn cannot turn into Search.
    assert(panel_step(&p, s, touch(PANEL_MOVE, 310, 800, 100010)) == PANEL_BLOCK);
    s.edges = 0;
    assert(panel_step(&p, s, down) == PANEL_PASS);
    struct panel_input edge = touch(PANEL_MOVE, 500, 523, 100200);
    edge.veto = true;
    assert(panel_step(&p, s, edge) == PANEL_PASS);
    assert(panel_step(&p, s, touch(PANEL_MOVE, 500, 547.3f, 100210)) == PANEL_CAPTURE);
    assert(p.kind == PANEL_SEARCH && p.progress == m.position && m.velocity > 1);
    float start = p.progress;
    assert(panel_step(&p, s, touch(PANEL_UP, 500, 510, 100230)) == PANEL_SETTLE);
    assert(p.animation.open && p.progress == start && p.animation.start == start);
    panel_step(&p, s, touch(PANEL_RESET, 0, 0, 0));
    s.edges = 2;
    panel_step(&p, s, down);
    assert(panel_step(&p, s, touch(PANEL_MOVE, 520, 499, 100250)) == PANEL_PASS);
    assert(panel_step(&p, s, touch(PANEL_MOVE, 470, 499, 100260)) == PANEL_CAPTURE);
    assert(p.kind == PANEL_LIBRARY);
    panel_step(&p, s, touch(PANEL_MOVE, -490, 499, 100270));
    panel_step(&p, s, touch(PANEL_UP, 0, 0, 0));
    // Even a fast fling near the end cannot skip ahead on release.
    assert(fabsf(p.progress - .967f) < 1e-6f && p.animation.open && p.animation.duration > 0);
    s.width = 1300;
    assert(panel_step(&p, s, down) == PANEL_RESUME);
    assert(m.span == 1000 && m.position == p.progress && !m.velocity);
}

static void interpolation(void) {
    // Exercise both axes, at rest through very fast flings, including
    // releases too fast to preserve speed and still land monotonically.
    for (int k = PANEL_LIBRARY; k <= PANEL_ZERO; ++k)
        for (int open = 0; open <= 1; ++open)
            for (int speed = 0; speed <= 16; ++speed) {
                struct panel_motion m = {};
                struct panel_surface s = surface(&m);
                float span = panel_span(k, s.width, s.height, s.inset, s.cell);
                float start = open ? .6f : .4f;
                float v = open ? speed : -speed;
                struct panel_host p = {.kind = k, .span = span, .progress = start, .captured = true};
                m = (struct panel_motion){.kind = k, .span = span, .position = start,
                                          .velocity = v, .time = 500};
                assert(panel_step(&p, s, touch(PANEL_UP, 0, 0, 508)) == PANEL_SETTLE);
                assert(p.animation.open == open && p.progress == start);
                int ms = p.animation.duration;
                assert(ms > 0 && ms <= 320);
                assert(panel_step(&p, s, touch(PANEL_FRAME, 0, 0, 0)) == PANEL_PASS);
                float prev = start;
                for (int i = 1; i <= 1000; ++i) {
                    float t = i / 1000.f;
                    assert(panel_step(&p, s, touch(PANEL_FRAME, t, 0, 0)) == PANEL_DRAW);
                    assert(p.progress >= 0 && p.progress <= 1);
                    assert(open ? p.progress >= prev : p.progress <= prev);
                    float observed = (p.progress - prev) * span * 1000 / ms;
                    if (i == 1 && speed * ms <= 3 * fabsf(open - start) * span)
                        assert(fabsf(observed - v) < .06f);
                    if (i == 1000)
                        assert(fabsf(observed) < .06f);
                    prev = p.progress;
                }
                assert(p.progress == open);
            }
}

static void interruption(void) {
    struct panel_motion m = {};
    struct panel_surface s = surface(&m);
    struct panel_host p = {};
    assert(panel_step(&p, s, direct(PANEL_LIBRARY)) == PANEL_SETTLE);
    assert(p.animation.duration == 320);
    assert(panel_step(&p, s, direct(PANEL_LIBRARY)) == PANEL_PASS);
    panel_step(&p, s, touch(PANEL_FRAME, .249f, 0, 0));
    float prev = p.progress;
    panel_step(&p, s, touch(PANEL_FRAME, .25f, 0, 0));
    float start = p.progress;
    double z = 4.4 * .25 / (1 - .25*.25);
    assert(fabs(start - (1 - (1+z)*exp(-z))) < 1e-6);
    float speed = (start - prev) * p.span / .32f;
    struct panel_input down = touch(PANEL_DOWN, 200, 150, 10000);
    down.veto = true;
    assert(panel_step(&p, s, down) == PANEL_RESUME);
    assert(!m.velocity && m.position == start && m.time == down.ms);
    assert(panel_step(&p, s, touch(PANEL_FRAME, .8f, 0, 0)) == PANEL_PASS);
    assert(panel_step(&p, s, touch(PANEL_REST, 0, 0, 0)) == PANEL_PASS);
    assert(p.progress == start);
    // Tap before halfway resumes the interrupted target and its tangent.
    panel_step(&p, s, touch(PANEL_UP, 0, 0, 10030));
    assert(p.animation.open && p.progress == start && p.animation.duration == 240);
    panel_step(&p, s, touch(PANEL_FRAME, .001f, 0, 0));
    assert(fabsf((p.progress - start) * p.span * 1000 / p.animation.duration - speed) < .03f);
    panel_step(&p, s, touch(PANEL_FRAME, .7f, 0, 0));
    start = p.progress;
    assert(start > .5f);
    down.ms = 11000;
    assert(panel_step(&p, s, down) == PANEL_RESUME);
    panel_step(&p, s, touch(PANEL_MOVE, 240, 150, 11010));
    assert(fabsf(p.progress - (start - .04f)) < 1e-6f);
    panel_step(&p, s, touch(PANEL_UP, 0, 0, 11020));
    assert(!p.animation.open && p.animation.slope > 0);
    panel_step(&p, s, touch(PANEL_FRAME, .4f, 0, 0));
    start = p.progress;
    assert(panel_step(&p, s, direct(PANEL_LIBRARY)) == PANEL_SETTLE);
    assert(p.progress == start && p.animation.duration < 320);
    assert(panel_step(&p, s, direct(PANEL_SEARCH)) == PANEL_PASS);
    assert(p.animation.slope < 0);
    panel_step(&p, s, touch(PANEL_FRAME, .001f, 0, 0));
    assert(p.progress < start);
    panel_step(&p, s, touch(PANEL_FRAME, .5f, 0, 0));
    assert(p.progress > start);
    panel_step(&p, s, touch(PANEL_REST, 0, 0, 0));
    assert(p.progress == 1 && !p.animation.running);
    assert(panel_step(&p, s, direct(PANEL_LIBRARY)) == PANEL_PASS);
    assert(panel_step(&p, s, down) == PANEL_BLOCK);
    assert(panel_step(&p, s, direct(0)) == PANEL_SETTLE);
    panel_step(&p, s, touch(PANEL_FRAME, .25f, 0, 0));
    assert(panel_step(&p, s, down) == PANEL_RESUME);
    panel_step(&p, s, touch(PANEL_UP, 0, 0, 11030));
    assert(!p.animation.open && p.progress > .5f);
    // A second pause in the last 60 ms must not extend the tail.
    panel_step(&p, s, touch(PANEL_FRAME, .75f, 0, 0));
    start = p.progress;
    down.ms = 11210;
    assert(panel_step(&p, s, down) == PANEL_RESUME);
    panel_step(&p, s, touch(PANEL_UP, 0, 0, 11220));
    assert(!p.animation.open && p.progress == start && p.animation.duration == 60);
    panel_step(&p, s, touch(PANEL_RESET, 0, 0, 0));
    assert(panel_step(&p, s, touch(PANEL_FRAME, 1, 0, 0)) == PANEL_PASS);
    assert(!p.kind && !p.progress);
}

static void cancellations(void) {
    struct panel_motion m = {};
    struct panel_surface s = surface(&m);
    struct panel_host p = {};
    for (int i = 0; i < 20; ++i) {
        int time = 1000 + i * 500;
        panel_step(&p, s, touch(PANEL_DOWN, 0, 0, time));
        assert(panel_step(&p, s, touch(PANEL_MOVE, 0, 350, time + 40)) == PANEL_CAPTURE);
        assert(p.kind == PANEL_SEARCH && p.progress > .5f);
        assert(panel_step(&p, s, touch(PANEL_CANCEL, 0, 0, time + 41)) == PANEL_SETTLE);
        assert(!p.animation.open && !p.animation.slope);
        assert(panel_step(&p, s, touch(PANEL_UP, 0, 0, time + 42)) == PANEL_PASS);
        panel_step(&p, s, touch(PANEL_RESET, 0, 0, 0));
    }
    struct panel_input open = direct(PANEL_SEARCH);
    open.reduced = true;
    panel_step(&p, s, open);
    assert(p.animation.open && !p.animation.duration);
    panel_step(&p, s, touch(PANEL_REST, 0, 0, 0));
    panel_step(&p, s, touch(PANEL_DOWN, 0, 500, 20000));
    panel_step(&p, s, touch(PANEL_MOVE, 0, 90, 20040));
    assert(p.progress < .5f);
    struct panel_input cancel = touch(PANEL_CANCEL, 0, 0, 20050);
    cancel.reduced = true;
    panel_step(&p, s, cancel);
    assert(p.animation.open && !p.animation.duration);
    panel_step(&p, s, touch(PANEL_REST, 0, 0, 0));
    panel_step(&p, s, touch(PANEL_DOWN, 0, 500, 21000));
    panel_step(&p, s, touch(PANEL_MOVE, 0, 350, 21020));
    m = (struct panel_motion){};
    assert(panel_step(&p, s, touch(PANEL_MOVE, 0, 340, 21030)) == PANEL_SETTLE);
    assert(!p.captured && !p.animation.open && !p.animation.duration);
}

static void release_history(void) {
    for (int i = 0; i < 3; ++i) {
        struct panel_motion m = {};
        struct panel_surface s = surface(&m);
        struct panel_host p = {};
        panel_step(&p, s, touch(PANEL_DOWN, 0, 0, 900000));
        panel_step(&p, s, touch(PANEL_MOVE, -100, 0, 900020));
        assert(m.velocity == 5 && p.progress < .5f);
        if (i == 1) {
            float start = p.progress;
            panel_step(&p, s, touch(PANEL_SWITCH, 800, 300, 900023));
            panel_step(&p, s, touch(PANEL_MOVE, 800, 300, 900027));
            assert(!m.velocity && p.progress == start);
        }
        panel_step(&p, s, touch(PANEL_UP, 0, 0, i == 2 ? 900200 : 900030));
        assert(p.animation.open == (i == 0));
    }
}

static void zero_page(void) {
    struct panel_motion m = {};
    struct panel_surface s = surface(&m);
    struct panel_host p = {};
    panel_step(&p, s, touch(PANEL_DOWN, 0, 0, 0));
    assert(panel_step(&p, s, touch(PANEL_MOVE, 544, 10, 1000000)) == PANEL_CAPTURE);
    assert(p.kind == PANEL_ZERO && p.span == 1042);
    struct panel_frame f = panel_transform(p.kind, p.span, p.progress, false);
    assert(f.panel_x == -521 && f.home_x == 521);
    panel_step(&p, s, touch(PANEL_MOVE, 1100, 10, 1001000));
    panel_step(&p, s, touch(PANEL_UP, 0, 0, 0));
    assert(p.animation.open && !p.animation.duration);
    panel_step(&p, s, touch(PANEL_REST, 0, 0, 0));
    panel_step(&p, s, touch(PANEL_DOWN, 400, 0, 0));
    assert(panel_step(&p, s, touch(PANEL_MOVE, 200, 0, 1002000)) == PANEL_CAPTURE);
    assert(p.return_open && m.origin == 1 && m.slop == -23);
    m = (struct panel_motion){};
    assert(panel_step(&p, s, touch(PANEL_UP, 0, 0, 0)) == PANEL_SETTLE);
    assert(!p.animation.open && !p.animation.duration);
}

static void swipes(void) {
    struct swipe s;
    swipe_begin(&s, 1, 1000, 32, 100, 100, false);
    swipe_move(&s, 132.99f, 100, true);
    swipe_move(&s, 10, 100, true);
    swipe_move(&s, 150, 150, true);
    assert(!s.active && s.raw == 1000 && !s.travel);
    swipe_move(&s, 150, 149, true);
    assert(s.active && s.travel == 50 && s.raw == 1000);
    swipe_move(&s, 149.5f, 149, true);
    assert(s.last == 150 && s.travel == 50.5f);
    swipe_move(&s, 147.75f, 149, true);
    assert(s.raw == 1002 && s.residue == .25f);
    swipe_move(&s, 151.5f, 149, true);
    assert(s.raw == 999 && s.residue == -.5f);
    struct swipe_distance d = swipe_distance(&s, 155);
    assert(d.dx == 55 && d.travel == 60.25f);
    swipe_begin(&s, 0, -10, 32, 150, 0, true);
    swipe_move(&s, 151, 0, false);
    assert(s.active && s.raw == -11 && s.travel == 1 && !s.residue);
    swipe_begin(&s, 0, 0, 32, 150, 0, false);
    swipe_move(&s, 100, 500, false);
    assert(s.active && s.travel == 50 && !s.raw);
}

static void shortcuts(void) {
    struct panel_motion m = {};
    struct panel_surface s = surface(&m);
    struct panel_host p = {};
    struct panel_input move = touch(PANEL_MOVE,100,165,10);
    move.target = 3;
    assert(panel_step(&p,s,touch(PANEL_DOWN,100,200,0))==PANEL_PASS);
    assert(panel_step(&p,s,move)==PANEL_PASS);
    move.y=120;
    assert(panel_step(&p,s,move)==PANEL_SHORTCUT_UP);
    move.y=280;
    assert(panel_step(&p,s,move)==PANEL_SHORTCUT_DOWN);
    move.veto=true;
    assert(panel_step(&p,s,move)==PANEL_PASS);
    move.veto=false;
    s.edges=-1;
    assert(panel_step(&p,s,move)==PANEL_BLOCK);
    s.edges=3;
    move.target=1;
    assert(panel_step(&p,s,move)==PANEL_CAPTURE && p.kind==PANEL_SEARCH);
}

int main(void) {
    assert(panel_widget_drag(0, 70, 22));
    assert(panel_widget_drag(12, -22, 22));
    assert(!panel_widget_drag(0, 21, 22));
    assert(!panel_widget_drag(80, 38, 22));
    assert(panel_widget_drag(-38, 38, 22));
    assert(!panel_widget_drag(NAN, 38, 22));
    shortcuts();
    routing();
    history();
    home_gestures();
    interpolation();
    interruption();
    cancellations();
    release_history();
    zero_page();
    swipes();
    puts("panels: ok");
}
