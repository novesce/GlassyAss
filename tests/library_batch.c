// SPDX-License-Identifier: GPL-3.0-only
#include "cards.h"
#include "library.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void profile(void) {
    for (int i = 0; i < 256; ++i) {
        bool legacy = i & 1, night = i & 2;
        struct library_screen s = {.density = (i + 80) / 80.f, .span = 301 + i, .bottom = i};
        int32_t p[LIB_PROFILE];
        library_profile(s, legacy, night, p);
        assert(p[LIB_SCROLL_BOTTOM] == (legacy ? 0 : p[LIB_BOTTOM]));
        assert(p[LIB_CANCEL_MAX] == s.span / 2);
        assert((uint32_t)p[LIB_FIELD_COLOR] == (night ? 0x80434343u : 0x66ffffffu));
        assert((uint32_t)p[LIB_CARD_COLOR] == (night ? 0xab333333u : 0x6dfafafau));
        for (int q = 0; q <= 1; ++q) {
            int expected[] = {q ? 0 : 8, p[q ? LIB_FIELD_CLEAR : LIB_INSET],
                              q ? 8 : 0, q ? 4 : 0, q ? 0 : 4};
            assert(!memcmp(p + (q ? LIB_QUERY : LIB_BROWSE), expected, sizeof expected));
        }
    }
}

static void measurements(void) {
    for (int i = -80; i <= 80; ++i) {
        int32_t p[] = {-1, 1, i, -i, i + 30, 40 - i, 0, 0, 30, 40,
                       0, 2, -i, i, 50 - i, i + 50, 1, 1, 24, 25, 25, 25, 50, 50 + i};
        library_bounds(p, 24, 10);
        assert(p[0] == LIB_READY && p[6] == i && p[7] == -i && p[8] == i + 30 && p[9] == 40 - i);
        assert(p[10] == (i > 0 ? LIB_CLIPPED : LIB_READY));
        assert(p[20] == 25 - i && p[21] == 25 + i && p[22] == 50 - i && p[23] == 50 + 2*i);
    }
}

// Alternate retained draws and geometry changes. Compare against the old
// separate full and reduced arrays, including restoration after validation fails.
static void faces(void) {
    struct card_mesh m = {.side = 120};
    for (int y = 0; y < CARD_ROW; ++y)
        for (int x = 0; x < CARD_ROW; ++x)
            m.xy[2 * (y * CARD_ROW + x) + 1] = y * 10;
    for (int i = 0; i < CARD_INDICES; ++i)
        m.triangles[i] = i / 72 * CARD_ROW + i % CARD_ROW;
    cards_prepare(&m);
    int32_t positions[] = {120, 0, 0, 0, 120, 140, 0, 140};
    struct card_cover covers[4] = {};
    int16_t shared[4 * CARD_INDICES], full[4 * CARD_INDICES], reduced[4 * CARD_INDICES];
    for (int dy = -250; dy <= 140; ++dy) {
        struct card_draw b = cards_visible(&m, positions, 4, 0, 0, dy, 240, 155);
        cards_faces(shared, &m, b);
        b.face_start = 0;
        cards_faces(full, &m, b);
        assert(!memcmp(shared, full, b.indices * sizeof *full));
        memset(covers, dy % 5 ? 0x55 : 0xff, sizeof covers);
        struct card_mesh ref = m;
        int n = cards_exposed(reduced, b.indices, &ref, covers, 4);
        assert(n >= 0 && n < b.indices);
        assert(cards_select(shared, b.indices, &m, covers, 4) == n);
        assert(!memcmp(shared, reduced, n * sizeof *reduced));
        assert(m.verify[0] != 0);
        if (dy % 3) {
            assert(cards_select(shared, b.indices, &m, dy % 2 ? nullptr : covers, 1) == b.indices);
            assert(!m.verify[0] && !memcmp(shared, full, b.indices * sizeof *full));
        }
    }
}

int main(void) {
    profile();
    measurements();
    faces();
    puts("library batch tests passed");
}
