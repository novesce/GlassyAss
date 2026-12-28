// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "gnu23.h"
#include "setting_plan.h"
#include "look.h"
#include "home.h"
#include "ported.h"
#include <string.h>

// Dialog-wide values. The variable-width column and slider still use the
// live measure/planSlide bindings, independently of this immutable table.
enum welcome_slot {
    W_BLUE, W_PAPER, W_INK, W_MUTED, W_TITLE_SP, W_NOTE_SP, W_ROW_SP, W_BUTTON_SP,
    W_TITLE_TOP, W_TITLE_BOTTOM, W_NOTE_BOTTOM, W_LIST_RADIUS, W_BUTTON_RADIUS,
    W_BUTTON_TOP, W_BUTTON_BOTTOM, W_ROW_HEIGHT, W_ROW_START, W_ROW_END,
    W_LIST_X, W_LIST_Y, W_SCROLL_LIFT, W_BAKE_WIDTH, W_BAKE_HEIGHT,
    W_NOTES, W_BUTTONS, W_PAPERS, W_LANGUAGES, W_LANGUAGE_ACTION,
    W_BODY_BASE
};
// Each body binds the illustration, optional form and two hints, followed
// by its button handlers indexed by setting_guide_button. No handler lookup
// or native call is needed when a staged choice changes.
enum welcome_illustration { W_PHONE, W_WALLPAPER, W_SIZE, W_CONTROLS, W_GLASS };
enum welcome_form { W_NONE, W_ARRANGE, W_EDGE_HINT, W_TIPS };
enum welcome_action {
    W_NO_ACTION, W_NEXT, W_SAVE_ARRANGE, W_SAVE_WALLPAPER, W_SAVE_SIZE,
    W_SAVE_GLASS, W_CLOSE, W_SETUP, W_DEFAULT
};
enum {
    W_HANDLERS = 4, W_BODY_WORDS = W_HANDLERS + GUIDE_NOT_NOW + 1,
    W_WORDS = W_BODY_BASE + W_BODY_WORDS * (GUIDE_HOME_TIPS + 1),
    W_COPY_BYTES = 2048, W_PRESETS = 5
};

// English keys go through Home.tr as before. The wallpaper descriptions
// are literal accessibility names and the language names use Android ICU.
#define WELCOME_LABELS(X) \
    X(LANGUAGE, "Choose language") \
    X(LATER, "You can change this later in Settings.") \
    X(SAVE, "Save") \
    X(ARRANGE, "Auto Arrange Home Screen") \
    X(FLEXIBLE, "Flexible Text Size") \
    X(EDGE, "Set up the edge gesture and choose which controls to enable.") \
    X(CHOOSER, "1. Open the Home app chooser.") \
    X(CONFIRM, "2. Choose GlassyAss and confirm.") \
    X(LIBRARY, "Swipe left past your last page for App Library.") \
    X(SEARCH, "Swipe down on Home to search.") \
    X(MOVE_NOTE, "Choose how icons move when you rearrange your Home screen.") \
    X(WALL_NOTE, "Pick a background for GlassyAss. Your system wallpaper stays the same.") \
    X(SIZE_NOTE, "Adjust your icons and see how the labels fit.") \
    X(CONTROL_NOTE, "Get to brightness, volume and music with a swipe.") \
    X(GLASS_NOTE, "Preview the dock and choose your glass style.") \
    X(HOME_NOTE, "Choose GlassyAss as your Home app to return here from other apps.") \
    X(ALREADY_HOME, "GlassyAss is already your Home app.") \
    X(LITE_NOTE, "These settings apply in Full rendering mode.") \
    X(NO_BUTTON, "") \
    X(CONTINUE, "Continue") \
    X(SET_WALLPAPER, "Set Wallpaper") \
    X(SKIP_SETUP, "Skip setup") \
    X(SKIP, "Skip") \
    X(SETUP, "Set up Control Center") \
    X(DEFAULT, "Set as default") \
    X(DONE, "Done") \
    X(NOT_NOW, "Not now") \
    X(TIDE, "Tide") \
    X(DUSK, "Dusk") \
    X(JADE, "Jade") \
    X(IRIS, "Iris") \
    X(NIGHT, "Night")
#define WELCOME_ID(id, text) WC_##id,
enum welcome_label { WELCOME_LABELS(WELCOME_ID) WC_COUNT };
#undef WELCOME_ID
#define WELCOME_TEXT(id, text) text "\n"
static const char welcome_labels[] = WELCOME_LABELS(WELCOME_TEXT);
#undef WELCOME_TEXT
#undef WELCOME_LABELS
static_assert(WC_LITE_NOTE - WC_MOVE_NOTE == SET_GUIDE_PAGES + 1);
static_assert(WC_NOT_NOW - WC_NO_BUTTON == GUIDE_NOT_NOW);
static_assert(WC_COUNT - WC_TIDE == W_PRESETS);

// One string transfer for all labels and all (tag, optional override)
// pairs. Reuse the canonical locale order, including any future additions.
static inline bool preview_welcome_copy(char *dest, size_t capacity) {
    size_t used = sizeof welcome_labels - 1;
    if (used >= capacity) return false;
    memcpy(dest, welcome_labels, used);
    for (int i = 0; ; ++i) {
        const char *tag = setting_language(i);
        if (!tag) break;
        const char *name = !strcmp(tag, "id-ID") ? "Bahasa Indonesia" :
                           !strcmp(tag, "fil-PH") ? "Filipino / Tagalog" : "";
        size_t n = strlen(tag), m = strlen(name);
        if (n + m + 2 >= capacity - used) return false;
        memcpy(dest + used, tag, n);
        used += n;
        dest[used++] = '\n';
        memcpy(dest + used, name, m);
        used += m;
        dest[used++] = '\n';
    }
    dest[used] = 0;
    return true;
}

static inline void preview_welcome_plan(int32_t *out, float d, bool only_language) {
    static constexpr uint8_t dp[] = {
        [W_TITLE_TOP] = 18, [W_TITLE_BOTTOM] = 6, [W_NOTE_BOTTOM] = 16, [W_LIST_RADIUS] = 18,
        [W_BUTTON_RADIUS] = 24, [W_BUTTON_TOP] = 12, [W_BUTTON_BOTTOM] = 14, [W_ROW_HEIGHT] = 51,
        [W_ROW_START] = 8, [W_ROW_END] = 12, [W_LIST_X] = 12, [W_LIST_Y] = 4, [W_SCROLL_LIFT] = 48
    };
    out[W_BLUE] = 0xff3080ea;
    out[W_PAPER] = 0xfff2f2f7;
    out[W_INK] = 0xff141418;
    out[W_MUTED] = 0xff67676d;
    out[W_TITLE_SP] = 24;
    out[W_NOTE_SP] = out[W_BUTTON_SP] = 16;
    out[W_ROW_SP] = 17;
    for (int i = W_TITLE_TOP; i <= W_SCROLL_LIFT; ++i) out[i] = port_dp(dp[i], d);
    out[W_BAKE_WIDTH] = 144;
    out[W_BAKE_HEIGHT] = 288;
    out[W_NOTES] = WC_MOVE_NOTE;
    out[W_BUTTONS] = WC_NO_BUTTON;
    out[W_PAPERS] = WC_TIDE;
    out[W_LANGUAGES] = WC_COUNT;
    out[W_LANGUAGE_ACTION] = only_language ? WC_SAVE : WC_CONTINUE;

    // Bind by body ID. Control Center precedes Glass in the guide, and
    // the last slide has different content for an existing Home user.
    static constexpr uint8_t bodies[][5] = {
        [GUIDE_ARRANGE] = {W_PHONE, W_ARRANGE, WC_ARRANGE, 0, W_SAVE_ARRANGE},
        [GUIDE_WALLPAPER] = {W_WALLPAPER, W_NONE, 0, 0, W_SAVE_WALLPAPER},
        [GUIDE_ICON_SIZE] = {W_SIZE, W_NONE, WC_FLEXIBLE, 0, W_SAVE_SIZE},
        [GUIDE_CONTROL_CENTER] = {W_CONTROLS, W_EDGE_HINT, WC_EDGE, 0, W_NEXT},
        [GUIDE_GLASS] = {W_GLASS, W_NONE, 0, 0, W_SAVE_GLASS},
        [GUIDE_HOME_SETUP] = {W_PHONE, W_TIPS, WC_CHOOSER, WC_CONFIRM, W_NEXT},
        [GUIDE_HOME_TIPS] = {W_PHONE, W_TIPS, WC_LIBRARY, WC_SEARCH, W_NEXT}
    };
    static_assert(gnu_countof(bodies) == GUIDE_HOME_TIPS + 1);
    for (int i = 0; i <= GUIDE_HOME_TIPS; ++i) {
        int32_t *row = out + W_BODY_BASE + W_BODY_WORDS * i;
        for (int j = 0; j < W_HANDLERS; ++j) row[j] = bodies[i][j];
        int32_t *action = row + W_HANDLERS;
        action[GUIDE_NONE] = W_NO_ACTION;
        action[GUIDE_CONTINUE] = action[GUIDE_SET_WALLPAPER] = bodies[i][4];
        action[GUIDE_SKIP_SETUP] = action[GUIDE_DONE] = action[GUIDE_NOT_NOW] = W_CLOSE;
        action[GUIDE_SKIP] = W_NEXT;
        action[GUIDE_SETUP_CONTROLS] = W_SETUP;
        action[GUIDE_SET_DEFAULT] = W_DEFAULT;
    }
}

// Welcome is staged: no preview position commits until Continue. The Home
// pitch and density are fixed for the page. Only font or label changes can
// invalidate the two label sizes at each slider position.
enum { W_SIZE_COUNT = SET_SIZE_MAX - SET_SIZE_MIN + 1, W_SIZE_WORDS = 2 + W_SIZE_COUNT * 4 };
static inline void preview_welcome_sizes(int32_t *out, int edge, int pitch, float density,
        bool compact, int font, bool labels) {
    *out++ = font;
    *out++ = labels ? 1 : -1; // Zero is the not-yet-planned state.
    int scale = gnu_clamp(font, LK_FONT_MIN, LK_FONT_MAX);
    for (int percent = SET_SIZE_MIN; percent <= SET_SIZE_MAX; ++percent) {
        struct cell_metrics flexible = cell_metrics(edge, pitch, density, compact, percent, false, !labels);
        struct cell_metrics fixed = cell_metrics(edge, pitch, density, compact, percent, true, !labels);
        float sizes[] = {look_label_size(flexible.label, scale), look_label_size(fixed.label, scale)};
        *out++ = percent;
        *out++ = flexible.icon;
        static_assert(sizeof sizes == 2 * sizeof *out);
        memcpy(out, sizes, sizeof sizes);
        out += 2;
    }
}
