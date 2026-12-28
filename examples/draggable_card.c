// SPDX-License-Identifier: GPL-3.0-only
// cc -std=gnu23 -O2 -I native -c examples/draggable_card.c  (link with -lm)
#include "ios_spring.h"

typedef struct {
    ios_spring y;
    double grab_y, start_y;
    bool dragging;
} card;

void card_grab(card *c, double finger_y) {
    // Catch a returning card at the displayed position, even outside the edge.
    c->dragging = true;
    c->grab_y = finger_y;
    c->start_y = c->y.position;
}

void card_move(card *c, double finger_y, double height) {
    if (!c->dragging) return;
    double start = ios_spring_unrubber(c->start_y, 0, height, height);
    c->y.position = ios_spring_rubber(start + (finger_y-c->grab_y), 0, height, height);
}

void card_release(card *c, double pixels_per_second, double height) {
    c->dragging = false;
    c->y.velocity = pixels_per_second;
    double rest = ios_spring_project(c->y.position, pixels_per_second, .998);
    ios_spring_retarget(&c->y, rest >= height*.5 ? height : 0);
}

// Start with card c = {0}. Render c.y.position after each input or frame.
// Interrupt any return with card_grab, or reverse mid-flight by calling
// ios_spring_retarget(&c.y, 0) and requesting another frame.
bool card_frame(card *c, double dt) {
    return !c->dragging && ios_spring_step(&c->y, SPRING_SHEET, dt);
}
