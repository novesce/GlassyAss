// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stdint.h>

// Ordinals are used only for the live bridge. Saved pages still use their
// original names, so a missing or unknown page can fall back to Settings.
enum setting_page {
    SET_ROOT, SET_MINI, SET_UPDATES, SET_ICON, SET_NAME, SET_GENERAL, SET_STYLE,
    SET_SEARCH, SET_APPEARANCE, SET_GRID, SET_ANIMATIONS, SET_TRANSITION, SET_ANIMATION_TRANSITION, SET_TEXT_SIZE
};
int setting_restore(int page, bool themed, bool profile);

struct setting_page_plan {
    int top, bottom, saved, nav_pad, nav_height, nav_stroke, title_inset;
    int preview_width, preview_height, preview_top, preview_bottom;
    bool root, back_to_animations, pin;
};
struct setting_page_plan setting_page_plan(int page, float density, bool pinned,
                                           bool functions, int settings_y, int tools_y);
struct setting_tab { int scroll, ltr, rtl, functions; };
struct setting_tab setting_tab(bool home, int settings_y, int tools_y);

// Welcome binds one immutable row per title. A missing neighbor dismisses
// on a button press, but swiping past either end leaves the page alone.
enum { SET_GUIDE_PAGES = 6, SET_GUIDE_GLASS = 3, SET_GUIDE_CONTROLS = 1, SET_GUIDE_HOME_NOTE = 2, SET_GUIDE_ACTION = 4 };
struct setting_guide_page {
    int previous, next, panel, flags, number;
    int32_t rail[SET_GUIDE_PAGES];
};
void setting_guide(struct setting_guide_page *pages, bool is_home, int wallpaper, int size);
enum { SET_GUIDE_WORDS = 5 + SET_GUIDE_PAGES, SET_GUIDE_BOUND = SET_GUIDE_WORDS + 4 };
void setting_guide_bindings(int32_t *out, const struct setting_guide_page *pages);

// Values shared by Settings and Functions. The two icon actions always
// appear together and moving Calculator keeps both columns in order.
struct setting_decoration { int gap, title_dp, radius; };
struct setting_menu {
    bool change_icon, calculator_second;
    int hero_bitmap, icon_bitmap;
    int hero_height, icon_height, text_height, hero_edge, icon_edge;
    struct setting_decoration hero, icon;
    int icon_inset, text_inset, app_pad, app_gap, app_height;
};
struct setting_menu setting_menu(bool themed, float density);
struct setting_bulk { bool hide, show; float hide_alpha, show_alpha; };
struct setting_bulk setting_bulk(int visible, int total);

struct setting_choice {
    int start, end, mode;
    bool dark, selected;
};
struct setting_picker {
    struct setting_choice cards[2];
    bool scheduled, system;
};
struct setting_picker setting_picker(bool style, bool dark, bool first, int mode, float density);

enum { SET_CHOICE_WORDS = 18 };
void setting_choices(int32_t *out, bool style, bool dark, bool enabled, int mode, float density,
                     int light, int night);

enum { SET_SIZE_MIN = 80, SET_SIZE_MAX = 120 };
enum { SET_WELCOME_LAYOUT = 9 };
void setting_guide_layout(int32_t *out, int width, int height, float density, int size);
struct setting_size { int percent; bool commit; };
struct setting_size setting_size(int progress, int saved, bool live, bool user, bool tracking, bool release);

struct setting_size setting_text_size(int percent, int saved, bool live, bool user, bool tracking, bool release);

struct setting_card {
    int height, tile_height;
    float unit, dock_y;
};
struct setting_card setting_card(int width, int height, bool style);
void setting_swatches(int32_t *colors, int count);

// Project a normalized workspace once per edit or resize. Radii always
// follow the horizontal scale, even on tall or landscape previews.
void setting_project(float *rects, int words, int width, int height);

// Main menu order, groups, row styles and optional actions are planned together before constructing Android views.
enum setting_entry {
    SET_PROMPT, SET_CUSTOMIZE, SET_GUIDE, SET_DEFAULT, SET_LABELS, SET_OPTIONS, SET_CHANGE,
    SET_HOME_STYLE, SET_SCREEN_GRID, SET_EFFECTS, SET_HIDDEN, SET_SHORTCUTS,
    SET_LIBRARY, SET_RENAME, SET_COLORS, SET_FIND, SET_CONTROLS, SET_LOCK,
    SET_GLASS, SET_RELEASES, SET_MOTION, SET_RELOAD, SET_RESTORE, SET_ENTRIES
};
enum setting_group { SET_CONTINUE, SET_PRIMARY, SET_FUNCTIONS, SET_LAUNCHER };
enum { SET_HERO = 1, SET_BADGE = 2, SET_READY = 4 };
struct setting_row { int action, group, flags; };
int setting_rows(struct setting_row *rows, bool is_home, bool themed, bool seen, int ready);

enum { SET_EFFECT_COUNT = 5 };
struct setting_effects {
    int selected, changed, start, vertical, end, check_inset, stroke;
    int first, joint, last;
};
struct setting_effects setting_effects(int saved, int requested, float density);


// Append two contiguous item styles to the legacy page metrics. Row
// bindings address a style directly, including fallback bitmap dimensions.
enum { SET_NORMAL_STYLE = 36, SET_HERO_STYLE = 42, SET_FONT_MIN = 48, SET_FONT_RANGE, SET_PAGE_WORDS };
void setting_styles(int32_t *data);
void setting_bindings(int32_t *out, const struct setting_row *rows, int count);

// First-run picker and Settings share one ordered locale list.
const char *setting_language(int index);
int setting_locale(const char *tag);

// Welcome consumes horizontal swipes even at a missing neighbor (-1).
enum { SET_GUIDE_PASS = -2 };
int setting_guide_swipe(float x, float y, float up_x, float up_y, float density,
                        bool rtl, int previous, int next);

// Recompute all page metrics and the Control Center scale together.
float setting_guide_preview(int32_t *out, int width, int height, int box_height, int hero_height,
                            int surface_width, int surface_height, float density, int size, bool glass);

// Welcome slide bindings. Android remeasures only the first SET_WELCOME_LAYOUT
// words. The remaining presentation stays fixed until the next slide.
enum setting_guide_body {
    GUIDE_ARRANGE, GUIDE_WALLPAPER, GUIDE_ICON_SIZE, GUIDE_GLASS = SET_GUIDE_GLASS,
    GUIDE_CONTROL_CENTER, GUIDE_HOME_SETUP, GUIDE_HOME_TIPS
};
enum setting_guide_button {
    GUIDE_NONE, GUIDE_CONTINUE, GUIDE_SET_WALLPAPER, GUIDE_SKIP_SETUP, GUIDE_SKIP,
    GUIDE_SETUP_CONTROLS, GUIDE_SET_DEFAULT, GUIDE_DONE, GUIDE_NOT_NOW
};
enum setting_guide_slot {
    GUIDE_BODY = SET_WELCOME_LAYOUT, GUIDE_NOTE, GUIDE_LABEL_VISIBILITY,
    GUIDE_TOP, GUIDE_BOTTOM, GUIDE_DOT_SIZE, GUIDE_DOT_MARGIN, GUIDE_DOT_RADIUS, GUIDE_RAIL_HEIGHT,
    GUIDE_TITLE_SP, GUIDE_TITLE_GAP, GUIDE_NOTE_SP, GUIDE_NOTE_GAP,
    GUIDE_HERO_GAP, GUIDE_HERO_RADIUS, GUIDE_HERO_FILL, GUIDE_PHONE_RADIUS, GUIDE_PHONE_FILL,
    GUIDE_PHONE_STROKE, GUIDE_CARD_GAP, GUIDE_CARD_PADDING, GUIDE_CARD_RADIUS, GUIDE_HINT_SP,
    GUIDE_HINT_GAP, GUIDE_STRIP_HEIGHT, GUIDE_THUMB_INSET, GUIDE_THUMB_RADIUS, GUIDE_THUMB_STROKE,
    GUIDE_LABEL_SP, GUIDE_VALUE_SP, GUIDE_VALUE_HEIGHT, GUIDE_SLIDER_HEIGHT,
    GUIDE_FOOTER_GAP, GUIDE_BUTTON_GAP, GUIDE_BUTTON_RADIUS, GUIDE_BUTTON_SP, GUIDE_RIPPLE,
    // Each button is a label/action ID followed by text and background colors.
    GUIDE_FIRST_BUTTON, GUIDE_SECOND_BUTTON = GUIDE_FIRST_BUTTON + 3,
    GUIDE_SLIDE_WORDS = GUIDE_SECOND_BUTTON + 3
};
float setting_guide_slide(int32_t *out, const int32_t *row, int width, int surface_width,
                          int surface_height, float density, int size, bool lite, bool labels);

// SettingsHub consumes a title, the start of the body, two optional picker
// cards and a stream of [kind, copy offset, argument, value]. On Root the
// Functions strip is a prefix, bound while constructing the navigation bar.
enum {
    SET_CARD_BASE = 2, SET_BODY = SET_CARD_BASE + 10, SET_ROW_WORDS = 4,
    SET_CONTENT_WORDS = SET_BODY + 40 * SET_ROW_WORDS
};
// Toggle arguments distinguish a saved preference with a fallback from
// a live Home snapshot, and identify the platform callback when needed.
enum setting_toggle { ST_PREF, ST_LIVE, ST_NAV, ST_ROTATE, ST_UPDATE, ST_WIDGETS };
enum setting_control {
    SC_SECTION, SC_NOTE, SC_LINK, SC_TOGGLE, SC_PROMPT, SC_SIZES, SC_STYLE, SC_APPEARANCE,
    SC_SLOT, SC_MODE, SC_LIGHT, SC_DARK, SC_CLEAR, SC_STATUS, SC_MINIS, SC_APPS, SC_GRID, SC_EFFECTS,
    SC_MOTION_GROUP
};
// Page destinations use setting_page. Only these additional actions leave
// the page via platform code and none of them can be restored as pages.
enum setting_action {
    SA_CUSTOMIZE = SET_TEXT_SIZE + 1, SA_GUIDE, SA_LANGUAGE, SA_DEFAULT, SA_HIDDEN,
    SA_LIBRARY, SA_CONTROLS, SA_LOCK, SA_GLASS, SA_RENDERING, SA_RELOAD, SA_RESTORE,
    SA_WALLPAPER, SA_CALCULATOR, SA_PACKS, SA_FONTS, SA_MATERIALS, SA_CHECK, SA_INSTALL
};
struct setting_state {
    bool home, themed, seen, lite, widgets, moving, official, history, has_results, dark, glass;
    int ready, mode, light, night;
    float density;
};
extern const char setting_copy[];
int setting_contents(int32_t *out, int page, struct setting_state state);
