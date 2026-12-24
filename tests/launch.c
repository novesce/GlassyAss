// SPDX-License-Identifier: GPL-3.0-only
#include "launch.h"
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>

static void workspace(void) {
    struct grid grid = grid_make(1080, 2340, 450 / 160.f, 111, 42, 4, true, 100);
    struct home home = {0};
    struct command scene[MAX_COMMANDS];
    unsigned char folders[48] = {0};
    home_resize(&home, grid, 48, false);
    home.folders = folders;
    int count = render(&home, scene, 1000000000);
    int icons = 0, widgets = 0, runs = 0;
    for (int i = 0; i < count; ++i) {
        struct command c = scene[i];
        if (c.kind == GRID_RUN)
            ++runs;
        if (c.kind != ICON && c.kind != CLOCK && c.kind != MONTH)
            continue;
        struct launch_plan p = launch_plan(scene, count, c.slot, 1080, 2340, 8, 40, false, true);
        assert(p.mode == LAUNCH_REVEAL);
        assert(p.x == roundf(c.x) && p.y == roundf(c.y));
        assert(p.left == p.x + 8 && p.top == p.y + 40);
        assert(p.right - p.left == c.w && p.bottom - p.top == c.h);
        assert(hit(&home, p.x + c.w / 2, p.y + c.h / 2) == c.slot);
        assert(badge_at(&home, scene, count, p.x, p.y) == c.slot);
        assert(badge_at(&home, scene, count, p.x + 40, p.y) == NONE);
        if (c.kind == ICON) {
            ++icons;
            folders[(int)c.slot] = 1;
            assert(badge_at(&home, scene, count, p.x, p.y) == NONE);
        } else
            ++widgets;
    }
    assert(icons == grid.first + grid.dock_count && widgets == 2 && runs == 1);
    assert(launch_plan(scene, count, 46, 1080, 2340, 0, 0, false, true).mode == LAUNCH_DEFAULT);
}

static void clipped(void) {
    struct command scene[] = {{ICON, 0, 1, 2, 20, 20, 1, 1}, // drag copy
                              {ICON, 0, 0, 0, 30, 30, 0, 0}, // transparent
                              {ICON, 0, -7.2f, 77.5f, 40, 40, .58f, 0}};
    struct launch_plan p = launch_plan(scene, 3, 0, 100, 100, 2, 20, false, true);
    assert(p.mode == LAUNCH_REVEAL && p.left == 2 && p.top == 98 && p.right == 35 && p.bottom == 120);
    assert(launch_plan(scene, 2, 0, 100, 100, 0, 0, false, true).mode == LAUNCH_DEFAULT);
    scene[2].y = NAN;
    assert(launch_plan(scene, 3, 0, 100, 100, 0, 0, false, true).mode == LAUNCH_DEFAULT);
    assert(launch_plan(scene, MAX_COMMANDS, 0, 100, 100, 0, 0, false, true).mode == LAUNCH_DEFAULT);
    assert(badge_at(NULL, scene, 3, 0, 0) == NONE);
}

static void views(void) {
    for (int reduced = 0; reduced < 2; ++reduced)
        for (int animate = 0; animate < 2; ++animate) {
            struct launch_plan p = launch_plan(NULL, 0, NONE, 88, 90, 23, 87, reduced, animate);
            assert(p.mode == (reduced || !animate ? LAUNCH_INSTANT : LAUNCH_REVEAL));
            assert(!p.x && !p.y && p.left == 23 && p.top == 87 && p.right == 111 && p.bottom == 177);
        }
    assert(launch_plan(NULL, 0, NONE, 0, 0, 0, 0, true, true).mode == LAUNCH_INSTANT);
    assert(launch_plan(NULL, 0, NONE, 0, 0, 0, 0, false, true).mode == LAUNCH_DEFAULT);
    assert(launch_plan(NULL, 0, NONE, 1, 1, INT_MAX, 0, false, true).mode == LAUNCH_DEFAULT);
    assert(launch_plan(NULL, 0, 2, 100, 200, 0, 0, false, true).mode == LAUNCH_DEFAULT);
}

int main(void) {
    workspace();
    clipped();
    views();
    puts("Icon launch bounds, retained pages, dock, widgets, motion settings and edit targets passed");
}
