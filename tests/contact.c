// SPDX-License-Identifier: GPL-3.0-only
#include "contact.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
    struct grid grid = grid_make(1080, 2340, 2.8125f, 111, 42, 4, true, 100);
    struct home h = {};
    unsigned char folders[48] = {};
    struct command scene[MAX_COMMANDS];
    home_resize(&h, grid, 48, false);
    h.folders = folders;
    h.contact = (struct contact){ .left=23, .right=1057, .top=134, .bottom=2275, .slop=22, .badge=NONE };
    int64_t now = 1000000000;
    int count = render(&h, scene, now);
    unsigned repeats = 0;
    for (int tablet = 0; tablet <= 1; ++tablet) {
        for (int direction = 0; direction < 2; ++direction) {
            struct home moving = h;
            moving.g.pager.tablet = tablet;
            moving.origin = direction ? grid.pager.stride : 0;
            moving.goal = !direction;
            moving.step = now;
            moving.duration = 710;
            for (int ms = 1; ms < 710; ++ms) {
                int64_t t = now + ms * 1000000;
                render(&moving, scene, t);
                int us = home_repeat_us(&moving, t);
                if (!us) continue;
                ++repeats;
                struct home probe = moving;
                for (int dt = 0; dt <= us; dt += 211) {
                    render(&probe, scene, t + dt * 1000);
                    assert(probe.raw == moving.raw);
                }
                probe.dot_animation = true;
                assert(home_repeat_us(&probe, t) == 0);
            }
        }
    }
    assert(repeats > 20);
    count = render(&h, scene, now);
#define SEND(t, x, y) contact_event(&h, t, x, y, now += 10000000, 0, scene, count)
    assert(SEND(DOWN, 0, 1).data[0] == -1);
    assert(SEND(LONG_PRESS, 0, 0).action == NONE);
    SEND(CANCEL, 0, 0);
    int icons = 0, widgets = 0;
    for (int i = 0; i < count; ++i) {
        struct command *c = &scene[i];
        if (c->kind != ICON && c->kind != CLOCK && c->kind != MONTH) continue;
        int slot = c->slot;
        float x = c->x + c->w / 2, y = c->y + c->h / 2;
        h.editing = false;
        struct contact_result down = SEND(DOWN,x,y);
        assert(down.data[0] == (slot >= 0 ? 300 : 0) && down.data[1] == NONE);
        assert(SEND(UP,x,y).action == slot);
        SEND(DOWN,x,y);
        assert(SEND(MOVE,x+22,y).action == NONE);
        assert(SEND(MOVE,x+22.5f,y).action == DROP_TIMER);
        assert(SEND(MOVE,x+23,y).action == NONE);
        assert(SEND(LONG_PRESS,0,0).action == NONE);
        SEND(CANCEL,0,0);
        SEND(DOWN,x,y);
        SEND(POINTER_CHANGE,x,y);
        assert(SEND(UP,x,y).action == NONE);
        SEND(DOWN,x,y);
        assert(SEND(LONG_PRESS,0,0).action == (slot >= 0 ? EDIT : WIDGET_MENU));
        SEND(CANCEL,0,0);
        h.editing = true;
        down = SEND(DOWN,c->x,c->y);
        assert(down.data[1] == slot && down.data[0] == -1);
        struct contact_result release = SEND(UP,c->x,c->y);
        assert(release.action == REMOVE_BADGE && release.data[0] == slot);
        // A displaced badge cannot remove the item at its former position.
        SEND(DOWN,c->x,c->y);
        float old = c->x;
        c->x += 150;
        assert(SEND(UP,old,c->y).action == NONE);
        c->x = old;
        if (slot < 0) {
            ++widgets;
            continue;
        }
        SEND(DOWN,x,y);
        assert(SEND(UP,x,y).action == CONTEXT);
        folders[slot] = 1;
        assert(SEND(DOWN,c->x,c->y).data[1] == NONE);
        SEND(CANCEL,0,0);
        SEND(DOWN,x,y);
        assert(SEND(UP,x,y).action == slot);
        ++icons;
    }
    assert(icons == grid.first + grid.dock_count && widgets == 2);
    puts("Home press, hold, handoff, edit and release parity passed");
}
