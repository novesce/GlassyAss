// SPDX-License-Identifier: GPL-3.0-only
#include "library.h"
#include "shelf.h"
#include "sections.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <math.h>
#include <string.h>

static void cards(void) {
    int32_t groups[12 * LIB_GROUP_WORDS] = {}, metrics[LIB_METRICS], icons[12 * 52];
    library_metrics((struct library_screen){.density = 2, .side = 301, .mini = 37}, metrics);
    for (int i = 0; i < 12; ++i) groups[i * LIB_GROUP_WORDS] = i;
    int words = library_groups(groups, 12, 3);
    library_cells(icons, groups, 12, metrics);
    int next = 0;
    for (int n = 0; n < 12; ++n) {
        int direct = n <= 4 ? n : 3, minis = n <= 4 ? 0 : n < 7 ? n - 3 : 4;
        int offset = groups[n * LIB_GROUP_WORDS + 1];
        for (int i = 0; i < direct + !!minis; ++i) {
            assert(offset == next && icons[offset] == LIB_CLIPPED);
            int *p = icons + offset;
            assert(p[2] == i && p[3] == (i == direct ? minis : 0));
            if (i == direct) {
                for (int j = 0; j < minis; ++j) {
                    assert(p[4+3*j] == metrics[LIB_MINI_START + j%2]);
                    assert(p[5+3*j] == metrics[LIB_MINI_START + j/2]);
                    assert(p[6+3*j] == 3+j);
                }
            } else {
                assert(p[4] == 3-i && p[5] == i%2);
                assert(p[6] == (i >= 2 ? 12 : 0) && p[7] == (i < 2 ? 12 : 0));
            }
            next += 6 + 4 * (i == direct ? minis : 1);
            offset = p[1];
        }
        assert(offset == LIB_END);
    }
    assert(next == words);
}

static void categories(void) {
    int32_t plan[LIB_CATEGORY_HEADER + 258];
    for (int n = 0; n <= 257; ++n) for (int cols = 1; cols <= 12; ++cols) {
        struct library_category c = library_category(2, cols, 1080, 210, 200, 140, n);
        library_category_plan(plan, c, n);
        assert(plan[5+c.rows] == n);
        for (int i = 1; i < c.rows; ++i)
            assert(plan[5+i] == (i-1)*cols && plan[6+i] == (i*cols < n ? i*cols : n));
    }
    float w[] = {0, -1, 87.125f, 101};
    library_captions(w, 4, 400, 2);
    assert(w[0] == 10 && w[1] == -1 && w[2] == 5 && w[3] == 2);
}

// Replay Java's lookup against the old per-row conversion, including
// integer boundaries, clipped categories and the empty label on a blank.
static void caption_table(void) {
    int32_t plan[512], old[300];
    for (int dpi = 120; dpi <= 640; dpi += 5) {
        float d = dpi / 160.f;
        for (int columns = 1; columns <= 12; columns++) {
            int count = (dpi + columns) % 257;
            int width = (dpi * 13 + columns) % 550;
            struct library_category c = library_category(d, columns, width, 301, 155, 127, count);
            int words = library_category_bindings(nullptr, c, count, d);
            int at = 5 + c.rows + 2;
            assert(words > at && words < 512);
            plan[words] = -99;
            assert(words == library_category_bindings(plan, c, count, d));
            assert(plan[words] == -99);
            library_category_plan(old, c, count);
            assert(!memcmp(plan, old, (at - 1) * sizeof *plan));
            int cell = c.width / columns;
            for (int i = 0; i <= 4 * cell + 24; i++) {
                float measured = i * .25f, expected = measured;
                library_captions(&expected, 1, cell, d);
                int index = (int)ceilf(measured) - plan[at - 1];
                if (index < 0) index = 0;
                if (index >= words - at) index = words - at - 1;
                assert(plan[at + index] == (int)expected);
            }
        }
    }
}

static void layers(void) {
    for (int mask = 0; mask < 16; ++mask) {
        struct shelf_update u = {.band = {{4, 9}, -10, 80}};
        for (int i = 0; i < 4; ++i)
            (i < 2 ? u.drop : u.add)[i%2] = (struct shelf_rows){i, i + ((mask >> i)&1)};
        int plan[LIB_BAND_WORDS];
        assert(library_layers(plan, &u) == 5);
        assert(plan[0] == 4 && plan[1] == 9 && plan[2] == -10 && plan[3] == 80);
        int at = 5;
        for (int i = 0; i < 4; ++i) if (mask & (1 << i)) {
            assert(plan[at] == i && plan[at+1] == i+1 && plan[at+2] == (i >= 2));
            at += 3;
        }
        assert(at == plan[4]);
    }
}

int main(void) {
    cards();
    categories();
    caption_table();
    layers();
    for (int i = 0; i <= 1001; ++i) {
        float t = i / 1000.f, out[5];
        library_search(out, &(struct shelf_search){1-t, t, -t, 500}, t);
        assert(out[0] == 1-t && out[1] == t && out[2] == -t);
        assert(out[3] == 1-t && out[4] == (t >= 1));
        library_index(out, &(struct sections_rail){t, 3}, 31, 55);
        assert(out[0] == t && out[1] == 3 && out[2] == t/(31*.28f) && out[3] == t*55);
    }
    puts("shelf batch tests passed");
}
