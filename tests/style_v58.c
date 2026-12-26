// SPDX-License-Identifier: GPL-3.0-only
#include "look.h"
#include "prefsmodel.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned sample(void) {
    static unsigned state = 17;
    return state = state * 1664525u + 1013904223u;
}

// Reference is the old forty-slot full-snapshot ring, including no-op
// marks, redo truncation and subsequent updates from a single SeekBar drag.
static void journal(void) {
    int32_t storage[2][LK_LOG_MAX] = {};
    int which = 0, words = 128, cursor = 0;
    bool unlinked = false;
    LookValues snapshots[LK_STEPS], live, reference, saved, published;
    struct look_editor e = {};
    look_edit(live, LK_PRESET, 0, 0, 0);
    memcpy(reference, live, sizeof live);
    memcpy(published, live, sizeof live);
    for (int i = 0; i < 50000; ++i) {
        int direction = i < 1000 ? 0 : i % 200 < 40 ? -1 : i % 200 < 80 ? 1 :
                        (int)(sample() % 5) - 2;
        if (direction < -1 || direction > 1) direction = 0;
        struct look_step step = look_history(cursor, direction);
        if (step.index < 0) continue;
        int32_t *slot = snapshots[step.index];
        if (direction) {
            assert(look_log_swap(storage[which], words, direction > 0, live));
            memcpy(published, live, sizeof live);
            memcpy(saved, reference, sizeof saved);
            memcpy(reference, slot, sizeof reference);
            memcpy(slot, saved, sizeof saved);
        } else {
            int op = i < 1000 ? LK_GLOBAL : (int)(sample() % (LK_REPLACE + 1));
            struct look_action a = {.op = op, .area = sample() % LK_AREAS,
                .key = op == LK_GLOBAL ? LK_WASH : LK_OPACITY, .value = sample() % LK_PRESETS};
            look_edit(saved, LK_PRESET, 0, 0, sample() % LK_PRESETS);
            struct look_span span = look_span(live, a, false);
            if (op == LK_SET && live[LK_OFFSET + a.area * LK_STRIDE] < 0) {
                assert(span.first == LK_OFFSET + a.area * LK_STRIDE && span.count == LK_STRIDE);
                unlinked = true;
            }
            if (!look_log_mark(storage[which], words, cursor, span, live + span.first)) {
                assert(words < LK_LOG_MAX);
                look_log_grow(storage[!which], storage[which], words);
                which = !which;
                words = words * 2 < LK_LOG_MAX ? words * 2 : LK_LOG_MAX;
                assert(look_log_mark(storage[which], words, cursor, span, live + span.first));
            }
            memcpy(slot, reference, sizeof reference);
            assert(look_apply(&e, live, a, saved));
            assert(look_apply(&e, reference, a, saved));
            // Mirror the JNI writeback independently of the full native draft.
            memcpy(published + span.first, live + span.first, span.count * sizeof *live);
            assert(!memcmp(published, reference, sizeof published));
            if (op == LK_GLOBAL || op == LK_SET) {
                a.value = sample() % 101;
                assert(!look_span(live, a, true).count);
                // Even the first drag on a linked surface now owns a single
                // word after the initial edit copied the inherited record.
                span = look_span(live, a, false);
                assert(span.count == 1);
                assert(look_apply(&e, live, a, saved));
                assert(look_apply(&e, reference, a, saved));
                published[span.first] = live[span.first];
            }
        }
        if (i < 1000) assert(words == 128);
        assert(!memcmp(live, reference, sizeof live));
        assert(!memcmp(published, reference, sizeof published));
        cursor = step.cursor;
    }
    assert(unlinked);
}

static void grids(void) {
    for (int c = 4; c <= 14; ++c) for (int n = 1; n <= 10; ++n)
        for (int r = -1; r <= 12; ++r) for (int changed = 0; changed < 2; ++changed) {
            int32_t tabs[PREFS_TABS];
            int shape = (c << 24) | (n << 16) | 345, rows = changed ? 0 : r;
            bool limit = prefs_grid_tabs(tabs, shape, r, changed);
            int selected = rows >= 3 && rows < n ? rows : n;
            assert(limit == (selected < n));
            assert(tabs[0] == rows && tabs[1] == c && tabs[2] == (n < 3 ? n : 3));
            assert(tabs[3] == n && tabs[4] == selected && !tabs[5]);
            for (int i = 4; i <= 6; ++i) assert(tabs[i+2] == i);
            for (int i = tabs[2]; i <= n; ++i) assert(tabs[9+i-tabs[2]] == (i == n ? 0 : i));
            int result = prefs_grid_result(shape, (5 << 8) | 6);
            assert((result < 0) == (c*n < 30) && (result & INT32_MAX) == shape);
        }
}

int main(void) {
    journal();
    grids();
    puts("Packed undo, redo, drag coalescing and grid bindings passed");
}
