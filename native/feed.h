// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum feed_mode { FEED_VIEW, FEED_EDIT, FEED_PICKER };
enum feed_event {
    FEED_SHOW, FEED_BEGIN, FEED_PICK, FEED_BACK, FEED_RESET,
    FEED_TWO, FEED_FOUR, FEED_CLOCK, FEED_CLEAR_APPS, FEED_CLEAR_CLOCK
};
enum feed_effect {
    FEED_RENDER = 1, FEED_OPEN = 2, FEED_HIDE = 4, FEED_SAVE = 8, FEED_TOP = 16,
    FEED_FADE_IN = 32, FEED_FADE_OUT = 64, FEED_WRAP = 128, FEED_EMPTY = 256
};
struct feed { int columns, clock, mode; };
unsigned feed_step(struct feed *, enum feed_event, bool reduced);

// Input in catalog order. Only clock entries participate in resolving the
// default intent, and a hidden match must never become a launch target.
enum { FEED_OTHER, FEED_BLOCKED, FEED_AVAILABLE };
enum { FEED_ALARMS = -1, FEED_SEARCH = -2 };
struct feed_tiles { int count, clock_target; };
struct feed_tiles feed_tiles(int ranked, int capacity, const uint8_t *apps, int count);
