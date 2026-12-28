// SPDX-License-Identifier: GPL-3.0-only
#include "gnu23.h"
#include "setting_plan.h"
#include "look.h"
#include "prefsmodel.h"
#include "ported.h"
#include <stdint.h>

int setting_restore(int page, bool, bool profile) {
    if ((unsigned)page > SET_TEXT_SIZE ||
        (page == SET_GRID && !profile)) return SET_ROOT;
    return page;
}

// Home.dp uses Math.round on each positive float product separately.
static int dp(float units, float density) {
    return port_dp(units, density);
}

struct setting_tab setting_tab(bool home, int settings_y, int tools_y) {
    int sign = home ? -1 : 1;
    return (struct setting_tab){home ? settings_y : tools_y, sign, -sign, port_prefs_functions_active(home)};
}

void setting_guide(struct setting_guide_page *pages, bool is_home, int wallpaper, int size) {
    for (int page = 0; page < SET_GUIDE_PAGES; ++page) {
        bool last = page == SET_GUIDE_PAGES - 1;
        struct setting_guide_page *p = &pages[page];
        p->previous = port_welcome_has_previous(page) ? port_welcome_previous(page) : -1;
        p->next = last ? -1 : port_welcome_next(page);
        p->panel = port_welcome_second(page) ? wallpaper : port_welcome_third(page) ? size :
                   page == SET_GUIDE_PAGES - 2 ? SET_GUIDE_GLASS : 0;
        p->flags = (port_welcome_last_page(page) ? SET_GUIDE_CONTROLS : 0) |
                   (port_welcome_done(last, is_home) ? SET_GUIDE_HOME_NOTE : 0) |
                   (port_welcome_primary_action(page, last, is_home) ? SET_GUIDE_ACTION : 0);
        p->number = port_welcome_next(page);
        for (int i = 0; i < SET_GUIDE_PAGES; ++i)
            p->rail[i] = port_welcome_selected(i, page) ? (int32_t)0xff3080ea : (int32_t)0xffc5c5cc;
    }
}

// Store neighbor row offsets and Android visibility values directly. A swipe
// ignores the -1 sentinel while Back and Continue handle it separately.
void setting_guide_bindings(int32_t *out, const struct setting_guide_page *pages) {
    enum { VISIBLE = 0, INVISIBLE = 4, GONE = 8 };
    for (int page = 0; page < SET_GUIDE_PAGES; ++page) {
        const struct setting_guide_page *p = &pages[page];
        int32_t *row = out + port_guide_row_offset(page, SET_GUIDE_BOUND, 0);
        bool last = port_guide_at_end(p->next);
        row[0] = port_guide_can_return(p->previous) ? port_guide_row_offset(p->previous, SET_GUIDE_BOUND, 0) : -1;
        row[1] = last ? -1 : port_guide_row_offset(p->next, SET_GUIDE_BOUND, 0);
        row[2] = p->panel;
        row[3] = port_guide_shows_controls(p->flags) ? VISIBLE : GONE;
        row[4] = p->number;
        for (int i = 0; i < SET_GUIDE_PAGES; ++i)
            row[port_guide_rail_slot(i)] = p->rail[i];
        row[SET_GUIDE_WORDS] = page;
        row[SET_GUIDE_WORDS + 1] = port_guide_default_home_note(p->flags);
        row[SET_GUIDE_WORDS + 2] = port_guide_action_visible(p->flags) ? VISIBLE : GONE;
        row[SET_GUIDE_WORDS + 3] = last ? INVISIBLE : VISIBLE;
    }
}

struct setting_page_plan setting_page_plan(int page, float d, bool pinned,
                                           bool functions, int settings_y, int tools_y) {
    bool root = page == SET_ROOT;
    struct setting_page_plan p = {
        .root = root, .back_to_animations = page == SET_ANIMATION_TRANSITION,
        .top = dp(root ? 44 : 8, d), .bottom = dp(root ? 96 : 36, d),
    };
    if (root) {
        p.saved = setting_tab(port_settings_main_selected(functions), settings_y, tools_y).scroll;
        p.nav_pad = dp(4, d);
        p.nav_height = dp(56, d) + 2 * p.nav_pad;
        p.nav_stroke = gnu_max(1, dp(.5f, d));
        p.title_inset = dp(16, d);
    } else if (page == SET_TRANSITION || page == SET_ANIMATION_TRANSITION) {
        p.pin = pinned;
        p.preview_width = dp(120, d);
        p.preview_height = dp(120 * 200.f / 112, d);
        p.preview_top = dp(pinned ? 24 : 16, d);
        p.preview_bottom = dp(pinned ? 16 : 24, d);
    }
    return p;
}

static struct setting_decoration decoration(bool hero, float d) {
    // Round only after applying the corner fraction. TextView takes DIP
    // directly, unlike the gap and GradientDrawable radius in pixels.
    return (struct setting_decoration){
        .gap = dp(port_settings_item_inset(hero), d), .title_dp = port_settings_item_size(hero),
        .radius = dp(port_settings_image_radius(hero), d),
    };
}

struct setting_menu setting_menu(bool, float d) {
    int hero = dp(56, d), icon = dp(34, d);
    return (struct setting_menu){
        .change_icon = true, .calculator_second = true,
        .hero_bitmap = gnu_min(hero, 128), .icon_bitmap = gnu_min(icon, 128),
        .hero_height = dp(80, d), .icon_height = dp(58, d), .text_height = dp(48, d),
        .hero_edge = hero, .icon_edge = icon,
        .hero = decoration(true, d), .icon = decoration(false, d),
        .icon_inset = dp(port_settings_divider(true), d), .text_inset = dp(port_settings_divider(false), d),
        .app_pad = dp(14, d), .app_gap = dp(12, d), .app_height = dp(52, d),
    };
}

struct setting_bulk setting_bulk(int visible, int total) {
    bool hide = visible > 0, show = visible < total;
    return (struct setting_bulk){hide, show, hide ? 1.f : .45f, show ? 1.f : .45f};
}

struct setting_picker setting_picker(bool style, bool dark, bool first, int mode, float d) {
    int outer = dp(32, d), inner = dp(20, d);
    struct setting_picker p = {.scheduled = mode == PREFS_AUTO, .system = mode == PREFS_SYSTEM};
    for (int i = 0; port_settings_more_choices(i); ++i) {
        bool left = port_settings_left_choice(i);
        p.cards[i] = (struct setting_choice){left ? outer : inner, left ? inner : outer,
            left ? PREFS_LIGHT : PREFS_DARK, style ? dark : port_settings_right_choice(left), first == left};
    }
    return p;
}

// The first 18 page words are scratch once the picker page is open.
// Keep the text row height and divider metrics used below the picker.
void setting_choices(int32_t *out, bool style, bool dark, bool enabled, int mode, float d,
                     int light, int night) {
    struct setting_picker p = setting_picker(style, dark, style ? enabled : port_settings_light_selected(dark), mode, d);
    for (int i = 0; port_settings_more_choices(i); ++i) {
        struct setting_choice c = p.cards[i];
        int k = port_settings_choice_base(i), minutes = port_settings_left_choice(i) ? light : night;
        out[k] = c.start;
        out[port_offset_1(k)] = c.end;
        out[port_offset_2(k)] = port_settings_preview_ink(c.dark);
        out[port_offset_3(k)] = c.selected;
        out[port_offset_4(k)] = c.mode;
        out[14 + 2*i] = port_settings_schedule_hour(minutes);
        out[15 + 2*i] = port_settings_schedule_minute(minutes);
    }
    out[10] = PREFS_AUTO;
    out[11] = p.scheduled;
    out[12] = PREFS_SYSTEM;
    out[13] = p.system;
}

// Only the illustration shrinks on a short display. The form itself can
// scroll at large font scales or in landscape. Keep the phone aspect fixed.
void setting_guide_layout(int32_t *out, int width, int height, float d, int size) {
    const int inset = dp(20, d);
    const int inner = gnu_max(1, gnu_min(width, dp(520, d)) - 2 * inset);
    const int hero = gnu_clamp(height, dp(132, d), dp(380, d));
    const int phone = gnu_max(1, gnu_min((hero - dp(24, d)) / 2, inner - inset));
    out[0] = inner;
    out[1] = hero;
    out[2] = phone;
    out[3] = 2 * phone;
    out[4] = gnu_clamp(size, SET_SIZE_MIN, SET_SIZE_MAX) - SET_SIZE_MIN;
    out[5] = SET_SIZE_MAX - SET_SIZE_MIN;
    out[6] = dp(46, d);
    out[7] = inset;
    // The landscape dock needs less height than the portrait phone.
    out[8] = gnu_clamp(height, dp(68, d), gnu_max(dp(68, d), inner * 2 / 5));
}

static struct setting_size size_edit(int percent, int saved, bool live, bool user, bool tracking, bool release) {
    return (struct setting_size){percent,
        live && percent != saved && (release || (user && !tracking))};
}

struct setting_size setting_text_size(int percent, int saved, bool live, bool user, bool tracking, bool release) {
    return size_edit(gnu_clamp(percent, LK_FONT_MIN, LK_FONT_MAX), saved, live, user, tracking, release);
}

struct setting_size setting_size(int progress, int saved, bool live,
                                 bool user, bool tracking, bool release) {
    // SeekBar already bounds user progress. A cancel restores its progress
    // before Android delivers the stop event, which then becomes a no-op.
    int percent = SET_SIZE_MIN + gnu_clamp(progress, 0, SET_SIZE_MAX - SET_SIZE_MIN);
    return size_edit(percent, saved, live, user, tracking, release);
}

struct setting_card setting_card(int width, int height, bool style) {
    // Android measures using integer truncation, but the dock is positioned
    // in float canvas units. Keep those two roundings independent.
    if (port_settings_natural_card(height)) height = (int32_t)((uint32_t)width * 200u) / 112;
    float unit = width / 24.f;
    return (struct setting_card){
        .height = height, .tile_height = style ? height - width / 4 : height,
        .unit = unit, .dock_y = height - 6 * unit,
    };
}

// The first nine entries come from prefs_card. Expand once on resize,
// leaving the original dock colors and swatches intact even for tiny cards.
void setting_swatches(int32_t *colors, int count) {
    for (int i = PREFS_SWATCHES; i < count; ++i)
        colors[i] = colors[i % PREFS_SWATCHES];
}

void setting_project(float *r, int words, int width, int height) {
    for (; words >= 5; words -= 5, r += 5) {
        r[0] *= width;
        r[1] *= height;
        r[2] *= width;
        r[3] *= height;
        r[4] *= width;
    }
}

int setting_rows(struct setting_row *rows, bool is_home, bool, bool seen, int ready) {
    int n = 0;
    for (int action = SET_PROMPT; action < SET_ENTRIES; ++action) {
        if (action == SET_PROMPT && is_home) continue;
        struct setting_row row = {.action = action};
        switch (action) {
        case SET_CUSTOMIZE: row.group = SET_PRIMARY; break;
        case SET_FIND: row.group = SET_FUNCTIONS; break;
        case SET_RELEASES:
            row.group = SET_LAUNCHER;
            if (ready > 0) row.flags |= SET_READY;
            break;
        case SET_HOME_STYLE: if (!seen) row.flags |= SET_BADGE; break;
        case SET_PROMPT: case SET_GUIDE: row.flags |= SET_HERO; break;
        }
        rows[n++] = row;
    }
    return n;
}

struct setting_effects setting_effects(int saved, int requested, float density) {
    // Unrecognized saved values leave every row unchecked. Tapping the
    // current value still plays it, but never writes or relayouts Home.
    bool choose = requested >= 1 && requested <= SET_EFFECT_COUNT;
    int effect = choose ? requested : saved;
    return (struct setting_effects){
        .selected = effect >= 1 && effect <= SET_EFFECT_COUNT ? effect - 1 : -1,
        .changed = choose && effect != saved,
        .start = dp(16, density), .vertical = dp(17, density), .end = dp(40, density),
        .check_inset = dp(32, density), .stroke = dp(1.75f, density),
        .first = dp(1, density), .joint = dp(6, density), .last = dp(15, density)
    };
}

void setting_styles(int32_t *data) {
    data[SET_FONT_MIN] = LK_FONT_MIN;
    data[SET_FONT_RANGE] = LK_FONT_MAX - LK_FONT_MIN;
    for (int i = 0; i < 2; ++i) {
        bool hero = i != 0;
        int at = hero ? SET_HERO_STYLE : SET_NORMAL_STYLE;
        data[at] = data[hero ? 18 : 19];
        data[at+1] = data[port_prefs_edge_index(hero)];
        data[at+2] = data[port_prefs_gap_index(hero)];
        data[at+3] = data[port_prefs_title_index(hero)];
        data[at+4] = data[port_prefs_bitmap_index(hero)];
        data[at+5] = data[port_prefs_radius_index(hero)];
    }
}

// Bind hero rows to their style. Home Style and Releases consume a
// boolean instead (badge visibility and ready status, respectively).
void setting_bindings(int32_t *out, const struct setting_row *rows, int count) {
    for (int i = 0; port_prefs_more_rows(i, count); i += 3, ++rows) {
        int flags = rows->flags;
        out[i] = rows->action;
        out[port_offset_1(i)] = rows->group;
        out[port_offset_2(i)] = port_prefs_row_hero(flags) ? SET_HERO_STYLE :
            port_prefs_row_badge(flags) || port_prefs_row_ready(flags);
    }
}

static const char *const locales[] = {
    "en-US", "vi-VN", "fr-FR", "id-ID", "th-TH", "ja-JP", "ru-RU", "ko-KR",
    "pt-PT", "es-ES", "ar-SA", "fa-IR", "tr-TR", "hi-IN", "de-DE",
    "fil-PH", "my-MM", "km-KH", "sw-KE", "ur-PK", "bn-BD"
};

const char *setting_language(int index) {
    return (unsigned)index < gnu_countof(locales) ? locales[index] : nullptr;
}

int setting_locale(const char *tag) {
    if (!tag) return 0;
    unsigned n = 0;
    while (tag[n] && tag[n] != '-' && tag[n] != '_') {
        if (n == 3) return 0;
        ++n;
    }
    if (n < 2) return 0;
    // Older Android versions emit "in" and "tl" for Indonesian and Tagalog.
    char code[4] = {};
    for (unsigned i = 0; i < n; ++i) code[i] = tag[i] | 32;
    if (__builtin_strcmp(code, "in") == 0) code[1] = 'd';
    if (__builtin_strcmp(code, "tl") == 0) {
        __builtin_memcpy(code, "fil", 4);
        n = 3;
    }
    for (unsigned i = 0; i < gnu_countof(locales); ++i)
        if (locales[i][n] == '-' && !__builtin_memcmp(locales[i], code, n)) return (int)i;
    return 0;
}

int setting_guide_swipe(float x, float y, float up_x, float up_y, float density,
                        bool rtl, int previous, int next) {
    float dx = up_x - x, distance = __builtin_fabsf(dx);
    if (distance >= dp(42, density) && distance > __builtin_fabsf(up_y - y))
        return (dx < 0) != rtl ? next : previous;
    return SET_GUIDE_PASS;
}

float setting_guide_preview(int32_t *out, int width, int height, int box_height, int hero_height,
                            int surface_width, int surface_height, float density, int size, bool glass) {
    // Replace the previous hero's share of the measured column with the available room.
    setting_guide_layout(out, width, height - box_height + hero_height, density, size);
    if (glass) out[1] = out[8];
    // Preserve Java's unconstrained axis when the surface hasn't been sized yet.
    float sx = surface_width ? (float)out[0] / surface_width : __builtin_inff();
    float sy = surface_height ? (float)out[1] / surface_height : __builtin_inff();
    return gnu_min(sx, sy);
}

static void guide_button(int32_t *slot, enum setting_guide_button action, bool primary) {
    slot[0] = action;
    slot[1] = primary ? (int32_t)0xffffffff : (int32_t)0xff141418;
    slot[2] = primary ? (int32_t)0xff3080ea : (int32_t)0xffe4e4ea;
}

float setting_guide_slide(int32_t *out, const int32_t *row, int width, int surface_width,
                          int surface_height, float d, int size, bool lite, bool labels) {
    // Even the glass page starts at phone height until Android measures the column.
    float scale = setting_guide_preview(out, width, 0, 0, 0, surface_width, surface_height, d, size, false);
    enum { VISIBLE = 0, GONE = 8, HOME_NOTE = SET_GUIDE_PAGES, LITE_NOTE };
    int page = row[SET_GUIDE_WORDS], panel = row[2];
    bool controls = row[3] == VISIBLE, home = row[SET_GUIDE_WORDS + 1];
    bool show_action = row[SET_GUIDE_WORDS + 2] == VISIBLE;
    bool last = row[SET_GUIDE_WORDS + 3] != VISIBLE;
    out[GUIDE_BODY] = controls ? GUIDE_CONTROL_CENTER :
        last ? (home ? GUIDE_HOME_TIPS : GUIDE_HOME_SETUP) : panel;
    out[GUIDE_NOTE] = panel == GUIDE_GLASS && lite ? LITE_NOTE : home ? HOME_NOTE : page;
    out[GUIDE_LABEL_VISIBILITY] = labels ? VISIBLE : GONE;

    // Round each dimension independently. Text sizes stay in sp for Android's font scaling.
    out[GUIDE_TOP] = dp(14, d);
    out[GUIDE_BOTTOM] = dp(16, d);
    out[GUIDE_DOT_SIZE] = dp(7, d);
    out[GUIDE_DOT_MARGIN] = dp(4, d);
    out[GUIDE_DOT_RADIUS] = dp(4, d);
    out[GUIDE_RAIL_HEIGHT] = dp(12, d);
    out[GUIDE_TITLE_SP] = 24;
    out[GUIDE_TITLE_GAP] = dp(14, d);
    out[GUIDE_NOTE_SP] = 16;
    out[GUIDE_NOTE_GAP] = dp(8, d);
    out[GUIDE_HERO_GAP] = dp(18, d);
    out[GUIDE_HERO_RADIUS] = dp(24, d);
    out[GUIDE_HERO_FILL] = (int32_t)0xffe4e4eb;
    out[GUIDE_PHONE_RADIUS] = dp(15, d);
    out[GUIDE_PHONE_FILL] = (int32_t)0xff1b1b20;
    out[GUIDE_PHONE_STROKE] = dp(3, d);
    out[GUIDE_CARD_GAP] = dp(14, d);
    out[GUIDE_CARD_PADDING] = dp(8, d);
    out[GUIDE_CARD_RADIUS] = dp(18, d);
    out[GUIDE_HINT_SP] = 15;
    out[GUIDE_HINT_GAP] = dp(12, d);
    out[GUIDE_STRIP_HEIGHT] = dp(76, d);
    out[GUIDE_THUMB_INSET] = dp(4, d);
    out[GUIDE_THUMB_RADIUS] = dp(12, d);
    out[GUIDE_THUMB_STROKE] = dp(3, d);
    out[GUIDE_LABEL_SP] = 13;
    out[GUIDE_VALUE_SP] = 16;
    out[GUIDE_VALUE_HEIGHT] = dp(28, d);
    out[GUIDE_SLIDER_HEIGHT] = dp(46, d);
    out[GUIDE_FOOTER_GAP] = dp(6, d);
    out[GUIDE_BUTTON_GAP] = dp(10, d);
    out[GUIDE_BUTTON_RADIUS] = dp(24, d);
    out[GUIDE_BUTTON_SP] = 16;
    out[GUIDE_RIPPLE] = 0x30000000;

    int32_t *first = out + GUIDE_FIRST_BUTTON, *second = out + GUIDE_SECOND_BUTTON;
    if (last) {
        guide_button(first, show_action ? GUIDE_SET_DEFAULT : GUIDE_DONE, true);
        guide_button(second, show_action ? GUIDE_NOT_NOW : GUIDE_NONE, false);
    } else if (controls) {
        guide_button(first, GUIDE_SETUP_CONTROLS, true);
        guide_button(second, GUIDE_CONTINUE, false);
    } else {
        guide_button(first, panel == GUIDE_WALLPAPER ? GUIDE_SET_WALLPAPER : GUIDE_CONTINUE, true);
        guide_button(second, page == 0 ? GUIDE_SKIP_SETUP : GUIDE_SKIP, false);
    }
    return scale;
}
