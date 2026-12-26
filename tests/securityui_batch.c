// SPDX-License-Identifier: GPL-3.0-only
#include "lock_plan.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void marks(void) {
    const int sides[] = {20, 22, 24, 32, 52, 72};
    int32_t p[LOCK_LAYOUT_SIZE], original[LOCK_LAYOUT_WORDS];
    float corners[4][8], expected[4][8];
    for (int dpi = 80; dpi <= 960; ++dpi) {
        float density = dpi / 160.f;
        lock_layout(original, density, dpi & 1, 11, 22, 33);
        lock_bindings(original, nullptr, expected);
        lock_panel(p, corners, density, dpi & 1, 11, 22, 33);
        assert(!memcmp(p, original, 143 * sizeof *p));
        assert(!memcmp(corners, expected, sizeof corners));
        lock_summary(p, 1, true, 33);
        for (int i = 0; i < 6; ++i) {
            float size = roundf(sides[i] * density) / density;
            float scale = density * (i >= 4 ? size / 24 : fminf(1, size / 24));
            assert(!memcmp(&scale, p + 152 + i, sizeof scale));
        }
    }
}

static void sections(void) {
    int32_t p[LOCK_LAYOUT_WORDS];
    int8_t rows[64], columns[LOCK_BIND_BYTES];
    float corners[4][8];
    lock_layout(p, 2.625f, false, 0, 0, 0);
    lock_bindings(p, columns, corners);
    int8_t shared[LOCK_SHARED_BYTES];
    lock_shared(shared);
    assert(!memcmp(shared, columns, sizeof columns));
    for (int size = 0; size < 32; ++size)
        assert(shared[160 + size] == (size >= 16));
    for (int n = 1; n <= 64; ++n)
        for (int split = 0; split <= n; ++split)
            for (int pick = 0; pick <= 1; ++pick) {
                lock_rows(rows, n, split, pick);
                for (int i = 0; i < n; ++i) {
                    int key = rows[i];
                    bool first = !i || i == split, last = i+1 == n || i+1 == split;
                    assert(key >= 0 && key < 32);
                    assert(columns[key] == (pick && first ? 0 : 8));
                    assert(columns[32+key] == (i < split));
                    assert(columns[64+key] == (i ? 24 : 0));
                    assert(columns[96+key] == first + 2*last);
                    assert(columns[128+key] == (last ? 8 : 0));
                }
            }
}

int main(void) {
    marks();
    sections();
    int32_t p[LOCK_LAYOUT_SIZE], a[LOCK_SELECTION_WORDS];
    for (int mask = 0; mask < 8; ++mask) {
        bool locked = mask & 1, picker = mask & 2, all = mask & 4;
        for (int n = 0; n <= 100; ++n) {
            lock_summary(p, n, locked, -123);
            for (int i = 0; i < 2; ++i) {
                bool on = i == 0;
                assert(p[145+i] == (locked == on));
                assert(p[147+i] == (locked == on ? -123 : 0));
                assert(p[150+i] == (locked != on));
            }
            lock_selection(a, n, locked, picker, all);
            assert(a[4] == !n);
            if (n) assert(a[9] == (all || n > 3 ? (n == 1 ? 0 : 1) : n+1));
        }
    }
    puts("Lock glyph scales, row bindings, filters and confirmation formats passed");
}
