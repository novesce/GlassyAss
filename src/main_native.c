// SPDX-License-Identifier: GPL-3.0-only
// Pure C23 NativeActivity Entry Point & Real-Time Event Loop for GlassyAss Launcher.
// Zero malloc/free and zero JNI calls on active render/scroll/input hot paths.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "../shim/os_bridge_jni.h"
#include "core/arena.h"
#include "core/atrace.h"
#include "core/catalog_soa.h"
#include "core/fuzzy_search.h"
#include "core/ipc_protocol.h"
#include "core/launcher_state.h"
#include "core/persistence.h"
#include "core/physics.h"
#include "gfx/atlas_packer.h"
#include "gfx/ui_renderer.h"
#include "gfx/vulkan_renderer.h"
#include "input/input_engine.h"
#include "input/pacing.h"
#include "legacy/legacy_compat.h"
#include "legacy/legacy_workspace.h"
#include "simd/simd_dispatch.h"
#include "simd/simd_kernels.h"

#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#ifdef __ANDROID__
#include <android/input.h>
#include <android/keycodes.h>
#include <android/log.h>
#include <android/looper.h>
#include <android/native_activity.h>
#include <android/native_window.h>

#if defined(__i386__)
extern void __stack_chk_fail(void) __attribute__((noreturn));
__attribute__((visibility("hidden"), used, noreturn))
void __stack_chk_fail_local(void) {
    __stack_chk_fail();
}
#endif

#define GA_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "GlassyAssC23", __VA_ARGS__)
#define GA_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "GlassyAssC23", __VA_ARGS__)
#else
#define GA_LOGI(...) ((void)0)
#define GA_LOGE(...) ((void)0)
#endif

static uint64_t ga_now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

#ifdef __ANDROID__
struct ga_app_runtime {
    ANativeActivity           *activity;
    pthread_t                  thread;
    pthread_mutex_t            lock;
    bool                       running;
    bool                       destroyed;
    bool                       focused;
    bool                       window_dirty;
    bool                       needs_redraw;
    ANativeWindow             *pending_window;
    ANativeWindow             *active_window;
    AInputQueue               *pending_input;
    AInputQueue               *active_input;
    ALooper                   *looper;

    // Subsystems (cold-initialized once)
    struct ga_launcher_state   state;
    struct ga_legacy_state     legacy;
    struct ga_scene_engine     scene;
    struct ga_gfx_renderer     gfx;
    struct ga_input_engine     input;

    // Touch gesture tracking
    bool                       touch_down;
    bool                       touch_dragging;
    float                      down_x, down_y;
    float                      last_x, last_y;
    uint64_t                   down_ns;
    int32_t                    active_slider; // -1=none, 0=brightness, 1=volume
    float                      slider_y0, slider_h;

    uint32_t                   icon_fetch_cursor;
    uint64_t                   last_frame_ns;
};

static struct ga_app_runtime *g_app = nullptr;

static void send_cmd_str(uint16_t cmd, const char *s) {
    char payload[192];
    memset(payload, 0, sizeof(payload));
    if (s) snprintf(payload, sizeof(payload), "%s", s);
    (void)ga_os_bridge_push_cmd(cmd, 0u, 0u, 0u, payload, sizeof(payload));
}

static void send_cmd_i32(uint16_t cmd, int32_t v) {
    (void)ga_os_bridge_push_cmd(cmd, 0u, 0u, 0u, &v, sizeof(v));
}

static void send_cmd_f32(uint16_t cmd, float v) {
    (void)ga_os_bridge_push_cmd(cmd, 0u, 0u, 0u, &v, sizeof(v));
}

static void queue_missing_icons(struct ga_app_runtime *app) {
    if (!app || app->scene.item_count <= 0) return;
    int32_t edge = (int32_t)(app->scene.native_home.g.icon > 24.0f ? app->scene.native_home.g.icon : 64.0f);
    if (edge < 48) edge = 48;
    if (edge > 128) edge = 128;

    uint32_t sent = 0u;
    for (int i = 0; i < app->scene.item_count && sent < 16u; i++) {
        struct ga_home_item *it = &app->scene.items[i];
        if (it->is_folder || !it->icon_spec[0]) continue;
        // Skip setting_icon items already synthesized natively unless whitesur is enabled
        if (strncmp(it->icon_spec, "setting:", 8) == 0) continue;

        bool already = false;
        for (uint32_t s = 0u; s < GA_UI_MAX_ICONS; s++) {
            if (app->scene.icons[s].app_id == it->app_id && (app->scene.icons[s].valid || app->scene.icons[s].requested)) {
                // Allow upgrading built-in fallback setting icon to WhiteSur WebP once
                if (!app->scene.icons[s].requested && strncmp(it->icon_spec, "ws", 2) == 0 && it->mini_id > 0) {
                    app->scene.icons[s].requested = 1u;
                    already = false;
                } else {
                    already = true;
                }
                break;
            }
        }
        if (already) continue;

        // Reserve requested flag
        for (uint32_t s = 0u; s < GA_UI_MAX_ICONS; s++) {
            if (!app->scene.icons[s].valid && !app->scene.icons[s].requested) {
                app->scene.icons[s].app_id = it->app_id;
                app->scene.icons[s].requested = 1u;
                break;
            }
        }

        uint8_t payload[256];
        memset(payload, 0, sizeof(payload));
        memcpy(payload + 0, &it->app_id, 8);
        memcpy(payload + 8, &edge, 4);
        snprintf((char *)(payload + 16), 120, "%s", it->icon_spec);
        snprintf((char *)(payload + 136), 120, "%s", it->mini_id == 0 ? it->component : "");
        if (ga_os_bridge_push_cmd(GA_CMD_FETCH_ICON_SPEC, 0u, 0u, 0u, payload, sizeof(payload))) {
            sent++;
        } else {
            break;
        }
    }
}

static void launch_home_item(struct ga_app_runtime *app, int16_t slot) {
    if (!app || slot < 0 || slot >= app->scene.item_count) return;
    const struct ga_home_item *it = &app->scene.items[slot];
    if (it->is_folder) {
        app->scene.open_folder_item = slot;
        app->state.screen = GA_SCREEN_FOLDER;
        app->needs_redraw = true;
        return;
    }
    if (it->mini_id > 0) {
        switch (it->mini_id) {
        case 1: app->state.screen = GA_SCREEN_SETTINGS; break;
        case 2: app->state.screen = GA_SCREEN_WEATHER; break;
        case 3: app->state.screen = GA_SCREEN_GALLERY; break;
        case 4: app->state.screen = GA_SCREEN_CALCULATOR; break;
        case 5: app->state.screen = GA_SCREEN_SETTINGS; break;
        case 6: app->state.screen = GA_SCREEN_APP_LOCK; break;
        case 7: app->state.screen = GA_SCREEN_LIBRARY; app->scene.lib_expanded_cat = -1; break;
        case 8: app->state.screen = GA_SCREEN_CONTROL_CENTER; break;
        case 9: app->state.screen = GA_SCREEN_LIBRARY; app->scene.lib_expanded_cat = -1; break;
        default: break;
        }
        app->needs_redraw = true;
        return;
    }
    if (it->component[0]) {
        send_cmd_str(GA_CMD_LAUNCH_APP, it->component);
    }
}

static void handle_tap_hit(struct ga_app_runtime *app, const struct ga_hit_box *hb) {
    if (!app || !hb) return;
    switch (hb->kind) {
    case GA_HIT_WELCOME_SKIP:
        app->state.settings.welcome_completed = 1u;
        app->state.screen = GA_SCREEN_HOME;
        app->needs_redraw = true;
        break;
    case GA_HIT_WELCOME_NEXT:
        if (app->state.settings.welcome_page + 1u < GA_WELCOME_PAGES) {
            app->state.settings.welcome_page++;
        } else {
            app->state.settings.welcome_completed = 1u;
            app->state.screen = GA_SCREEN_HOME;
        }
        app->needs_redraw = true;
        break;
    case GA_HIT_HOME_CC_HANDLE:
    case GA_HIT_OPEN_CC:
        app->state.screen = GA_SCREEN_CONTROL_CENTER;
        app->needs_redraw = true;
        break;
    case GA_HIT_OPEN_SEARCH:
        app->state.screen = GA_SCREEN_SEARCH;
        app->state.search_query[0] = '\0';
        send_cmd_i32(GA_CMD_SET_IME, 1);
        app->needs_redraw = true;
        break;
    case GA_HIT_OPEN_LIBRARY:
        app->state.screen = GA_SCREEN_LIBRARY;
        app->scene.lib_expanded_cat = -1;
        app->needs_redraw = true;
        break;
    case GA_HIT_OPEN_SETTINGS:
        app->state.screen = GA_SCREEN_SETTINGS;
        app->needs_redraw = true;
        break;
    case GA_HIT_BACK_HOME:
        if (app->state.screen == GA_SCREEN_SEARCH) {
            send_cmd_i32(GA_CMD_SET_IME, 0);
        }
        if (app->state.screen == GA_SCREEN_LIBRARY && app->scene.lib_expanded_cat >= 0) {
            app->scene.lib_expanded_cat = -1;
        } else {
            app->state.screen = GA_SCREEN_HOME;
        }
        app->needs_redraw = true;
        break;
    case GA_HIT_SEARCH_CLEAR:
        app->state.search_query[0] = '\0';
        app->needs_redraw = true;
        break;
    case GA_HIT_SEARCH_BAR:
        send_cmd_i32(GA_CMD_SET_IME, 1);
        break;
    case GA_HIT_APP_LAUNCH:
        if (app->state.screen == GA_SCREEN_SEARCH) send_cmd_i32(GA_CMD_SET_IME, 0);
        launch_home_item(app, hb->arg0);
        break;
    case GA_HIT_FOLDER_OPEN:
        app->scene.open_folder_item = hb->arg0;
        app->state.screen = GA_SCREEN_FOLDER;
        app->needs_redraw = true;
        break;
    case GA_HIT_LIB_CATEGORY:
        app->scene.lib_expanded_cat = hb->arg0;
        app->needs_redraw = true;
        break;
    case GA_HIT_CLOCK_WIDGET:
        // Launch first clock app if installed
        for (int i = 0; i < app->scene.item_count; i++) {
            if (strstr(app->scene.items[i].component, "deskclock") || strstr(app->scene.items[i].component, "clock")) {
                launch_home_item(app, (int16_t)i);
                break;
            }
        }
        break;
    case GA_HIT_MONTH_WIDGET:
        for (int i = 0; i < app->scene.item_count; i++) {
            if (strstr(app->scene.items[i].component, "calendar")) {
                launch_home_item(app, (int16_t)i);
                break;
            }
        }
        break;
    case GA_HIT_CC_TOGGLE:
        if (hb->arg0 == 0) send_cmd_str(GA_CMD_OPEN_SETTINGS, "android.settings.AIRPLANE_MODE_SETTINGS");
        else if (hb->arg0 == 1) send_cmd_str(GA_CMD_OPEN_SETTINGS, "android.settings.DATA_ROAMING_SETTINGS");
        else if (hb->arg0 == 2) {
            app->state.cc.wifi = !app->state.cc.wifi;
            send_cmd_str(GA_CMD_OPEN_SETTINGS, "android.settings.WIFI_SETTINGS");
        } else if (hb->arg0 == 3) send_cmd_str(GA_CMD_OPEN_SETTINGS, "android.settings.BLUETOOTH_SETTINGS");
        else if (hb->arg0 == 4) {
            app->state.cc.auto_rotate = !app->state.cc.auto_rotate;
            send_cmd_i32(GA_CMD_SET_ROTATION, app->state.cc.auto_rotate ? 1 : 0);
        } else if (hb->arg0 == 5) {
            app->state.cc.silent_mode = !app->state.cc.silent_mode;
            send_cmd_i32(GA_CMD_SET_SILENT, app->state.cc.silent_mode ? 1 : 0);
        } else if (hb->arg0 == 6) {
            app->scene.cc_timeout_sec = control_timeout(app->scene.cc_timeout_sec);
            send_cmd_i32(GA_CMD_SET_TIMEOUT, app->scene.cc_timeout_sec * 1000);
        }
        app->needs_redraw = true;
        break;
    case GA_HIT_CC_MEDIA:
        if (hb->arg0 == 0) send_cmd_i32(GA_CMD_MEDIA_KEY, AKEYCODE_MEDIA_PREVIOUS);
        else if (hb->arg0 == 1) send_cmd_i32(GA_CMD_MEDIA_KEY, AKEYCODE_MEDIA_PLAY_PAUSE);
        else if (hb->arg0 == 2) send_cmd_i32(GA_CMD_MEDIA_KEY, AKEYCODE_MEDIA_NEXT);
        app->needs_redraw = true;
        break;
    case GA_HIT_CC_SHORTCUT:
        switch (hb->arg0) {
        case 0: app->state.cc.torch = !app->state.cc.torch; send_cmd_i32(GA_CMD_TOGGLE_TORCH, app->state.cc.torch); break;
        case 1: send_cmd_str(GA_CMD_OPEN_SETTINGS, "android.settings.DATE_SETTINGS"); break;
        case 2: app->state.screen = GA_SCREEN_CALCULATOR; break;
        case 3: send_cmd_i32(GA_CMD_SCAN_QR, 0); break;
        case 4: app->state.screen = GA_SCREEN_GALLERY; break;
        case 5: app->state.screen = GA_SCREEN_WEATHER; break;
        case 6: app->state.screen = GA_SCREEN_SETTINGS; break;
        case 7: app->state.screen = GA_SCREEN_SETTINGS; break;
        case 8: app->state.screen = GA_SCREEN_HOME; break;
        default: break;
        }
        app->needs_redraw = true;
        break;
    case GA_HIT_CALC_KEY:
        (void)calculator_press(&app->scene.calc, (int)hb->arg0);
        app->needs_redraw = true;
        break;
    case GA_HIT_WEATHER_UNIT:
        app->state.weather.fahrenheit = !app->state.weather.fahrenheit;
        app->needs_redraw = true;
        break;
    case GA_HIT_SETTINGS_ITEM:
        if (hb->arg0 >= 100 && hb->arg0 < 105) {
            app->state.look.current.active_preset = (uint8_t)(hb->arg0 - 100);
            app->scene.scene_baked = false;
        } else if (hb->arg0 >= 200 && hb->arg0 < 206) {
            prefs_edit(&app->scene.glass_prefs, PREFS_RECIPE, 0, hb->arg0 - 200);
            struct prefs_material mat = prefs_material(&app->scene.glass_prefs);
            memcpy(app->scene.optics, mat.blurred, sizeof(app->scene.optics));
            for (int k = 0; k < PREFS_OPTICS; k++) app->state.settings.optics[k] = app->scene.optics[k];
            app->scene.scene_baked = false;
        } else if (hb->arg0 == 1) {
            app->state.settings.icon_pack_mode =
                (app->state.settings.icon_pack_mode == GA_ICON_PACK_WHITESUR) ? GA_ICON_PACK_SYSTEM : GA_ICON_PACK_WHITESUR;
            app->scene.workspace_dirty = true;
        } else if (hb->arg0 == 2) {
            app->state.settings.hide_labels = !app->state.settings.hide_labels;
            app->scene.scene_baked = false;
        } else if (hb->arg0 == 3) {
            bool on = (app->state.widgets.slots[0].kind == GA_WIDGET_NONE);
            app->state.widgets.slots[0].kind = on ? GA_WIDGET_CLOCK : GA_WIDGET_NONE;
            app->state.widgets.slots[1].kind = on ? GA_WIDGET_CALENDAR : GA_WIDGET_NONE;
            app->scene.scene_baked = false;
        } else if (hb->arg0 == 4) {
            app->state.settings.grid_cols = app->state.settings.grid_cols == 4 ? 5 : (app->state.settings.grid_cols == 5 ? 6 : 4);
            app->scene.scene_baked = false;
            app->scene.workspace_dirty = true;
        } else if (hb->arg0 == 5) {
            app->state.screen = GA_SCREEN_LEGACY_HOME;
        } else if (hb->arg0 == 6) {
            send_cmd_i32(GA_CMD_SET_DEFAULT_HOME, 0);
        } else if (hb->arg0 == 7) {
            send_cmd_i32(GA_CMD_CHECK_UPDATE, 0);
        } else if (hb->arg0 == 8) {
            app->state.settings.welcome_page = 0u;
            app->state.settings.welcome_completed = 0u;
            app->state.screen = GA_SCREEN_WELCOME;
        } else if (hb->arg0 == 9) {
            app->state.settings.render_mode = (uint8_t)((app->state.settings.render_mode + 1u) % 5u);
            app->scene.scene_baked = false;
        }
        app->needs_redraw = true;
        break;
    case GA_HIT_GALLERY_ZOOM:
        app->state.gallery.zoom_level = (uint8_t)((app->state.gallery.zoom_level + 1u) % 3u);
        app->needs_redraw = true;
        break;
    case GA_HIT_APPLOCK_TOGGLE:
        if (hb->arg0 >= 0 && hb->arg0 < app->scene.item_count) {
            (void)ga_catalog_toggle_locked(&app->state.catalog, app->scene.items[hb->arg0].app_id);
            app->needs_redraw = true;
        }
        break;
    case GA_HIT_LEGACY_EXIT:
        app->state.screen = GA_SCREEN_HOME;
        app->needs_redraw = true;
        break;
    case GA_HIT_LEGACY_PALETTE:
        app->legacy.palette = (app->legacy.palette + 1) % (int32_t)GA_LEGACY_PALETTE_COUNT;
        app->needs_redraw = true;
        break;
    default:
        break;
    }
}

static void handle_motion(struct ga_app_runtime *app, AInputEvent *ev) {
    int32_t action = AMotionEvent_getAction(ev) & AMOTION_EVENT_ACTION_MASK;
    float x = AMotionEvent_getX(ev, 0);
    float y = AMotionEvent_getY(ev, 0);
    uint64_t now_ns = ga_now_ns();
    float slop = 10.0f * app->scene.density;

    if (action == AMOTION_EVENT_ACTION_DOWN) {
        app->touch_down = true;
        app->touch_dragging = false;
        app->down_x = app->last_x = x;
        app->down_y = app->last_y = y;
        app->down_ns = now_ns;
        app->active_slider = -1;

        if (app->state.screen == GA_SCREEN_CONTROL_CENTER) {
            const struct ga_hit_box *hb = ga_scene_hit_test(&app->scene, x, y);
            if (hb && hb->kind == GA_HIT_CC_SLIDER) {
                app->active_slider = hb->arg0;
                app->slider_y0 = hb->y;
                app->slider_h = hb->h > 1.0f ? hb->h : 100.0f;
                float frac = 1.0f - (y - app->slider_y0) / app->slider_h;
                if (frac < 0.05f) frac = 0.05f;
                if (frac > 1.0f) frac = 1.0f;
                if (app->active_slider == 0) app->state.cc.brightness = frac;
                else app->state.cc.volume = frac;
                app->needs_redraw = true;
                return;
            }
        }
        if (app->state.screen == GA_SCREEN_HOME) {
            (void)input(&app->scene.native_home, DOWN, x, y, (int64_t)(now_ns / 1000000ULL));
        }
    } else if (action == AMOTION_EVENT_ACTION_MOVE && app->touch_down) {
        float dx = x - app->down_x;
        float dy = y - app->down_y;
        if (fabsf(dx) > slop || fabsf(dy) > slop) app->touch_dragging = true;
        app->last_x = x;
        app->last_y = y;

        if (app->active_slider >= 0 && app->state.screen == GA_SCREEN_CONTROL_CENTER) {
            float frac = 1.0f - (y - app->slider_y0) / app->slider_h;
            if (frac < 0.05f) frac = 0.05f;
            if (frac > 1.0f) frac = 1.0f;
            if (app->active_slider == 0) app->state.cc.brightness = frac;
            else app->state.cc.volume = frac;
            app->needs_redraw = true;
            return;
        }
        if (app->state.screen == GA_SCREEN_HOME && app->touch_dragging) {
            (void)input(&app->scene.native_home, MOVE, x, y, (int64_t)(now_ns / 1000000ULL));
            app->needs_redraw = true;
        }
    } else if ((action == AMOTION_EVENT_ACTION_UP || action == AMOTION_EVENT_ACTION_CANCEL) && app->touch_down) {
        float dx = x - app->down_x;
        float dy = y - app->down_y;
        bool was_drag = app->touch_dragging;
        app->touch_down = false;
        app->touch_dragging = false;

        if (app->active_slider >= 0) {
            if (app->active_slider == 0) send_cmd_f32(GA_CMD_SET_BRIGHTNESS, app->state.cc.brightness);
            else send_cmd_f32(GA_CMD_SET_VOLUME, app->state.cc.volume);
            app->active_slider = -1;
            app->needs_redraw = true;
            return;
        }

        if (app->state.screen == GA_SCREEN_HOME) {
            int home_act = input(&app->scene.native_home,
                                 action == AMOTION_EVENT_ACTION_UP ? UP : CANCEL,
                                 x, y, (int64_t)(now_ns / 1000000ULL));
            if (was_drag && action == AMOTION_EVENT_ACTION_UP) {
                // Swipe down from top-right -> Control Center
                if (dy > 48.0f * app->scene.density && app->down_x > (float)app->scene.width * 0.65f
                    && app->down_y < (float)app->scene.height * 0.25f) {
                    app->state.screen = GA_SCREEN_CONTROL_CENTER;
                    app->needs_redraw = true;
                    return;
                }
                // Swipe down in middle -> Search
                if (dy > 52.0f * app->scene.density && fabsf(dy) > fabsf(dx) * 1.4f) {
                    app->state.screen = GA_SCREEN_SEARCH;
                    app->state.search_query[0] = '\0';
                    send_cmd_i32(GA_CMD_SET_IME, 1);
                    app->needs_redraw = true;
                    return;
                }
                // Swipe left past last page -> App Library
                if (home_act == OPEN_LIBRARY || (dx < -60.0f * app->scene.density
                    && app->scene.native_home.goal >= app->scene.native_home.pages - 1)) {
                    app->state.screen = GA_SCREEN_LIBRARY;
                    app->scene.lib_expanded_cat = -1;
                    app->needs_redraw = true;
                    return;
                }
                app->needs_redraw = true;
                return;
            }
        } else if (was_drag && action == AMOTION_EVENT_ACTION_UP) {
            if (app->state.screen == GA_SCREEN_WELCOME && fabsf(dx) > 40.0f * app->scene.density) {
                if (dx < 0.0f && app->state.settings.welcome_page + 1u < GA_WELCOME_PAGES) app->state.settings.welcome_page++;
                else if (dx > 0.0f && app->state.settings.welcome_page > 0u) app->state.settings.welcome_page--;
                app->needs_redraw = true;
                return;
            }
            if (app->state.screen == GA_SCREEN_LIBRARY && dx > 60.0f * app->scene.density) {
                app->state.screen = GA_SCREEN_HOME;
                app->needs_redraw = true;
                return;
            }
            if (app->state.screen == GA_SCREEN_CONTROL_CENTER && dy < -56.0f * app->scene.density) {
                app->state.screen = GA_SCREEN_HOME;
                app->needs_redraw = true;
                return;
            }
        }

        if (!was_drag && action == AMOTION_EVENT_ACTION_UP) {
            const struct ga_hit_box *hb = ga_scene_hit_test(&app->scene, x, y);
            if (hb) handle_tap_hit(app, hb);
        }
    }
}

static void handle_key_event(struct ga_app_runtime *app, int32_t keycode, const char *utf8) {
    if (!app) return;
    if (keycode == AKEYCODE_BACK || keycode == AKEYCODE_ESCAPE) {
        if (app->state.screen == GA_SCREEN_SEARCH) send_cmd_i32(GA_CMD_SET_IME, 0);
        if (app->state.screen != GA_SCREEN_HOME) {
            app->state.screen = GA_SCREEN_HOME;
            app->needs_redraw = true;
        }
        return;
    }
    if (app->state.screen == GA_SCREEN_SEARCH) {
        size_t len = strlen(app->state.search_query);
        if (keycode == AKEYCODE_DEL) {
            if (len > 0u) {
                app->state.search_query[len - 1u] = '\0';
                app->needs_redraw = true;
            }
        } else if (utf8 && utf8[0] && len + strlen(utf8) < sizeof(app->state.search_query) - 1u) {
            strcat(app->state.search_query, utf8);
            app->needs_redraw = true;
        }
    } else if (app->state.screen == GA_SCREEN_CALCULATOR && utf8 && utf8[0]) {
        (void)calculator_press(&app->scene.calc, (unsigned char)utf8[0]);
        app->needs_redraw = true;
    }
}

static void drain_os_events(struct ga_app_runtime *app) {
    struct ga_ipc_slot slot;
    uint8_t *bulk = ga_os_bridge_bulk();
    while (ga_os_bridge_pop_event(&slot)) {
        switch (slot.type) {
        case GA_MSG_FONT_DATA:
            if (bulk && slot.bulk_length > 0u && slot.bulk_offset + slot.bulk_length <= GA_IPC_BULK_BYTES) {
                bool ok = ga_scene_load_font(&app->scene, slot.flags != 0u,
                                             bulk + slot.bulk_offset, slot.bulk_length);
                GA_LOGI("Loaded FreeSans %s (%u bytes): %s", slot.flags ? "Bold" : "Regular",
                        slot.bulk_length, ok ? "OK" : "FAIL");
                app->needs_redraw = true;
            }
            break;
        case GA_MSG_DEFAULT_HANDLERS: {
            char h[ROLE_HANDLERS][64];
            memcpy(h, slot.payload, sizeof(h));
            ga_scene_set_default_handlers(&app->scene, h);
            app->needs_redraw = true;
            break;
        }
        case GA_MSG_INSETS_CHANGED: {
            struct ga_insets_payload ins;
            memcpy(&ins, slot.payload, sizeof(ins));
            if (ins.width > 0 && ins.height > 0) {
                ga_scene_resize(&app->scene, (uint32_t)ins.width, (uint32_t)ins.height,
                                ins.density, ins.top, ins.bottom, ins.left, ins.right);
                app->needs_redraw = true;
            }
            break;
        }
        case GA_MSG_DEVICE_STATE: {
            struct ga_device_state_payload ds;
            memcpy(&ds, slot.payload, sizeof(ds));
            app->state.device = ds;
            app->state.cc.wifi = (ds.flags & (1u << 3)) != 0u;
            app->state.cc.torch = (ds.flags & (1u << 6)) != 0u;
            app->state.cc.auto_rotate = (ds.flags & (1u << 7)) != 0u;
            app->state.cc.silent_mode = (ds.flags & (1u << 8)) != 0u;
            app->needs_redraw = true;
            break;
        }
        case GA_MSG_CATALOG_BATCH: {
            uint32_t count = 0u, rec_sz = 0u;
            memcpy(&count, slot.payload + 0, 4);
            memcpy(&rec_sz, slot.payload + 4, 4);
            if (bulk && count > 0u && rec_sz == sizeof(struct ga_app_wire_record)
                && slot.bulk_offset + count * rec_sz <= GA_IPC_BULK_BYTES) {
                const struct ga_app_wire_record *recs =
                    (const struct ga_app_wire_record *)(bulk + slot.bulk_offset);
                (void)ga_catalog_ingest_batch(&app->state.catalog, recs, count, true);
                ga_scene_rebuild_workspace(&app->scene, &app->state);
                queue_missing_icons(app);
                app->needs_redraw = true;
                GA_LOGI("Catalog ingested: %u apps -> %d workspace items", count, app->scene.item_count);
            }
            break;
        }
        case GA_MSG_ICON_BATCH: {
            uint32_t count = 0u;
            memcpy(&count, slot.payload + 0, 4);
            if (bulk && count > 0u && slot.bulk_offset + sizeof(struct ga_icon_wire_record) <= GA_IPC_BULK_BYTES) {
                const struct ga_icon_wire_record *rec =
                    (const struct ga_icon_wire_record *)(bulk + slot.bulk_offset);
                if (rec->width > 0u && rec->width == rec->height
                    && rec->pixel_offset + rec->pixel_bytes <= GA_IPC_BULK_BYTES) {
                    const uint32_t *px = (const uint32_t *)(bulk + rec->pixel_offset);
                    (void)ga_scene_ingest_icon_rgba(&app->scene, rec->app_id, px, rec->width,
                                                    (rec->format & 1u) != 0u);
                    app->needs_redraw = true;
                }
            }
            break;
        }
        case GA_MSG_MEDIA_SESSION:
            memcpy(app->state.cc.media.title, slot.payload + 0, 96);
            memcpy(app->state.cc.media.artist, slot.payload + 96, 96);
            app->state.cc.media.playing = slot.payload[192];
            app->state.cc.media.active = slot.payload[193];
            app->needs_redraw = true;
            break;
        case GA_MSG_KEY_INPUT: {
            int32_t act = 0, code = 0;
            char utf8[64] = {0};
            memcpy(&act, slot.payload + 0, 4);
            memcpy(&code, slot.payload + 4, 4);
            memcpy(utf8, slot.payload + 8, 63);
            (void)act;
            handle_key_event(app, code, utf8);
            break;
        }
        case GA_MSG_INTENT_HOME_NEW:
            app->state.screen = GA_SCREEN_HOME;
            app->scene.native_home.goal = 0;
            app->scene.native_home.page = 0.0f;
            app->needs_redraw = true;
            break;
        default:
            break;
        }
    }
}

static void *render_thread_main(void *arg) {
    struct ga_app_runtime *app = (struct ga_app_runtime *)arg;
    pthread_setname_np(pthread_self(), "glassyass-rt");
    app->looper = ALooper_prepare(ALOOPER_PREPARE_ALLOW_NON_CALLBACKS);

    ga_simd_init();
    ga_atrace_init(true);
    (void)ga_launcher_init(&app->state, nullptr);
    ga_legacy_init(&app->legacy, 320, 640, 2.0f, 128, 26);
    app->state.screen = GA_SCREEN_WELCOME; // Exact 01_welcome_or_home.png startup experience!
    app->state.look.current.active_preset = 4u; // Night wallpaper default matching Home.java:341!
    app->state.widgets.slots[0].kind = GA_WIDGET_CLOCK;
    app->state.widgets.slots[1].kind = GA_WIDGET_CALENDAR;
    app->state.settings.hide_labels = 0u;
    app->state.settings.icon_pack_mode = GA_ICON_PACK_WHITESUR;
    app->state.settings.grid_cols = 4u;
    app->state.cc.handle_enabled = 1u;
    app->state.cc.brightness = 0.42f;
    app->state.cc.volume = 0.72f;
    app->state.cc.wifi = 1u;

    (void)ga_scene_init(&app->scene, 320u, 640u, 2.0f);
    ga_scene_rebuild_workspace(&app->scene, &app->state);
    app->needs_redraw = true;

    while (app->running) {
        // 1. Apply pending window / input queue transitions safely off hot path
        pthread_mutex_lock(&app->lock);
        if (app->window_dirty) {
            app->window_dirty = false;
            if (app->active_window != app->pending_window) {
                if (app->active_window) ga_gfx_on_window_destroyed(&app->gfx);
                app->active_window = app->pending_window;
                if (app->active_window) {
                    int32_t w = ANativeWindow_getWidth(app->active_window);
                    int32_t h = ANativeWindow_getHeight(app->active_window);
                    if (w > 0 && h > 0) {
                        ANativeWindow_setBuffersGeometry(app->active_window, w, h, WINDOW_FORMAT_RGBA_8888);
                        if (app->gfx.backend == GA_GFX_NONE) {
                            (void)ga_gfx_init(&app->gfx, app->active_window, (uint32_t)w, (uint32_t)h,
                                              ga_os_bridge_cache_dir(), false);
                        } else {
                            (void)ga_gfx_on_window_created(&app->gfx, app->active_window, (uint32_t)w, (uint32_t)h);
                        }
                        ga_scene_resize(&app->scene, (uint32_t)w, (uint32_t)h, app->scene.density,
                                        app->scene.inset_top, app->scene.inset_bottom,
                                        app->scene.inset_left, app->scene.inset_right);
                        app->needs_redraw = true;
                    }
                }
            }
        }
        if (app->active_input != app->pending_input) {
            if (app->active_input) AInputQueue_detachLooper(app->active_input);
            app->active_input = app->pending_input;
            if (app->active_input) {
                AInputQueue_attachLooper(app->active_input, app->looper, 1, nullptr, nullptr);
            }
        }
        pthread_mutex_unlock(&app->lock);

        // 2. Drain OS IPC events & flush queued OS commands strictly OFF hot path
        drain_os_events(app);
        if (app->scene.workspace_dirty) {
            ga_scene_rebuild_workspace(&app->scene, &app->state);
            app->needs_redraw = true;
        }
        queue_missing_icons(app);
        (void)ga_os_bridge_flush_commands();

        // 3. Poll input queue
        int ident = ALooper_pollOnce(app->needs_redraw ? 0 : 16, nullptr, nullptr, nullptr);
        if (ident == 1 && app->active_input) {
            AInputEvent *ev = nullptr;
            while (AInputQueue_getEvent(app->active_input, &ev) >= 0) {
                if (AInputQueue_preDispatchEvent(app->active_input, ev)) continue;
                int32_t handled = 0;
                int32_t etype = AInputEvent_getType(ev);
                if (etype == AINPUT_EVENT_TYPE_MOTION) {
                    handle_motion(app, ev);
                    handled = 1;
                } else if (etype == AINPUT_EVENT_TYPE_KEY) {
                    if (AKeyEvent_getAction(ev) == AKEY_EVENT_ACTION_DOWN) {
                        int32_t kc = AKeyEvent_getKeyCode(ev);
                        if (kc == AKEYCODE_BACK) {
                            handle_key_event(app, kc, nullptr);
                            handled = 1;
                        }
                    }
                }
                AInputQueue_finishEvent(app->active_input, ev, handled);
            }
        }

        // 4. Cold-path scene rebake if size/palette/optics changed
        if (app->active_window) {
            ga_scene_bake_if_needed(&app->scene, &app->state);
        }

        // 5. Render & present frame (STRICT ZERO-MALLOC, ZERO-JNI HOT PATH!)
        uint64_t now_ns = ga_now_ns();
        bool anim = animating(&app->scene.native_home);
        // Periodic 1Hz redraw for live clock second hand
        bool tick_1hz = (now_ns - app->last_frame_ns) > 950000000ULL;
        if (app->active_window && app->gfx.surface_valid && (app->needs_redraw || anim || tick_1hz)) {
            app->needs_redraw = false;
            app->last_frame_ns = now_ns;

            ga_os_bridge_enter_hot_path();
            ga_scene_render_frame(&app->scene, &app->state, &app->legacy, now_ns);
            if (ga_gfx_begin_frame(&app->gfx)) {
                (void)ga_gfx_present_pixels(&app->gfx, app->scene.fb_rgba, app->scene.width, app->scene.height);
            }
            ga_os_bridge_leave_hot_path();
        }
    }

    if (app->active_input) AInputQueue_detachLooper(app->active_input);
    ga_gfx_destroy(&app->gfx);
    ga_scene_destroy(&app->scene);
    ga_launcher_destroy(&app->state);
    return nullptr;
}

static void on_destroy(ANativeActivity *act) {
    struct ga_app_runtime *app = (struct ga_app_runtime *)act->instance;
    if (!app) return;
    app->running = false;
    if (app->looper) ALooper_wake(app->looper);
    pthread_join(app->thread, nullptr);
    pthread_mutex_destroy(&app->lock);
    free(app);
    act->instance = nullptr;
    g_app = nullptr;
}

static void on_window_created(ANativeActivity *act, ANativeWindow *win) {
    struct ga_app_runtime *app = (struct ga_app_runtime *)act->instance;
    if (!app) return;
    pthread_mutex_lock(&app->lock);
    app->pending_window = win;
    app->window_dirty = true;
    pthread_mutex_unlock(&app->lock);
    if (app->looper) ALooper_wake(app->looper);
}

static void on_window_destroyed(ANativeActivity *act, ANativeWindow *win) {
    (void)win;
    struct ga_app_runtime *app = (struct ga_app_runtime *)act->instance;
    if (!app) return;
    pthread_mutex_lock(&app->lock);
    app->pending_window = nullptr;
    app->window_dirty = true;
    pthread_mutex_unlock(&app->lock);
    if (app->looper) ALooper_wake(app->looper);
}

static void on_window_resized(ANativeActivity *act, ANativeWindow *win) {
    on_window_created(act, win);
}

static void on_input_created(ANativeActivity *act, AInputQueue *q) {
    struct ga_app_runtime *app = (struct ga_app_runtime *)act->instance;
    if (!app) return;
    pthread_mutex_lock(&app->lock);
    app->pending_input = q;
    pthread_mutex_unlock(&app->lock);
    if (app->looper) ALooper_wake(app->looper);
}

static void on_input_destroyed(ANativeActivity *act, AInputQueue *q) {
    (void)q;
    struct ga_app_runtime *app = (struct ga_app_runtime *)act->instance;
    if (!app) return;
    pthread_mutex_lock(&app->lock);
    app->pending_input = nullptr;
    pthread_mutex_unlock(&app->lock);
    if (app->looper) ALooper_wake(app->looper);
}

static void on_focus_changed(ANativeActivity *act, int focused) {
    struct ga_app_runtime *app = (struct ga_app_runtime *)act->instance;
    if (!app) return;
    app->focused = (focused != 0);
    app->needs_redraw = true;
    if (app->looper) ALooper_wake(app->looper);
}

__attribute__((visibility("default")))
void ANativeActivity_onCreate(ANativeActivity *activity, void *savedState, size_t savedStateSize) {
    (void)savedState;
    (void)savedStateSize;
    struct ga_app_runtime *app = (struct ga_app_runtime *)calloc(1u, sizeof(*app));
    if (!app) return;
    app->activity = activity;
    app->running = true;
    pthread_mutex_init(&app->lock, nullptr);
    g_app = app;
    activity->instance = app;

    activity->callbacks->onDestroy = on_destroy;
    activity->callbacks->onNativeWindowCreated = on_window_created;
    activity->callbacks->onNativeWindowDestroyed = on_window_destroyed;
    activity->callbacks->onNativeWindowResized = on_window_resized;
    activity->callbacks->onInputQueueCreated = on_input_created;
    activity->callbacks->onInputQueueDestroyed = on_input_destroyed;
    activity->callbacks->onWindowFocusChanged = on_focus_changed;

    pthread_create(&app->thread, nullptr, render_thread_main, app);
}
#endif
