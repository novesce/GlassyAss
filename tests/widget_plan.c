// SPDX-License-Identifier: GPL-3.0-only
#include "widgets.h"
#include <assert.h>
#include <stdio.h>

static void controls(void) {
    for (int side = -1; side <= 1; ++side) {
        struct widget_toolbar t = {.side = side, .pad_y = 7};
        widget_controls(&t, 3, 17, 23, 31);
        assert(t.button_width == (side ? -1 : 0));
        assert(t.button_weight == (side ? 0 : 1));
        assert(t.left == (side ? 10 : 0) && t.right == (side ? 30 : 0));
        assert(t.top == (side ? 17 : 0) && t.bottom == (side ? 31 : 38));
    }
}

// Compare the compact View updates with a full scan for each picker offset.
static void picker(int count, int offset) {
    uint16_t labels[3 * 96], query[] = {'a', 0xd83d, 0xde00, 'z'};
    int lengths[] = {1, 2, 3, 4, 3, 1, 0, 4, 0};
    int32_t index[320] = {};
    uint8_t visible[96], last[96];
    int units = 0, previous = 0;
    for (int i = 0; i < count; ++i) {
        last[i] = 1;
        for (int j = 0; j < i % 4; ++j) labels[units++] = query[j];
        index[i] = units;
    }
    int status = count + 2 * ((count + 31) / 32), words = status + 1 + count;
    assert(widget_filter_plan(labels, units, index, words, count, query, 1, true, INT32_MAX) == -1);
    assert(widget_filter_plan(labels, units, index, words - 1, count, query, 1, true, offset) == -1);
    for (unsigned k = 0; k < sizeof lengths / sizeof *lengths; ++k) {
        int length = lengths[k];
        int matches = widget_filter(labels, units, index, count, query, length, visible);
        int end = widget_filter_plan(labels, units, index, words, count, query, length,
                                     length > previous, offset);
        assert(index[status] == (matches ? 8 : 0));
        int at = status + 1;
        for (int i = 0; i < count; ++i) {
            if (last[i] == visible[i]) continue;
            assert(at < end && index[at] >> 4 == i + offset);
            assert((index[at] & 15) == (visible[i] ? 0 : 8));
            ++at;
            last[i] = visible[i];
        }
        assert(at == end && end <= words);
        previous = length;
    }
}

// Reference the old Slot.size and editMode decisions, including a preview
// that ends with unchanged geometry and a retry deferred while hidden.
static void hosted(void) {
    struct widget_host host = {};
    struct widget_slot_sample slots[] = {{0, 20, 2, 0, 0}, {10, 23, 0, 0, 0}};
    float rows[26] = {[2] = 100, [3] = 80, [12] = 60, [13] = 90};
    bool measured[2] = {}, editing[2] = {};
    uint64_t published[2] = {};
    unsigned previous = 0;
    host.state[0] = WH_PROVIDER | WH_FRESH;
    host.state[1] = WH_FRESH;
    for (int step = 0; step < 1000; ++step) {
        unsigned shown = step % 13 == 8 ? 1 : step % 7 == 5 ? 2 : 3;
        host.preview = step % 5 == 1 || step % 5 == 2;
        host.editing = step % 11 < 4;
        if (step % 5 == 2) rows[2] += 1;
        if (step % 9 == 0) slots[1].inset ^= 2;
        if (step % 13 == 8) host.state[1] |= WH_RETRY;
        if (step % 17 == 0) host.state[0] |= WH_RETRY;
        if (step % 19 == 8) host.state[1] = (host.state[1] ^ WH_PROVIDER) | WH_FRESH;
        unsigned changes = widget_frames(&host, rows, 26, slots, shown, previous);
        for (int i = 0; i < 2; ++i, changes >>= 8) {
            unsigned state = host.state[i];
            bool publish = false, edit = false;
            if (shown & (1u << i)) {
                if (state & WH_FRESH) editing[i] = false;
                if (state & (WH_FRESH | WH_RETRY)) {
                    measured[i] = false;
                    published[i] = 0;
                }
                if ((state & WH_PROVIDER) && ((changes & WH_SIZE) || (!measured[i] && !host.preview))) {
                    measured[i] = !host.preview;
                    if (measured[i]) {
                        int at = slots[i].at, pad = 2 * slots[i].inset;
                        uint64_t size = (uint64_t)(rows[at + 2] - pad) << 32 | (unsigned)(rows[at + 3] - pad);
                        publish = size != published[i];
                        published[i] = size;
                    }
                }
                edit = editing[i] != host.editing;
                editing[i] = host.editing;
                host.state[i] &= WH_PROVIDER;
            }
            assert(!!(changes & WH_PUBLISH) == publish);
            assert(!!(changes & WH_EDIT_MODE) == edit);
            if (edit) {
                assert(host.accessibility == (host.editing ? 4 : 0));
                assert(host.focus == (host.editing ? 393216 : 262144));
            }
        }
        previous = shown;
    }
}

int main(void) {
    controls();
    hosted();
    for (int count = 1; count <= 96; ++count) {
        picker(count, 0);
        picker(count, 1);
    }
    puts("Widget control margins, provider updates, edit transitions and picker rows passed.");
}
