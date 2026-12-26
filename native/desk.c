// SPDX-License-Identifier: GPL-3.0-only
#include "desk.h"
#include "ported.h"
#include "home.h"
#include <limits.h>
#include <stddef.h>

enum { FRONT_SLOTS = 28, MINIATURES = 4, INITIAL_ICONS = 24, USED = 16 };

static bool take(int32_t *flags, int count, int index) {
    if (index < 0 || index >= count || (flags[index] & USED)) return false;
    flags[index] |= USED;
    return true;
}

int desk_plan(int32_t *batch, int words, const int32_t *saved, int length,
              bool preload, bool add, bool has_order) {
    return desk_plan_pins(batch, words, saved, length, preload, add, has_order, nullptr);
}

int desk_plan_pins(int32_t *batch, int words, const int32_t *saved, int length,
                   bool preload, bool add, bool has_order, int *pins) {
    int32_t binding[DESK_BIND_WORDS] = {pins ? *pins : 0};
    int size = desk_bind(batch, words, saved, length, preload, add, has_order, binding);
    if (pins) *pins = binding[DESK_PINS];
    return size;
}

int desk_bind(int32_t *batch, int words, const int32_t *saved, int length,
              bool preload, bool add, bool has_order, int32_t *binding) {
    if (!binding || words < 0 || words % 3 || (words && !batch) || length < 0 || (length && !saved))
        return -1;
    int count = words / 3, dock = binding[DESK_PINS];
    binding[DESK_PINS] = binding[DESK_PRESERVE] = binding[DESK_HIDE_COUNT] = 0;
    binding[DESK_DEFAULTS] = !length && port_desk_restore_unsaved(has_order);
    if (!count) return 0;
    int32_t *out = batch + count;
    for (int i = 0; port_desk_restore_next(i, count); ++i) {
        batch[i] &= ~USED;
        if (preload) continue;
        if (!add && has_order && (batch[i] & DESK_NEW)) batch[i] |= DESK_HIDDEN;
        if (batch[i] & (DESK_HIDDEN | DESK_CONCEALED)) batch[i] |= USED;
    }

    int size = 0;
    bool saved_keys = false;
    for (int slot = 0, pos = 0; pos < length; ++slot) {
        if (preload && slot == FRONT_SLOTS) break;
        int id = saved[pos++];
        if (port_desk_restore_loose(id)) {
            if (port_desk_restore_valid(id, count) && (batch[id] & DESK_MINI_HIDDEN)) binding[DESK_PRESERVE] = 1;
            saved_keys = true;
            if (take(batch, count, id)) {
                out[size++] = id;
                if (slot < dock) ++binding[DESK_PINS];
            }
            continue;
        }
        int members = ~id;
        if (members > length - pos) return -1;
        int limit = preload && members > MINIATURES ? MINIATURES : members;
        saved_keys |= limit > 0;
        int start = size;
        for (int j = 0; port_desk_restore_member_next(j, limit); ++j) {
            int app = saved[pos + j];
            if (port_desk_restore_valid(app, count) && (batch[app] & DESK_MINI_HIDDEN)) binding[DESK_PRESERVE] = 1;
            if (!take(batch, count, app)) continue;
            // Delay the header until the second survivor. Empty folders vanish,
            // singletons stay loose, and two output words per app always suffice.
            if (!preload && size == start + 1) {
                out[start + 2] = out[start];
                out[start] = ~slot;
                size += 2;
            }
            out[size++] = app;
        }
        if (size > start && slot < dock) ++binding[DESK_PINS];
        if (!preload && size > start + 1) out[start + 1] = size - start - 2;
        pos += members;
    }
    if (preload) {
        // A stale key still counts as saved placement. With no saved keys,
        // preload every priority role even when there are more than 24.
        if (saved_keys) return size;
        for (int i = 0; i < count; ++i)
            if ((batch[i] & DESK_PRIORITY) && take(batch, count, i)) out[size++] = i;
    }
    for (int i = 0; i < count && (!preload || size < INITIAL_ICONS); ++i)
        if (take(batch, count, i)) out[size++] = i;
    return size;
}

int desk_hidden(int32_t *batch, int n) {
    int hidden = 0;
    for (int i = 0; port_desk_restore_hidden_next(i, n); ++i)
        if ((batch[i] & (DESK_NEW | DESK_HIDDEN)) == (DESK_NEW | DESK_HIDDEN))
            batch[hidden++] = i;
    return hidden;
}

int desk_drop(int action, int count, int dock, bool arrange, int from, int to,
              int from_members, int to_members, int32_t edit[DESK_WORDS]) {
    if (!edit || from < 0 || from >= count || dock < 0) return DESK_IGNORE;
    // Moving across an empty boundary changes membership even if the first
    // page item already occupies the desired index in the flat order.
    if (action == PIN || action == UNPIN) {
        if (dock > count || (action == PIN ? from < dock || to < 0 || to > dock : from >= dock))
            return DESK_IGNORE;
        edit[DESK_FROM] = from;
        edit[DESK_TO] = action == PIN ? to : (to < 0 ? count - 1 : dock - 1);
        edit[DESK_TICK] = 1;
        return DESK_MOVE;
    }
    if (action == APPEND) {
        if (from < dock) return DESK_IGNORE;
        to = count - 1;
    }
    if (to < 0 || to >= count || from == to) return DESK_IGNORE;
    // Only an explicit swap can cross the dock boundary. A compacting
    // insert or folder removal here would promote a page item into the dock.
    if ((action == REORDER && (from < dock) != (to < dock)) ||
        (action == MERGE && (from < dock || to < dock)))
        return DESK_IGNORE;
    edit[DESK_FROM] = from;
    edit[DESK_TO] = to;
    edit[DESK_TICK] = action != APPEND;
    switch (action) {
    case APPEND:
    case REORDER:
        return DESK_MOVE;
    case SWAP:
        return arrange && from >= dock && to >= dock ? DESK_MOVE : DESK_SWAP;
    case MERGE: {
        if (from_members < -1 || to_members < -1) return DESK_IGNORE;
        int a = from_members < 0 ? 1 : from_members;
        int b = to_members < 0 ? 1 : to_members;
        if (a > INT_MAX - b) return DESK_IGNORE;
        // Replace the target before removing the source, even for forward drops.
        edit[DESK_TITLE] = to_members < 0 ? -1 : to;
        edit[DESK_SIZE] = a + b;
        edit[DESK_FIRST] = to_members < 0 ? to : ~to;
        edit[DESK_SECOND] = from_members < 0 ? from : ~from;
        return DESK_GROUP;
    }
    default:
        return DESK_IGNORE;
    }
}
