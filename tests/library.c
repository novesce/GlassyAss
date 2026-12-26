// SPDX-License-Identifier: GPL-3.0-only
#include "library.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static int dp(int units, float density) {
    return (int)floor((double)(units * density) + .5);
}

static void metrics(void) {
    for (int dpi = 120; dpi <= 640; ++dpi) {
        float d = dpi / 160.f;
        for (int top = 0; top <= 200; top += 25) {
            struct library_screen s = {d, 1080, top, 32, 17, 41, 199, 251, 123, 377, 887, 41};
            int32_t out[LIB_METRICS];
            library_metrics(s, out);
            int gap = dp(12, d) / 2, pitch = (188 - gap * 3) / 2;
            assert(out[LIB_PAD] == gap && out[LIB_EDGE] == 188);
            assert(out[LIB_MINI_START] == gap + (pitch - 41) / 2);
            assert(out[LIB_MINI_END] == gap + pitch + (pitch - 41) / 2);
            assert(out[LIB_CAPTION] == dp(37, d) && out[LIB_PITCH] == 377 + dp(37, d));
            int y = dp(48, d) > top ? dp(48, d) - top : 0;
            int list = y + dp(100, d) - dp(48, d);
            assert(out[LIB_TOP] == y && out[LIB_FIELD_BOTTOM] == y + dp(44, d));
            assert(out[LIB_SHADE] == y + dp(44, d) + dp(120, d) - dp(92, d));
            assert(out[LIB_LIST_TOP] == list && out[LIB_SHELF_TOP] == list + dp(16, d));
            assert(out[LIB_BOTTOM] == dp(26, d) + 32);
            assert(out[LIB_LIST_START] == 37 && out[LIB_LIST_END] == 16);
            assert(out[LIB_EMPTY_TOP] == list + dp(40, d));
            assert(out[LIB_RESULT_SIZE] == 98 && out[LIB_RESULT_INSET] == 30);
            assert(out[LIB_RESULT_HEIGHT] == (dp(48, d) > 159 ? dp(48, d) : 159));
            assert(out[LIB_RESULT_TEXT] == 159 + dp(12, d));
        }
    }
    int32_t out[LIB_METRICS];
    library_metrics((struct library_screen){.density = 2, .width = 400, .span = 500,
        .cell_width = 80, .cell_height = 120, .icon = 60, .side = 42, .mini = 6}, out);
    assert(!out[LIB_LIST_START] && !out[LIB_LIST_END]);
    assert(out[LIB_MINI_END] == out[LIB_MINI_START] + 1);
}

static void categories(void) {
    for (int cols = 0; cols <= 14; ++cols)
        for (int root = 0; root <= 1400; root += 17) {
            int n = cols ? cols : 1;
            struct library_category c = library_category(2.5f, cols, root, 168, 89, 126, 157);
            int width = root < 168 * n ? root : 168 * n;
            int size = width / n < 126 ? width / n : 126;
            assert(c.columns == n && c.width == width && c.height == 120);
            assert(c.edge == (size < 75 ? size : 75));
            int centered = (120 - c.edge) / 2;
            assert(c.y == (centered < 75 - c.edge ? centered : 75 - c.edge));
            assert(c.rows == 1 + (157 + n - 1) / n);
            float row[14];
            for (int i = 0; i < n; ++i) row[i] = i * 13.25f;
            library_captions(row, n, width, 2.5f);
            for (int i = 0; i < n; ++i) {
                int inset = (width / n - (int)ceil(i * 13.25)) / 2 - 1;
                assert(row[i] == (inset < 3 ? 3 : inset > 13 ? 13 : inset));
            }
        }
    assert(library_category(1, 4, 300, 80, 70, 50, 0).rows == 1);
    assert(library_category_top(801, 30, 760, 101) == 320);
    assert(library_category_top(801, 30, 390, 370) == 20);
    assert(library_category_top(801, 30, 390, 391) == 0);
}

static void frames(void) {
    int32_t positions[] = {20, 0, 130, 0, 20, 110, 130, 110};
    struct library_viewport v;
    library_columns(&v, positions, 4, 100);
    assert(v.min_dx == -119 && v.max_dx == -131);
    struct library_sample s = {250, 400, 125, 100, 0, -20, 0, 30, 50, 390, 1, 0, 0};
    uint64_t mesh = (12u << 16) | 42;
    assert(!library_frame(&v, s, -72, -68, false, 0));
    assert(v.dx == 0 && v.dy == -70 && v.width == 250 && v.height == 340);
    assert(v.sx == 2 && v.sy == 4 && v.tx == 0 && v.ty == -10);
    for (int dx = -121; dx <= 121; ++dx) {
        s.x = 0;
        library_frame(&v, s, -72, -68, false, 0);
        s.x = dx;
        bool all = dx + 20 + 100 > 0 && dx + 130 < 250;
        assert(library_frame(&v, s, -72, -68, false, mesh) == all);
        assert(v.tx == -dx);
    }
    s.x = 0;
    library_frame(&v, s, -72, -68, false, 0);
    for (int y = -24; y <= -16; ++y) {
        s.top = y;
        assert(library_frame(&v, s, -72, -68, false, mesh) == (y >= -22 && y <= -18));
    }
    s.top = -20;
    assert(!library_frame(&v, s, -72, -68, true, mesh));
    assert(library_frame(&v, s, -72, -68, true, 8));
    s.shift = -.25f;
    s.subpixel = .25f;
    assert(!library_frame(&v, s, -72, -68, true, 8));
    assert(v.dx == 1 && v.dy == -70 && v.width == 251 && v.height == 341);
    assert(v.tx == -.25f && v.ty == -9.75f);
    s.shift = .5f;
    s.subpixel = -.5f;
    assert(library_frame(&v, s, -72, -68, true, 8));
    assert(v.dx == 0 && v.dy == -69 && v.tx == .5f && v.ty == -10.5f);
    s.zoom = .8f;
    s.x = 131;
    s.left = 5;
    s.clip_top = 0;
    assert(!library_frame(&v, s, -72, -68, true, 8));
    assert(v.dx == 5 && v.dy == -19 && v.sx == 2.5f && v.sy == 5);
    assert(v.tx == -5 - 130.5f / .8f && v.ty == 19.5f - 30 / .8f);
}

int main(void) {
    metrics();
    categories();
    frames();
    puts("library tests passed");
}
