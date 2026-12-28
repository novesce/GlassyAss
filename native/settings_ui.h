// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "gnu23.h"
#include "ported.h"
#include "prefsmodel.h"
#include "setting_plan.h"

// Bind the four column tabs followed by the natural row choices. The row
// caption and stored value differ on the last tab (zero means automatic).
enum { UI_TAB_WORDS = 3, UI_GRID_WORDS = UI_TAB_WORDS * (PREFS_COLUMNS + PREFS_ROWS) };
static inline int settings_grid_options(int32_t *out, const int32_t *tabs, int columns) {
    int first = tabs[2], last = tabs[3];
    if (first < 0 || last < first || last > PREFS_ROWS || last - first >= PREFS_ROWS)
        return 0;
    for (int i = 0; i < PREFS_COLUMNS; ++i) {
        int value = tabs[5 + i];
        *out++ = value;
        *out++ = value == columns;
        *out++ = value == 0;
    }
    for (int row = first; row <= last; ++row) {
        *out++ = tabs[5 + PREFS_COLUMNS + row - first];
        *out++ = row == tabs[4];
        *out++ = row;
    }
    return PREFS_COLUMNS + last - first + 1;
}

// Replace each snapshot with +1 (check), -1 (uncheck) or 0 (leave alone).
enum { UI_HIDDEN = 1, UI_CHECKED = 2 };
static inline struct setting_bulk settings_shortcuts(int8_t *states, int n) {
    int visible = 0;
    for (int i = 0; i < n; ++i) {
        bool show = !(states[i] & UI_HIDDEN);
        bool checked = states[i] & UI_CHECKED;
        visible += show;
        states[i] = show - checked;
    }
    return setting_bulk(visible, n);
}

enum {
    UI_RESIZE_SAMPLE = 1, UI_HIDE_LABEL = 2, UI_ICON_VALUE = 4, UI_FONT_VALUE = 8,
    UI_SAVE_ICON = 16, UI_SAVE_FONT = 32
};
// The existing size planners own touch/release and accessibility timing.
// Repainting a value and committing it are independent on touch release.
static inline int settings_preview_flags(struct setting_size icon, struct setting_size font,
        int edge, int width, int height, bool hidden, int displayed, int displayed_font) {
    return ((width != edge || height != edge) ? UI_RESIZE_SAMPLE : 0)
        | (hidden ? UI_HIDE_LABEL : 0)
        | (displayed != icon.percent ? UI_ICON_VALUE : 0)
        | (displayed_font != font.percent ? UI_FONT_VALUE : 0)
        | (icon.commit ? UI_SAVE_ICON : 0)
        | (font.commit ? UI_SAVE_FONT : 0);
}

// Pixel measurements are rounded separately, including the thumb inset and
// the one-dp caption gap. The Canvas shapes below stay in local coordinates.
enum {
    UI_ROW_PAD, UI_ROW_HEIGHT, UI_SWITCH_GAP, UI_TRACK_WIDTH, UI_TRACK_HEIGHT,
    UI_THUMB_WIDTH, UI_THUMB_HEIGHT, UI_THUMB_INSET, UI_TRACK_RADIUS, UI_THUMB_RADIUS,
    UI_TITLE_PAD, UI_BAR_BUTTON_SIZE, UI_BACK_LIFT, UI_BAR_HEIGHT, UI_SHADE_HEIGHT, UI_FADE_HEIGHT,
    UI_NAV_LIFT, UI_NAV_ICON, UI_NAV_LABEL, UI_HAIRLINE, UI_FUNCTION_HEIGHT,
    UI_FUNCTION_INSET, UI_HEADING_TOP, UI_SECTION_GAP, UI_INNER_GAP, UI_DETAIL_PAD,
    UI_BADGE_X, UI_BADGE_Y, UI_MINI_HEIGHT, UI_MINI_ICON, UI_ACTION_MARGIN,
    UI_SLIDER_TOP, UI_CAPTION_TOP, UI_SAMPLE_EXTRA, UI_PICKER_BOTTOM, UI_PICKER_MARK,
    UI_POSITION_HEIGHT, UI_TAB_PAD, UI_TAB_MIN, UI_CARD_RADIUS, UI_PREVIEW_RADIUS,
    UI_GRID_START, UI_GRID_END, UI_GRID_INK, UI_WALL_SHADE, UI_GEAR_TEETH,
    UI_SCHEDULE_PAD, UI_TIME_PAD, UI_ENTER_X, UI_ENTER_Y, UI_METRICS
};
enum {
    UI_BACK = 0, UI_GEAR = UI_BACK + 7, UI_LAYERS = UI_GEAR + 8,
    UI_STRIPES = UI_LAYERS + 8, UI_PICK = UI_STRIPES + 13, UI_DOCK = UI_PICK + 11,
    UI_ART_WORDS = UI_DOCK + 6
};

static inline void settings_drawing(int32_t *px, float *art, float density) {
    static constexpr unsigned char dp[] = {
        [UI_ROW_PAD] = 16, [UI_ROW_HEIGHT] = 48, [UI_SWITCH_GAP] = 8,
        [UI_TRACK_WIDTH] = 60, [UI_TRACK_HEIGHT] = 26, [UI_THUMB_WIDTH] = 35,
        [UI_THUMB_HEIGHT] = 22, [UI_THUMB_INSET] = 2, [UI_TRACK_RADIUS] = 16,
        [UI_THUMB_RADIUS] = 14, [UI_TITLE_PAD] = 72, [UI_BAR_BUTTON_SIZE] = 40,
        [UI_BACK_LIFT] = 4, [UI_BAR_HEIGHT] = 52, [UI_SHADE_HEIGHT] = 44, [UI_FADE_HEIGHT] = 56,
        [UI_NAV_LIFT] = 8, [UI_NAV_ICON] = 24, [UI_NAV_LABEL] = 18, [UI_HAIRLINE] = 1,
        [UI_FUNCTION_HEIGHT] = 72, [UI_FUNCTION_INSET] = 64, [UI_HEADING_TOP] = 32,
        [UI_SECTION_GAP] = 24, [UI_INNER_GAP] = 8, [UI_DETAIL_PAD] = 12,
        [UI_BADGE_X] = 7, [UI_BADGE_Y] = 4, [UI_MINI_HEIGHT] = 56, [UI_MINI_ICON] = 32,
        [UI_ACTION_MARGIN] = 14, [UI_SLIDER_TOP] = 6, [UI_CAPTION_TOP] = 3,
        [UI_SAMPLE_EXTRA] = 24, [UI_PICKER_BOTTOM] = 18, [UI_PICKER_MARK] = 24,
        [UI_POSITION_HEIGHT] = 58, [UI_TAB_PAD] = 4, [UI_TAB_MIN] = 60,
        [UI_CARD_RADIUS] = 12, [UI_PREVIEW_RADIUS] = 16
    };
    static_assert(gnu_countof(dp) == UI_GRID_START);
    for (int i = 0; i < UI_GRID_START; ++i) px[i] = port_dp(dp[i], density);
    px[UI_GRID_START] = 0xff282e4b;
    px[UI_GRID_END] = 0xff161927;
    px[UI_GRID_INK] = 0xf2ffffff;
    px[UI_WALL_SHADE] = 0x49000000;

    // Keep successive rotations for the teeth. Changing to a transformed
    // path would change the rasterizer's round-rect coverage at small sizes.
    px[UI_GEAR_TEETH] = 8;
    px[UI_SCHEDULE_PAD] = port_dp(13, density);
    px[UI_TIME_PAD] = port_dp(9, density);
    px[UI_ENTER_X] = port_dp(44, density);
    px[UI_ENTER_Y] = port_dp(18, density);
    float back[] = {2.5f, 3, -7, -4, 0, 3, 7};
    float gear[] = {4, 5.4f, -1.6f, -9.5f, 1.6f, -6, 1, 360.f / px[UI_GEAR_TEETH]};
    __builtin_memcpy(art + UI_BACK, back, sizeof back);
    __builtin_memcpy(art + UI_GEAR, gear, sizeof gear);

    float half = 8, rise = 5, gap = 4;
    float layer[] = {-half, -gap, 0, -gap - rise, half, -gap, 0, rise - gap};
    __builtin_memcpy(art + UI_LAYERS, layer, sizeof layer);
    art[UI_STRIPES] = 2;
    for (int i = 0; i < 2; ++i) {
        float y = i * gap;
        float line[] = {-half, y, 0, y + rise, half, y};
        __builtin_memcpy(art + UI_STRIPES + 1 + 6*i, line, sizeof line);
    }

    // Center on the unrounded 24-unit artboard before Canvas scales it.
    float center = dp[UI_PICKER_MARK] * .5f;
    float pick[] = {1.6f, center, center, center - 1, 2,
                    center - 5, center, center - 1, center + 4, center + 5, center - 4};
    __builtin_memcpy(art + UI_PICK, pick, sizeof pick);
    float dock[] = {1, 0, 24 - 1, 5, 2, .2f};
    __builtin_memcpy(art + UI_DOCK, dock, sizeof dock);
}

// Measured text rows may have different heights. Precompute both directions
// so direction changes need no measurement and onDraw only replays lines.
enum { UI_CHECK_POINTS = 6, UI_CHECK_ROW = UI_CHECK_POINTS * 2 };
static inline void settings_checks(float *out, const int32_t *sizes, float density) {
    struct setting_effects p = setting_effects(0, 0, density);
    for (int row = 0; row < SET_EFFECT_COUNT; ++row) {
        float y = sizes[2*row + 1] * .5f;
        for (int rtl = 0; rtl < 2; ++rtl) {
            float x = rtl ? p.start : (int32_t)((uint32_t)sizes[2*row] - (uint32_t)p.check_inset);
            *out++ = x + p.first;
            *out++ = y;
            *out++ = x + p.joint;
            *out++ = y + p.joint;
            *out++ = x + p.last;
            *out++ = y - p.joint;
        }
    }
}
