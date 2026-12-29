// SPDX-License-Identifier: GPL-3.0-only
#include "library.h"
#include "cards.h"
#include <assert.h>
#include <stdio.h>

// Compare the native stream to the original IconCell constructor order,
// including the hidden group, a fourth direct launch and partial previews.
static void groups(void) {
    for (int columns = 1; columns <= 6; ++columns) {
        int32_t plan[20 * LIB_GROUP_WORDS] = {};
        for (int n = 0; n < 20; ++n) plan[n * LIB_GROUP_WORDS] = n;
        int words = library_groups(plan, 20, columns), offset = 0;
        for (int n = 0; n < 20; ++n) {
            int32_t *g = plan + n * LIB_GROUP_WORDS;
            int direct = n <= 4 ? n : 3, minis = n <= 4 ? 0 : n < 7 ? n - 3 : 4;
            int cells = direct + (minis > 0);
            assert(g[LIB_ROW_START] == (n % columns == 0));
            assert(g[LIB_CELLS] == cells);
            for (int i = 0; i < cells; ++i) {
                assert(g[LIB_OFFSETS + i] == offset);
                offset += 6 + 4 * (i == direct ? minis : 1);
            }
        }
        assert(words == offset);
    }
    assert(library_groups(nullptr, 0, 0) == 0);
}

static void geometry(void) {
    for (int dpi = 120; dpi <= 640; ++dpi) {
        int32_t m[LIB_METRICS];
        library_metrics((struct library_screen){.density = dpi / 160.f, .side = dpi, .mini = dpi / 7}, m);
        for (int i = 0; i < 4; ++i) {
            int32_t *q = m + LIB_QUADRANTS + i * LIB_QUAD_WORDS;
            assert(q[LIB_GLYPH_CORNER] == 3 - i && q[LIB_PAD_START] == i % 2);
            assert(q[LIB_PAD_TOP] == (i >= 2 ? m[LIB_PAD] : 0));
            assert(q[LIB_PAD_BOTTOM] == (i < 2 ? m[LIB_PAD] : 0));
            assert(q[LIB_MINI_X] == m[LIB_MINI_START + i % 2]);
            assert(q[LIB_MINI_Y] == m[LIB_MINI_START + i / 2]);
            assert(q[LIB_MINI_ITEM] == i + 3);
        }
        for (int rtl = 0; rtl <= 1; ++rtl) {
            float p[LIB_CLEAR_WORDS];
            int w = m[LIB_FIELD_HEIGHT], h = w + 1;
            library_clear(p, w, h, m[LIB_CLEAR_SIZE], m[LIB_INSET], rtl);
            float r = m[LIB_CLEAR_SIZE] * .5f, center = m[LIB_INSET] + r;
            float x = rtl ? center : w - center, y = h * .5f, d = r * .36f;
            assert(p[0] == x && p[1] == y && p[2] == r && p[3] == r * .2f);
            assert(p[4] == x - d && p[5] == y - d && p[6] == x + d && p[7] == y + d);
        }
        float labels[LIB_BASELINES + 73];
        for (int n = 0; n <= 73; ++n) {
            int widest = 0;
            for (int i = 0; i < n; ++i) {
                float measured = (i * 13 % 22) + .875f;
                labels[2 + i] = measured;
                if ((int)measured > widest) widest = (int)measured;
            }
            int pitch = m[LIB_RAIL_PITCH], ascent = m[LIB_RAIL_ASCENT], gutter = m[LIB_HEADING_PAD];
            int width = library_rail(labels, n, pitch, ascent, gutter);
            assert(width >= pitch && width >= widest + gutter);
            assert(labels[0] == width * .5f && labels[1] == labels[0]);
            for (int i = 0; i < n; ++i) assert(labels[2 + i] == i * pitch + ascent);
        }
    }
}

static void categories(void) {
    int32_t plan[LIB_CATEGORY_HEADER + 258];
    for (int cols = 1; cols <= 16; ++cols)
        for (int n = 0; n <= 257; ++n) {
            struct library_category c = library_category(2, cols, 1080, 156, 164, 120, n);
            library_category_plan(plan, c, n);
            assert(plan[0] == cols && plan[1] == c.width && plan[2] == c.height);
            assert(plan[3] == c.edge && plan[4] == c.y && plan[5] == c.rows);
            assert(plan[5 + c.rows] == n);
            for (int i = 1; i < plan[5]; ++i) {
                int first = plan[5 + i], filled = plan[6 + i] - first;
                assert(first == (i - 1) * cols);
                for (int x = 0; x < cols; ++x)
                    assert((x < filled) == (first + x < n));
            }
        }
}

static void storage(void) {
    struct library_viewport v;
    int32_t p[2 * 129];
    for (int i = 0; i < 129; ++i) {
        p[2*i] = (i % 3) * 80;
        p[2*i + 1] = (i / 3) * 80;
    }
    for (int n = 0; n <= 129; ++n)
        for (int legacy = 0; legacy <= 1; ++legacy) {
            int needed = library_capacity(p, n, 70, 280);
            int slots = !legacy && n <= 128 ? 4 * n : 0;
            assert(library_storage(&v, p, n, 70, 280, legacy, 0) == needed);
            assert(v.storage[LIB_FLOATS] == (legacy ? 2 : CARD_FLOATS) * needed);
            assert(v.storage[LIB_INDICES] == (legacy ? 0 : CARD_INDICES) * needed);
            assert(!library_storage(&v, p, n, 70, 280, legacy, needed));
            assert(v.storage[LIB_SLOTS] == slots && v.storage[LIB_BOX_BYTES] == 16 * slots);
            assert(v.storage[LIB_MASK_BYTES] == slots / 4 * 12 * 4);
        }
}

int main(void) {
    groups();
    geometry();
    categories();
    storage();
    puts("library layout tests passed");
}
