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
struct feed_tiles feed_targets(int ranked, int capacity, bool found_clock, int available);
struct feed_tiles feed_tiles(int ranked, int capacity, const uint8_t *apps, int count);

// Derived alongside each transition, including picker entry and reset.
// Android keeps the measured span records unchanged across edits.
enum feed_display {
    FEED_CONTROLS = 1, FEED_DISMISSIBLE = 2, FEED_APPS = 4, FEED_WIDE = 8,
    FEED_TIME = 16, FEED_OFFER_CLOCK = 32, FEED_IMMEDIATE = 64
};
struct feed_metrics { int top, edit_top; float clock; int alpha, night; };
struct feed_plan { int flags, duration, bar, clock_max; uint32_t fill, shade; };
struct feed_plan feed_plan(struct feed, enum feed_event, unsigned effects, struct feed_metrics);

// Predict the same padded, centered suggestion panel used by ZeroPage.
// This is a sizing hint only. The live view always verifies the crop.
struct zero_layout;
struct feed_lens { int left, top, width, height; float radius; uint32_t fill; };
struct feed_lens feed_lens(const struct zero_layout *, int width, int inset, int top, bool rtl, bool night);

// Low nibble first, in dispatch order. Render options travel with the
// transition so a delayed fade callback can retain its own snapshot.
enum feed_command {
    FEED_CMD_HIDE = 1, FEED_CMD_CANCEL, FEED_CMD_TOP, FEED_CMD_SCROLL, FEED_CMD_SAVE, FEED_CMD_OPEN, FEED_CMD_FADE, FEED_CMD_RENDER, FEED_CMD_RENDER_ANIMATED
};
enum feed_render { FR_FADE = 128, FR_WRAP = 256, FR_EMPTY = 512 };
unsigned feed_commands(unsigned effects, struct feed_plan *plan);

// The two-column span uses only four of its eight measured tile positions.
// Reuse the tail for dispatch and the selected span's Android parameters.
enum feed_clock_action { FC_ALARMS, FC_SEARCH, FC_APP };
struct feed_render_plan {
    uint8_t commands[8];
    int inner, clock_inner, pitch, tile_height;
    uint8_t positions, end, apps_event, clock_event, wrap, empty, clock_action, search;
};
bool feed_dispatch(struct feed_render_plan *, unsigned ops, int flags);
void feed_render_plan(struct feed_render_plan *, const void *layout, int span,
                      struct feed_tiles, int flags);
