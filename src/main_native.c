// SPDX-License-Identifier: GPL-3.0-only
// Pure C23 ANativeActivity Entry Point & Unified Engine Loop (Zero Java UI).
// Supports both full GlassyAss and standalone Legacy builds (-DGLASSYASS_STANDALONE_LEGACY).
#include "core/arena.h"
#include "core/atrace.h"
#include "core/catalog_soa.h"
#include "core/fuzzy_search.h"
#include "core/ipc_protocol.h"
#include "core/launcher_state.h"
#include "core/persistence.h"
#include "core/physics.h"
#include "core/ringbuf.h"
#include "gfx/atlas_packer.h"
#include "gfx/ui_renderer.h"
#include "gfx/vulkan_renderer.h"
#include "input/input_engine.h"
#include "input/pacing.h"
#include "legacy/legacy_compat.h"
#include "legacy/legacy_workspace.h"
#include "simd/simd_dispatch.h"
#include "../shim/os_bridge_jni.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#if defined(__ANDROID__) && defined(__i386__)
// 32-bit x86 PIC emits calls to __stack_chk_fail_local; forward to Bionic's __stack_chk_fail.
__attribute__((visibility("hidden"), used, noreturn))
void __stack_chk_fail_local(void) {
    extern void __stack_chk_fail(void) __attribute__((noreturn));
    __stack_chk_fail();
}
#endif

#ifdef __ANDROID__
#include <android/configuration.h>
#include <android/input.h>
#include <android/looper.h>
#include <android/native_activity.h>
#include <android/native_window.h>
#include <sys/syscall.h>
#endif

// ---------------------------------------------------------------------------
// Unified App Runtime (allocated once on cold start; ZERO hot-path allocs)
// ---------------------------------------------------------------------------
struct ga_app_runtime {
    struct ga_compat_table   compat;
    struct ga_arena          frame_arena;
    struct ga_ipc_channel    ipc;
    struct ga_launcher_state launcher;
    struct ga_legacy_state   legacy;
    struct ga_atlas_packer   atlas;
    struct ga_gfx_renderer   gfx;
    struct ga_input_engine   input;
    struct ga_pacing_engine  pacing;

    // Pre-allocated hot-path frame structures (ZERO malloc/free per frame)
    struct ga_ui_snapshot    ui_snap;
    struct ga_draw_list      draw_list;

    // Lifecycle synchronization
    pthread_mutex_t          lock;
    pthread_t                thread;
    _Atomic bool             running;
    _Atomic bool             focused;
    _Atomic bool             window_ready;
    _Atomic bool             needs_redraw;
    _Atomic bool             standalone_legacy;

    void                    *pending_window;
    void                    *pending_input_queue;
    uint32_t                 surface_w;
    uint32_t                 surface_h;
    float                    density;

    char                     persist_path[512];
    char                     atlas_cache_path[512];
};

static enum ga_ui_screen map_ui_screen(enum ga_screen s) {
    switch (s) {
    case GA_SCREEN_HOME:           return GA_UI_SCREEN_HOME;
    case GA_SCREEN_LIBRARY:        return GA_UI_SCREEN_LIBRARY;
    case GA_SCREEN_SEARCH:         return GA_UI_SCREEN_SEARCH;
    case GA_SCREEN_FOLDER:         return GA_UI_SCREEN_FOLDER;
    case GA_SCREEN_CONTROL_CENTER: return GA_UI_SCREEN_CONTROL_CENTER;
    case GA_SCREEN_SETTINGS:       return GA_UI_SCREEN_SETTINGS;
    case GA_SCREEN_CUSTOMIZE:      return GA_UI_SCREEN_LOOK_EDITOR;
    case GA_SCREEN_WIDGET_EDITOR:  return GA_UI_SCREEN_HOME;
    case GA_SCREEN_SHORTCUT_MENU:  return GA_UI_SCREEN_HOME;
    case GA_SCREEN_CALCULATOR:     return GA_UI_SCREEN_MINI_CALC;
    case GA_SCREEN_GALLERY:        return GA_UI_SCREEN_MINI_GALLERY;
    case GA_SCREEN_WEATHER:        return GA_UI_SCREEN_MINI_WEATHER;
    case GA_SCREEN_WELCOME:        return GA_UI_SCREEN_WELCOME;
    case GA_SCREEN_APP_LOCK:       return GA_UI_SCREEN_SETTINGS;
    case GA_SCREEN_LEGACY_HOME:    return GA_UI_SCREEN_LEGACY_HOME;
    default:                       return GA_UI_SCREEN_HOME;
    }
}

static enum ga_surface_mode map_surface_mode(uint8_t effective_render) {
    switch (effective_render) {
    case GA_RENDER_FROST: return GA_SURFACE_FROST;
    case GA_RENDER_AERO:  return GA_SURFACE_AERO;
    case GA_RENDER_FAST:  return GA_SURFACE_FAST;
    default:              return GA_SURFACE_LIQUID_GLASS;
    }
}

static uint32_t argb_to_rgba(uint32_t argb) {
    uint8_t a = (uint8_t)(argb >> 24);
    uint8_t r = (uint8_t)(argb >> 16);
    uint8_t g = (uint8_t)(argb >> 8);
    uint8_t b = (uint8_t)(argb & 0xFFu);
    return ga_rgba(r, g, b, a);
}

static void copy_cstr(char *dst, size_t cap, const char *src, size_t len) {
    if (cap == 0u) return;
    if (src == nullptr || len == 0u) {
        dst[0] = '\0';
        return;
    }
    if (len >= cap) len = cap - 1u;
    memcpy(dst, src, len);
    dst[len] = '\0';
}

// Populates pre-allocated ui_snap from pure C23 launcher_state + legacy_state + catalog_soa.
// Strictly ZERO heap allocations and ZERO JNI calls!
static void ga_app_populate_snapshot(struct ga_app_runtime *app, int64_t now_ns) {
    struct ga_ui_snapshot *snap = &app->ui_snap;
    const struct ga_launcher_state *st = &app->launcher;
    const struct ga_catalog_soa *cat = &st->catalog;

    memset(snap, 0, sizeof(*snap));
    snap->width  = app->surface_w > 0u ? app->surface_w : 1080u;
    snap->height = app->surface_h > 0u ? app->surface_h : 2340u;
    snap->density = app->density > 0.0f ? app->density : 2.75f;
    snap->inset_top    = st->insets.top;
    snap->inset_bottom = st->insets.bottom;
    snap->inset_left   = st->insets.left;
    snap->inset_right  = st->insets.right;
    snap->ime_bottom   = st->insets.ime_bottom;
    snap->frame_time_ns = (uint64_t)(now_ns > 0 ? now_ns : 0);

    bool use_legacy = atomic_load_explicit(&app->standalone_legacy, memory_order_relaxed)
                   || st->settings.legacy_home_enabled != 0u
                   || st->screen == GA_SCREEN_LEGACY_HOME;
    snap->screen = use_legacy ? GA_UI_SCREEN_LEGACY_HOME : map_ui_screen(st->screen);
    snap->surface_mode = map_surface_mode(st->settings.effective_render);
    snap->dark_mode = st->settings.effective_dark != 0u;
    snap->reduced_motion = (st->device.animator_scale == 0.0f);

    const struct ga_surface_material *mat = &st->look.current.surfaces[GA_SURFACE_ALL];
    snap->wallpaper_top    = argb_to_rgba(mat->color_primary ? mat->color_primary : 0xFF0E1B3Bu);
    snap->wallpaper_bottom = argb_to_rgba(mat->color_secondary ? mat->color_secondary : 0xFF060B18u);
    snap->accent_color     = argb_to_rgba(mat->color_accent ? mat->color_accent : 0xFF4ECFCCu);
    snap->glass_tint       = ga_rgba(255u, 255u, 255u, 48u);
    snap->glass_blur       = mat->tint_strength > 0.0f ? mat->tint_strength : 0.72f;

    snap->grid_cols    = st->settings.grid_cols > 0u ? st->settings.grid_cols : 4u;
    snap->grid_rows    = st->settings.grid_rows > 0u ? st->settings.grid_rows : 6u;
    snap->page_count   = (uint16_t)(st->page_count > 0 ? st->page_count : 1);
    snap->current_page = (uint16_t)(st->current_page >= 0 ? st->current_page : 0);
    snap->page_scroll  = st->page_spring.pos;
    snap->edit_mode    = st->edit_mode != 0u;
    snap->drag_icon_idx    = -1;
    snap->drop_target_slot = -1;
    snap->locate_icon_idx  = -1;

    if (st->locating_app_id != 0u) {
        snap->locate_pulse = snap->reduced_motion ? 1.0f : ga_locate_pulse(st->locate_elapsed_sec);
    }

    // Populate Home icons from SoA catalog (zero heap alloc)
    uint32_t max_home = cat->home_slot_count < GA_UI_MAX_VISIBLE_ICONS
                      ? cat->home_slot_count : GA_UI_MAX_VISIBLE_ICONS;
    uint16_t h_out = 0u;
    for (uint32_t i = 0u; i < max_home; ++i) {
        const struct ga_home_slot *hs = &cat->home_slots[i];
        if (hs->kind == GA_HOME_SLOT_EMPTY) continue;
        int32_t found = ga_catalog_find_by_id(cat, hs->target_id);
        if (found < 0) continue;
        uint32_t idx = (uint32_t)found;
        struct ga_ui_icon_item *dst = &snap->home_icons[h_out];
        dst->app_id = cat->app_id[idx];
        dst->badge_count = cat->badge_count[idx];
        dst->is_folder = (hs->kind == GA_HOME_SLOT_FOLDER);
        dst->is_work_profile = (cat->flags[idx] & (1u << 2)) != 0u;
        dst->page = hs->page;
        dst->slot = hs->cell;
        dst->accent_color = ga_rgba(
            (uint8_t)(60u + ((dst->app_id * 37u) % 160u)),
            (uint8_t)(90u + ((dst->app_id * 73u) % 140u)),
            (uint8_t)(130u + ((dst->app_id * 113u) % 110u)),
            255u);
        const struct ga_atlas_entry *ae = ga_atlas_find(&app->atlas, dst->app_id);
        if (ae != nullptr) {
            float uv[4];
            ga_atlas_entry_uv(&app->atlas, ae, uv);
            dst->u0 = uv[0]; dst->v0 = uv[1]; dst->u1 = uv[2]; dst->v1 = uv[3];
            dst->has_atlas_uv = true;
        }
        copy_cstr(dst->label, sizeof(dst->label),
                  cat->display_arena + cat->display_off[idx], cat->display_len[idx]);
        if (st->locating_app_id != 0u && dst->app_id == st->locating_app_id) {
            snap->locate_icon_idx = (int32_t)h_out;
        }
        h_out++;
    }
    snap->home_icon_count = h_out;

    // Dock pins
    uint8_t d_out = 0u;
    for (uint32_t i = 0u; i < cat->dock_pin_count && d_out < GA_MAX_DOCK_PINS; ++i) {
        int32_t found = ga_catalog_find_by_id(cat, cat->dock_pins[i]);
        if (found < 0) continue;
        uint32_t idx = (uint32_t)found;
        struct ga_ui_icon_item *dst = &snap->dock_icons[d_out];
        dst->app_id = cat->app_id[idx];
        dst->badge_count = cat->badge_count[idx];
        dst->is_work_profile = (cat->flags[idx] & (1u << 2)) != 0u;
        dst->accent_color = ga_rgba(78u, 207u, 204u, 255u);
        copy_cstr(dst->label, sizeof(dst->label),
                  cat->display_arena + cat->display_off[idx], cat->display_len[idx]);
        d_out++;
    }
    snap->dock_count = d_out;

    // Built-in / hosted widget slots
    for (uint32_t w = 0u; w < 2u; ++w) {
        snap->widgets[w].kind   = st->widgets.slots[w].kind;
        snap->widgets[w].col    = st->widgets.slots[w].col;
        snap->widgets[w].row    = st->widgets.slots[w].row;
        snap->widgets[w].span_x = st->widgets.slots[w].w_cells;
        snap->widgets[w].span_y = st->widgets.slots[w].h_cells;
        snap->widgets[w].tex_id = (st->widgets.slots[w].app_widget_id >= 0) ? (w + 1u) : 0u;
    }

    // Wall clock & calendar date (localtime_r is lock-free / zero-malloc on Bionic & glibc)
    time_t epoch = time(nullptr);
    struct tm lt;
    if (localtime_r(&epoch, &lt) != nullptr) {
        snap->clock_hour = (uint8_t)lt.tm_hour;
        snap->clock_min  = (uint8_t)lt.tm_min;
        snap->clock_sec  = (uint8_t)lt.tm_sec;
        snap->cal_year   = (uint16_t)(lt.tm_year + 1900);
        snap->cal_month  = (uint8_t)(lt.tm_mon + 1);
        snap->cal_day    = (uint8_t)lt.tm_mday;
        int wday_first = (lt.tm_wday - (lt.tm_mday - 1) % 7 + 7) % 7;
        snap->cal_first_weekday = (uint8_t)wday_first;
        static constexpr uint8_t kDays[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
        uint8_t dim = kDays[lt.tm_mon % 12];
        if (lt.tm_mon == 1 && ((snap->cal_year % 4u == 0u && snap->cal_year % 100u != 0u) || (snap->cal_year % 400u == 0u))) {
            dim = 29u;
        }
        snap->cal_days_in_month = dim;
    }

    // Search results
    copy_cstr(snap->search_query, sizeof(snap->search_query), st->search_query, strlen(st->search_query));
    uint8_t s_cnt = (uint8_t)(st->search_hit_count < GA_UI_MAX_SEARCH_RESULTS
                              ? st->search_hit_count : GA_UI_MAX_SEARCH_RESULTS);
    snap->search_result_count = s_cnt;
    for (uint8_t i = 0u; i < s_cnt; ++i) {
        uint32_t idx = st->search_hits[i].app_index;
        if (idx >= cat->count) continue;
        snap->search_results[i].app_id = cat->app_id[idx];
        snap->search_results[i].accent_color = ga_rgba(90u, 175u, 240u, 255u);
        snap->search_results[i].can_locate = true;
        copy_cstr(snap->search_results[i].label, sizeof(snap->search_results[i].label),
                  cat->display_arena + cat->display_off[idx], cat->display_len[idx]);
    }

    // Control Center
    snap->control_center.page = (uint8_t)st->cc.page;
    snap->control_center.open_progress = st->cc.pull_progress;
    snap->control_center.brightness = st->cc.brightness;
    snap->control_center.volume = st->cc.volume;
    snap->control_center.media_playing = st->cc.media.playing != 0u;
    snap->control_center.media_progress = st->cc.media.dur_ms > 0u
        ? (float)st->cc.media.pos_ms / (float)st->cc.media.dur_ms : 0.0f;
    copy_cstr(snap->control_center.media_title, sizeof(snap->control_center.media_title),
              st->cc.media.title, strlen(st->cc.media.title));
    copy_cstr(snap->control_center.media_artist, sizeof(snap->control_center.media_artist),
              st->cc.media.artist, strlen(st->cc.media.artist));

    // Look Editor, Calculator, Gallery, Weather, Welcome, Legacy palette
    snap->look_editor.preset_idx = st->look.current.active_preset;
    snap->look_editor.surface_mode = (uint8_t)snap->surface_mode;
    snap->look_editor.texture_idx = (uint8_t)(mat->texture_id >= 0 ? mat->texture_id : 0);
    snap->look_editor.blur_intensity = snap->glass_blur;
    snap->look_editor.can_undo = st->look.undo_avail > 0u;
    snap->look_editor.can_redo = st->look.redo_avail > 0u;

    copy_cstr(snap->calc.display, sizeof(snap->calc.display), st->calc.display, strlen(st->calc.display));
    snap->calc.pressed_key = -1;

    snap->gallery.zoom_level = st->gallery.zoom_level;
    snap->gallery.item_count = (uint16_t)(st->gallery.photo_count < GA_UI_MAX_GALLERY_ITEMS
                                          ? st->gallery.photo_count : GA_UI_MAX_GALLERY_ITEMS);

    if (st->weather.city_count > 0u && st->weather.active_city < st->weather.city_count) {
        const struct ga_weather_city *wc = &st->weather.cities[st->weather.active_city];
        copy_cstr(snap->weather.city, sizeof(snap->weather.city), wc->name, strlen(wc->name));
        snap->weather.current_temp = (int16_t)wc->current_temp_c;
        snap->weather.high_temp = (int16_t)wc->high_c;
        snap->weather.low_temp = (int16_t)wc->low_c;
        snap->weather.fahrenheit = st->weather.fahrenheit != 0u;
    }

    snap->welcome_page = st->settings.welcome_page;
    snap->legacy_palette_idx = (uint8_t)(app->legacy.palette >= 0 ? app->legacy.palette : 0);
    snap->context_menu.open = (st->screen == GA_SCREEN_SHORTCUT_MENU);
    snap->app_lock.open     = (st->screen == GA_SCREEN_APP_LOCK);
}

// Dispatches high-level input gestures into C23 launcher_state / legacy_workspace (ZERO alloc, ZERO JNI).
static void ga_app_dispatch_input_events(struct ga_app_runtime *app, int64_t now_ns) {
    struct ga_input_event evt;
    while (ga_input_poll_event(&app->input, &evt)) {
        struct ga_action act = {0};
        switch (evt.type) {
        case GA_EVT_SWIPE_LEFT:
            act.type = GA_ACT_SET_PAGE;
            act.arg0 = app->launcher.current_page + 1;
            (void)ga_launcher_handle_action(&app->launcher, &act, now_ns);
            break;
        case GA_EVT_SWIPE_RIGHT:
            act.type = GA_ACT_SET_PAGE;
            act.arg0 = app->launcher.current_page > 0 ? app->launcher.current_page - 1 : 0;
            (void)ga_launcher_handle_action(&app->launcher, &act, now_ns);
            break;
        case GA_EVT_SWIPE_DOWN:
            act.type = GA_ACT_NAVIGATE;
            act.arg0 = GA_SCREEN_SEARCH;
            (void)ga_launcher_handle_action(&app->launcher, &act, now_ns);
            break;
        case GA_EVT_SWIPE_UP:
            act.type = GA_ACT_NAVIGATE;
            act.arg0 = GA_SCREEN_LIBRARY;
            (void)ga_launcher_handle_action(&app->launcher, &act, now_ns);
            break;
        case GA_EVT_CONTROL_CENTER_PULL:
            act.type = GA_ACT_NAVIGATE;
            act.arg0 = GA_SCREEN_CONTROL_CENTER;
            (void)ga_launcher_handle_action(&app->launcher, &act, now_ns);
            break;
        case GA_EVT_LONG_PRESS:
            act.type = GA_ACT_TOGGLE_EDIT_MODE;
            act.arg0 = app->launcher.edit_mode ? 0 : 1;
            (void)ga_launcher_handle_action(&app->launcher, &act, now_ns);
            break;
        case GA_EVT_KEY_BACK:
            act.type = GA_ACT_BACK;
            (void)ga_launcher_handle_action(&app->launcher, &act, now_ns);
            break;
        case GA_EVT_KEY_HOME:
            act.type = GA_ACT_GO_HOME;
            (void)ga_launcher_handle_action(&app->launcher, &act, now_ns);
            break;
        default:
            break;
        }
        atomic_store_explicit(&app->needs_redraw, true, memory_order_release);
    }
}

// Single frame execution: strictly guarded with zero-alloc & zero-JNI hot-path guards.
static void ga_app_run_frame(struct ga_app_runtime *app, int64_t vsync_ns) {
    int64_t t0 = ga_now_monotonic_ns();

    // ---- HOT PATH BEGIN: ZERO malloc/free, ZERO JNI ----
    ga_hot_path_enter();
    ga_os_bridge_enter_hot_path();

    ga_pacing_begin_frame(&app->pacing, t0);

    ga_atrace_begin("GA_Input");
    (void)ga_input_drain_android_queue(&app->input);
    ga_input_tick(&app->input, vsync_ns);
    ga_app_dispatch_input_events(app, vsync_ns);
    ga_atrace_end();

    ga_atrace_begin("GA_Step");
    bool still_anim = ga_launcher_step_frame(&app->launcher, vsync_ns);
    ga_atrace_end();

    ga_atrace_begin("GA_BuildUI");
    ga_app_populate_snapshot(app, vsync_ns);
    ga_ui_build_draw_list(&app->ui_snap, &app->draw_list);
    ga_atrace_end();

    ga_atrace_begin("GA_Render");
    if (app->gfx.surface_valid && ga_gfx_begin_frame(&app->gfx)) {
        ga_gfx_submit_quads(&app->gfx, &app->draw_list, &app->atlas);
        (void)ga_gfx_end_frame(&app->gfx, &app->draw_list, &app->atlas);
    }
    ga_atrace_end();

    int64_t t1 = ga_now_monotonic_ns();
    ga_pacing_end_frame(&app->pacing, t1);
    ga_telemetry_record_frame_ns(&app->launcher.telemetry, (uint64_t)(t1 > t0 ? t1 - t0 : 1));

    ga_os_bridge_leave_hot_path();
    ga_hot_path_exit();
    // ---- HOT PATH END ----

    // OFF HOT PATH ONLY: drain OS->C23 events & flush queued C23->OS commands
    if (ga_os_bridge_is_bound()) {
        (void)ga_launcher_process_ipc(&app->launcher, t1);
        if (ga_ring_pending_c23(&app->ipc) > 0u) {
            (void)ga_os_bridge_flush_commands();
        }
    }

    if (still_anim) {
        atomic_store_explicit(&app->needs_redraw, true, memory_order_release);
    }
}

static bool ga_app_init_core(struct ga_app_runtime *app, const char *files_dir, const char *cache_dir,
                             bool standalone_legacy, bool force_sw) {
    memset(app, 0, sizeof(*app));
    pthread_mutex_init(&app->lock, nullptr);
    atomic_init(&app->running, true);
    atomic_init(&app->focused, true);
    atomic_init(&app->window_ready, false);
    atomic_init(&app->needs_redraw, true);
    atomic_init(&app->standalone_legacy, standalone_legacy);

    app->surface_w = 1080u;
    app->surface_h = 2340u;
    app->density   = 2.75f;

    ga_compat_init(&app->compat);
    ga_simd_init();
    ga_atrace_init(true);
    if (!ga_arena_init(&app->frame_arena, TUNED_ARENA_SLAB_BYTES)) return false;

    if (ga_os_bridge_is_bound()) {
        ga_hot_path_bind_shm(ga_os_bridge_shm());
        (void)ga_ring_init(&app->ipc, ga_os_bridge_shm(), GA_IPC_TOTAL_BYTES,
                           GA_IPC_RING_CAP, GA_IPC_BULK_BYTES, false);
    }

    if (!ga_launcher_init(&app->launcher, ga_os_bridge_is_bound() ? &app->ipc : nullptr)) {
        return false;
    }
    if (standalone_legacy) {
        app->launcher.settings.legacy_home_enabled = 1u;
        app->launcher.screen = GA_SCREEN_LEGACY_HOME;
    }

    ga_legacy_init(&app->legacy, (int32_t)app->surface_w, (int32_t)app->surface_h,
                   app->density, 256, app->compat.api_level);

    if (files_dir && files_dir[0] != '\0') {
        snprintf(app->persist_path, sizeof(app->persist_path), "%s/glassyass_state.bin", files_dir);
        (void)ga_persist_load(&app->launcher, app->persist_path);
    }
    if (cache_dir && cache_dir[0] != '\0') {
        snprintf(app->atlas_cache_path, sizeof(app->atlas_cache_path), "%s/glassyass_atlas.bin", cache_dir);
    }

    (void)ga_gfx_init(&app->gfx, nullptr, app->surface_w, app->surface_h,
                      cache_dir ? cache_dir : "", force_sw);
    enum ga_tex_format fmt = ga_gfx_choose_atlas_format(&app->gfx.caps);
    bool atlas_loaded = (app->atlas_cache_path[0] != '\0')
        && ga_atlas_load_cache_mmap(&app->atlas, app->atlas_cache_path, 0x47415631ULL, true);
    if (!atlas_loaded) {
        (void)ga_atlas_init(&app->atlas, TUNED_ATLAS_DIM, fmt, 0x47415631ULL, true);
    }

    (void)ga_input_init(&app->input, (int32_t)app->surface_w, (int32_t)app->surface_h, app->density);
    (void)ga_pacing_init(&app->pacing, 120u, nullptr, 0u);
    return true;
}

static void ga_app_shutdown_core(struct ga_app_runtime *app) {
    if (app->persist_path[0] != '\0') {
        (void)ga_persist_save_atomic(&app->launcher, app->persist_path);
    }
    if (app->atlas_cache_path[0] != '\0') {
        (void)ga_atlas_save_cache(&app->atlas, app->atlas_cache_path);
    }
    (void)ga_gfx_save_pipeline_cache(&app->gfx);
    ga_pacing_destroy(&app->pacing);
    ga_input_destroy(&app->input);
    ga_gfx_destroy(&app->gfx);
    ga_atlas_destroy(&app->atlas);
    ga_launcher_destroy(&app->launcher);
    ga_arena_destroy(&app->frame_arena);
    ga_compat_shutdown(&app->compat);
    pthread_mutex_destroy(&app->lock);
}

#ifdef __ANDROID__
static void *ga_render_thread_main(void *arg) {
    struct ga_app_runtime *app = (struct ga_app_runtime *)arg;
    (void)ga_pacing_configure_thread(GA_THREAD_RENDER);

    int32_t tid = (int32_t)syscall(SYS_gettid);
    ga_pacing_destroy(&app->pacing);
    (void)ga_pacing_init(&app->pacing, 120u, &tid, 1u);

    ALooper *looper = ALooper_prepare(ALOOPER_PREPARE_ALLOW_NON_CALLBACKS);

    // Kick off initial cold app catalog scan via OS bridge (off hot path)
    if (ga_os_bridge_is_bound()) {
        (void)ga_os_bridge_push_cmd(GA_CMD_SCAN_APPS, 0u, 0u, 0u, nullptr, 0u);
        (void)ga_os_bridge_flush_commands();
    }

    while (atomic_load_explicit(&app->running, memory_order_acquire)) {
        pthread_mutex_lock(&app->lock);
        if (app->pending_window != nullptr) {
            ANativeWindow *win = (ANativeWindow *)app->pending_window;
            app->pending_window = nullptr;
            uint32_t w = (uint32_t)ANativeWindow_getWidth(win);
            uint32_t h = (uint32_t)ANativeWindow_getHeight(win);
            if (w > 0u && h > 0u) {
                app->surface_w = w;
                app->surface_h = h;
                (void)ga_gfx_on_window_created(&app->gfx, win, w, h);
                atomic_store_explicit(&app->window_ready, true, memory_order_release);
                atomic_store_explicit(&app->needs_redraw, true, memory_order_release);
            }
        }
        if (app->pending_input_queue != nullptr) {
            ga_input_attach_android_queue(&app->input, app->pending_input_queue, looper);
            app->pending_input_queue = nullptr;
        }
        pthread_mutex_unlock(&app->lock);

        int timeout_ms = atomic_load_explicit(&app->needs_redraw, memory_order_acquire) ? 0 : 16;
        ALooper_pollOnce(timeout_ms, nullptr, nullptr, nullptr);

        if (atomic_load_explicit(&app->window_ready, memory_order_acquire)
            && atomic_exchange_explicit(&app->needs_redraw, false, memory_order_acq_rel)) {
            int64_t now_ns = ga_now_monotonic_ns();
            ga_pacing_on_vsync(&app->pacing, now_ns);
            ga_app_run_frame(app, now_ns);
        }
    }
    return nullptr;
}

static void on_start(ANativeActivity *act) {
    struct ga_app_runtime *app = (struct ga_app_runtime *)act->instance;
    if (app) atomic_store_explicit(&app->needs_redraw, true, memory_order_release);
}

static void on_resume(ANativeActivity *act) {
    struct ga_app_runtime *app = (struct ga_app_runtime *)act->instance;
    if (app) {
        ga_arena_activate(&app->frame_arena);
        ga_atlas_advise_cache(&app->atlas, true);
        atomic_store_explicit(&app->needs_redraw, true, memory_order_release);
    }
}

static void on_pause(ANativeActivity *act) {
    struct ga_app_runtime *app = (struct ga_app_runtime *)act->instance;
    if (app) {
        if (app->persist_path[0] != '\0') (void)ga_persist_save_atomic(&app->launcher, app->persist_path);
        (void)ga_gfx_save_pipeline_cache(&app->gfx);
    }
}

static void on_stop(ANativeActivity *act) {
    struct ga_app_runtime *app = (struct ga_app_runtime *)act->instance;
    if (app) {
        ga_arena_trim(&app->frame_arena);
        ga_atlas_advise_cache(&app->atlas, false);
    }
}

static void on_low_memory(ANativeActivity *act) {
    struct ga_app_runtime *app = (struct ga_app_runtime *)act->instance;
    if (app) {
        ga_arena_trim(&app->frame_arena);
        ga_atlas_advise_cache(&app->atlas, false);
        ga_legacy_trim(&app->legacy);
    }
}

static void on_window_focus_changed(ANativeActivity *act, int focused) {
    struct ga_app_runtime *app = (struct ga_app_runtime *)act->instance;
    if (app) {
        atomic_store_explicit(&app->focused, focused != 0, memory_order_release);
        if (focused) atomic_store_explicit(&app->needs_redraw, true, memory_order_release);
    }
}

static void on_native_window_created(ANativeActivity *act, ANativeWindow *window) {
    struct ga_app_runtime *app = (struct ga_app_runtime *)act->instance;
    if (!app) return;
    pthread_mutex_lock(&app->lock);
    app->pending_window = window;
    pthread_mutex_unlock(&app->lock);
    ga_input_wake(&app->input);
}

static void on_native_window_resized(ANativeActivity *act, ANativeWindow *window) {
    struct ga_app_runtime *app = (struct ga_app_runtime *)act->instance;
    if (!app || !window) return;
    uint32_t w = (uint32_t)ANativeWindow_getWidth(window);
    uint32_t h = (uint32_t)ANativeWindow_getHeight(window);
    if (w > 0u && h > 0u) {
        pthread_mutex_lock(&app->lock);
        app->surface_w = w;
        app->surface_h = h;
        (void)ga_gfx_on_window_resized(&app->gfx, w, h);
        pthread_mutex_unlock(&app->lock);
        atomic_store_explicit(&app->needs_redraw, true, memory_order_release);
    }
}

static void on_native_window_redraw(ANativeActivity *act, ANativeWindow *window) {
    (void)window;
    struct ga_app_runtime *app = (struct ga_app_runtime *)act->instance;
    if (app) atomic_store_explicit(&app->needs_redraw, true, memory_order_release);
}

static void on_native_window_destroyed(ANativeActivity *act, ANativeWindow *window) {
    (void)window;
    struct ga_app_runtime *app = (struct ga_app_runtime *)act->instance;
    if (!app) return;
    atomic_store_explicit(&app->window_ready, false, memory_order_release);
    pthread_mutex_lock(&app->lock);
    ga_gfx_on_window_destroyed(&app->gfx);
    pthread_mutex_unlock(&app->lock);
}

static void on_input_queue_created(ANativeActivity *act, AInputQueue *queue) {
    struct ga_app_runtime *app = (struct ga_app_runtime *)act->instance;
    if (!app) return;
    pthread_mutex_lock(&app->lock);
    app->pending_input_queue = queue;
    pthread_mutex_unlock(&app->lock);
    ga_input_wake(&app->input);
}

static void on_input_queue_destroyed(ANativeActivity *act, AInputQueue *queue) {
    struct ga_app_runtime *app = (struct ga_app_runtime *)act->instance;
    if (!app) return;
    pthread_mutex_lock(&app->lock);
    ga_input_detach_android_queue(&app->input, queue);
    pthread_mutex_unlock(&app->lock);
}

static void on_content_rect_changed(ANativeActivity *act, const ARect *rect) {
    struct ga_app_runtime *app = (struct ga_app_runtime *)act->instance;
    if (!app || !rect) return;
    struct ga_insets_payload ins = app->launcher.insets;
    ins.left = rect->left;
    ins.top  = rect->top;
    if ((int32_t)app->surface_w > rect->right)  ins.right  = (int32_t)app->surface_w - rect->right;
    if ((int32_t)app->surface_h > rect->bottom) ins.bottom = (int32_t)app->surface_h - rect->bottom;
    app->launcher.insets = ins;
    ga_insets_apply(&app->input, &ins);
    atomic_store_explicit(&app->needs_redraw, true, memory_order_release);
}

static void on_configuration_changed(ANativeActivity *act) {
    struct ga_app_runtime *app = (struct ga_app_runtime *)act->instance;
    if (!app || !act->assetManager) return;
    AConfiguration *cfg = AConfiguration_new();
    if (cfg) {
        AConfiguration_fromAssetManager(cfg, act->assetManager);
        int32_t dpi = AConfiguration_getDensity(cfg);
        if (dpi > 0 && dpi < 2000) app->density = (float)dpi / 160.0f;
        AConfiguration_delete(cfg);
    }
    atomic_store_explicit(&app->needs_redraw, true, memory_order_release);
}

static void on_destroy(ANativeActivity *act) {
    struct ga_app_runtime *app = (struct ga_app_runtime *)act->instance;
    if (!app) return;
    atomic_store_explicit(&app->running, false, memory_order_release);
    ga_input_wake(&app->input);
    (void)pthread_join(app->thread, nullptr);
    ga_app_shutdown_core(app);
    free(app);
    act->instance = nullptr;
}

__attribute__((visibility("default")))
void ANativeActivity_onCreate(ANativeActivity *activity, void *savedState, size_t savedStateSize) {
    (void)savedState;
    (void)savedStateSize;
    struct ga_app_runtime *app = (struct ga_app_runtime *)calloc(1u, sizeof(*app));
    if (!app) return;

#ifdef GLASSYASS_STANDALONE_LEGACY
    bool standalone = true;
#else
    bool standalone = false;
#endif
    const char *files_dir = ga_os_bridge_files_dir()[0] ? ga_os_bridge_files_dir() : activity->internalDataPath;
    const char *cache_dir = ga_os_bridge_cache_dir()[0] ? ga_os_bridge_cache_dir() : activity->internalDataPath;
    if (!ga_app_init_core(app, files_dir, cache_dir, standalone, false)) {
        free(app);
        return;
    }

    activity->instance = app;
    activity->callbacks->onStart                  = on_start;
    activity->callbacks->onResume                 = on_resume;
    activity->callbacks->onPause                  = on_pause;
    activity->callbacks->onStop                   = on_stop;
    activity->callbacks->onDestroy                = on_destroy;
    activity->callbacks->onWindowFocusChanged     = on_window_focus_changed;
    activity->callbacks->onNativeWindowCreated    = on_native_window_created;
    activity->callbacks->onNativeWindowResized    = on_native_window_resized;
    activity->callbacks->onNativeWindowRedrawNeeded = on_native_window_redraw;
    activity->callbacks->onNativeWindowDestroyed  = on_native_window_destroyed;
    activity->callbacks->onInputQueueCreated      = on_input_queue_created;
    activity->callbacks->onInputQueueDestroyed    = on_input_queue_destroyed;
    activity->callbacks->onContentRectChanged     = on_content_rect_changed;
    activity->callbacks->onConfigurationChanged   = on_configuration_changed;
    activity->callbacks->onLowMemory              = on_low_memory;

    (void)pthread_create(&app->thread, nullptr, ga_render_thread_main, app);
}
#else
// Host end-to-end integration verifier (exercises the complete native engine without Android runtime).
bool ga_app_host_integration_verify(bool standalone_legacy, uint32_t frames,
                                    uint64_t *out_alloc_violations,
                                    uint64_t *out_jni_violations,
                                    double *out_frame_p99_ms) {
    uint8_t *shm_buf = (uint8_t *)calloc(1u, GA_IPC_TOTAL_BYTES);
    struct ga_app_runtime *app = (struct ga_app_runtime *)calloc(1u, sizeof(*app));
    if (!shm_buf || !app) {
        free(shm_buf);
        free(app);
        return false;
    }
    if (!ga_os_bridge_bind_host_mock(shm_buf, GA_IPC_TOTAL_BYTES, "/tmp", "/tmp", nullptr, nullptr)) {
        free(shm_buf);
        free(app);
        return false;
    }
    if (!ga_app_init_core(app, "/tmp", "/tmp", standalone_legacy, true)) {
        ga_os_bridge_unbind();
        free(shm_buf);
        free(app);
        return false;
    }
    // Seed 64 synthetic apps via OS->C23 bulk IPC batch
    struct ga_app_wire_record *recs = (struct ga_app_wire_record *)ga_os_bridge_bulk();
    for (uint32_t i = 0u; i < 64u; ++i) {
        memset(&recs[i], 0, sizeof(recs[i]));
        recs[i].app_id = 0x1000ULL + i;
        recs[i].revision = 1u;
        recs[i].flags = (i % 7u == 0u) ? (1u << 2) : 0u; // work profile badges
        recs[i].badge_count = (i % 5u == 0u) ? 3u : 0u;
        snprintf(recs[i].component, sizeof(recs[i].component), "org.app.%u/.Main", i);
        snprintf(recs[i].label, sizeof(recs[i].label), "App %u", i);
    }
    uint32_t batch_count = 64u;
    (void)ga_os_bridge_push_os_event(GA_MSG_CATALOG_BATCH, 0u, 0u,
                                     (uint32_t)(batch_count * sizeof(recs[0])),
                                     &batch_count, sizeof(batch_count));
    (void)ga_launcher_process_ipc(&app->launcher, ga_now_monotonic_ns());

    ga_hot_path_reset_violations();
    app->gfx.surface_valid = true;

    for (uint32_t f = 0u; f < frames; ++f) {
        int64_t ts = ga_now_monotonic_ns();
        if (f == 2u) {
            ga_input_feed_touch(&app->input, GA_TOUCH_DOWN, 0, 800.0f, 1200.0f, 12.0f, 12.0f, ts);
            ga_input_feed_touch(&app->input, GA_TOUCH_MOVE, 0, 300.0f, 1205.0f, 12.0f, 12.0f, ts + 8000000);
            ga_input_feed_touch(&app->input, GA_TOUCH_UP,   0, 260.0f, 1205.0f, 12.0f, 12.0f, ts + 16000000);
        }
        ga_app_run_frame(app, ts);
    }

    struct ga_percentiles fp = ga_hist_percentiles(&app->launcher.telemetry.frame_ns);
    if (out_alloc_violations) *out_alloc_violations = ga_hot_path_alloc_violations();
    if (out_jni_violations)   *out_jni_violations   = atomic_load(&ga_os_bridge_shm()->hot_path_jni_violations);
    if (out_frame_p99_ms)     *out_frame_p99_ms     = (double)fp.p99 / 1e6;

    ga_app_shutdown_core(app);
    ga_os_bridge_unbind();
    free(app);
    free(shm_buf);
    return true;
}
#endif
