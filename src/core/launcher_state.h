// SPDX-License-Identifier: GPL-3.0-only
// Unified Pure C23 GlassyAss Launcher State Machine (Zero Java UI).
#pragma once

#include "atrace.h"
#include "catalog_soa.h"
#include "fuzzy_search.h"
#include "ipc_protocol.h"
#include "physics.h"
#include "ringbuf.h"
#include <stddef.h>
#include <stdint.h>

enum {
    GA_OPTICS_COUNT          = 19u,
    GA_LOOK_PRESET_COUNT     = 7u,
    GA_LOOK_UNDO_DEPTH       = 16u,
    GA_BUILTIN_TEXTURE_COUNT = 13u,
    GA_HOME_WIDGET_SLOTS     = 2u,
    GA_WELCOME_PAGES         = 5u,
    GA_MAX_GALLERY_ALBUMS    = 32u,
    GA_MAX_GALLERY_PHOTOS    = 256u,
    GA_WEATHER_HOURS         = 24u,
    GA_WEATHER_DAYS          = 10u,
    GA_SEARCH_MAX_RESULTS    = 64u,
};

// ---------------------------------------------------------------------------
// 1. All 15 Launcher Screens
// ---------------------------------------------------------------------------
enum ga_screen : uint8_t {
    GA_SCREEN_HOME           = 0,
    GA_SCREEN_LIBRARY        = 1,
    GA_SCREEN_SEARCH         = 2,
    GA_SCREEN_FOLDER         = 3,
    GA_SCREEN_CONTROL_CENTER = 4,
    GA_SCREEN_SETTINGS       = 5,
    GA_SCREEN_CUSTOMIZE      = 6,
    GA_SCREEN_WIDGET_EDITOR  = 7,
    GA_SCREEN_SHORTCUT_MENU  = 8,
    GA_SCREEN_CALCULATOR     = 9,
    GA_SCREEN_GALLERY        = 10,
    GA_SCREEN_WEATHER        = 11,
    GA_SCREEN_WELCOME        = 12,
    GA_SCREEN_APP_LOCK       = 13,
    GA_SCREEN_LEGACY_HOME    = 14,
    GA_SCREEN_COUNT          = 15,
};

// ---------------------------------------------------------------------------
// 2. Look / Customize Live Editor
// ---------------------------------------------------------------------------
enum ga_surface_id : uint8_t {
    GA_SURFACE_ALL             = 0,
    GA_SURFACE_DOCK            = 1,
    GA_SURFACE_SEARCH          = 2,
    GA_SURFACE_FOLDERS         = 3,
    GA_SURFACE_APP_LIBRARY     = 4,
    GA_SURFACE_CONTROL_CENTER  = 5,
    GA_SURFACE_MENUS           = 6,
    GA_SURFACE_CLOCK_WIDGET    = 7,
    GA_SURFACE_CALENDAR_WIDGET = 8,
    GA_SURFACE_COUNT           = 9,
};

struct ga_surface_material {
    uint8_t  override_enabled;
    int8_t   texture_id;     // -1=none, 0..12=built-in, 13..20=custom slots 0..7
    uint8_t  reserved[2];
    float    tint_strength;  // 0..1
    float    tile_scale;     // 0.25..4.0
    float    angle_deg;      // 0..360
    float    tex_strength;   // 0..1
    uint32_t color_primary;  // ARGB
    uint32_t color_secondary;// ARGB
    uint32_t color_accent;   // ARGB
};

struct ga_custom_texture_slot {
    uint8_t active;
    uint8_t reserved[3];
    uint32_t width;
    uint32_t height;
    char     name[48];
    char     uri[128];
};

struct ga_look_snapshot {
    uint8_t                    active_preset;
    uint8_t                    reserved[3];
    struct ga_surface_material surfaces[GA_SURFACE_COUNT];
};

struct ga_look_draft {
    uint8_t                 active;
    uint8_t                 reserved[3];
    char                    name[48];
    struct ga_look_snapshot snapshot;
};

struct ga_look_editor_state {
    enum ga_surface_id            selected_surface;
    uint8_t                       reserved[3];
    struct ga_look_snapshot       current;
    struct ga_look_draft          drafts[GA_MAX_LOOK_DRAFTS];
    struct ga_custom_texture_slot custom_textures[GA_MAX_CUSTOM_TEXTURES];
    struct ga_look_snapshot       undo_ring[GA_LOOK_UNDO_DEPTH];
    uint32_t                      undo_pos;   // current index in ring
    uint32_t                      undo_avail; // steps available to undo
    uint32_t                      redo_avail; // steps available to redo
};

// ---------------------------------------------------------------------------
// 3. Control Center
// ---------------------------------------------------------------------------
enum ga_cc_page : uint8_t {
    GA_CC_PAGE_CONTROLS     = 0,
    GA_CC_PAGE_MUSIC        = 1,
    GA_CC_PAGE_CONNECTIVITY = 2,
    GA_CC_PAGE_COUNT        = 3,
};

enum ga_cc_shortcut_kind : uint8_t {
    GA_CC_SC_NONE       = 0,
    GA_CC_SC_TORCH      = 1,
    GA_CC_SC_WIFI       = 2,
    GA_CC_SC_BLUETOOTH  = 3,
    GA_CC_SC_SILENT     = 4,
    GA_CC_SC_ROTATION   = 5,
    GA_CC_SC_SYNC       = 6,
    GA_CC_SC_TIMEOUT    = 7,
    GA_CC_SC_QR_SCAN    = 8,
    GA_CC_SC_CALCULATOR = 9,
    GA_CC_SC_GALLERY    = 10,
    GA_CC_SC_WEATHER    = 11,
    GA_CC_SC_SETTINGS   = 12,
    GA_CC_SC_CUSTOM_APP = 13,
};

struct ga_cc_shortcut {
    uint8_t  kind;     // enum ga_cc_shortcut_kind
    uint8_t  enabled;
    uint8_t  reserved[2];
    uint64_t app_id;   // used when kind == GA_CC_SC_CUSTOM_APP
};

struct ga_media_session {
    char     title[96];
    char     artist[96];
    uint8_t  playing;
    uint8_t  active;
    uint8_t  reserved[2];
    uint64_t pos_ms;
    uint64_t dur_ms;
};

struct ga_control_center_state {
    enum ga_cc_page       page;
    uint8_t               handle_side;    // 0=right, 1=left
    uint8_t               handle_hidden;
    uint8_t               handle_enabled;
    float                 handle_pos_pct; // 0..100
    float                 handle_opacity; // 0..1
    uint32_t              handle_color_argb;
    float                 pull_progress;  // 0..1.15
    float                 brightness;     // 0..1
    float                 volume;         // 0..1
    uint8_t               brightness_expanded;
    uint8_t               volume_expanded;
    uint8_t               torch;
    uint8_t               wifi;
    uint8_t               bluetooth;
    uint8_t               sync_enabled;
    uint8_t               auto_rotate;
    uint8_t               silent_mode;
    uint32_t              screen_timeout_ms;
    struct ga_cc_shortcut shortcuts[GA_MAX_CC_SHORTCUTS];
    struct ga_media_session media;
};

// ---------------------------------------------------------------------------
// 4. Widgets (2 Home Slots + Move/Resize/Swap Editor Rollback)
// ---------------------------------------------------------------------------
enum ga_widget_kind : uint8_t {
    GA_WIDGET_NONE           = 0,
    GA_WIDGET_CLOCK          = 1,
    GA_WIDGET_CALENDAR       = 2,
    GA_WIDGET_PHOTO          = 3,
    GA_WIDGET_ANDROID_HOSTED = 4,
};

struct ga_widget_slot {
    uint8_t  kind;          // enum ga_widget_kind
    uint8_t  col;
    uint8_t  row;
    uint8_t  w_cells;
    uint8_t  h_cells;
    uint8_t  reserved[3];
    int32_t  app_widget_id; // Android AppWidgetHost id, -1 if none
    char     photo_uri[128];
};

struct ga_widget_editor_state {
    uint8_t               active;
    uint8_t               selected_slot;
    uint8_t               reserved[2];
    struct ga_widget_slot slots[GA_HOME_WIDGET_SLOTS];
    struct ga_widget_slot snapshot[GA_HOME_WIDGET_SLOTS];
};

// ---------------------------------------------------------------------------
// 5. Settings Hub & Preferences
// ---------------------------------------------------------------------------
enum ga_appearance_mode : uint8_t {
    GA_APPEAR_SYSTEM    = 0,
    GA_APPEAR_LIGHT     = 1,
    GA_APPEAR_DARK      = 2,
    GA_APPEAR_SCHEDULED = 3,
};

enum ga_render_mode : uint8_t {
    GA_RENDER_AUTO  = 0,
    GA_RENDER_FULL  = 1,
    GA_RENDER_FROST = 2,
    GA_RENDER_AERO  = 3,
    GA_RENDER_FAST  = 4,
};

enum ga_icon_pack_mode : uint8_t {
    GA_ICON_PACK_SYSTEM   = 0,
    GA_ICON_PACK_WHITESUR = 1,
    GA_ICON_PACK_IMPORTED = 2,
    GA_ICON_PACK_CUSTOM   = 3,
};

enum ga_mini_app_vis_flag : uint32_t {
    GA_MINI_VIS_SETTINGS   = 1u << 0,
    GA_MINI_VIS_THEMES     = 1u << 1,
    GA_MINI_VIS_LOCK       = 1u << 2,
    GA_MINI_VIS_GAMES      = 1u << 3,
    GA_MINI_VIS_CONTROLS   = 1u << 4,
    GA_MINI_VIS_APPS       = 1u << 5,
    GA_MINI_VIS_CALCULATOR = 1u << 6,
    GA_MINI_VIS_GALLERY    = 1u << 7,
    GA_MINI_VIS_WEATHER    = 1u << 8,
    GA_MINI_VIS_ALL        = 0x1FFu,
};

enum ga_update_state : uint8_t {
    GA_UPDATE_IDLE        = 0,
    GA_UPDATE_CHECKING    = 1,
    GA_UPDATE_UP_TO_DATE  = 2,
    GA_UPDATE_AVAILABLE   = 3,
    GA_UPDATE_DOWNLOADING = 4,
    GA_UPDATE_READY       = 5,
    GA_UPDATE_ERROR       = 6,
};

struct ga_app_lock_state {
    uint8_t  enabled;
    uint8_t  biometric_allowed;
    uint8_t  unlocked;
    uint8_t  failed_attempts;
    uint64_t pin_hash;       // FNV-1a 64-bit hash of PIN
    uint64_t pending_app_id; // App waiting for unlock
};

struct ga_update_feed_state {
    uint8_t  state; // enum ga_update_state
    uint8_t  progress_pct;
    uint8_t  reserved[2];
    char     latest_version[32];
    char     changelog[192];
};

struct ga_settings_state {
    // Grid
    uint8_t  grid_cols;      // 0 = auto, or 3..14
    uint8_t  grid_rows;      // 0 = auto, or 3..10
    int8_t   grid_row_offset;
    uint8_t  hide_labels;

    // Appearance
    uint8_t  appearance_mode; // enum ga_appearance_mode
    uint8_t  effective_dark;
    uint16_t schedule_light_min; // minutes from midnight (default 7*60=420)
    uint16_t schedule_night_min; // minutes from midnight (default 20*60=1200)

    // Rendering & Liquid Ass Optics
    uint8_t  render_mode;        // enum ga_render_mode (configured)
    uint8_t  effective_render;   // resolved (FULL/FROST/AERO/FAST)
    uint8_t  glass_enabled;
    uint8_t  launcher_glass;     // 0=Pear glass, 1=Launcher glass
    uint8_t  icon_rim_light;     // independent light mode rim switch
    uint8_t  icon_rim_dark;      // independent dark mode rim switch
    int32_t  optics[GA_OPTICS_COUNT];

    // Icon pack
    uint8_t  icon_pack_mode;     // enum ga_icon_pack_mode
    uint8_t  reserved_pack[3];
    char     icon_pack_name[64];

    // Mini Apps visibility flags
    uint32_t mini_apps_visible;

    // Beginner's Guide 5-page state
    uint8_t  welcome_page;       // 0..4
    uint8_t  welcome_completed;
    uint8_t  legacy_home_enabled;
    uint8_t  reserved_misc;

    // App Lock & Sideload Update
    struct ga_app_lock_state    app_lock;
    struct ga_update_feed_state update_feed;
};

// ---------------------------------------------------------------------------
// 6. Mini Apps State (Calculator, Gallery, Weather)
// ---------------------------------------------------------------------------
struct ga_calculator_state {
    char    display[32];
    double  accumulator;
    double  current_value;
    int32_t pending_op; // 0=none, '+', '-', '*', '/'
    uint8_t entering_rhs;
    uint8_t has_decimal;
    uint8_t error;
    uint8_t reserved;
};

struct ga_gallery_album {
    uint32_t album_id;
    uint32_t photo_count;
    char     name[48];
};

struct ga_gallery_photo {
    uint64_t media_id;
    uint32_t album_id;
    int64_t  date_sec;
    uint16_t width;
    uint16_t height;
    char     title[64];
};

struct ga_gallery_state {
    struct ga_gallery_album albums[GA_MAX_GALLERY_ALBUMS];
    uint32_t                album_count;
    struct ga_gallery_photo photos[GA_MAX_GALLERY_PHOTOS];
    uint32_t                photo_count;
    int32_t                 active_album;   // -1 = all
    int32_t                 selected_photo; // -1 = grid
    uint8_t                 zoom_level;     // 0..3
    uint8_t                 reserved[3];
    char                    search_query[64];
};

struct ga_weather_hour {
    float   temp_c;
    uint8_t wmo_code;
    uint8_t precip_pct;
    uint8_t is_day;
    uint8_t hour_of_day;
};

struct ga_weather_day {
    float   temp_low_c;
    float   temp_high_c;
    uint8_t wmo_code;
    uint8_t precip_pct;
    uint8_t weekday;
    uint8_t reserved;
};

struct ga_weather_city {
    uint8_t                active;
    uint8_t                wmo_code;
    uint8_t                is_day;
    uint8_t                precip_pct;
    float                  lat;
    float                  lon;
    float                  current_temp_c;
    float                  high_c;
    float                  low_c;
    int64_t                updated_ms;
    char                   name[64];
    struct ga_weather_hour hourly[GA_WEATHER_HOURS];
    struct ga_weather_day  daily[GA_WEATHER_DAYS];
};

struct ga_weather_state {
    struct ga_weather_city cities[GA_MAX_WEATHER_CITIES];
    uint32_t               city_count;
    uint32_t               active_city;
    uint8_t                fahrenheit;
    uint8_t                loading;
    uint8_t                reserved[2];
};

// ---------------------------------------------------------------------------
// 7. Action Dispatch & Unified Launcher State
// ---------------------------------------------------------------------------
enum ga_action_type : uint16_t {
    GA_ACT_NONE               = 0,
    GA_ACT_NAVIGATE           = 1,  // arg0 = enum ga_screen
    GA_ACT_GO_HOME            = 2,
    GA_ACT_BACK               = 3,
    GA_ACT_SET_PAGE           = 4,  // arg0 = page index
    GA_ACT_LAUNCH_APP         = 5,  // id0 = app_id
    GA_ACT_OPEN_FOLDER        = 6,  // arg0 = folder_id
    GA_ACT_CLOSE_FOLDER       = 7,
    GA_ACT_OPEN_SHORTCUT_MENU = 8,  // id0 = app_id
    GA_ACT_SEARCH_QUERY       = 9,  // text = query string
    GA_ACT_TOGGLE_EDIT_MODE   = 10, // arg0 = 0/1
    GA_ACT_LOCATE_APP         = 11, // id0 = app_id
    GA_ACT_LOOK_PRESET        = 12, // arg0 = preset 0..6
    GA_ACT_LOOK_UNDO          = 13,
    GA_ACT_LOOK_REDO          = 14,
    GA_ACT_LOOK_SAVE_DRAFT    = 15, // arg0 = draft slot, text = name
    GA_ACT_LOOK_LOAD_DRAFT    = 16, // arg0 = draft slot
    GA_ACT_CC_SET_PAGE        = 17, // arg0 = enum ga_cc_page
    GA_ACT_CC_TOGGLE_TORCH    = 18,
    GA_ACT_CC_SET_BRIGHTNESS  = 19, // f0 = 0..1
    GA_ACT_CC_SET_VOLUME      = 20, // f0 = 0..1
    GA_ACT_CC_EXPAND_SLIDER   = 21, // arg0 = 0(bright)/1(vol), arg1 = 0/1
    GA_ACT_CC_MEDIA_KEY       = 22, // arg0 = 0(play/pause),1(next),2(prev)
    GA_ACT_WIDGET_EDIT_BEGIN  = 23,
    GA_ACT_WIDGET_EDIT_SWAP   = 24,
    GA_ACT_WIDGET_EDIT_CANCEL = 25,
    GA_ACT_WIDGET_EDIT_DONE   = 26,
    GA_ACT_APP_LOCK_SUBMIT_PIN= 27, // text = pin
    GA_ACT_CALC_KEY           = 28, // arg0 = key char ('0'..'9','+','-','*','/','=','C','.')
    GA_ACT_GALLERY_ZOOM       = 29, // arg0 = zoom 0..3
    GA_ACT_WEATHER_UNIT       = 30, // arg0 = 0(C)/1(F)
    GA_ACT_WELCOME_STEP       = 31, // arg0 = delta (+1/-1)
    GA_ACT_CHECK_UPDATE       = 32,
};

struct ga_action {
    uint16_t type;   // enum ga_action_type
    uint16_t flags;
    int32_t  arg0;
    int32_t  arg1;
    uint64_t id0;
    float    f0;
    float    f1;
    char     text[96];
};

struct ga_launcher_state {
    alignas(TUNED_CACHELINE_ALIGN) struct ga_ipc_channel *ipc;
    uint32_t                     cmd_seq;
    int64_t                      last_frame_ns;
    float                        elapsed_sec;

    // Navigation & home workspace state
    enum ga_screen               screen;
    enum ga_screen               prev_screen;
    int32_t                      current_page;
    int32_t                      page_count;
    uint32_t                     open_folder_id;
    uint64_t                     shortcut_menu_app_id;
    uint64_t                     locating_app_id;
    float                        locate_elapsed_sec;
    uint8_t                      edit_mode;
    uint8_t                      animating;
    uint8_t                      dirty_persist;
    uint8_t                      reserved_nav;

    // Insets & Device state from OS bridge
    struct ga_insets_payload       insets;
    struct ga_device_state_payload device;

    // Physics springs
    struct ga_spring             page_spring;
    struct ga_zoom_spring        launch_zoom;
    struct ga_folder_spring      folder_spring;
    struct ga_spring             cc_spring;

    // Search state (zero heap allocations)
    char                         search_query[GA_MAX_LABEL_BYTES];
    uint32_t                     search_hit_count;
    struct ga_search_hit         search_hits[GA_SEARCH_MAX_RESULTS];
    struct ga_search_scratch     search_scratch;

    // Subsystems
    struct ga_settings_state       settings;
    struct ga_look_editor_state    look;
    struct ga_control_center_state cc;
    struct ga_widget_editor_state  widgets;
    struct ga_calculator_state     calc;
    struct ga_gallery_state        gallery;
    struct ga_weather_state        weather;
    struct ga_telemetry            telemetry;

    // SoA App Catalog
    struct ga_catalog_soa          catalog;
};

GA_NODISCARD bool ga_launcher_init(struct ga_launcher_state *st, struct ga_ipc_channel *ipc);
void ga_launcher_destroy(struct ga_launcher_state *st);
uint32_t ga_launcher_process_ipc(struct ga_launcher_state *st, int64_t now_ns);
bool ga_launcher_step_frame(struct ga_launcher_state *st, int64_t now_ns);
GA_NODISCARD bool ga_launcher_handle_action(struct ga_launcher_state *st,
                                            const struct ga_action *act,
                                            int64_t now_ns);

// Look / Customize helpers
void ga_look_apply_preset(struct ga_look_editor_state *look, uint8_t preset_idx);
void ga_look_push_undo(struct ga_look_editor_state *look);
GA_NODISCARD bool ga_look_undo(struct ga_look_editor_state *look);
GA_NODISCARD bool ga_look_redo(struct ga_look_editor_state *look);
GA_NODISCARD bool ga_look_save_draft(struct ga_look_editor_state *look, uint32_t slot, const char *name);
GA_NODISCARD bool ga_look_load_draft(struct ga_look_editor_state *look, uint32_t slot);

// Widget editor helpers
void ga_widget_editor_begin(struct ga_widget_editor_state *w);
void ga_widget_editor_swap(struct ga_widget_editor_state *w);
void ga_widget_editor_cancel(struct ga_widget_editor_state *w);
void ga_widget_editor_done(struct ga_widget_editor_state *w);

// Calculator key helper
void ga_calc_press_key(struct ga_calculator_state *c, char key);

// PIN hash helper (FNV-1a 64-bit)
GA_NODISCARD uint64_t ga_hash_pin_str(const char *pin) GA_REPRODUCIBLE;
