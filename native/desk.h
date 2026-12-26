// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <stdbool.h>
#include <stdint.h>

enum { DESK_PRIORITY = 1, DESK_HIDDEN = 2, DESK_CONCEALED = 4, DESK_NEW = 8, DESK_MINI_HIDDEN = 32 };

// One flag word per app in catalog order, followed by 2 * count output words.
// Saved slots are app indices or ~member_count followed by the member indices.
// Missing keys map to count. The restore plan uses ~original_slot, size, members
// for surviving folders so Java can recover the exact title from the JSON.
// Returns the output length or -1 for a malformed batch. No retained pointers.
int desk_plan(int32_t *batch, int words, const int32_t *saved, int length,
              bool preload, bool add, bool has_order);
// Update the saved dock boundary to count only surviving top-level pins.
int desk_plan_pins(int32_t *batch, int words, const int32_t *saved, int length,
                   bool preload, bool add, bool has_order, int *pins);

// UI binding also compacts newly hidden ids into the discarded flag prefix.
// The saved stream is immutable, including folders collapsed by hidden minis.
enum { DESK_PINS, DESK_PRESERVE, DESK_DEFAULTS, DESK_HIDE_COUNT, DESK_BIND_WORDS };
int desk_bind(int32_t *batch, int words, const int32_t *saved, int length,
              bool preload, bool add, bool has_order, int32_t *binding);

int desk_hidden(int32_t *batch, int n);

enum { DESK_IGNORE, DESK_SWAP, DESK_MOVE, DESK_GROUP };
enum { DESK_FROM, DESK_TO, DESK_TICK, DESK_TITLE, DESK_SIZE, DESK_FIRST, DESK_SECOND, DESK_WORDS };

// Member counts are -1 for loose apps. The two sources in a group edit
// encode a loose slot as its index and a folder to flatten as ~index.
int desk_drop(int action, int count, int dock, bool arrange, int from, int to,
              int from_members, int to_members, int32_t edit[DESK_WORDS]);
