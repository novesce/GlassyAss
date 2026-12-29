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
        int32_t large[LIB_PROFILE];
        memcpy(large, p, sizeof large);
        library_text_metrics(large, s.density, 26*s.density, 32*s.density, 36*s.density);
        assert(large[LIB_CAPTION] > p[LIB_CAPTION]);
        assert(large[LIB_PITCH] == large[LIB_CAPTION] + s.side);
        assert(large[LIB_FIELD_HEIGHT] > p[LIB_FIELD_HEIGHT]);
        assert(large[LIB_HEADING_HEIGHT] > p[LIB_HEADING_HEIGHT]);
        assert(large[LIB_RESULT_HEIGHT] >= large[LIB_HEADING_HEIGHT]);
        for (int i = LIB_FIELD_BOTTOM; i <= LIB_SHELF_TOP; ++i)
            assert(large[i] - p[i] == large[LIB_FIELD_HEIGHT] - p[LIB_FIELD_HEIGHT]);
        assert(p[LIB_SCROLL_BOTTOM] == (legacy ? 0 : p[LIB_BOTTOM]));
        assert(p[LIB_CANCEL_MAX] == s.span / 2);
        assert((uint32_t)p[LIB_FIELD_COLOR] == (night ? 0x80434343u : 0x66ffffffu));
        assert((uint32_t)p[LIB_CARD_COLOR] == (night ? 0x65323237u : 0x38fafafau));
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

// Compare the retained-frame scheduler to a fresh index selection at
// each step. Mask changes, loss of eligibility, and animated tiles can all
// occur without a vertex change, even when every triangle was removed.
static void retained_faces(void) {
    struct card_mesh m = {.side = 120, .valid = 1, .part = {{0, CARD_GRID, 0}}};
    const int vertices[] = {0, 1, CARD_ROW + 1, 0, CARD_ROW + 1, CARD_ROW};
    for (int i = 0; i < CARD_INDICES; ++i) {
        int cell = i / 6;
        m.triangles[i] = cell / CARD_GRID * CARD_ROW + cell % CARD_GRID + vertices[i % 6];
    }
    struct card_cover cover = {};
    int16_t actual[CARD_INDICES], expected[CARD_INDICES];
    int previous = LIB_FULL, reuses = 0;
    assert(cards_select(actual, CARD_INDICES, &m, nullptr, 0) == CARD_INDICES);
    for (int step = 0; step < 1200; ++step) {
        bool eligible = (step / 11) % 3 != 0;
        if (step % 17 == 0) {
            memset(&cover, step % 3 == 0 ? 0xff : step % 3 == 1 ? 0 : 0x33, sizeof cover);
            if (previous >= 0) previous = LIB_DIRTY;
        }
        int choice = library_selection(previous, CARD_INDICES, eligible);
        if (choice == LIB_SELECT || choice == LIB_RESTORE) {
            int n = cards_select(actual, CARD_INDICES, &m, eligible ? &cover : nullptr, 1);
            assert(n >= 0);
            choice = eligible ? n : LIB_FULL;
        } else ++reuses;
        bool unstable = step % 19 == 0 && m.verify[0];
        if (unstable) {
            assert(cards_select(actual, CARD_INDICES, &m, nullptr, 0) == CARD_INDICES);
            choice = LIB_FULL;
        }
        int used = choice >= 0 ? choice : CARD_INDICES;
        struct card_mesh ref = m;
        assert(cards_select(expected, CARD_INDICES, &ref, eligible && !unstable ? &cover : nullptr, 1) == used);
        assert(!memcmp(actual, expected, used * sizeof *actual));
        assert(m.verify[0] == ref.verify[0]);
        previous = choice;
    }
    assert(reuses > 1000);
}

int main(void) {
    profile();
    measurements();
    faces();
    retained_faces();
    puts("library batch tests passed");
}
