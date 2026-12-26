// SPDX-License-Identifier: GPL-3.0-only
#include "routes.h"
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

int main(void) {
    panels();
    editing();
    search();
    zoom();
    puts("routes: panel, swipe, edit, search and zoom passed");
}
