// SPDX-License-Identifier: GPL-3.0-only
#include "cards.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>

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
    for (int i = 0; i < CARD_FLOATS; ++i) {
        m.xy[i] = i * .521f;
        m.uv[i] = i * .417f - .07f;
    }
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
            cards_translate(vertices + k * CARD_FLOATS, m.xy, m.local + 2 * k, n);
            cards_translate(coords + k * CARD_FLOATS, m.uv, m.local + 2 * k, n);
            for (int i = 0; i < b.count; ++i) {
                assert(shown < expected);
                int index = want[shown++];
                for (int j = 0; j < CARD_FLOATS; ++j) {
                    float offset = origins[2 * index + j % 2];
                    assert(vertices[i * CARD_FLOATS + j] == m.xy[j] + offset);
                    assert(coords[i * CARD_FLOATS + j] == m.uv[j] + offset);
                }
            }
            assert(!cards_visible(&m, origins, N, start, dx, dy, width, height).end_dirty);
            start = b.next;
        } while (start);
        assert(shown == expected);
    }
}

int main(void) {
    for (int i = 1; i <= 6; i++)
        for (int rtl = 0; rtl < 2; ++rtl)
            scrolling(i, rtl);
    int16_t indices[CARD_INDICES * CARD_BATCH];
    for (int i = 0; i < CARD_INDICES; i++)
        indices[i] = i % (CARD_FLOATS / 2);
    cards_faces(indices);
    for (int i = 0; i < CARD_INDICES * CARD_BATCH; i++)
        assert(indices[i] == indices[i % CARD_INDICES] + i / CARD_INDICES * (CARD_FLOATS / 2));
    struct card_mesh m = {.side = 100};
    int32_t pos[] = {0, INT_MIN, 1, INT_MAX};
    assert(cards_visible(&m, pos, 2, 0, 0, INT_MIN, 300, 300).count == 1);
    assert(!cards_visible(&m, pos, 2, 0, 0, 0, 300, 300).count);
    assert(cards_visible(&m, pos, 2, 0, 0, INT_MAX, 300, 300).count == 1);
    puts("Library glass batches match full geometry across 6,000 frames");
}
