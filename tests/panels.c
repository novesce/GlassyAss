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
    struct panel_motion m = {0};
    struct panel_surface s = surface(&m);
    struct panel_host p = {0};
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
    assert(p.detectors[PANEL_LIBRARY].time == 0);
    assert(p.detectors[PANEL_SEARCH].time == 1000000 && !p.detectors[PANEL_SEARCH].velocity);
    assert(panel_step(&p, s, touch(PANEL_MOVE, 77, 223, 1001010)) == PANEL_CAPTURE);
    assert(p.kind == PANEL_LIBRARY && p.span == 1000 && m.slop == 23);
    panel_step(&p, s, touch(PANEL_SWITCH, 800, 300, 0));
    assert(panel_step(&p, s, touch(PANEL_MOVE, 300, 310, 1002010)) == PANEL_DRAW);
    assert(p.last.x == -523 && p.last.y == 33 && p.visible == .5f);
    struct panel_frame f = panel_transform(p.kind, p.span, p.visible, false);
    assert(f.panel_x == 500 && f.home_x == -500 && f.scale == 1 && f.home_alpha == .5f);
    assert(panel_step(&p, s, touch(PANEL_UP, 0, 0, 1003000)) == PANEL_SETTLE);
    assert(!p.animation.open && p.animation.duration == 300 && m.time == 1002010);
    panel_step(&p, s, touch(PANEL_RESET, 0, 0, 0));
    assert(!p.kind && !p.captured && p.last.ms == 1002010 && !p.progress);
}

static void history(void) {
    struct panel_motion m = {0}, reference = {.kind = PANEL_SEARCH, .slop = 23, .span = 468};
    struct panel_surface s = surface(&m);
    struct panel_host p = {0};
    panel_step(&p, s, touch(PANEL_DOWN, 0, 0, 0));
    for (int i = 1; i <= 21; ++i) {
        int y = i % 2 ? i : -i;
        assert(panel_step(&p, s, touch(PANEL_MOVE, 5, y, 1000000 + i * 10)) == PANEL_PASS);
        panel_move(&reference, 5, y, 1000000 + i * 10);
    }
    assert(p.detectors[PANEL_SEARCH].velocity == reference.velocity);
    assert(panel_step(&p, s, touch(PANEL_MOVE, 12, 80, 1000220)) == PANEL_CAPTURE);
    assert(p.visible == panel_move(&reference, 12, 80, 1000220));
    assert(p.kind == PANEL_SEARCH && m.velocity == reference.velocity);
    assert(p.detectors[PANEL_LIBRARY].time == 1000220);
    assert(p.detectors[PANEL_ZERO].time == 1000210);
    struct panel_frame f = panel_transform(p.kind, p.span, p.visible, false);
    assert(f.panel_y == -234 * (1 - p.visible) && f.scale == 1 - .05f * p.visible);
    f = panel_transform(p.kind, p.span, p.visible, true);
    assert(f.scale == 1 && !f.home_x && !f.panel_y && f.home_alpha == 1 - p.visible);
}

static void home_gestures(void) {
    struct panel_motion m = {0};
    struct panel_surface s = surface(&m);
    struct panel_host p = {0};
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
    assert(p.kind == PANEL_SEARCH && p.progress != p.visible && m.velocity > 1);
    assert(panel_step(&p, s, touch(PANEL_UP, 500, 510, 100230)) == PANEL_SETTLE);
    assert(p.animation.open && p.visible == (int)(936 * p.progress) / 936.f);
    panel_step(&p, s, touch(PANEL_RESET, 0, 0, 0));
    s.edges = 2;
    panel_step(&p, s, down);
    assert(panel_step(&p, s, touch(PANEL_MOVE, 520, 499, 100250)) == PANEL_PASS);
    assert(panel_step(&p, s, touch(PANEL_MOVE, 470, 499, 100260)) == PANEL_CAPTURE);
    assert(p.kind == PANEL_LIBRARY);
    panel_step(&p, s, touch(PANEL_MOVE, -490, 499, 100270));
    panel_step(&p, s, touch(PANEL_UP, 0, 0, 0));
    // Projection reached the end, but the release clock still runs.
    assert(p.progress == 1 && p.animation.open && p.animation.duration == 100);
    s.width = 1300;
    assert(panel_step(&p, s, down) == PANEL_RESUME);
    assert(m.span == 1000 && m.position == 1 && !m.velocity);
}

static void interruption(void) {
    struct panel_motion m = {0};
    struct panel_surface s = surface(&m);
    struct panel_host p = {0};
    assert(panel_step(&p, s, direct(PANEL_LIBRARY)) == PANEL_SETTLE);
    assert(p.animation.duration == 320 && p.animation.curve == PANEL_LINEAR);
    assert(panel_step(&p, s, direct(PANEL_LIBRARY)) == PANEL_PASS);
    panel_step(&p, s, touch(PANEL_FRAME, .7003f, 0, 0));
    assert(p.visible == .7003f);
    struct panel_input down = touch(PANEL_DOWN, 200, 150, 0);
    down.veto = true;
    assert(panel_step(&p, s, down) == PANEL_RESUME);
    assert(!m.velocity && !m.origin && fabsf(m.position - .7003f) < 1e-6f);
    panel_step(&p, s, touch(PANEL_MOVE, 200, 150, 1000000));
    panel_step(&p, s, touch(PANEL_MOVE, 240, 150, 1000010));
    panel_step(&p, s, touch(PANEL_UP, 0, 0, 0));
    assert(!p.animation.open && !p.from_panel && p.animation.curve == PANEL_CUBIC);
    float start = p.progress;
    panel_step(&p, s, touch(PANEL_FRAME, .5f, 0, 0));
    assert(p.progress == start - .875f * start);
    assert(p.visible == (int)(2000 * p.progress) / 2000.f && p.visible != p.progress);
    assert(panel_step(&p, s, down) == PANEL_RESUME);
    assert(!m.velocity && !m.origin && m.time == 1000010);
    assert(fabsf(m.position - p.progress) < 1e-6f);
    panel_step(&p, s, touch(PANEL_MOVE, 80, 150, 1000020));
    panel_step(&p, s, touch(PANEL_UP, 0, 0, 0));
    assert(p.animation.open && p.animation.curve == PANEL_QUINTIC);
    start = p.progress;
    panel_step(&p, s, touch(PANEL_FRAME, .5f, 0, 0));
    assert(p.progress == start + .96875f * (1 - start));
    panel_step(&p, s, touch(PANEL_REST, 0, 0, 0));
    assert(p.progress == 1 && p.animation.curve == PANEL_IDLE);
    assert(panel_step(&p, s, down) == PANEL_BLOCK);
    assert(panel_step(&p, s, direct(0)) == PANEL_SETTLE);
    panel_step(&p, s, touch(PANEL_FRAME, .25f, 0, 0));
    assert(panel_step(&p, s, down) == PANEL_RESUME);
    assert(m.origin == 1 && p.from_panel && m.last == -250 && !m.velocity);
    panel_step(&p, s, touch(PANEL_UP, 0, 0, 0));
    assert(p.animation.open && p.from_panel);
    panel_step(&p, s, touch(PANEL_FRAME, .3f, 0, 0));
    assert(p.visible == 1 - (int)(2000 * (1 - p.progress)) / 2000.f);
}

static void zero_page(void) {
    struct panel_motion m = {0};
    struct panel_surface s = surface(&m);
    struct panel_host p = {0};
    panel_step(&p, s, touch(PANEL_DOWN, 0, 0, 0));
    assert(panel_step(&p, s, touch(PANEL_MOVE, 544, 10, 1000000)) == PANEL_CAPTURE);
    assert(p.kind == PANEL_ZERO && p.span == 1042);
    struct panel_frame f = panel_transform(p.kind, p.span, p.visible, false);
    assert(f.panel_x == -521 && f.home_x == 521);
    panel_step(&p, s, touch(PANEL_MOVE, 1100, 10, 1001000));
    panel_step(&p, s, touch(PANEL_UP, 0, 0, 0));
    assert(p.animation.open && !p.animation.duration);
    panel_step(&p, s, touch(PANEL_REST, 0, 0, 0));
    panel_step(&p, s, touch(PANEL_DOWN, 400, 0, 0));
    assert(panel_step(&p, s, touch(PANEL_MOVE, 200, 0, 1002000)) == PANEL_CAPTURE);
    assert(p.from_panel && m.origin == 1 && m.slop == -23);
    m = (struct panel_motion){0};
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

int main(void) {
    routing();
    history();
    home_gestures();
    interruption();
    zero_page();
    swipes();
    puts("panels: ok");
}
