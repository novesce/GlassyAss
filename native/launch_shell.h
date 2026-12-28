// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>

// Home.menu: the first word holds the top-level position, or -1 for a
// library item or folder member. Subsequent words are ordered row actions.
enum launch_row {
    LR_FOLDER_NAME, LR_FOLDER_EDIT, LR_FOLDER_REMOVE, LR_UNGROUP,
    LR_TAKE_OUT, LR_RENAME, LR_CATEGORY, LR_REMOVE, LR_ADD, LR_ICON,
    LR_HIDE_MINI, LR_HIDE_APP, LR_LOCK, LR_SHORTCUTS, LR_INFO,
    LR_UNPIN, LR_PIN, LR_EDIT, LR_CUSTOMIZE, LR_SETTINGS, LR_COUNT
};
struct launch_item {
    int owner, dock;
    bool top_level, in_folder, folder, hidden, themed, mini, external;
};
enum { LAUNCH_MENU_WORDS = 1 + LR_COUNT };
int launch_menu(struct launch_item item, int out[LAUNCH_MENU_WORDS]);

// Labels are cached once per Home. Only the raw translation keys are cached,
// so the next menu still follows any language change.
enum { LR_UNLOCK = LR_COUNT, LAUNCH_LABELS = LR_COUNT + 1 };
const char *launch_caption(unsigned row);
unsigned launch_translations(void);

// A dialog has fixed content geometry and a live safe area. IME and system
// bar updates only need the vertical padding and must not resize the panel.
enum launch_sheet_word {
    LS_WIDTH, LS_HEIGHT, LS_RADIUS, LS_STROKE, LS_PADDING, LS_GAP, LS_TOP, LS_BOTTOM, LS_COUNT
};
float launch_sheet(float density, int width, int left, int right, int top, int bottom,
                   bool tall, bool floating, int out[LS_COUNT]);
struct launch_padding { int top, bottom; };
struct launch_padding launch_padding(int gap, int top, int bottom, int bar_top, int bar_bottom, int ime);

// Selected indices, then the value to apply for each button in both groups.
enum {
    LA_SIZE, LA_COLUMNS, LA_SIZES, LA_GRIDS = LA_SIZES + 5, LA_COUNT = LA_GRIDS + 4
};
void launch_appearance(int percent, int columns, int out[LA_COUNT]);
