// SPDX-License-Identifier: GPL-3.0-only
#include "launch.h"
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>

static void workspace(void) {
    struct grid grid = grid_make(1080, 2340, 450 / 160.f, 111, 42, 4, true, 100);
    struct home home = {};
    struct command scene[MAX_COMMANDS];
    unsigned char folders[48] = {};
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
        assert(p.mode == LAUNCH_ZOOM);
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
    assert(p.mode == LAUNCH_ZOOM && p.left == 2 && p.top == 98 && p.right == 35 && p.bottom == 120);
    assert(launch_plan(scene, 2, 0, 100, 100, 0, 0, false, true).mode == LAUNCH_DEFAULT);
    scene[2].y = NAN;
    assert(launch_plan(scene, 3, 0, 100, 100, 0, 0, false, true).mode == LAUNCH_DEFAULT);
    assert(launch_plan(scene, MAX_COMMANDS, 0, 100, 100, 0, 0, false, true).mode == LAUNCH_DEFAULT);
    assert(badge_at(nullptr, scene, 3, 0, 0) == NONE);
}

static void views(void) {
    for (int reduced = 0; reduced < 2; ++reduced)
        for (int animate = 0; animate < 2; ++animate) {
            struct launch_plan p = launch_plan(nullptr, 0, NONE, 88, 90, 23, 87, reduced, animate);
            assert(p.mode == (reduced || !animate ? LAUNCH_INSTANT : LAUNCH_ZOOM));
            assert(!p.x && !p.y && p.left == 23 && p.top == 87 && p.right == 111 && p.bottom == 177);
        }
    assert(launch_plan(nullptr, 0, NONE, 0, 0, 0, 0, true, true).mode == LAUNCH_INSTANT);
    assert(launch_plan(nullptr, 0, NONE, 0, 0, 0, 0, false, true).mode == LAUNCH_DEFAULT);
    assert(launch_plan(nullptr, 0, NONE, 1, 1, INT_MAX, 0, false, true).mode == LAUNCH_DEFAULT);
    assert(launch_plan(nullptr, 0, 2, 100, 200, 0, 0, false, true).mode == LAUNCH_DEFAULT);
}

static void zoom(void) {
    float a[ZOOM_FLOATS];
    struct rect tile = {388, 944, 110, 110};
    assert(!launch_zoom(a, 720, 1560, NAN, tile));
    assert(!launch_zoom(a, 720, 1560, 2, (struct rect){-100, 0, 80, 80}));
    assert(launch_zoom(a, 720, 1560, 1.84f, tile));
    assert(a[0] == 388 && a[1] == 944 && a[2] == 498 && a[3] == 1054);
    assert(a[5] == 110 && a[6] == 0 && a[7] == 0);
    // No first-frame lurch. Follow the elapsed-time table on a missed
    // vsync too, and leave only the last few percent for task handoff.
    assert(a[16 * ZOOM_FIELDS] > tile.x * .90f);
    assert(a[33 * ZOOM_FIELDS] > tile.x * .70f);
    const float *handoff = a + (2 * ZOOM_MS / 3) * ZOOM_FIELDS;
    assert(handoff[0] > 0 && handoff[0] < .05f * tile.x && handoff[7] == 255);
    assert(launch_icon_alpha(0, false)==255 && launch_icon_alpha(2*ZOOM_MS/3, false)==0);
    assert(launch_icon_alpha(0, true)==255 && launch_icon_alpha(ZOOM_MS, true)==176);
    int mid=ZOOM_MS/3;
    assert(a[mid*ZOOM_FIELDS+5] > 1.5f * tile.w && launch_icon_alpha(mid, false)>160);
    float speed = 0;
    for (int i = 1; i <= ZOOM_MS; ++i) {
        const float *p = a + i * ZOOM_FIELDS, *prev = p - ZOOM_FIELDS;
        assert(p[0] <= prev[0] && p[1] <= prev[1]);
        assert(p[2] >= prev[2] && p[3] >= prev[3]);
        assert(p[4] >= 0 && p[5] <= p[2] - p[0] && p[5] <= p[3] - p[1]);
        assert(p[6] >= prev[6] && p[6] <= 88 && p[7] >= prev[7] && p[7] <= 255);
        assert(p[5] >= prev[5]);
        assert(launch_icon_alpha(i, false) >= 0 && launch_icon_alpha(i, false) <= launch_icon_alpha(i-1, false));
        assert(launch_icon_alpha(i,true) >= 176 && launch_icon_alpha(i,true) <= launch_icon_alpha(i-1,true));
        float step = (prev[1] - p[1]) / tile.y;
        assert(fabsf(step - speed) < .001f);
        speed = step;
    }
    assert(speed < 1e-5f);
    float *end = a + ZOOM_MS * ZOOM_FIELDS;
    assert(end[0] == 0 && end[1] == 0 && end[2] == 720 && end[3] == 1560);
    assert(end[4] == 0 && end[7] == 255);
    assert(launch_zoom(a, 1560, 720, 1.84f, (struct rect){-15, 5, 97, 97}));
}

// Compare native layer commands with the original Canvas calls, including
// transparent intermediate paints and the mini icon held over the final fill.
static void painting(void) {
    float curve[Z_PARAMS], row[ZOOM_FIELDS];
    assert(launch_curve(curve, 1080, 2221, 2.625f, (struct rect){-13, 2067, 151, 147}));
    for (int mini = 0; mini <= 1; ++mini) for (int night = 0; night <= 1; ++night) {
        int32_t fill = (int32_t)(night || mini ? 0xff18181bu : 0xfff9f9fbu);
        for (int ms = 0; ms <= ZOOM_MS; ++ms) {
            launch_sample(curve, ms, row);
            int dim = row[6], alpha = row[7];
            struct launch_layers layers = launch_layers(ms, mini, fill, dim, alpha);
            int32_t backdrop = ms == ZOOM_MS ? fill : ms ? dim * 0x1000000 : 0;
            assert(layers.backdrop == backdrop && (int32_t)(float)layers.backdrop == backdrop);
            uint32_t paint = ms && ms < ZOOM_MS ? (uint32_t)fill - (255u-alpha)*0x1000000u : 0;
            assert(layers.surface == paint && layers.icon_alpha == launch_icon_alpha(ms, mini));
            if (ms == ZOOM_MS) assert(layers.icon_alpha == (mini ? 176 : 0));
        }
    }
}

static void zoom_windows(void) {
    float frames[ZOOM_FLOATS];
    // A clipped popup, a tiny multi-window root at high density, a
    // landscape dock and a widget as wide as the available surface.
    const struct { int w, h; float density; struct rect tile; } cases[] = {
        {320, 568, 2, {-19, -8, 55, 74}}, {48, 36, 4, {0, 0, 8, 8}},
        {1280, 720, 2, {1210, 650, 70, 70}}, {540, 960, 1.5f, {0, 8, 540, 182}}
    };
    for (unsigned k = 0; k < sizeof cases / sizeof *cases; ++k) {
        int w = cases[k].w, h = cases[k].h;
        struct rect tile = cases[k].tile;
        assert(launch_zoom(frames, w, h, cases[k].density, tile));
        for (int i = 0; i <= ZOOM_MS; ++i) {
            float *p = frames + i * ZOOM_FIELDS;
            float side = fminf(p[2] - p[0], p[3] - p[1]);
            assert(side > 0 && p[4] >= 0 && 2 * p[4] <= side + .001f);
            assert(p[5] > 0 && p[5] <= side + .001f);
            if (tile.x + tile.w == w) assert(p[2] == w);
            if (tile.y + tile.h == h) assert(p[3] == h);
        }
        float *last = frames + ZOOM_MS * ZOOM_FIELDS;
        assert(last[0] == 0 && last[1] == 0 && last[2] == w && last[3] == h);
        assert(last[4] == 0 && last[6] == 88 && last[7] == 255);
    }
    assert(!launch_zoom(frames, 0, 0, 2, cases[0].tile));
    assert(!launch_zoom(frames, 320, 568, 2, (struct rect){320, 0, 55, 74}));
    assert(!launch_zoom(frames, 320, 568, 2, (struct rect){0, 0, INFINITY, 74}));
}

static void spotlight(void) {
    const int t[] = {-1, 0, 50, 100, 175, 250, 325, 400, 550, 700, 750, 800};
    const float zoom[] = {1, 1, 1, 1, 1.25f, 1.5f, 1.25f, 1, 1.5f, 1, 1, 1};
    const float dim[] = {0, 0, .25f, .5f, .5f, .5f, .5f, .5f, .5f, .5f, .25f, 0};
    for (unsigned i = 0; i < sizeof t / sizeof *t; ++i) {
        struct spotlight a = locate_pose(t[i], false), b = locate_pose(t[i], true);
        assert(fabsf(a.scale - zoom[i]) < 1e-5f && fabsf(a.dim - dim[i]) < 1e-5f);
        assert(b.scale == 1 && b.dim == a.dim);
    }
}

static void menu_edges(void) {
    int left[10] = {12, 36, 72, 96, 10, 30, 390, 750, 184, 224};
    shortcut_rect(left, 1);
    assert(left[0] == 12 && left[1] == 98 && left[4] == 28 && left[5] == 0);
    int right[10] = {320, 660, 380, 720, 10, 30, 390, 750, 184, 224};
    shortcut_rect(right, 1);
    assert(right[0] == 196 && right[1] == 434 && right[4] == 160 && right[5] == 224);
    int landscape[10] = {640, 230, 700, 290, 30, 10, 760, 320, 184, 224};
    shortcut_rect(landscape, 1);
    assert(landscape[0] == 446 && landscape[1] == 66);
    int small[10] = {10, 20, 64, 74, 8, 14, 158, 180, 560, 688};
    shortcut_rect(small, 3);
    assert(small[0] == 8 && small[1] == 14 && small[2] == 150 && small[3] == 166);
    assert(small[4] >= 0 && small[4] <= small[2] && small[5] <= small[3]);
}

int main(void) {
    painting();
    zoom();
    zoom_windows();
    spotlight();
    menu_edges();
    workspace();
    clipped();
    views();
    puts("Icon launch bounds, retained pages, dock, widgets, motion settings and edit targets passed");
}
