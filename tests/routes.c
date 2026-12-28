// SPDX-License-Identifier: GPL-3.0-only
#include "routes.h"
#include "mini.h"
#include "widgets.h"
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void panels(void) {
    assert(route_frame(0) == ROUTE_REVEAL);
    assert(route_frame(nextafterf(0, 1)) == (ROUTE_REVEAL | ROUTE_SLIDING));
    assert(route_frame(nextafterf(1, 0)) == (ROUTE_REVEAL | ROUTE_SLIDING));
    assert(route_frame(1) == ROUTE_COVER);
    for (int mask = 0; mask < 4; mask++) {
        assert(route_shortcuts(false, mask & 1, mask & 2) == mask);
        assert(route_shortcuts(true, mask & 1, mask & 2) == 0);
    }
    assert(route_padding(PANEL_LIBRARY, 80, 0) == 0);
    assert(route_padding(PANEL_LIBRARY, 80, 380) == 380);
    assert(route_padding(PANEL_SEARCH, 80, 380) == 80);
    assert(route_padding(PANEL_ZERO, 80, 0) == 80);
    assert(route_padding(PANEL_ZERO, 80, 380) == 380);
    assert(route_back(true, 0, false) == ROUTE_EDIT);
    assert(route_back(false, 0, false) == ROUTE_PASS);
    assert(route_back(false, PANEL_SEARCH, true) == ROUTE_CLEAR);
    assert(route_back(false, PANEL_SEARCH, false) == ROUTE_CLOSE);
    assert(route_back(false, PANEL_LIBRARY, true) == ROUTE_CLOSE);
    assert(route_speed(1234.99f) == 1234 && route_speed(-623.99f) == -623);
    assert(route_speed(NAN) == 0 && route_speed(INFINITY) == INT_MAX);
    assert(route_speed(-INFINITY) == INT_MIN);
}

static void editing(void) {
    struct route_edit open = route_edit(true), close = route_edit(false);
    assert(open.event == START_EDIT && close.event == END_EDIT);
    assert(open.duration == 100 && close.duration == 100 && open.idle == 30000);
    assert(open.scale == 1 && close.scale == 0);
    struct rect b = {-17.25f, 119.5f, 75, 81};
    for (int widget = 0; widget < 2; ++widget)
        for (int t = -1; t <= 512; ++t) {
            float a[5], expected[3];
            route_pose(41, INT_MIN, widget, t, b, a);
            edit_pose(41 ^ INT_MIN, widget, t, expected);
            assert(!memcmp(a, expected, sizeof expected));
            assert(a[3] == 20.25f && a[4] == 160);
        }
}

static void search(void) {
    struct find_grid g = find_grid(4, 215, 143, 1080, 2048, false, 2.625f);
    int px[RM_COUNT];
    float detail[2];
    route_metrics(g.icon, 2.625f, 630, px, detail);
    assert(detail[0] == 47.5f && detail[1] == .3f * 2.625f);
    assert(px[RM_SCANNER] && px[RM_FIELD] == 116 && px[RM_RULE] == 1);
    assert(px[RM_DIVIDER] == 175 && px[RM_HISTORY] == 6 && px[RM_ARRIVAL_MS] == 300);
    route_metrics(g.icon, 2.625f, 629, px, detail);
    assert(!px[RM_SCANNER]);
    struct route_glyph v = route_glyph(115, 117, 2.625f);
    assert(v.dots_x == 52.5f && v.middle == 58.5f && v.top == 40.5f && v.bottom == 76.5f);
    assert(v.radius == 24 && v.stroke == 1.6f * 2.625f && v.dot_radius == 1.9f * 2.625f);
    assert(v.left == 57.5f - 3.2f * 2.625f && v.y1 == 58.5f + 3.2f * 2.625f);
    for (int ime = 0; ime <= 700; ime++) {
        struct find_bounds b = {1080, 1080, 11, 17, 124, ime, 86};
        struct route_spacing a = route_spacing(&g, b);
        struct find_margins m = find_margins(&g, b);
        assert(a.list == m.list && a.field == m.field && a.shift == (ime > 86 ? 86 - ime : 0));
    }
    assert(route_focus(500, -190.9f, 56, 111, 206, 2.625f) == find_focus(173, 167, 206));
    assert(route_blank(9.9f, 40, 50, 70));
    assert(!route_blank(10, 40, 50, 70));
    assert(route_blank(30, 40, 50, 70));
    assert(route_submit(0, INT64_MIN) && !route_submit(599, 100) && route_submit(600, 100));
    for (int n = 0; n < 20; n++) {
        struct route_list r = route_results(n);
        assert(r.first == (n < 3 ? n : 3) && r.total == (n < 8 ? n : 8));
        for (int cols = 1; cols <= 4; cols++) {
            struct route_list s = route_suggestions(n, cols);
            assert(s.first == (n < cols ? n : cols));
            assert(s.total == (n < 2 * cols ? n : 2 * cols));
        }
    }
}

static void zoom(void) {
    float a[ROUTE_ZOOM_FLOATS], base[ZOOM_FLOATS];
    assert(!route_zoom(a, 100, 100, 2, false, 0, 0, 100, 20, 50, 50));
    for (int night = 0; night < 2; night++) {
        assert(route_zoom(a, 1080, 2221, 2.625f, night, 50, 40, 37, 2107, 151, 147));
        assert(launch_zoom(base, 1080, 2221, 2.625f, (struct rect){-13, 2067, 151, 147}));
        assert(a[ROUTE_DURATION] == 180 && a[ROUTE_HANDOFF] == 2.f / 3);
        assert(a[ROUTE_DEADLINE] == 300 && a[ROUTE_CLEANUP] == 900);
        assert((uint32_t)(int)a[ROUTE_FILL] == (night ? 0xff18181bu : 0xfff9f9fbu));
        for (int i = 0; i <= ZOOM_MS; i++) {
            float *src = base + i * ZOOM_FIELDS, *dst = a + ROUTE_HEADER + i * ROUTE_STRIDE;
            float x = (src[0] + src[2]) * .5f, y = (src[1] + src[3]) * .5f, half = src[5] * .5f;
            float bounds[] = {x - half, y - half, x + half, y + half};
            assert(!memcmp(src, dst, 5 * sizeof(float)));
            assert(dst[5] == (int)src[6] && dst[6] == (int)src[7]);
            assert(!memcmp(bounds, dst + 7, sizeof bounds));
        }
    }
}

static void dialogs(void) {
    // Decode the packed JNI result using the same bit positions and
    // destinations that the Android callbacks consume.
    for (int plan = 0; plan < 256; ++plan)
        for (int tool = 0; tool < 6; ++tool)
            for (int resume = 0; resume <= 1; ++resume) {
                int result = route_dialog(plan, tool, resume);
                assert(!!(result & 2) == !!(plan & MINI_PARK));
                assert(!!(result & 4) == !!(plan & MINI_RELEASE));
                assert(!!(result & 8) == !!(plan & MINI_ATTACH));
                assert(!!(result & 16) == !!(plan & MINI_RESTORE));
                assert(!!(result & 32) == !!(plan & (MINI_OPEN | MINI_SETUP)));
                int dest = !plan ? 0 : !resume ? 1 : plan & MINI_CLOSE ? 2 :
                           plan & MINI_SETUP ? 3 : plan & MINI_OPEN ? 4 + tool : 1;
                assert((result >> 8) == dest);
            }
}

static void panel_layouts(void) {
    static_assert(RP_WORDS == 29);
    for (int kind = 1; kind <= 3; ++kind)
        for (int ime = 0; ime < 801; ime += 5)
            for (int direct = 0; direct < 2; ++direct) {
                int32_t plan[RP_WORDS + 1] = {[RP_WORDS] = -1};
                route_panel_layout(plan, kind, 97, ime, direct, 123);
                assert(plan[RP_WORDS] == -1);
                assert(plan[0] == (kind == 1 ? ime : kind == 2 || ime < 97 ? 97 : ime));
                assert(plan[1] == 3 && plan[2] == (kind == 2 ? 2 : 3));
                assert(plan[3] == (kind == 2));
                for (int mode = 0; mode < 5; ++mode) {
                    const int32_t *style = plan + 4 + mode * 5;
                    assert((uint32_t)style[0] == (mode == 4 ? 123 : 0xff1c3460u));
                    assert((uint32_t)style[1] == (mode == 4 ? 123 : 0xbe000000u));
                    assert(style[2] == (mode == 3 ? 1 : mode == 4 ? 2 : 0));
                    assert(style[3] == (kind == 1 && mode == 1));
                    assert(style[4] == (kind == 1 && direct && mode != 4 ? 250 : 0));
                }
            }
}

// Replay deltas from the direct buffer. Compare all bound values with
// unconditional setters, including source swaps during a stationary frame.
static void display_updates(void) {
    for (int kind = 1; kind <= 3; ++kind) {
        struct route_display previous = {};
        float x = 0, home = 0, y = 0, scale = 1, progress = 0, alpha = 1;
        int layer = -1;
        for (int i = 0; i < 8192; ++i) {
            float t = (i % 513) / 512.f;
            bool reduced = i & 1024;
            struct panel_host host = {.progress = t, .kind = kind};
            struct panel_frame f = {.home_alpha = 1 - t, .scale = 1};
            if (!reduced && kind == 2) {
                f.scale -= .05f * t;
                f.panel_y = -200 * (1 - t);
            } else if (!reduced) {
                float span = kind == 1 ? 951 : -951;
                f.panel_x = span * (1 - t);
                f.home_x = -span * t;
            }
            struct route_display next = route_display(&host, kind, f);
            int changes = route_updates(i % 191 ? &previous : nullptr, &next);
            assert(!route_updates(&next, &next));
            if (changes & 1) { x = next.frame[2]; home = next.frame[4]; }
            if (changes & 2) y = next.frame[3];
            if (changes & 4) scale = next.frame[5];
            if (changes & 8) progress = next.frame[1];
            int sampled = (i / 17) & 1;
            if (layer != sampled || (changes & (sampled ? 32 : 16)))
                alpha = next.layer[sampled].alpha;
            assert(x == f.panel_x && home == f.home_x && y == f.panel_y);
            assert(scale == f.scale && progress == t && alpha == (sampled && t < 1 ? 1 : 1 - t));
            previous = next;
            layer = sampled;
        }
    }
}

int main(void) {
    dialogs();
    panel_layouts();
    display_updates();
    panels();
    editing();
    search();
    zoom();
    puts("routes: panel, swipe, edit, search and zoom passed");
}
