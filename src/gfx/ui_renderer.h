// SPDX-License-Identifier: GPL-3.0-only
// Pure C23 Pixel-Faithful GlassyAss Renderer (Direct native/ Optics, FreeSans TTF, Real Icons).
// Zero malloc/free and zero JNI calls on active render/scroll/input hot paths.
#pragma once

#include "../core/ipc_protocol.h"
#include "../core/launcher_state.h"
#include "../legacy/legacy_workspace.h"
#include "atlas_packer.h"
#include "ttf_font.h"
#include "../../native/home.h"
#include "../../native/dialplan.h"
#include "../../native/control_layout.h"
#include "../../native/calculator.h"
#include "../../native/prefsmodel.h"
#include "../../native/roles.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    GA_UI_MAX_QUADS       = 1024u,
    GA_UI_MAX_TEXT_RUNS   = 256u,
    GA_UI_TEXT_BYTES      = 48u,
    GA_UI_TEXT_POOL_BYTES = 8192u,
    GA_UI_MAX_ICONS       = 256u,
    GA_UI_MAX_HIT_BOXES   = 96u,
};

enum ga_quad_kind : uint8_t {
    GA_QUAD_RECT       = 0,
    GA_QUAD_GLASS      = 1,
    GA_QUAD_ATLAS_ICON = 2,
    GA_QUAD_ICON       = 2,
    GA_QUAD_GLYPH_RUN  = 3,
    GA_QUAD_TEXT       = 3,
    GA_QUAD_CIRCLE     = 4,
    GA_QUAD_LINE       = 5,
    GA_QUAD_WIDGET_TEX = 6,
};

enum ga_quad_flags : uint32_t {
    GA_QFLAG_NONE         = 0u,
    GA_QFLAG_GRADIENT_V   = 1u << 0,
    GA_QFLAG_RIM          = 1u << 1,
    GA_QFLAG_SHADOW       = 1u << 2,
    GA_QFLAG_CLIP         = 1u << 3,
    GA_QFLAG_STROKE_ONLY  = 1u << 4,
    GA_QFLAG_ALIGN_CENTER = 1u << 5,
    GA_QFLAG_ALIGN_RIGHT  = 1u << 6,
};

struct ga_atlas_uv {
    float u0, v0, u1, v1;
};

struct ga_draw_quad {
    float    x, y, w, h;
    float    u0, v0, u1, v1;
    uint32_t color;
    uint32_t color2;
    float    radius;
    float    blur_strength;
    uint32_t flags;
    uint16_t text_idx;
    uint16_t text_offset;
    uint16_t text_len;
    uint8_t  kind;
    uint8_t  layer;
};

struct ga_text_run {
    char  text[GA_UI_TEXT_BYTES];
    float scale;
    uint8_t align;
    uint8_t reserved[3];
};

struct ga_draw_list {
    struct ga_draw_quad quads[GA_UI_MAX_QUADS];
    uint32_t            quad_count;
    struct ga_text_run  texts[GA_UI_MAX_TEXT_RUNS];
    uint32_t            text_count;
    char                text_pool[GA_UI_TEXT_POOL_BYTES];
    uint32_t            text_pool_used;
    uint32_t            viewport_w;
    uint32_t            viewport_h;
    uint32_t            bg_color;
};

// Interactive hit target registered during layout/render for exact touch dispatch
enum ga_hit_kind : uint16_t {
    GA_HIT_NONE            = 0,
    GA_HIT_WELCOME_SKIP    = 1,
    GA_HIT_WELCOME_NEXT    = 2,
    GA_HIT_WELCOME_ACTION  = 3,
    GA_HIT_HOME_CC_HANDLE  = 4,
    GA_HIT_APP_LAUNCH      = 5,
    GA_HIT_FOLDER_OPEN     = 6,
    GA_HIT_OPEN_SEARCH     = 7,
    GA_HIT_OPEN_LIBRARY    = 8,
    GA_HIT_OPEN_SETTINGS   = 9,
    GA_HIT_OPEN_CC         = 10,
    GA_HIT_BACK_HOME       = 11,
    GA_HIT_SEARCH_CLEAR    = 12,
    GA_HIT_SEARCH_BAR      = 13,
    GA_HIT_CC_TOGGLE       = 14,
    GA_HIT_CC_SLIDER       = 15,
    GA_HIT_CC_MEDIA        = 16,
    GA_HIT_CC_PAGE         = 17,
    GA_HIT_CC_SHORTCUT     = 18,
    GA_HIT_CALC_KEY        = 19,
    GA_HIT_SETTINGS_ITEM   = 20,
    GA_HIT_WEATHER_UNIT    = 21,
    GA_HIT_WEATHER_REFRESH = 22,
    GA_HIT_LIB_CATEGORY    = 23,
    GA_HIT_LEGACY_EXIT     = 24,
    GA_HIT_LEGACY_PALETTE  = 25,
    GA_HIT_LEGACY_PAGE     = 26,
    GA_HIT_CLOCK_WIDGET    = 27,
    GA_HIT_MONTH_WIDGET    = 28,
    GA_HIT_GALLERY_ZOOM    = 29,
    GA_HIT_APPLOCK_TOGGLE  = 30,
};

struct ga_hit_box {
    float    x, y, w, h;
    uint16_t kind;
    int16_t  arg0;
    int32_t  arg1;
};

struct ga_icon_slot {
    uint64_t app_id;
    uint32_t edge;
    uint32_t pool_offset; // Offset into icon_pixel_pool (RGBA8888, squircle-masked + rimmed)
    uint8_t  valid;
    uint8_t  is_live_date;
    uint8_t  is_live_clock;
    uint8_t  requested;
};

struct ga_home_item {
    uint64_t app_id;
    int32_t  catalog_idx; // >=0 real catalog app, <0 built-in mini app (-1..-9)
    int16_t  mini_id;     // 0=none, 1=Settings, 2=Weather, 3=Gallery, 4=Calc, 5=Themes, 6=AppLock, 7=GamePicks, 8=CC, 9=AppPicks
    uint8_t  is_folder;
    uint8_t  is_live_date;
    uint8_t  is_live_clock;
    uint8_t  folder_count;
    int16_t  folder_members[16];
    char     label[GA_MAX_LABEL_BYTES];
    char     component[GA_MAX_COMPONENT_BYTES];
    char     icon_spec[96];
    struct role_placement placement;
};

// Persistent pre-allocated scene & pixel-faithful renderer engine (zero hot-path malloc!)
struct ga_scene_engine {
    uint32_t width;
    uint32_t height;
    float    density;
    int32_t  inset_top;
    int32_t  inset_bottom;
    int32_t  inset_left;
    int32_t  inset_right;

    // Baked native/art.c & native/launcher_glass.c buffers (resized only on resize/palette/optics change)
    uint32_t *bg_rgba;
    uint32_t *glass_rgba;
    uint32_t *blur_rgba;
    uint32_t  blur_w;
    uint32_t  blur_h;
    uint32_t *icon_rim_rgba;
    uint32_t  icon_rim_edge;
    uint32_t *fb_rgba;
    uint32_t  fb_cap_pixels;
    int32_t   baked_palette;
    int32_t   baked_optics_hash;
    uint32_t  baked_w;
    uint32_t  baked_h;
    bool      scene_baked;

    // Pre-allocated real GNU FreeSans Regular & Bold TrueType rasterizers
    struct ga_ttf_font font_reg;
    struct ga_ttf_font font_bold;

    // Pre-allocated real icon cache pool (zero hot-path malloc)
    struct ga_icon_slot icons[GA_UI_MAX_ICONS];
    uint32_t           *icon_pool;
    uint32_t            icon_pool_cap_px;
    uint32_t            icon_pool_used_px;

    // Native Home layout, optics, dial, control center, calculator state
    struct home         native_home;
    struct command      home_cmds[MAX_COMMANDS];
    struct dial_row     home_rows[MAX_COMMANDS];
    int32_t             home_cmd_count;
    struct prefs_glass  glass_prefs;
    int32_t             optics[PREFS_OPTICS];
    float               round_dial[264];
    float               icon_dial[264];
    float               minute_angles[DIAL_MINUTE];
    int32_t             last_hour;
    int32_t             last_minute;
    int32_t             today_day;
    int32_t             today_month;
    int32_t             today_year;
    int32_t             month_offset;
    int32_t             month_days;
    char                month_name[24];
    char                default_handlers[ROLE_HANDLERS][64];

    // Ordered workspace items (dock 0..dock_count-1, then home pages)
    struct ga_home_item items[256];
    uint8_t             folder_flags[256];
    int32_t             item_count;
    int32_t             dock_count;
    bool                workspace_dirty;

    // Mini App Calculator state (native/calculator.c)
    struct calculator   calc;
    // Control Center active drag slider (-1=none, 0=brightness, 1=volume)
    int32_t             cc_drag_slider;
    float               cc_drag_start_y;
    float               cc_drag_start_val;
    int32_t             cc_timeout_sec;
    // Settings scroll offset
    float               settings_scroll_y;
    // Expanded library category (-1=overview grid)
    int32_t             lib_expanded_cat;
    // Opened folder item index (-1=none)
    int32_t             open_folder_item;
    // Weather sky pre-baked cache
    uint32_t           *weather_sky_rgba;
    uint32_t            weather_sky_w;
    uint32_t            weather_sky_h;
    int32_t             weather_sky_sym;

    // Interactive hit boxes built each frame (zero alloc)
    struct ga_hit_box   hits[GA_UI_MAX_HIT_BOXES];
    uint32_t            hit_count;
};

static inline uint32_t ga_rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    return (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16) | ((uint32_t)a << 24);
}

static inline uint32_t ga_argb_to_rgba(uint32_t argb) {
    uint8_t a = (uint8_t)((argb >> 24) & 0xFFu);
    uint8_t r = (uint8_t)((argb >> 16) & 0xFFu);
    uint8_t g = (uint8_t)((argb >> 8) & 0xFFu);
    uint8_t b = (uint8_t)(argb & 0xFFu);
    return ga_rgba(r, g, b, a);
}

// Lifecycle (cold-path only)
bool ga_scene_init(struct ga_scene_engine *se, uint32_t w, uint32_t h, float density);
void ga_scene_destroy(struct ga_scene_engine *se);
void ga_scene_resize(struct ga_scene_engine *se, uint32_t w, uint32_t h, float density,
                     int32_t top, int32_t bottom, int32_t left, int32_t right);

// Cold-path asset ingestion
bool ga_scene_load_font(struct ga_scene_engine *se, bool bold, const uint8_t *ttf, size_t len);
void ga_scene_set_default_handlers(struct ga_scene_engine *se, const char handlers[ROLE_HANDLERS][64]);
void ga_scene_rebuild_workspace(struct ga_scene_engine *se, const struct ga_launcher_state *st);
bool ga_scene_ingest_icon_rgba(struct ga_scene_engine *se, uint64_t app_id,
                               const uint32_t *src_rgba, uint32_t edge, bool is_whitesur);
void ga_scene_bake_if_needed(struct ga_scene_engine *se, const struct ga_launcher_state *st);

// Hot-path pixel-faithful frame renderer (ZERO malloc/free, ZERO JNI!)
void ga_scene_render_frame(struct ga_scene_engine *se,
                           const struct ga_launcher_state *st,
                           const struct ga_legacy_state *legacy,
                           uint64_t now_ns);

// Hit-testing against current frame's registered hit boxes
const struct ga_hit_box *ga_scene_hit_test(const struct ga_scene_engine *se, float x, float y);

// Legacy draw-list compatibility helpers (used by existing unit tests)
void ga_draw_list_reset(struct ga_draw_list *list, uint32_t w, uint32_t h, uint32_t bg_rgba);
void ga_draw_push_rect(struct ga_draw_list *list, float x, float y, float w, float h,
                       uint32_t color, float radius);
void ga_draw_push_rect_grad(struct ga_draw_list *list, float x, float y, float w, float h,
                            uint32_t top_color, uint32_t bot_color, float radius);
void ga_draw_push_glass(struct ga_draw_list *list, float x, float y, float w, float h,
                        uint32_t tint_rgba, float radius, float blur_strength, bool rim);
void ga_draw_push_icon(struct ga_draw_list *list, float x, float y, float w, float h,
                       const struct ga_atlas_uv *uv, float radius, uint32_t tint_rgba);
void ga_draw_push_text(struct ga_draw_list *list, float x, float y, float w, float h,
                       const char *utf8, float scale, uint32_t color_rgba, uint8_t align);
void ga_draw_push_circle(struct ga_draw_list *list, float cx, float cy, float r, uint32_t color_rgba);
void ga_draw_push_line(struct ga_draw_list *list, float x0, float y0, float x1, float y1,
                       float thickness, uint32_t color_rgba);
void ga_ui_build_frame(struct ga_draw_list *list,
                       const struct ga_launcher_state *state,
                       const struct ga_atlas_packer *atlas,
                       const struct ga_legacy_state *legacy,
                       uint32_t width,
                       uint32_t height,
                       uint64_t now_ns);
