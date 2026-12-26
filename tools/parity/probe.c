// SPDX-License-Identifier: GPL-3.0-only
// Host-only probe. Exercise the implementation directly, including the internal
// double score and legacy JNI policy, without adding exports to either APK.
#include "control_layout.h"
#include "control_settings.h"
#include "dialplan.h"
#include "find.h"
#include "glass/blend.h"
#include "icon_cache.h"
#include "launch.h"
#include "launcher_math.h"
#include "roles.h"
#include "scene_cache.h"
#include "shelf.h"
#include "widgets.h"
#include "legacy/native/fast.c"
#include "search.c"
#include <assert.h>
#include <stdio.h>
#include <stddef.h>
#include <inttypes.h>

#define COUNT(a) ((int)(sizeof(a) / sizeof *(a)))
#define OFFSET(t, field, word) static_assert(offsetof(struct t, field) == 4 * (word))
static_assert(sizeof(float) == 4 && sizeof(int) == 4 && sizeof(double) == 8);
static_assert(sizeof(struct command) == 32 && MAX_COMMANDS == 192);
OFFSET(command, kind, 0); OFFSET(command, slot, 1); OFFSET(command, x, 2);
OFFSET(command, y, 3); OFFSET(command, w, 4); OFFSET(command, h, 5);
OFFSET(command, alpha, 6); OFFSET(command, flags, 7);
static_assert(sizeof(struct dial_row) == 128 && DIAL_WORDS == 32);
#ifdef PINNED_REFERENCE
OFFSET(dial_row, visible, 0);
#else
OFFSET(dial_row, op, 0);
#endif
OFFSET(dial_row, moving, 1); OFFSET(dial_row, pose, 2);
OFFSET(dial_row, cx, 5); OFFSET(dial_row, cy, 6); OFFSET(dial_row, caption_x, 7);
OFFSET(dial_row, caption_y, 8); OFFSET(dial_row, app, 9); OFFSET(dial_row, pane, 9);
static_assert(sizeof(struct zero_layout) == 232 && sizeof(struct role_placement) == 8);
OFFSET(zero_layout, text, 13); OFFSET(zero_layout, two, 16); OFFSET(zero_layout, four, 37);
OFFSET(control_pager, shift, 0); OFFSET(control_pager, visible, 3);
OFFSET(control_pager, selected, 4); OFFSET(control_pager, ms, 5); OFFSET(control_pager, tracking, 6);
static_assert(SEARCH_FORMAT == 0x53495801 && SEARCH_HEADER == 24 && CC_SHORTCUT == 9);
static_assert(ZOOM_MS == 180 && ZOOM_FIELDS == 8 && DIAL_DATE == 34 && DIAL_MINUTE == 300);

static void contracts(void) {
    printf("kinds = %d %d %d %d %d %d %d %d %d %d\n",
           ICON, DOCK, CLOCK, MONTH, SEARCH, DOT, DROP, PAGE_START, PAGE_END, GRID_RUN);
    printf("events = %d %d %d %d %d %d %d %d %d %d %d\n",
           DOWN, MOVE, UP, CANCEL, LONG_PRESS, HOME, PAGE, LOCATE, START_EDIT, END_EDIT, POINTER_CHANGE);
    printf("actions = %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n",
           NONE, OPEN_CLOCK, OPEN_MONTH, OPEN_SEARCH, OPEN_LIBRARY, SETTINGS, CONTEXT, SWAP,
           MERGE, EDIT, APPEND, WIDGET_MENU, EXIT_EDIT, PICKUP, REORDER, PIN, UNPIN);
    // The caller gives us a unique empty working directory. Never use device data.
    uint32_t pixels[] = {0, 0xff030201, 0x80221104, 0xff010203, 0x44010203, 0xff123456};
    uint32_t tail[] = {1, 2, 3, 4};
    int32_t key[] = {-2, 4, 0x12345678};
    struct scene_plane bg = {pixels, 2, 3, 8, sizeof pixels}, glass = {tail, 2, 2, 8, sizeof tail};
    assert(scene_cache(".", key, COUNT(key), bg, glass, true));
    struct icon_cache *cache = icon_cache_open(".", 2, 42);
    assert(cache);
    for (int i = 0; i < 2; i++)
        assert(icon_cache_put(cache, icon_cache_key(7, 8, i), pixels + i, 8));
    assert(icon_cache_close(cache));
}

static void layout_case(const char *name, int width, int height, float d, struct display display,
                        int percent, int rows, int offset, unsigned mask) {
    struct grid g = grid_profile(width, height, d, display, true, percent);
    grid_rows(&g, rows, offset);
    grid_widgets(&g, mask);
    printf("grid/%s = %d %d %d %d %d %.9g %.9g %.9g %.9g %.9g %.9g %.9g %d %d %d %d %d %d %d %d\n",
           name, g.cols, g.rows, g.first, g.capacity, g.dock_count, g.cell_w, g.cell_h,
           g.side, g.top, g.bottom, g.icon, g.label, g.vertical, grid_origin_y(&g),
           g.pager.left, g.pager.top, g.pager.width, g.pager.height, g.pager.stride, g.pager.fade);
    struct home h = {0};
    home_resize(&h, g, 160, false);
    struct library_grid lib = library_grid(width - display.left - display.right, g.icon, d);
    struct find_grid search = find_grid(g.cols, g.cell_w, g.icon, width, height, display.tablet, d);
    printf("library/%s = %d %d %d %d %d %d\n", name, lib.cols, lib.side, lib.gap, lib.span, lib.icon, lib.mini);
    printf("search/%s = %d %d %d %d %d %d %d %d %d %d", name, search.columns, search.pitch,
           search.icon, search.top, search.cell_top, search.gap, search.label_width, search.chip_gap,
           find_hit(&search, width, 16, 140.75f), find_hit(&search, width, 16, width));
    for (int ime = 0; ime <= height / 2; ime += height / 4) {
        struct find_margins m = find_margins(&search, (struct find_bounds){
            width, width, display.left, display.right, display.bottom, ime, display.bottom});
        printf(" %d %d %d", m.list, m.field, find_focus(height - ime, height / 2, g.cell_h));
    }
    puts("");
    printf("edges/%s =", name);
    struct rect targets[] = {g.dock, g.search, g.clock, g.month};
    for (int i = 0; i < COUNT(targets); ++i) {
        struct rect r = targets[i];
        printf(" %d %d %d %d", hit(&h, r.x - .01f, r.y), hit(&h, r.x, r.y),
               hit(&h, r.x + r.w - .01f, r.y + r.h - .01f), hit(&h, r.x + r.w, r.y + r.h));
    }
    puts("");
    struct command cmds[MAX_COMMANDS];
    int64_t base = INT64_C(8000000000000);
    for (int page = 0; page < 2; ++page) {
        int n = render(&h, cmds, base + page * INT64_C(750000000));
        printf("scene/%s/%d = %d", name, page, n);
        for (int i = 0; i < n; i++) {
            struct command c = cmds[i];
            printf(" %.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%d", c.kind, c.slot, c.x, c.y, c.w, c.h,
                   c.alpha, c.flags, hit(&h, c.x + c.w / 2, c.y + c.h / 2));
        }
        puts("");
        if (page) break;
        input(&h, PAGE, 1, 0, base);
        printf("paging/%s =", name);
        const int ns[] = {1, 8333333, 16666667, 100000000, 375000000, 749999999, 750000000};
        for (int i = 0; i < COUNT(ns); i++) {
            int count = render(&h, cmds, base + ns[i]);
            printf(" %d,%d,%d,%d", h.raw, h.duration, count, wait_ms(&h, base + ns[i]));
        }
        puts("");
    }
}

static void grids(void) {
    layout_case("phone", 1080, 2340, 2.8125f, (struct display){.top=111,.bottom=42,.columns=4},100,0,0,3);
    layout_case("bars", 1080, 2340, 2.8125f, (struct display){.top=68,.bottom=68},100,0,0,3);
    layout_case("dense", 720, 1600, 2, (struct display){.columns=6,.hide_labels=true},120,5,100,0);
    layout_case("small", 480, 800, 1.5f, (struct display){.top=42,.bottom=80,.columns=5},70,0,0,1);
    layout_case("rtl", 2340, 1080, 2.8125f, (struct display){.rtl=true,.left=57,.right=130,
                .fixed_labels=true,.pill_width=310},90,3,50,2);
    layout_case("fold", 1768, 2208, 2.5f, (struct display){.tablet=true,.folded_out=true,
                .top=70,.bottom=45,.left=10,.right=15},100,0,0,3);
    layout_case("tablet", 2560, 1600, 2, (struct display){.tablet=true,.large_tablet=true},105,0,0,3);
}

static void physics(void) {
    const int dx[] = {-1500,-500,-401,-400,-330,-20,0,20,330,400,401,500,1500};
    const int speed[] = {-4200,-1001,-1000,0,1000,1001,4200};
    for (int i = 0; i < COUNT(dx); ++i) {
        int x = dx[i];
        printf("fling/%d = %d %d %d %d", x, page_pixel(-x, 1000, 3), page_pixel(2000-x, 1000, 3),
               page_capture(x, 0, 20), page_capture(x, 360, 20));
        for (int j = 0; j < COUNT(speed); ++j) {
            struct release r = page_release(1, 3, 1000, 1000-x, x, abs(x), speed[j], 2, 20, i%2);
            struct control_motion m = control_drag(1, x, 1000);
            struct control_snap s = control_snap(m.page, 1, x, speed[j], 1000, 2);
            printf(" %d,%d,%d,%d", r.target, r.ms, s.page, s.ms);
        }
        puts("");
    }
    float zoom[ZOOM_FLOATS];
    assert(launch_zoom(zoom, 1080, 2340, 2.8125f, (struct rect){81, 712, 165, 165}));
    const int ms[] = {0, 1, 8, 16, 30, 59, 60, 90, 119, 120, 121, 150, 179, 180, 250, 399, 550, 799, 800};
    for (int i = 0; i < COUNT(ms); i++) {
        int t = ms[i];
        struct spotlight p = locate_pose(t, false);
        float pose[3];
        edit_pose(13, false, t, pose);
        printf("motion/%d ~ %.9g %.9g %.9g %.9g %.9g %.9g", t, p.scale, p.dim,
               library_return(t * .001f), pose[0], pose[1], pose[2]);
        if (t <= ZOOM_MS)
            for (int j = 0; j < ZOOM_FIELDS; j++) printf(" %.9g", zoom[t * ZOOM_FIELDS + j]);
        puts("");
    }
    const float fractions[] = {0, .01f, .125f, .25f, .495f, .5f, .625f, .75f, .99f, 1};
    for (int k = PANEL_LIBRARY; k <= PANEL_ZERO; k++) {
        struct panel_host host = {0};
        struct panel_motion motion = {0};
        struct panel_surface surface = {&motion, 3, 1080, 2340, 81, 251};
        panel_step(&host, surface, (struct panel_input){.event=PANEL_DIRECT, .target=k});
        printf("panel/%d = %d\n", k, host.animation.duration);
        for (int i = 0; i < COUNT(fractions); i++) {
            float t = fractions[i];
            panel_step(&host, surface, (struct panel_input){.event=PANEL_FRAME, .x=t});
            struct panel_frame p = panel_transform(k, host.span, host.progress, false);
            printf("panel/%d/%d ~ %.9g %.9g %.9g %.9g %.9g %.9g\n", k, i, host.progress,
                   p.panel_x, p.panel_y, p.home_x, p.scale, p.home_alpha);
        }
    }
    for (int i = 0; i < COUNT(fractions); i++) {
        float t = fractions[i];
        struct find_arrival f = find_arrival(i, t);
        printf("curves/%d ~ %.9g %.9g %.9g", i, f.alpha, f.translation, library_pull(t));
        for (int j = 1; j <= 5; j++) {
            struct page_effect e = page_effect(j, 2*t-1);
            printf(" %.9g %.9g %.9g", e.scale, e.alpha, e.angle);
        }
        printf("\ncolors/%d = %d", i, f.delay_ms);
        for (int dark = 0; dark < 2; dark++) {
            struct control_switch s = control_switch_frame(120, 52, 2, dark, dark, .25f, !dark, t);
            printf(" %08x", s.track);
            const uint32_t colors[] = {0, 0x0100ff00, 0x802060a0, 0xfefffeff, 0xffffffff};
            for (int j = 0; j < COUNT(colors); ++j) {
                uint32_t out = colors[j];
                over(&out, s.track, (int)(255 * t));
                printf(" %08x", out);
            }
        }
        puts("");
    }
}

static void ranking(void) {
    // Inputs correspond to Catalog.SearchIndex after Home.fold. Fixtures cover
    // duplicate tiers, time skew, overlaps, missing usage, NUL and surrogates.
    const uint16_t labels[] = {'m','a','p', 'm','a','p','s', 'a','m','a','p', 'm','a','p',
                               'a','b','a','b','a','b','c', 0,0xd800, 0xd83d,0xde80,'m','a','p'};
    const int32_t ends[] = {0,3,7,11,14,21,23,28};
    const int64_t now = 172800000, opened[] = {0,1,now-1,now,now+1,now,now-86400000,INT64_MIN};
    const int32_t uses[] = {0,1,2,INT32_MAX,0,0,-1,3};
    const uint16_t query[][7] = {{0},{'m'},{'m','a','p'},{'a','p'},{'a','b','a','b','c'},
                                 {0,0xd800},{0xd83d,0xde80},{'z'}, {'p','m'}};
    const int lengths[] = {0,1,3,2,5,2,2,1,2};
    enum { n = COUNT(ends), units = COUNT(labels), limit = COUNT(query[0]) };
    printf("score =");
    for (int i = 0; i < n; ++i) printf(" %a", score(now, opened[i], uses[i]));
    puts("");
    for (int mode = 0; mode < 3; ++mode) {
        bool metrics = mode > 0, suggest = mode == 2;
        int bytes = 24 + (metrics ? 36 : 9) * n + 6 * limit + 2 * units;
        unsigned char *p = calloc(1, bytes);
        assert(p);
        const int32_t header[] = {0x53495801, bytes, n, units, limit, metrics};
        memcpy(p, header, sizeof header);
        memcpy(p + 24 + 4*n, ends, sizeof ends);
        if (metrics) {
            memcpy(p + 24 + 8*n, opened, sizeof opened);
            memcpy(p + 24 + 32*n, uses, sizeof uses);
        }
        unsigned char *q = p + 24 + (metrics ? 36 : 8) * n + 4 * limit;
        memcpy(q + 2*limit, labels, sizeof labels);
        for (int i = 0; i < COUNT(query); ++i) {
            memcpy(q, query[i], sizeof query[i]);
            int32_t order[n];
            struct search_batch batch = {n, labels, units, ends, suggest ? opened : NULL, suggest ? uses : NULL};
            int found = search_rank(batch, query[i], lengths[i], now, order);
            assert(found >= 0 && found <= n);
            assert(search_direct(p, bytes, lengths[i], suggest, now) == found);
            assert(!memcmp(order, p + 24, found * sizeof *order));
            printf("rank/%d/%d = %d", mode, i, found);
            for (int j = 0; j < found; ++j) printf(" %d", order[j]);
            puts("");
        }
        assert(search_direct(p, bytes-1, 0, suggest, now) == SEARCH_INVALID);
        assert(search_direct(p, bytes, limit+1, suggest, now) == SEARCH_INVALID);
        p[0] ^= 1;
        assert(search_direct(p, bytes, 0, suggest, now) == SEARCH_INVALID);
        free(p);
    }
}

int main(void) {
#ifndef PINNED_REFERENCE
#include "expressions.inc"
#endif
    contracts();
    grids();
    physics();
    ranking();
    return 0;
}
