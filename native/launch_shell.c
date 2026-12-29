// SPDX-License-Identifier: GPL-3.0-only
#include "launch_shell.h"
#include "gnu23.h"
#include "ported.h"

int launch_menu(struct launch_item item, int out[LAUNCH_MENU_WORDS]) {
    int pos = port_menu_has_owner(item.owner) && item.top_level ? item.owner : -1;
    int n = 0;
    out[n++] = pos;
    if (item.folder) {
        if (port_menu_missing(pos)) return 0;
        out[n++] = LR_FOLDER_NAME;
        out[n++] = LR_FOLDER_EDIT;
    } else {
        if (port_menu_has_owner(item.owner) && item.in_folder) out[n++] = LR_TAKE_OUT;
        out[n++] = LR_RENAME;
        out[n++] = LR_CATEGORY;
        if (item.hidden) out[n++] = LR_ADD;
        out[n++] = LR_ICON;
        if (item.mini) {
            out[n++] = LR_HIDE_MINI;
        } else if (item.external) {
            out[n++] = LR_HIDE_APP;
            out[n++] = LR_LOCK;
            // Android still checks shortcut host permission and enabled rows.
            out[n++] = LR_SHORTCUTS;
        }
        out[n++] = LR_INFO;
    }
    if (port_menu_placed(pos) && pos < item.dock) out[n++] = LR_UNPIN;
    if (pos >= item.dock) out[n++] = LR_PIN;
    out[n++] = LR_EDIT;
    out[n++] = LR_CUSTOMIZE;
    out[n++] = LR_SETTINGS;
    if (item.folder) {
        out[n++] = LR_UNGROUP;
        out[n++] = LR_FOLDER_REMOVE;
    } else if (!item.hidden) {
        out[n++] = LR_REMOVE;
    }
    return n;
}

const char *launch_caption(unsigned row) {
    static const char *const labels[LAUNCH_LABELS] = {
        [LR_FOLDER_NAME] = "Rename", [LR_FOLDER_EDIT] = "Edit folder contents",
        [LR_FOLDER_REMOVE] = "Remove folder from Home", [LR_UNGROUP] = "Ungroup apps",
        [LR_TAKE_OUT] = "Move out of ", [LR_RENAME] = "Change app name",
        [LR_CATEGORY] = "Choose library category", [LR_REMOVE] = "Remove from Home Screen",
        [LR_ADD] = "Add to Home Screen", [LR_ICON] = "Change icon",
        [LR_HIDE_MINI] = "Hide mini app", [LR_HIDE_APP] = "Hide app",
        [LR_LOCK] = "Require device unlock", [LR_UNLOCK] = "Remove app lock",
        [LR_INFO] = "App info", [LR_UNPIN] = "Move out of dock", [LR_PIN] = "Move to dock",
        [LR_EDIT] = "Edit Home Screen", [LR_CUSTOMIZE] = "Customize", [LR_SETTINGS] = "Home settings",
    };
    return row < gnu_countof(labels) ? labels[row] : nullptr;
}

unsigned launch_translations(void) {
    static_assert(LAUNCH_LABELS < 32);
    return (1u << LR_FOLDER_NAME) | (1u << LR_REMOVE) | (1u << LR_ADD) |
           (1u << LR_ICON) | (1u << LR_INFO) | (1u << LR_EDIT);
}

// Preserve Java int arithmetic for insets and narrow windows.
static int add(int a, int b) { return (int)((unsigned)a + (unsigned)b); }
static int sub(int a, int b) { return (int)((unsigned)a - (unsigned)b); }

struct launch_padding launch_padding(int gap, int top, int bottom, int bar_top, int bar_bottom, int ime) {
    int t = add(gnu_max(top, bar_top), gap);
    int b = add(gnu_max(bottom, bar_bottom), gap);
    return (struct launch_padding){t, gnu_max(ime, b)};
}

float launch_sheet(float d, int width, int left, int right, int top, int bottom,
                   bool tall, bool floating, int out[LS_COUNT]) {
    bool framed = port_sheet_framed(floating);
    int available = sub(width, port_dp(24, d));
    int bounded = gnu_min(port_dp(560, d), available);
    out[LS_WIDTH] = framed ? gnu_max(port_dp(180, d), bounded) : sub(sub(width, left), right);
    out[LS_HEIGHT] = port_sheet_height(tall);
    out[LS_RADIUS] = port_dp(30, d);
    out[LS_STROKE] = framed ? gnu_max(1, port_dp(.65f, d)) : 0;
    out[LS_PADDING] = framed ? port_dp(18, d) : 0;
    out[LS_GAP] = port_dp(12, d);
    out[LS_TOP] = add(top, out[LS_GAP]);
    out[LS_BOTTOM] = add(bottom, out[LS_GAP]);
    return port_sheet_dim(floating);
}

void launch_appearance(int percent, int columns, int out[LA_COUNT]) {
    out[LA_SIZE] = port_appearance_scale_index(percent);
    out[LA_COLUMNS] = port_appearance_column_index(columns);
    for (int i = 0; i < LA_GRIDS - LA_SIZES; ++i) out[LA_SIZES + i] = port_appearance_scale(i);
    for (int i = 0; i < LA_COUNT - LA_GRIDS; ++i) out[LA_GRIDS + i] = port_appearance_columns(i);
}
