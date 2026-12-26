// SPDX-License-Identifier: GPL-3.0-only
#include "library.h"
#include "cards.h"
#include "shelf.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void overview(void) {
    int32_t p[LIB_PROFILE];
    library_profile((struct library_screen){.density = 2.625f, .side = 369, .mini = 41}, false, true, p);
    for (int columns = 0; columns <= 8; ++columns) {
        int32_t expanded[LIB_GROUP_WORDS * 32] = {}, pairs[LIB_PAIR * 32] = {};
        int32_t old[52 * 32] = {}, compact[52 * 32] = {};
        for (int i = 0; i < 32; ++i)
            expanded[i * LIB_GROUP_WORDS] = pairs[i * LIB_PAIR] = (i * 7 % 13) - 1;
        int words = library_groups(expanded, 32, columns);
        library_cells(old, expanded, 32, p);
        assert(library_overview(pairs, 32, columns, nullptr, nullptr) == words);
        assert(library_overview(pairs, 32, columns, compact, p) == words);
        assert(!memcmp(old, compact, sizeof old));
        for (int i = 0; i < 32; ++i)
            assert(!memcmp(expanded + i * LIB_GROUP_WORDS, pairs + i * LIB_PAIR, LIB_PAIR * sizeof(int32_t)));
    }
    library_header(p, 2.625f);
    assert(p[2] == -7 && p[3] == -5 && p[61] == -6);
    assert(p[62] == 45 && p[63] == 47 && p[64] == 24);
    assert(LIB_BAND == 37 && LIB_RIMS == 54 && !p[37] && !p[38]);
    for (int i = 0; i < 7; i++) p[LIB_RIMS + i] = 10 * i;
    struct shelf_rows old = {};
    for (int i = 0; i < 500; ++i) {
        struct shelf_update u = shelf_update(33, 120, i % 10, i * 73 % 3200, 100, 640, old);
        library_layers(p + LIB_BAND, &u);
        old = u.band.rows;
        for (int j = 0; j < 7; ++j) assert(p[LIB_RIMS + j] == 10 * j);
    }
}

static void previews(void) {
    for (int side = 35; side <= 480; ++side) {
        int p[LIB_PROFILE], mini = side / 7;
        library_profile((struct library_screen){.density = 2, .side = side, .mini = mini}, false, false, p);
        int pos[] = {p[LIB_MINI_START], p[LIB_MINI_END]};
        library_header(p, 2);
        for (int rtl = 0; rtl <= 1; ++rtl) for (int n = 2; n <= 4; ++n) {
            int edge = side / 2, left = rtl ? 0 : side - edge, top = side - edge;
            int cell[LIB_RECTS + 16] = {LIB_END, n, left, top, left + edge, top + edge};
            memcpy(cell + LIB_RECTS, p + (rtl ? LIB_PREVIEW_RTL : LIB_PREVIEW_LTR), n * 4 * sizeof(int));
            library_bounds(cell, LIB_RECTS + n * 4, 0);
            bool clipped = false;
            for (int i = 0; i < n; ++i) {
                int x = rtl ? edge - mini - pos[i % 2] : pos[i % 2], y = pos[i / 2];
                clipped |= x < 0 || y < 0 || x + mini > edge || y + mini > edge;
                int expected[] = {left+x, top+y, left+x+mini, top+y+mini};
                assert(!memcmp(expected, cell + LIB_RECTS + 4*i, sizeof expected));
            }
            assert(cell[0] == (clipped ? LIB_CLIPPED : LIB_READY));
        }
    }
}

static void storage(void) {
    struct card_mesh m = {.side = 300};
    for (int j = 0; j < CARD_GRID; ++j) {
        m.enter[j] = -1 - (j + 1) * 25;
        m.leave[j] = 1 - j * 25;
    }
    int p[40];
    for (int i = 0; i < 20; ++i) {
        p[2*i] = i % 2 * 325;
        p[2*i+1] = i / 2 * 374;
    }
    struct library_viewport v;
    for (int h = 1; h <= 2000; h += 37) {
        int capacity = library_mesh_storage(&v, p, 20, &m, h, 0), actual = 0;
        int peak = capacity & 255;
        for (int dy = -3750; dy <= h; ++dy) {
            int bands = 0;
            for (int i = 0; i < 20; ++i) {
                int y = p[2*i+1] + dy;
                if (y >= h + 1 || y + m.side <= 0) continue;
                for (int j = 0; j < CARD_GRID; ++j)
                    bands += y >= m.enter[j] && y <= h + 1 + m.leave[j];
            }
            if (bands > actual) actual = bands;
        }
        assert(peak == actual && v.storage[LIB_INDICES] == peak * 6 * CARD_GRID);
        int cards = library_capacity(p, 20, m.side, h);
        assert(v.storage[LIB_FLOATS] == (peak + cards) * 2 * CARD_ROW);
        if (h == 1259) {
            int before = cards * (8 * CARD_FLOATS + 2 * CARD_INDICES);
            int after = 8 * v.storage[LIB_FLOATS] + 2 * v.storage[LIB_INDICES];
            assert(after < before);
            printf("Shelf mesh arrays at height %d: %d -> %d bytes\n", h, before, after);
        }
        assert(!library_mesh_storage(&v, p, 20, &m, h, capacity));
    }
}

static void gestures(void) {
    for (int panel = 0; panel <= 1; ++panel)
    for (int y = 0; y < 600; ++y) {
        struct shelf_hit hit = {.listing = true, .results = true, .panel = panel, .rail = true,
            .left = 10, .top = 16.5f, .right = 30, .bottom = 87.25f};
        struct shelf_edge e = {}, ref = {};
        int owner = shelf_begin_region(&e, hit, 32, y * .25f, 3.75f);
        if (panel) hit.right += hit.left;
        else hit.top += 3.75f;
        hit.bottom += hit.top;
        assert(owner == shelf_begin(&ref, hit, 32, y * .25f));
    }
    for (int target = 0; target <= 3; ++target)
    for (int dy = -140; dy <= 140; ++dy)
    for (int mode = 0; mode < 16; ++mode)
    for (int action = 1; action <= 5; ++action) {
        struct shelf_edge e = {.target = target, .anchor = 100, .scrolled = mode & 1};
        struct shelf_contact c = {.following = mode & 2, .active = mode & 4, .scroll = 50};
        struct shelf_input in = {.action = SHELF_MOVE, .y = 100 + dy, .slop = 8,
            .reduced = mode & 8, .pull_distance = 100};
        struct shelf_edge ref = e;
        struct shelf_contact prior = c;
        for (int step = 0; step < 2; ++step) {
            bool handoff = !step && (mode & 1);
            struct shelf_effect r = handoff ? shelf_handoff(&ref, 95, in.y) : shelf_touch(&ref, in);
            struct shelf_adjustment a = {};
            if (in.action == SHELF_UP || in.action == SHELF_CANCEL)
                a = shelf_contact_step(&prior, SC_FINISH, 0, 0, 53, 8, 600, false);
            float out[4] = {-1, -1, -1, -1};
            int64_t packed = shelf_dispatch(&e, &c, in, handoff, 95, 53, out);
            int plan = packed >> 40;
            assert(plan == shelf_decide(r.actions));
            assert(((packed >> 32) & 255) == a.actions && (int32_t)packed == a.value);
            assert(c.active == prior.active && c.following == prior.following);
            if (plan >= 2 && (plan & 255) < 6) assert(out[0] == r.shift);
            if (plan >= 256) {
                float preview = (plan & 255) >= 4 ? 0 : r.preview;
                assert(out[1] == preview && out[2] == (preview > 0 ? 0 : 8) && out[3] == 1 - preview);
            }
            in.action = action;
            in.opacity = r.preview;
        }
    }
}

int main(void) {
    overview();
    previews();
    storage();
    gestures();
    puts("Listing layout and gesture differentials passed");
}
