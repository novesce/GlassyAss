// SPDX-License-Identifier: GPL-3.0-only
#include "desk.h"
#include "home.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

#define LEN(a) ((int)(sizeof(a) / sizeof((a)[0])))

static void examples(void) {
    // Slot 1 collapses, slot 2 survives, slot 3 vanishes. The final
    // folder keeps its original title index, even after earlier removals.
    int32_t saved[] = {5, ~4, 5, 1, 2, 9, ~4, 2, 3, 4, 7, ~0, 4, ~3, 8, 6, 7};
    int32_t batch[27] = {0, DESK_CONCEALED, 0, DESK_HIDDEN, 0, 0, 0, 0, DESK_NEW};
    int32_t expected[] = {5, 2, ~2, 2, 4, 7, ~5, 2, 8, 6, 0};
    assert(desk_plan(batch, LEN(batch), saved, LEN(saved), false, true, true) == LEN(expected));
    assert(!memcmp(batch + 9, expected, sizeof expected));
    assert(desk_plan(batch, LEN(batch), saved, LEN(saved), false, false, true) == 8);
    assert(batch[8] & DESK_HIDDEN);
    assert(!memcmp(batch + 9, (int32_t[]){5, 2, ~2, 2, 4, 7, 6, 0}, 8 * sizeof *batch));

    int32_t icons[40 * 3] = {};
    for (int i = 10; i < 40; ++i) icons[i] = DESK_PRIORITY;
    int32_t empty[] = {~0, ~0};
    assert(desk_plan(icons, LEN(icons), empty, LEN(empty), true, false, true) == 30);
    for (int i = 0; i < 30; ++i) assert(icons[40 + i] == i + 10);
    int32_t stale[] = {40, INT_MAX, ~0};
    assert(desk_plan(icons, LEN(icons), stale, LEN(stale), true, false, true) == 0);
    int32_t front[34] = {~5, 0, 1, 1, 2, 3};
    for (int i = 6; i < LEN(front); ++i) front[i] = i - 2;
    assert(desk_plan(icons, LEN(icons), front, LEN(front), true, false, true) == 30);
    for (int i = 0; i < 30; ++i) assert(icons[40 + i] == i + (i >= 3));
    // A full plan at exactly 2n words can still consume later empty folders.
    int32_t pairs[] = {~2, 3, 2, ~2, 1, 0, ~2, 0, 1};
    int32_t data[13] = {[12] = 12345};
    assert(desk_plan(data, 12, pairs, LEN(pairs), false, true, true) == 8);
    assert(data[12] == 12345);
    assert(!memcmp(data + 4, (int32_t[]){~0, 2, 3, 2, ~1, 2, 1, 0}, 8 * sizeof *data));

    // A removed pin, a collapsed folder and a stale duplicate precede
    // the workspace. None may pull a replacement from the next page.
    int pins = 4;
    int32_t arranged[] = {2, 0, ~2, 1, 3, 2, 4, 5}, apps[18] = {DESK_HIDDEN, DESK_CONCEALED};
    assert(desk_plan_pins(apps, LEN(apps), arranged, LEN(arranged), false, true, true, &pins) == 4);
    assert(pins == 2 && !memcmp(apps + 6, (int32_t[]){2, 3, 4, 5}, 4 * sizeof *apps));
    pins = 0;
    assert(desk_plan_pins(apps, LEN(apps), arranged, LEN(arranged), false, true, true, &pins) == 4);
    assert(pins == 0);
}

enum { APPS = 83, SLOTS = 60, MEMBERS = 14 };
static uint32_t state = 159;
static int pick(int bound) {
    state = 1664525u * state + 1013904223u;
    return (int)((state >> 8) % (unsigned)bound);
}

// Direct model of the saved top-level array and per-folder lists, independent
// of the flat representation and its in-place flags.
static void compare(void) {
    struct slot { int count, ids[MEMBERS]; } order[SLOTS];
    int n = pick(APPS + 1), slots = pick(SLOTS + 1), words = 0;
    int32_t saved[SLOTS * (MEMBERS + 1)], flags[APPS];
    for (int i = 0; i < n; ++i) flags[i] = pick(16);
    for (int i = 0; i < slots; ++i) {
        int k = order[i].count = pick(2) ? -1 : pick(MEMBERS + 1);
        if (k >= 0) saved[words++] = ~k;
        for (int j = 0; j < (k < 0 ? 1 : k); ++j)
            saved[words++] = order[i].ids[j] = pick(n + 2);
    }
    for (int mode = 0; mode < 5; ++mode) {
        bool preload = mode == 4, add = mode & 1, has_order = mode & 2;
        bool used[APPS] = {}, any = false;
        int32_t batch[3 * APPS + 1], want[2 * APPS];
        int size = 0;
        memcpy(batch, flags, (size_t)n * sizeof *flags);
        batch[3 * n] = 12345;
        int actual = desk_plan(batch, 3 * n, saved, words, preload, add, has_order);
        assert(batch[3 * n] == 12345);
        for (int i = 0; i < n; ++i) {
            bool hidden = (flags[i] & DESK_HIDDEN) ||
                (!preload && !add && has_order && (flags[i] & DESK_NEW));
            assert(((batch[i] & DESK_HIDDEN) != 0) == hidden);
            used[i] = !preload && (hidden || (flags[i] & DESK_CONCEALED));
        }
        for (int i = 0; i < slots && (!preload || i < 28); ++i) {
            int k = order[i].count, group[MEMBERS], length = 0;
            if (k < 0) k = 1;
            if (preload && k > 4) k = 4;
            for (int j = 0; j < k; ++j) {
                any = true;
                int id = order[i].ids[j];
                if (id >= n || used[id]) continue;
                group[length++] = id;
                used[id] = true;
            }
            if (length > 1 && !preload) {
                want[size++] = ~i;
                want[size++] = length;
            }
            for (int j = 0; j < length; ++j) want[size++] = group[j];
        }
        if (preload && !any)
            for (int i = 0; i < n; ++i)
                if (flags[i] & DESK_PRIORITY) {
                    want[size++] = i;
                    used[i] = true;
                }
        if (!preload || !any)
            for (int i = 0; i < n && (!preload || size < 24); ++i)
                if (!used[i]) want[size++] = i;
        assert(actual == size);
        assert(!memcmp(batch + n, want, (size_t)size * sizeof *want));
    }
}

static void drops(void) {
    int actions[] = {NONE, SWAP, MERGE, REORDER, APPEND, PICKUP, 1};
    int32_t edit[DESK_WORDS];
    for (int arrange = 0; arrange <= 1; ++arrange) {
        assert(desk_drop(UNPIN, 52, 4, arrange, 1, 0, -1, -1, edit) == DESK_MOVE);
        assert(edit[DESK_FROM] == 1 && edit[DESK_TO] == 3);
        assert(desk_drop(UNPIN, 52, 4, arrange, 1, NONE, -1, -1, edit) == DESK_MOVE);
        assert(edit[DESK_TO] == 51);
        assert(desk_drop(PIN, 52, 3, arrange, 29, 3, -1, -1, edit) == DESK_MOVE);
        assert(edit[DESK_FROM] == 29 && edit[DESK_TO] == 3);
        for (int insert = -1; insert <= 4; ++insert) {
            int action = desk_drop(PIN, 52, 3, arrange, 29, insert, -1, -1, edit);
            if (insert >= 0 && insert <= 3) {
                assert(action == DESK_MOVE && edit[DESK_FROM] == 29 && edit[DESK_TO] == insert);
            } else assert(!action);
        }
        assert(desk_drop(PIN, 52, 0, arrange, 0, 0, -1, -1, edit) == DESK_MOVE);
        assert(!desk_drop(PIN, 52, 4, arrange, 2, 4, -1, -1, edit));
        assert(!desk_drop(UNPIN, 52, 4, arrange, 4, 0, -1, -1, edit));
    }
    for (int n = 0; n <= 12; ++n)
        for (int dock = 0; dock <= 7; ++dock)
            for (int a = -1; a <= n; ++a)
                for (int b = -1; b <= n; ++b)
                    for (int arrange = 0; arrange < 2; ++arrange)
                        for (int i = 0; i < LEN(actions); ++i) {
                            int code = actions[i];
                            int kind = desk_drop(code, n, dock, arrange, a, b, -1, -1, edit);
                            int expected = DESK_IGNORE;
                            if (code == APPEND) {
                                if (a >= dock && a < n - 1) expected = DESK_MOVE;
                            } else if (a >= 0 && a < n && b >= 0 && b < n && a != b) {
                                if (code == MERGE && a >= dock && b >= dock) expected = DESK_GROUP;
                                if (code == REORDER && (a < dock) == (b < dock)) expected = DESK_MOVE;
                                if (code == SWAP)
                                    expected = arrange && a >= dock && b >= dock ? DESK_MOVE : DESK_SWAP;
                            }
                            assert(kind == expected);
                            if (!kind) continue;
                            assert(edit[DESK_FROM] == a);
                            assert(edit[DESK_TO] == (code == APPEND ? n - 1 : b));
                            assert(edit[DESK_TICK] == (code != APPEND));
                        }
    for (int a = 0; a <= 1; ++a)
        for (int x = -1; x <= 8; ++x)
            for (int y = -1; y <= 8; ++y) {
                int b = 1 - a;
                assert(desk_drop(MERGE, 2, 0, true, a, b, x, y, edit) == DESK_GROUP);
                assert(edit[DESK_FIRST] == (y < 0 ? b : ~b));
                assert(edit[DESK_SECOND] == (x < 0 ? a : ~a));
                assert(edit[DESK_TITLE] == (y < 0 ? -1 : b));
                assert(edit[DESK_SIZE] == (x < 0 ? 1 : x) + (y < 0 ? 1 : y));
            }
    assert(!desk_drop(MERGE, 2, 0, false, 0, 1, INT_MAX, -1, edit));
    assert(!desk_drop(MERGE, 2, 0, false, 0, 1, -2, 0, edit));
    assert(!desk_drop(APPEND, INT_MIN, 0, false, 0, 1, -1, -1, edit));
    assert(!desk_drop(SWAP, 2, 0, false, 0, 1, -1, -1, nullptr));
}

int main(void) {
    int32_t bad[] = {0, INT_MIN}, batch[3] = {};
    assert(desk_plan(nullptr, 0, nullptr, 0, false, false, false) == 0);
    assert(desk_plan(nullptr, 3, nullptr, 0, false, false, false) == -1);
    assert(desk_plan(batch, 2, nullptr, 0, false, false, false) == -1);
    assert(desk_plan(batch, 3, nullptr, 1, true, false, false) == -1);
    assert(desk_plan(batch, 3, bad, 2, false, true, false) == -1);
    examples();
    for (int i = 0; i < 10000; i++) compare();
    drops();
    puts("desk: restore, preload, visibility and drop policies passed");
    return 0;
}
