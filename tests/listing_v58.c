// SPDX-License-Identifier: GPL-3.0-only
#include "library.h"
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
    gestures();
    puts("Listing layout and gesture differentials passed");
}
