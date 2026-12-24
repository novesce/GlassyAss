// SPDX-License-Identifier: GPL-3.0-only
#include "cards.h"
#include "launcher_glass.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>

static void setup(struct card_mesh *m, int mode, float radius) {
    int p[] = {mode, 100, 25, 50, 16, 28, 3, 2, 22, 0, 9, 4, 4, 45, 50, 0, 63, 0, 0};
    assert(library_mesh(m->side, radius, 2, p, CARD_GRID, m->xy, m->uv, m->triangles) >= 0);
    cards_prepare(m);
}

// Compare the native retained batches to a full scan and reconstruction
// on large jumps, horizontal reveals, overscroll and reversed columns.
static void scrolling(int columns, int rtl) {
    enum { N = 193, SIDE = 223 };
    int32_t origins[2 * N];
    struct card_mesh m = {.side = SIDE};
    float vertices[CARD_BATCH * CARD_FLOATS], coords[CARD_BATCH * CARD_FLOATS];
    for (int i = 0; i < N; ++i) {
        int col = i % columns;
        origins[2 * i] = 38 + (rtl ? columns - col - 1 : col) * 243;
        origins[2 * i + 1] = 117 + (i / columns) * 308;
    }
    setup(&m, columns + 1, SIDE * (rtl ? .5f : .18f));
    int16_t indices[CARD_INDICES * CARD_BATCH];
    unsigned random = 12345;
    for (int frame = 0; frame < 500; frame++) {
        random = random * 1664525u + 1013904223u;
        int dx = (int)(random % 600) - 300;
        int dy = 800 - (int)(random % (N * 308 / columns + 2500));
        int width = columns * 243, height = 2400;
        int start = 0, shown = 0;
        int want[N], expected = 0;
        for (int i = 0; i < N; ++i) {
            int x = origins[2*i] + dx, y = origins[2*i+1] + dy;
            if (x + SIDE > 0 && y + SIDE > 0 && x < width && y < height)
                want[expected++] = i;
        }
        do {
            struct card_draw b = cards_visible(&m, origins, N, start, dx, dy, width, height);
            assert(b.count <= CARD_BATCH && (!b.next || b.next > start));
            int k = b.first_dirty, n = b.end_dirty - k;
            assert(k >= 0 && n >= 0 && k + n <= b.count);
            cards_translate(vertices, m.xy, &m, b);
            cards_translate(coords, m.uv, &m, b);
            if (b.faces_dirty) cards_faces(indices, &m, b);
            int f = 0, t = 0;
            for (int i = 0; i < b.count; ++i) {
                assert(shown < expected);
                int index = want[shown++], y = origins[2*index+1] + dy;
                struct card_part p = m.part[i];
                assert(p.bands && p.first + p.bands <= CARD_GRID);
                int source = p.first * 2 * CARD_ROW, size = (p.bands + 1) * 2 * CARD_ROW;
                for (int j = 0; j < size; ++j) {
                    float offset = origins[2 * index + j % 2];
                    assert(vertices[f+j] == m.xy[source+j] + offset);
                    assert(coords[f+j] == m.uv[source+j] + offset);
                }
                // Check every triangle against the uncropped renderer,
                // independently of the precomputed band bounds.
                for (int j = 0; j < CARD_INDICES; j += 3) {
                    int band = j / (6 * CARD_GRID);
                    if (band < p.first || band >= p.first + p.bands) {
                        for (int l = 0; l < 3; ++l) {
                            float py = y + m.xy[2 * m.triangles[j+l] + 1];
                            assert(band < p.first ? py < 0 : py > height);
                        }
                    } else {
                        for (int l = 0; l < 3; ++l)
                            assert(indices[t++] == (f - source) / 2 + m.triangles[j+l]);
                    }
                }
                f += size;
            }
            assert(f == b.floats && t == b.indices);
            struct card_draw again = cards_visible(&m, origins, N, start, dx, dy, width, height);
            assert(!again.end_dirty && !again.faces_dirty);
            start = b.next;
        } while (start);
        assert(shown == expected);
    }
}

int main(void) {
    for (int i = 1; i <= 6; i++)
        for (int rtl = 0; rtl < 2; ++rtl)
            scrolling(i, rtl);
    struct card_mesh m = {.side = 100};
    setup(&m, 7, 43);
    int32_t pair[] = {0, 0, 110, 0};
    struct card_draw whole = cards_visible(&m, pair, 2, 0, 0, 0, 210, 100);
    assert(whole.indices == 2 * CARD_INDICES && whole.floats == 2 * CARD_FLOATS);
    struct card_draw edge = cards_visible(&m, pair, 2, 0, 0, -98, 210, 100);
    assert(edge.indices < whole.indices / 2 && edge.floats < whole.floats / 2 && edge.faces_dirty);
    assert(cards_visible(&m, pair, 2, 0, 0, 0, 210, 100).faces_dirty);
    int32_t pos[] = {0, INT_MIN, 1, INT_MAX};
    assert(cards_visible(&m, pos, 2, 0, 0, INT_MIN, 300, 300).count == 1);
    assert(!cards_visible(&m, pos, 2, 0, 0, 0, 300, 300).count);
    assert(cards_visible(&m, pos, 2, 0, 0, INT_MAX, 300, 300).count == 1);
    puts("Library glass batches match full geometry across 6,000 frames");
}
