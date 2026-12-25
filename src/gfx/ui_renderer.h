// SPDX-License-Identifier: GPL-3.0-only
// Pure C23 Full-Screen UI Compositor (Zero Hot-Path Allocations, Zero Circular Dependencies).
// Emits flat struct ga_draw_list commands consumed by both Vulkan and Software renderers.
#pragma once

#include "../core/ipc_protocol.h"
#include "atlas_packer.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    GA_UI_MAX_QUADS           = 2048u,
    GA_UI_TEXT_POOL_BYTES     = 32768u,
    GA_UI_MAX_VISIBLE_ICONS   = 128u,
    GA_UI_MAX_FOLDER_VISIBLE  = 32u,
    GA_UI_MAX_LIBRARY_CATS    = 12u,
    GA_UI_MAX_SEARCH_RESULTS  = 24u,
    GA_UI_MAX_SETTINGS_ITEMS  = 24u,
    GA_UI_MAX_GALLERY_ITEMS   = 32u,
    GA_UI_WEATHER_HOURS       = 24u,
    GA_UI_WEATHER_DAYS        = 10u,
    GA_UI_LOOK_PRESETS        = 7u,
    GA_UI_LOOK_TEXTURES       = 13u,
    GA_UI_LEGACY_PALETTES     = 6u,
    GA_UI_WELCOME_PAGES       = 5u,
};

enum ga_ui_screen : uint8_t {
    GA_UI_SCREEN_HOME           = 0,
    GA_UI_SCREEN_FOLDER         = 1,
    GA_UI_SCREEN_LIBRARY        = 2,
    GA_UI_SCREEN_SEARCH         = 3,
    GA_UI_SCREEN_CONTROL_CENTER = 4,
    GA_UI_SCREEN_SETTINGS       = 5,
    GA_UI_SCREEN_LOOK_EDITOR    = 6,
    GA_UI_SCREEN_MINI_CALC      = 7,
    GA_UI_SCREEN_MINI_GALLERY   = 8,
    GA_UI_SCREEN_MINI_WEATHER   = 9,
    GA_UI_SCREEN_WELCOME        = 10,
    GA_UI_SCREEN_LEGACY_HOME    = 11,
};

enum ga_surface_mode : uint8_t {
    GA_SURFACE_LIQUID_GLASS  = 0,
    GA_SURFACE_FROST         = 1,
    GA_SURFACE_AERO          = 2,
    GA_SURFACE_FAST          = 3,
};

enum ga_quad_kind : uint8_t {
    GA_QUAD_RECT             = 0, // Solid or vertical-gradient rounded rect / squircle
    GA_QUAD_GLASS            = 1, // Glass panel with blur/refraction/tint + specular rim
    GA_QUAD_ICON             = 2, // Textured atlas icon with continuous-corner mask + rim
    GA_QUAD_TEXT             = 3, // Native embedded bitmap/SDF text run
    GA_QUAD_LINE             = 4, // Analytic line segment (x,y -> w,h as x2,y2; radius = thickness)
    GA_QUAD_CIRCLE           = 5, // Filled/stroked circle (x,y = top-left, w,h = diameter)
    GA_QUAD_WIDGET_TEX       = 6, // Hosted AppWidget or Photo external texture quad
};

enum ga_quad_flags : uint32_t {
    GA_QFLAG_SQUIRCLE        = 1u << 0,
    GA_QFLAG_GRADIENT_V      = 1u << 1,
    GA_QFLAG_RIM             = 1u << 2,
    GA_QFLAG_ALIGN_CENTER    = 1u << 3,
    GA_QFLAG_ALIGN_RIGHT     = 1u << 4,
    GA_QFLAG_STROKE_ONLY     = 1u << 5,
    GA_QFLAG_WORK_BADGE      = 1u << 6,
    GA_QFLAG_EDIT_WIGGLE     = 1u << 7,
};

struct ga_draw_quad {
    alignas(64) float x, y, w, h; // Screen pixels (for LINE: x1, y1, x2, y2)
    float    u0, v0, u1, v1;    // Normalized atlas UV (or extra params for glass/line)
    uint32_t color;             // Primary RGBA8888 (0xAABBGGRR or packed via ga_rgba)
    uint32_t color2;            // Secondary gradient bottom color or rim color
    float    radius;            // Corner radius (or stroke width for LINE/CIRCLE)
    float    blur_strength;     // Glass blur/frost intensity 0..1
    uint32_t text_offset;       // Offset into ga_draw_list.text_pool
    uint16_t text_len;          // Byte length of UTF-8/ASCII text
    uint8_t  kind;              // enum ga_quad_kind
    uint8_t  surface_mode;      // enum ga_surface_mode
    uint32_t flags;             // enum ga_quad_flags
    uint32_t tex_id;            // External texture slot (0 = main atlas, 1+ = widget/photo)
};

struct ga_draw_list {
    struct ga_draw_quad quads[GA_UI_MAX_QUADS];
    uint32_t            quad_count;
    char                text_pool[GA_UI_TEXT_POOL_BYTES];
    uint32_t            text_used;
    uint32_t            screen_w;
    uint32_t            screen_h;
    uint32_t            dropped_quads; // Diagnostic if capacity exceeded
};

// ---------------------------------------------------------------------------
// Self-contained UI Snapshot (populated by main_native.c from launcher_state)
// ---------------------------------------------------------------------------

struct ga_ui_icon_item {
    uint64_t app_id;
    float    u0, v0, u1, v1;    // Pre-resolved atlas UVs (0 if fallback icon color)
    uint32_t accent_color;      // Fallback icon fill color
    uint32_t badge_count;       // Notification badge
    uint16_t page;
    uint16_t slot;
    bool     is_folder;
    bool     is_work_profile;
    bool     has_atlas_uv;
    char     label[32];
};

struct ga_ui_widget_slot {
    uint8_t  kind;              // 0=none, 1=clock, 2=calendar, 3=photo, 4=hosted_appwidget
    uint8_t  col, row, span_x, span_y;
    uint32_t tex_id;
    char     title[32];
};

struct ga_ui_folder_state {
    bool     open;
    uint16_t page;
    uint16_t page_count;
    uint8_t  grid_dim;          // 3 or 4
    uint16_t item_count;
    char     title[32];
    struct ga_ui_icon_item items[GA_UI_MAX_FOLDER_VISIBLE];
};

struct ga_ui_library_cat {
    char     name[24];
    uint16_t app_count;
    uint32_t card_colors[4];
};

struct ga_ui_search_result {
    uint64_t app_id;
    uint32_t accent_color;
    uint16_t home_page;
    bool     can_locate;
    char     label[32];
    char     subtitle[32];
};

struct ga_ui_cc_tile {
    char     label[16];
    bool     active;
    uint32_t accent_color;
};

struct ga_ui_control_center {
    uint8_t  page;              // 0=Controls, 1=Music, 2=Connectivity
    float    open_progress;     // 0..1
    float    brightness;        // 0..1
    float    volume;            // 0..1
    bool     media_playing;
    float    media_progress;    // 0..1
    char     media_title[48];
    char     media_artist[32];
    struct ga_ui_cc_tile tiles[GA_MAX_CC_SHORTCUTS];
};

struct ga_ui_setting_item {
    char     title[32];
    char     value_text[24];
    uint8_t  kind;              // 0=toggle, 1=slider, 2=action
    bool     toggle_on;
    float    slider_val;        // 0..1
};

struct ga_ui_look_editor {
    uint8_t  preset_idx;        // 0..6
    uint8_t  surface_mode;      // 0..3
    uint8_t  texture_idx;       // 0..12
    float    tint_r, tint_g, tint_b, tint_a;
    float    blur_intensity;    // 0..1
    bool     can_undo;
    bool     can_redo;
    bool     comparing;
};

struct ga_ui_calc_state {
    char     expression[48];
    char     display[32];
    int8_t   pressed_key;       // -1 if none, else 0..19
};

struct ga_ui_gallery_state {
    uint8_t  active_tab;        // 0=All, 1=Recents, 2=Favorites, 3=Screenshots
    uint8_t  zoom_level;        // 0..2
    uint16_t item_count;
    uint32_t item_colors[GA_UI_MAX_GALLERY_ITEMS];
    char     item_labels[GA_UI_MAX_GALLERY_ITEMS][16];
};

struct ga_ui_weather_state {
    char     city[32];
    int16_t  current_temp;
    int16_t  high_temp;
    int16_t  low_temp;
    uint8_t  symbol;            // enum weather_symbol (0..9)
    bool     fahrenheit;
    char     condition[24];
    int16_t  hourly_temp[GA_UI_WEATHER_HOURS];
    uint8_t  hourly_sym[GA_UI_WEATHER_HOURS];
    uint8_t  hourly_hour[GA_UI_WEATHER_HOURS];
    int16_t  daily_lo[GA_UI_WEATHER_DAYS];
    int16_t  daily_hi[GA_UI_WEATHER_DAYS];
    uint8_t  daily_sym[GA_UI_WEATHER_DAYS];
    char     daily_name[GA_UI_WEATHER_DAYS][8];
};

struct ga_ui_context_menu {
    bool     open;
    float    anchor_x, anchor_y;
    char     app_label[32];
    uint8_t  shortcut_count;
    char     shortcuts[GA_MAX_SHORTCUTS][32];
};

struct ga_ui_app_lock {
    bool     open;
    uint8_t  pin_length;        // 4 or 6
    uint8_t  entered_digits;
    bool     biometric_available;
    bool     error_shake;
    char     target_label[32];
};

struct ga_ui_snapshot {
    // Viewport & insets
    uint32_t width, height;
    float    density;
    int32_t  inset_top, inset_bottom, inset_left, inset_right;
    int32_t  ime_bottom;
    uint64_t frame_time_ns;

    // Active screen & appearance
    enum ga_ui_screen    screen;
    enum ga_surface_mode surface_mode;
    uint32_t wallpaper_top;
    uint32_t wallpaper_bottom;
    uint32_t glass_tint;
    uint32_t accent_color;
    float    glass_blur;        // 0..1
    bool     dark_mode;
    bool     reduced_motion;

    // Home grid & paging
    uint8_t  grid_cols;
    uint8_t  grid_rows;
    uint16_t page_count;
    uint16_t current_page;
    float    page_scroll;       // Fractional page index
    bool     edit_mode;
    bool     dragging;
    float    drag_x, drag_y;
    int32_t  drag_icon_idx;
    int32_t  drop_target_slot;
    int32_t  locate_icon_idx;   // >= 0 activates locate spotlight dim/pulse
    float    locate_pulse;      // 0..1
    float    dots_alpha;        // 0 = Search pill, 1 = page indicator dots

    // Home icons & Dock
    uint16_t               home_icon_count;
    struct ga_ui_icon_item home_icons[GA_UI_MAX_VISIBLE_ICONS];
    uint8_t                dock_count;
    struct ga_ui_icon_item dock_icons[GA_MAX_DOCK_PINS];

    // Built-in & Hosted Widgets
    struct ga_ui_widget_slot widgets[2];
    uint8_t  clock_hour, clock_min, clock_sec;
    uint16_t cal_year;
    uint8_t  cal_month;         // 1..12
    uint8_t  cal_day;           // 1..31
    uint8_t  cal_first_weekday; // 0=Sun..6=Sat
    uint8_t  cal_days_in_month; // 28..31

    // Sub-screens
    struct ga_ui_folder_state  folder;
    uint8_t                    library_cat_count;
    struct ga_ui_library_cat   library_cats[GA_UI_MAX_LIBRARY_CATS];
    char                       search_query[64];
    uint8_t                    search_result_count;
    struct ga_ui_search_result search_results[GA_UI_MAX_SEARCH_RESULTS];
    struct ga_ui_control_center control_center;
    uint8_t                    settings_tab; // 0..4
    uint8_t                    settings_count;
    struct ga_ui_setting_item  settings_items[GA_UI_MAX_SETTINGS_ITEMS];
    struct ga_ui_look_editor   look_editor;
    struct ga_ui_calc_state    calc;
    struct ga_ui_gallery_state gallery;
    struct ga_ui_weather_state weather;
    uint8_t                    welcome_page;       // 0..4
    uint8_t                    legacy_palette_idx; // 0..5

    // Overlays (composable on top of any screen)
    struct ga_ui_context_menu  context_menu;
    struct ga_ui_app_lock      app_lock;
};

// Color packing helper (little-endian RGBA8888: R=bits 0..7, G=8..15, B=16..23, A=24..31)
static inline uint32_t ga_rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    return (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16) | ((uint32_t)a << 24);
}

// Reset draw list without allocation
void ga_draw_list_reset(struct ga_draw_list *list, uint32_t w, uint32_t h);

// Populate draw list for the entire active screen + overlays (zero allocations)
void ga_ui_build_draw_list(const struct ga_ui_snapshot *snap, struct ga_draw_list *out_list);
