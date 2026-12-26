// SPDX-License-Identifier: GPL-3.0-only
#include "library.h"
#include "cards.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static int dp(float units, float density) {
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
            assert(out[LIB_INSET] == dp(12, d) && out[LIB_CAPTION_TOP] == dp(3, d));
            assert(out[LIB_HEADING_HEIGHT] == dp(34.5f, d) && out[LIB_HEADING_PAD] == dp(6, d));
            assert(out[LIB_RULE] == (dp(.5f, d) > 1 ? dp(.5f, d) : 1));
            assert(out[LIB_RAIL_PITCH] == dp(13.5f, d));
            assert(out[LIB_RAIL_ASCENT] == dp(13.5f, d) - dp(2, d));
            assert(out[LIB_RAIL_INSET] == dp(.7f, d) && out[LIB_PULL] == dp(100, d));
            assert(out[LIB_FIELD_HEIGHT] == dp(44, d) && out[LIB_FIELD_START] == dp(38, d));
            assert(out[LIB_FIELD_CLEAR] == dp(32, d) && out[LIB_CLEAR_SIZE] == dp(16, d));
            assert(out[LIB_EMPTY_SIZE] == dp(54, d) && out[LIB_CATEGORY_BOTTOM] == dp(74, d));
            assert(out[LIB_TITLE_START] == dp(14, d) && out[LIB_TITLE_TOP] == dp(48, d));
            assert(out[LIB_TITLE_BOTTOM] == dp(24, d));
        }
    }
    int32_t out[LIB_METRICS];
    library_metrics((struct library_screen){.density = 2, .width = 400, .span = 500,
        .cell_width = 80, .cell_height = 120, .icon = 60, .side = 42, .mini = 6}, out);
    assert(!out[LIB_LIST_START] && !out[LIB_LIST_END]);
    assert(out[LIB_MINI_END] == out[LIB_MINI_START] + 1);
}

static void overview(void) {
    for (int cols = 1; cols <= 4; ++cols) {
        int32_t groups[17 * LIB_GROUP_WORDS] = {};
        for (int i = 0; i < 17; ++i) groups[i * LIB_GROUP_WORDS] = i;
        library_groups(groups, 17, cols);
        for (int i = 0; i < 17; ++i) {
            int32_t *g = groups + i * LIB_GROUP_WORDS;
            assert(g[LIB_ROW_START] == (i % cols == 0));
            assert(g[LIB_DIRECT] == (i <= 4 ? i : 3));
            assert(g[LIB_MINIS] == (i <= 4 ? 0 : i >= 7 ? 4 : i - 3));
        }
    }

    // A measured single icon and a right-to-left miniature cell linked
    // backwards. Touching a boundary is allowed. Clipping one miniature
    // by one pixel sends the entire cell through Android.
    for (int n = 1; n <= 4; ++n)
        for (int edge = -1; edge < 4; ++edge) {
            int32_t plan[] = {LIB_END, 1, 101, 100, 100, 100, 0, 0, 91, 91,
                0, n, 3, 101, 100, 100, 50, 0, 100, 50, 0, 0, 50, 50,
                50, 50, 100, 100, 0, 50, 50, 100};
            int len = 10 + LIB_RECTS + 4 * n;
            if (edge >= 0) plan[len - 4 + edge] = edge < 2 ? -1 : 101;
            int32_t before[32];
            for (int i = 0; i < len; ++i) before[i] = plan[i];
            library_icons(plan, len, 10);
            assert(plan[0] == LIB_READY && plan[6] == 101 && plan[7] == 100);
            assert(plan[8] == 192 && plan[9] == 191);
            assert(plan[10] == (edge < 0 ? LIB_READY : LIB_CLIPPED));
            for (int i = 10 + LIB_RECTS; i < len; ++i)
                assert(plan[i] == before[i] + (i % 2 ? 101 : 3));
            // Only the newly measured cell gets translated again.
            plan[0] = LIB_END;
            plan[6] = plan[7] = 1;
            plan[8] = plan[9] = 99;
            library_icons(plan, len, 0);
            assert(plan[0] == LIB_READY && plan[6] == 102 && plan[7] == 101);
            assert(plan[10 + LIB_RECTS] == before[10 + LIB_RECTS] + 3);
        }
    int32_t truncated[] = {0, 1, 1, 1, 5, 5, 1, 1, 2, 2};
    library_icons(truncated, 9, 0);
    assert(truncated[0] == 0);
    library_icons(truncated, 10, 0);
    assert(truncated[0] == LIB_READY && truncated[6] == 2);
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

static void capacity(void) {
    int32_t positions[64] = {};
    assert(!library_capacity(nullptr, 0, 10, 100));
    // Compare with every scroll offset, including a fractional pull's
    // extra pixel, a partial final row and a right-to-left layout.
    for (int columns = 1; columns <= 6; ++columns) {
        for (int i = 0; i < 31; ++i) {
            positions[2*i] = (columns - i % columns - 1) * 14;
            positions[2*i + 1] = i / columns * 14;
        }
        for (int h = 1; h <= 90; ++h) {
            int peak = 0;
            for (int dy = -440; dy <= h; ++dy) {
                int n = 0;
                for (int i = 0; i < 31; ++i) {
                    int y = positions[2*i + 1] + dy;
                    n += y + 10 > 0 && y < h + 1;
                }
                if (n > peak) peak = n;
            }
            assert(library_capacity(positions, 31, 10, h) == (peak > CARD_BATCH ? CARD_BATCH : peak));
        }
    }
}

static void frames(void) {
    int32_t positions[] = {20, 0, 130, 0, 20, 110, 130, 110};
    struct library_viewport v;
    library_columns(&v, positions, 4, 100);
    assert(v.min_dx == -119 && v.max_dx == -131);
    struct library_sample s = {250, 400, 125, 100, 0, -20, 0, 30, 50, 390, 1, 0, 0};
    uint64_t mesh = (12u << 16) | 42;
    assert(!library_frame(&v, s, false));
    assert(v.dx == 0 && v.dy == -70 && v.width == 250 && v.height == 340);
    assert(v.sx == 2 && v.sy == 4 && v.tx == 0 && v.ty == -10);
    for (int dx = -121; dx <= 121; ++dx) {
        s.x = 0;
        library_frame(&v, s, false);
        library_retain(&v, s, mesh, -72, -68);
        s.x = dx;
        bool all = dx + 20 + 100 > 0 && dx + 130 < 250;
        assert(library_frame(&v, s, false) == (all ? mesh : 0));
        assert(v.tx == -dx);
    }
    s.x = 0;
    library_frame(&v, s, false);
    for (int y = -24; y <= -16; ++y) {
        library_retain(&v, s, mesh, -72, -68);
        assert(v.min_top == -22 && v.max_top == -18);
        s.top = y;
        assert(library_frame(&v, s, false) == (y >= -22 && y <= -18 ? mesh : 0));
    }
    s.top = -20;
    library_retain(&v, s, mesh, -72, -68);
    assert(!library_frame(&v, s, true));
    library_retain(&v, s, 8, -72, -68);
    assert(library_frame(&v, s, true) == 8);
    s.shift = -.25f;
    s.subpixel = .25f;
    assert(!library_frame(&v, s, true));
    assert(v.dx == 1 && v.dy == -70 && v.width == 251 && v.height == 341);
    assert(v.tx == -.25f && v.ty == -9.75f);
    library_retain(&v, s, 8, -72, -68);
    assert(v.min_top > v.max_top);
    s.shift = .5f;
    s.subpixel = -.5f;
    assert(library_frame(&v, s, true));
    assert(v.dx == 0 && v.dy == -69 && v.tx == .5f && v.ty == -10.5f);
    s.zoom = .8f;
    s.x = 131;
    s.left = 5;
    s.clip_top = 0;
    assert(!library_frame(&v, s, true));
    assert(v.dx == 5 && v.dy == -19 && v.sx == 2.5f && v.sy == 5);
    assert(v.tx == -5 - 130.5f / .8f && v.ty == 19.5f - 30 / .8f);
}

static void slides(void) {
    // Exhaustively compare consecutive, reversing and jumping slides to
    // the actual per-card clip predicate, including the extra guard pixel.
    int32_t positions[24];
    struct library_viewport v;
    uint64_t mesh = (144u << 16) | 78;
    for (int cols = 1; cols <= 5; ++cols) {
        for (int i = 0; i < 2 * cols - 1; ++i) {
            positions[2*i] = (cols - 1 - i % cols) * 14;
            positions[2*i + 1] = i / cols * 14;
        }
        library_columns(&v, positions, 2 * cols - 1, 11);
        assert(v.columns == (cols <= LIB_COLUMNS ? cols : -1));
        int previous = -1;
        for (int x = -90; x <= 90; ++x)
            for (int step = -4; step <= 4; ++step) {
                struct library_sample s = {45, 100, 64, 80, 0, 10, x + step, 12, 8, 98,
                                           1, step % 3 * .25f, 0};
                int dx = s.x + (s.subpixel > 0), width = s.width + (s.subpixel != 0);
                int mask = 0;
                for (int i = 0; i < 2 * cols - 1; ++i) {
                    int left = positions[2*i] + dx;
                    if (left + 11 > 0 && left < width) mask |= 1 << i;
                }
                uint64_t result = library_frame(&v, s, false);
                if (cols <= LIB_COLUMNS || result)
                    assert(result == (mask == previous ? mesh : 0));
                assert(v.tx == -(s.x + s.subpixel) && v.ty == -22);
                if (!result) library_retain(&v, s, mesh, INT32_MIN, INT32_MAX);
                assert(v.min_top == INT32_MIN + 8 && v.max_top == INT32_MAX);
                previous = mask;
            }
    }

    struct library_sample s = {200, 100, 64, 80, 0, 10, 0, 12, 8, 98, 1, 0, 0};
    library_columns(&v, positions, 4, 11);
    assert(!library_frame(&v, s, false));
    library_retain(&v, s, (16ULL << 32) | mesh, 0, 10);
    assert(v.min_top > v.max_top && !library_frame(&v, s, false));
    library_retain(&v, s, mesh, 0, 10);
    s.zoom = .95f;
    assert(library_frame(&v, s, false) == mesh && v.min_top > v.max_top);
    s.zoom = 1;
    assert(library_frame(&v, s, false) == mesh && v.min_top == 8 && v.max_top == 18);
    library_columns(&v, positions, 4, 11);
    assert(!library_frame(&v, s, false));
}

int main(void) {
    metrics();
    overview();
    categories();
    capacity();
    frames();
    slides();
    puts("library tests passed");
}
