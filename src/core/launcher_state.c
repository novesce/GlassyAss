// SPDX-License-Identifier: GPL-3.0-only
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include "launcher_state.h"
#include "arena.h"
#include "persistence.h"
#include "../simd/simd_dispatch.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Default 19-param Liquid Ass optics matching native/prefsmodel.c (Apple 26 / Clear default)
static const int32_t g_default_optics[GA_OPTICS_COUNT] = {
    3, 100, 45, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 45, 50, 50, 12, 0, 0
};

static const struct ga_surface_material g_look_presets[GA_LOOK_PRESET_COUNT] = {
    // 0: Liquid Glass (Clear)
    { .override_enabled = 1, .texture_id = 0,  .tint_strength = 0.16f, .tile_scale = 1.0f, .angle_deg = 0.0f,   .tex_strength = 0.12f, .color_primary = 0x38FFFFFFu, .color_secondary = 0x18D8ECFFu, .color_accent = 0xFF4AA8FFu },
    // 1: Frosted Mist
    { .override_enabled = 1, .texture_id = 1,  .tint_strength = 0.34f, .tile_scale = 1.2f, .angle_deg = 15.0f,  .tex_strength = 0.28f, .color_primary = 0x58F2F6FAu, .color_secondary = 0x30C8D6E8u, .color_accent = 0xFF5E9EFFu },
    // 2: Obsidian Glass
    { .override_enabled = 1, .texture_id = 2,  .tint_strength = 0.48f, .tile_scale = 1.0f, .angle_deg = 45.0f,  .tex_strength = 0.22f, .color_primary = 0x70141820u, .color_secondary = 0x40262D3Cu, .color_accent = 0xFF7CA6FFu },
    // 3: Aurora Prism
    { .override_enabled = 1, .texture_id = 4,  .tint_strength = 0.28f, .tile_scale = 1.5f, .angle_deg = 30.0f,  .tex_strength = 0.35f, .color_primary = 0x4832E6C8u, .color_secondary = 0x388258FFu, .color_accent = 0xFF42F0D2u },
    // 4: Warm Amber Aero
    { .override_enabled = 1, .texture_id = 6,  .tint_strength = 0.30f, .tile_scale = 0.9f, .angle_deg = 20.0f,  .tex_strength = 0.20f, .color_primary = 0x52FFD2A0u, .color_secondary = 0x30FF9654u, .color_accent = 0xFFFF9E42u },
    // 5: Emerald Botanical
    { .override_enabled = 1, .texture_id = 8,  .tint_strength = 0.32f, .tile_scale = 1.1f, .angle_deg = 60.0f,  .tex_strength = 0.26f, .color_primary = 0x4822B878u, .color_secondary = 0x2E0F5440u, .color_accent = 0xFF34D896u },
    // 6: Graphite Minimal
    { .override_enabled = 1, .texture_id = -1, .tint_strength = 0.42f, .tile_scale = 1.0f, .angle_deg = 0.0f,   .tex_strength = 0.00f, .color_primary = 0x6422262Cu, .color_secondary = 0x40181B20u, .color_accent = 0xFFAAB4C4u },
};

static uint8_t ga_resolve_render_mode(const struct ga_settings_state *s,
                                      const struct ga_device_state_payload *dev) {
    if (s->render_mode != GA_RENDER_AUTO) {
        return s->render_mode;
    }
    bool low_ram = (dev->flags & 1u) != 0u;
    uint64_t bytes = dev->total_ram_bytes;
    int32_t heap_mb = dev->heap_class_mb;
    int32_t cpus = dev->cpu_count;
    int32_t api = dev->api_level;
    constexpr uint64_t gib = UINT64_C(1) << 30;

    if (bytes ? bytes <= gib : (heap_mb > 0 && heap_mb <= 32)) {
        return GA_RENDER_FAST;
    }
    if ((bytes && bytes <= 2u * gib) || (heap_mb > 0 && heap_mb <= 64)) {
        return GA_RENDER_AERO;
    }
    if (low_ram || (cpus > 0 && cpus <= 2) || (api > 0 && api <= 28 && bytes && bytes <= 3u * gib)) {
        return GA_RENDER_FROST;
    }
    return GA_RENDER_FULL;
}

static bool ga_emit_cmd(struct ga_launcher_state *st, uint16_t type,
                        const void *payload, size_t payload_len) {
    if (st == nullptr || st->ipc == nullptr) {
        return false;
    }
    struct ga_ipc_slot slot = {0};
    slot.type = type;
    slot.seq = ++st->cmd_seq;
    if (payload != nullptr && payload_len > 0u) {
        size_t n = (payload_len > GA_IPC_PAYLOAD_BYTES) ? GA_IPC_PAYLOAD_BYTES : payload_len;
        memcpy(slot.payload, payload, n);
    }
    return ga_ring_push_c23(st->ipc, &slot);
}

uint64_t ga_hash_pin_str(const char *pin) {
    if (pin == nullptr) {
        return 0u;
    }
    return ga_fnv1a64(pin, strnlen(pin, 32u));
}

// ---------------------------------------------------------------------------
// Look / Customize Helpers
// ---------------------------------------------------------------------------
void ga_look_push_undo(struct ga_look_editor_state *look) {
    if (look == nullptr) {
        return;
    }
    look->undo_pos = (look->undo_pos + 1u) % GA_LOOK_UNDO_DEPTH;
    look->undo_ring[look->undo_pos] = look->current;
    if (look->undo_avail + 1u < GA_LOOK_UNDO_DEPTH) {
        look->undo_avail++;
    }
    look->redo_avail = 0u;
}

void ga_look_apply_preset(struct ga_look_editor_state *look, uint8_t preset_idx) {
    if (look == nullptr || preset_idx >= GA_LOOK_PRESET_COUNT) {
        return;
    }
    look->current.active_preset = preset_idx;
    for (uint32_t s = 0u; s < GA_SURFACE_COUNT; ++s) {
        look->current.surfaces[s] = g_look_presets[preset_idx];
        look->current.surfaces[s].override_enabled = (s == GA_SURFACE_ALL) ? 1u : 0u;
    }
    ga_look_push_undo(look);
}

bool ga_look_undo(struct ga_look_editor_state *look) {
    if (look == nullptr || look->undo_avail == 0u) {
        return false;
    }
    look->undo_pos = (look->undo_pos + GA_LOOK_UNDO_DEPTH - 1u) % GA_LOOK_UNDO_DEPTH;
    look->undo_avail--;
    if (look->redo_avail + 1u < GA_LOOK_UNDO_DEPTH) {
        look->redo_avail++;
    }
    look->current = look->undo_ring[look->undo_pos];
    return true;
}

bool ga_look_redo(struct ga_look_editor_state *look) {
    if (look == nullptr || look->redo_avail == 0u) {
        return false;
    }
    look->undo_pos = (look->undo_pos + 1u) % GA_LOOK_UNDO_DEPTH;
    look->redo_avail--;
    if (look->undo_avail + 1u < GA_LOOK_UNDO_DEPTH) {
        look->undo_avail++;
    }
    look->current = look->undo_ring[look->undo_pos];
    return true;
}

bool ga_look_save_draft(struct ga_look_editor_state *look, uint32_t slot, const char *name) {
    if (look == nullptr || slot >= GA_MAX_LOOK_DRAFTS) {
        return false;
    }
    struct ga_look_draft *d = &look->drafts[slot];
    d->active = 1u;
    d->snapshot = look->current;
    if (name != nullptr && name[0] != '\0') {
        size_t n = strnlen(name, sizeof(d->name) - 1u);
        memcpy(d->name, name, n);
        d->name[n] = '\0';
    } else {
        snprintf(d->name, sizeof(d->name), "Draft %u", slot + 1u);
    }
    return true;
}

bool ga_look_load_draft(struct ga_look_editor_state *look, uint32_t slot) {
    if (look == nullptr || slot >= GA_MAX_LOOK_DRAFTS || !look->drafts[slot].active) {
        return false;
    }
    look->current = look->drafts[slot].snapshot;
    ga_look_push_undo(look);
    return true;
}

// ---------------------------------------------------------------------------
// Widget Editor Helpers
// ---------------------------------------------------------------------------
void ga_widget_editor_begin(struct ga_widget_editor_state *w) {
    if (w == nullptr) {
        return;
    }
    memcpy(w->snapshot, w->slots, sizeof(w->slots));
    w->active = 1u;
    w->selected_slot = 0u;
}

void ga_widget_editor_swap(struct ga_widget_editor_state *w) {
    if (w == nullptr || !w->active) {
        return;
    }
    struct ga_widget_slot tmp = w->slots[0];
    w->slots[0] = w->slots[1];
    w->slots[1] = tmp;
    uint8_t c0 = w->slots[0].col;
    uint8_t r0 = w->slots[0].row;
    w->slots[0].col = w->slots[1].col;
    w->slots[0].row = w->slots[1].row;
    w->slots[1].col = c0;
    w->slots[1].row = r0;
}

void ga_widget_editor_cancel(struct ga_widget_editor_state *w) {
    if (w == nullptr) {
        return;
    }
    if (w->active) {
        memcpy(w->slots, w->snapshot, sizeof(w->slots));
        w->active = 0u;
    }
}

void ga_widget_editor_done(struct ga_widget_editor_state *w) {
    if (w == nullptr) {
        return;
    }
    w->active = 0u;
}

// ---------------------------------------------------------------------------
// Calculator Mini App Engine
// ---------------------------------------------------------------------------
static void ga_calc_format(struct ga_calculator_state *c, double val) {
    if (isnan(val) || isinf(val)) {
        c->error = 1u;
        memcpy(c->display, "Error", 6u);
        return;
    }
    snprintf(c->display, sizeof(c->display), "%.10g", val);
}

static double ga_calc_apply_op(double a, double b, int32_t op, uint8_t *err) {
    switch (op) {
        case '+': return a + b;
        case '-': return a - b;
        case '*': return a * b;
        case '/':
            if (b == 0.0) {
                *err = 1u;
                return 0.0;
            }
            return a / b;
        default:
            return b;
    }
}

void ga_calc_press_key(struct ga_calculator_state *c, char key) {
    if (c == nullptr) {
        return;
    }
    if (key == 'C' || key == 'c') {
        memset(c, 0, sizeof(*c));
        c->display[0] = '0';
        c->display[1] = '\0';
        return;
    }
    if (c->error) {
        memset(c, 0, sizeof(*c));
        c->display[0] = '0';
        c->display[1] = '\0';
    }

    if ((key >= '0' && key <= '9') || key == '.') {
        if (c->entering_rhs) {
            c->display[0] = '\0';
            c->entering_rhs = 0u;
            c->has_decimal = 0u;
        }
        size_t len = strnlen(c->display, sizeof(c->display) - 1u);
        if (key == '.') {
            if (c->has_decimal) {
                return;
            }
            c->has_decimal = 1u;
            if (len == 0u) {
                c->display[0] = '0';
                c->display[1] = '.';
                c->display[2] = '\0';
            } else if (len + 1u < sizeof(c->display)) {
                c->display[len] = '.';
                c->display[len + 1u] = '\0';
            }
        } else {
            if (len == 1u && c->display[0] == '0') {
                c->display[0] = key;
                c->display[1] = '\0';
            } else if (len + 1u < sizeof(c->display)) {
                c->display[len] = key;
                c->display[len + 1u] = '\0';
            }
        }
        c->current_value = strtod(c->display, nullptr);
        return;
    }

    if (key == '+' || key == '-' || key == '*' || key == '/') {
        if (c->pending_op != 0 && !c->entering_rhs) {
            c->accumulator = ga_calc_apply_op(c->accumulator, c->current_value, c->pending_op, &c->error);
            if (c->error) {
                memcpy(c->display, "Error", 6u);
                return;
            }
            ga_calc_format(c, c->accumulator);
        } else {
            c->accumulator = c->current_value;
        }
        c->pending_op = (int32_t)key;
        c->entering_rhs = 1u;
        c->has_decimal = 0u;
        return;
    }

    if (key == '=') {
        if (c->pending_op != 0) {
            double res = ga_calc_apply_op(c->accumulator, c->current_value, c->pending_op, &c->error);
            if (c->error) {
                memcpy(c->display, "Error", 6u);
                return;
            }
            c->accumulator = res;
            c->current_value = res;
            c->pending_op = 0;
            c->entering_rhs = 1u;
            ga_calc_format(c, res);
        }
    }
}

// ---------------------------------------------------------------------------
// Init & Destroy
// ---------------------------------------------------------------------------
bool ga_launcher_init(struct ga_launcher_state *st, struct ga_ipc_channel *ipc) {
    if (st == nullptr) {
        return false;
    }
    memset(st, 0, sizeof(*st));
    ga_simd_init();

    st->ipc = ipc;
    st->screen = GA_SCREEN_HOME;
    st->prev_screen = GA_SCREEN_HOME;
    st->current_page = 0;
    st->page_count = 1;

    // Default insets until OS reports real metrics
    st->insets.width = 1080;
    st->insets.height = 2400;
    st->insets.density = 2.75f;
    st->insets.smallest_dp = 392;

    // Default device state
    st->device.total_ram_bytes = UINT64_C(6) << 30;
    st->device.cpu_count = 8;
    st->device.api_level = 34;
    st->device.animator_scale = 1.0f;
    st->device.transition_scale = 1.0f;

    // Physics springs
    ga_spring_init_critical(&st->page_spring, 0.0f, 310.0f, 0.5f);
    ga_folder_spring_init(&st->folder_spring);
    ga_spring_init(&st->cc_spring, 0.0f, 340.0f, 33.0f, 0.001f);

    // Settings defaults
    st->settings.grid_cols = 0u; // auto
    st->settings.grid_rows = 0u; // auto
    st->settings.grid_row_offset = 0;
    st->settings.appearance_mode = GA_APPEAR_SYSTEM;
    st->settings.schedule_light_min = 7u * 60u;
    st->settings.schedule_night_min = 20u * 60u;
    st->settings.render_mode = GA_RENDER_AUTO;
    st->settings.effective_render = ga_resolve_render_mode(&st->settings, &st->device);
    st->settings.glass_enabled = 1u;
    st->settings.launcher_glass = 1u;
    st->settings.icon_rim_light = 1u;
    st->settings.icon_rim_dark = 1u;
    memcpy(st->settings.optics, g_default_optics, sizeof(g_default_optics));
    st->settings.icon_pack_mode = GA_ICON_PACK_SYSTEM;
    st->settings.mini_apps_visible = GA_MINI_VIS_ALL;
    st->settings.welcome_page = 0u;
    st->settings.welcome_completed = 0u;
    st->settings.app_lock.biometric_allowed = 1u;

    // Look editor defaults (preset 0, clean undo root)
    st->look.selected_surface = GA_SURFACE_ALL;
    st->look.current.active_preset = 0u;
    for (uint32_t s = 0u; s < GA_SURFACE_COUNT; ++s) {
        st->look.current.surfaces[s] = g_look_presets[0];
        st->look.current.surfaces[s].override_enabled = (s == GA_SURFACE_ALL) ? 1u : 0u;
    }
    st->look.undo_ring[0] = st->look.current;
    st->look.undo_pos = 0u;
    st->look.undo_avail = 0u;
    st->look.redo_avail = 0u;

    // Control Center defaults
    st->cc.page = GA_CC_PAGE_CONTROLS;
    st->cc.handle_side = 0u; // right edge
    st->cc.handle_enabled = 1u;
    st->cc.handle_pos_pct = 28.0f;
    st->cc.handle_opacity = 0.72f;
    st->cc.handle_color_argb = 0xB8FFFFFFu;
    st->cc.brightness = 0.55f;
    st->cc.volume = 0.50f;
    st->cc.screen_timeout_ms = 60000u;
    static const uint8_t default_sc[GA_MAX_CC_SHORTCUTS] = {
        GA_CC_SC_WIFI, GA_CC_SC_BLUETOOTH, GA_CC_SC_TORCH, GA_CC_SC_SILENT,
        GA_CC_SC_ROTATION, GA_CC_SC_SYNC, GA_CC_SC_TIMEOUT, GA_CC_SC_QR_SCAN,
        GA_CC_SC_CALCULATOR, GA_CC_SC_GALLERY, GA_CC_SC_WEATHER, GA_CC_SC_SETTINGS,
    };
    for (uint32_t i = 0u; i < GA_MAX_CC_SHORTCUTS; ++i) {
        st->cc.shortcuts[i].kind = default_sc[i];
        st->cc.shortcuts[i].enabled = 1u;
    }

    // Default 2 Home Widgets (Clock + Calendar)
    st->widgets.slots[0] = (struct ga_widget_slot){
        .kind = GA_WIDGET_CLOCK, .col = 0u, .row = 0u, .w_cells = 2u, .h_cells = 2u, .app_widget_id = -1
    };
    st->widgets.slots[1] = (struct ga_widget_slot){
        .kind = GA_WIDGET_CALENDAR, .col = 2u, .row = 0u, .w_cells = 2u, .h_cells = 2u, .app_widget_id = -1
    };

    // Calculator & Gallery & Weather defaults
    st->calc.display[0] = '0';
    st->calc.display[1] = '\0';
    st->gallery.active_album = -1;
    st->gallery.selected_photo = -1;
    st->gallery.zoom_level = 1u;

    ga_telemetry_init(&st->telemetry);
    ga_catalog_init(&st->catalog);
    return true;
}

void ga_launcher_destroy(struct ga_launcher_state *st) {
    if (st == nullptr) {
        return;
    }
    st->ipc = nullptr;
}

// ---------------------------------------------------------------------------
// IPC Inbound Processing (OS -> C23)
// ---------------------------------------------------------------------------
uint32_t ga_launcher_process_ipc(struct ga_launcher_state *st, int64_t now_ns) {
    if (st == nullptr || st->ipc == nullptr) {
        return 0u;
    }
    ga_atrace_begin("ga_launcher_process_ipc");
    uint32_t processed = 0u;
    struct ga_ipc_slot slot;

    while (ga_ring_pop_os(st->ipc, &slot)) {
        processed++;
        switch (slot.type) {
            case GA_MSG_CATALOG_BATCH: {
                if (st->ipc->bulk != nullptr &&
                    (uint64_t)slot.bulk_offset + slot.bulk_length <= st->ipc->bulk_cap) {
                    uint32_t rec_count = slot.bulk_length / (uint32_t)sizeof(struct ga_app_wire_record);
                    const struct ga_app_wire_record *recs =
                        (const struct ga_app_wire_record *)(st->ipc->bulk + slot.bulk_offset);
                    bool replace = (slot.flags & 1u) != 0u;
                    int64_t t0 = ga_now_monotonic_ns();
                    (void)ga_catalog_ingest_batch(&st->catalog, recs, rec_count, replace);
                    int64_t t1 = ga_now_monotonic_ns();
                    if (t1 >= t0) {
                        ga_telemetry_set_cold_index_ms(&st->telemetry, (double)(t1 - t0) / 1e6);
                    }
                    uint32_t apps_per_page = 20u;
                    st->page_count = (int32_t)((st->catalog.count + apps_per_page - 1u) / apps_per_page);
                    if (st->page_count < 1) st->page_count = 1;
                }
                break;
            }
            case GA_MSG_INSETS_CHANGED: {
                memcpy(&st->insets, slot.payload, sizeof(struct ga_insets_payload));
                if (st->settings.appearance_mode == GA_APPEAR_SYSTEM) {
                    st->settings.effective_dark = (st->insets.flags & (1u << 4)) ? 1u : 0u;
                }
                break;
            }
            case GA_MSG_DEVICE_STATE: {
                memcpy(&st->device, slot.payload, sizeof(struct ga_device_state_payload));
                st->settings.effective_render = ga_resolve_render_mode(&st->settings, &st->device);
                st->cc.wifi        = (st->device.flags & (1u << 3)) ? 1u : 0u;
                st->cc.bluetooth   = (st->device.flags & (1u << 4)) ? 1u : 0u;
                st->cc.sync_enabled= (st->device.flags & (1u << 5)) ? 1u : 0u;
                st->cc.torch       = (st->device.flags & (1u << 6)) ? 1u : 0u;
                st->cc.auto_rotate = (st->device.flags & (1u << 7)) ? 1u : 0u;
                st->cc.silent_mode = (st->device.flags & (1u << 8)) ? 1u : 0u;
                break;
            }
            case GA_MSG_MEDIA_SESSION: {
                // Wire format in payload: title[96], artist[96], playing(1), active(1), pad(2), pos_ms(8), dur_ms(8)
                memcpy(&st->cc.media, slot.payload, sizeof(struct ga_media_session));
                break;
            }
            case GA_MSG_BADGE_UPDATE: {
                // Payload holds up to 16 pairs of (uint64_t app_id, uint32_t count, uint32_t pad)
                uint32_t n = slot.flags;
                if (n > 16u) n = 16u;
                for (uint32_t i = 0u; i < n; ++i) {
                    uint64_t aid = 0u;
                    uint32_t cnt = 0u;
                    memcpy(&aid, slot.payload + i * 16u, sizeof(aid));
                    memcpy(&cnt, slot.payload + i * 16u + 8u, sizeof(cnt));
                    ga_catalog_apply_badges(&st->catalog, &aid, &cnt, 1u);
                }
                break;
            }
            case GA_MSG_AUTH_RESULT: {
                bool ok = (slot.flags & 1u) != 0u;
                if (ok) {
                    st->settings.app_lock.unlocked = 1u;
                    st->settings.app_lock.failed_attempts = 0u;
                    uint64_t pending = st->settings.app_lock.pending_app_id;
                    st->settings.app_lock.pending_app_id = 0u;
                    if (pending != 0u) {
                        ga_catalog_record_launch(&st->catalog, pending, now_ns / 1000000);
                        (void)ga_emit_cmd(st, GA_CMD_LAUNCH_APP, &pending, sizeof(pending));
                        ga_launch_zoom_begin(&st->launch_zoom, 1.0f, 24.0f);
                    }
                    if (st->screen == GA_SCREEN_APP_LOCK) {
                        st->screen = GA_SCREEN_HOME;
                    }
                } else {
                    if (st->settings.app_lock.failed_attempts < 255u) {
                        st->settings.app_lock.failed_attempts++;
                    }
                }
                break;
            }
            case GA_MSG_UPDATE_STATUS: {
                memcpy(&st->settings.update_feed, slot.payload, sizeof(struct ga_update_feed_state));
                break;
            }
            case GA_MSG_INTENT_HOME_NEW: {
                st->screen = st->settings.legacy_home_enabled ? GA_SCREEN_LEGACY_HOME : GA_SCREEN_HOME;
                st->current_page = 0;
                st->edit_mode = 0u;
                ga_folder_spring_set_open(&st->folder_spring, false);
                ga_spring_set_target(&st->cc_spring, 0.0f);
                break;
            }
            case GA_MSG_LEGACY_PREFS_IMPORT: {
                if (st->ipc->bulk != nullptr &&
                    (uint64_t)slot.bulk_offset + slot.bulk_length <= st->ipc->bulk_cap) {
                    const char *kv = (const char *)(st->ipc->bulk + slot.bulk_offset);
                    (void)ga_persist_migrate_legacy_kv(st, kv, slot.bulk_length);
                }
                break;
            }
            default:
                break;
        }
    }

    ga_atrace_end();
    return processed;
}

// ---------------------------------------------------------------------------
// Frame Step (Hot Path — Strictly Zero Heap Allocations)
// ---------------------------------------------------------------------------
bool ga_launcher_step_frame(struct ga_launcher_state *st, int64_t now_ns) {
    if (st == nullptr) {
        return false;
    }
    ga_hot_path_enter();
    ga_atrace_begin("ga_launcher_step_frame");

    int64_t t_start = ga_now_monotonic_ns();
    float dt = 0.0166667f;
    if (st->last_frame_ns > 0 && now_ns > st->last_frame_ns) {
        dt = (float)(now_ns - st->last_frame_ns) * 1e-9f;
        if (dt > 0.05f) dt = 0.05f;
        if (dt < 0.0f)  dt = 0.0f;
    }
    st->last_frame_ns = now_ns;
    st->elapsed_sec += dt;

    bool active = false;
    float page_span = (st->insets.width > 0) ? (float)st->insets.width : 1080.0f;
    if (ga_page_spring_step(&st->page_spring, st->current_page, page_span, dt)) {
        active = true;
    }
    if (ga_launch_zoom_step(&st->launch_zoom, 24.0f, dt)) {
        active = true;
    }
    if (ga_folder_spring_step(&st->folder_spring, dt)) {
        active = true;
    }
    if (ga_spring_step(&st->cc_spring, dt)) {
        active = true;
    }
    st->cc.pull_progress = st->cc_spring.pos;

    if (st->locating_app_id != 0u) {
        st->locate_elapsed_sec += dt;
        if (ga_locate_pulse(st->locate_elapsed_sec) > 0.0f || st->locate_elapsed_sec < 1.1f) {
            active = true;
        } else {
            st->locating_app_id = 0u;
            st->locate_elapsed_sec = 0.0f;
        }
    }
    if (st->edit_mode) {
        active = true;
    }
    st->animating = active ? 1u : 0u;

    int64_t t_end = ga_now_monotonic_ns();
    if (t_end >= t_start) {
        ga_telemetry_record_frame_ns(&st->telemetry, (uint64_t)(t_end - t_start));
    }

    ga_atrace_end();
    ga_hot_path_exit();
    return active;
}

// ---------------------------------------------------------------------------
// Action Dispatch
// ---------------------------------------------------------------------------
bool ga_launcher_handle_action(struct ga_launcher_state *st,
                               const struct ga_action *act,
                               int64_t now_ns) {
    if (st == nullptr || act == nullptr) {
        return false;
    }
    switch (act->type) {
        case GA_ACT_NAVIGATE: {
            if (act->arg0 < 0 || act->arg0 >= (int32_t)GA_SCREEN_COUNT) {
                return false;
            }
            enum ga_screen next = (enum ga_screen)act->arg0;
            if (next != st->screen) {
                st->prev_screen = st->screen;
                st->screen = next;
                if (next == GA_SCREEN_CONTROL_CENTER) {
                    ga_spring_set_target(&st->cc_spring, 1.0f);
                } else if (st->prev_screen == GA_SCREEN_CONTROL_CENTER) {
                    ga_spring_set_target(&st->cc_spring, 0.0f);
                }
                if (next == GA_SCREEN_WIDGET_EDITOR) {
                    ga_widget_editor_begin(&st->widgets);
                }
            }
            return true;
        }
        case GA_ACT_GO_HOME: {
            st->prev_screen = st->screen;
            st->screen = st->settings.legacy_home_enabled ? GA_SCREEN_LEGACY_HOME : GA_SCREEN_HOME;
            st->edit_mode = 0u;
            ga_folder_spring_set_open(&st->folder_spring, false);
            ga_spring_set_target(&st->cc_spring, 0.0f);
            return true;
        }
        case GA_ACT_BACK: {
            if (st->screen == GA_SCREEN_WIDGET_EDITOR) {
                ga_widget_editor_cancel(&st->widgets);
                st->screen = GA_SCREEN_HOME;
                return true;
            }
            if (st->screen == GA_SCREEN_FOLDER) {
                ga_folder_spring_set_open(&st->folder_spring, false);
                st->open_folder_id = 0u;
                st->screen = GA_SCREEN_HOME;
                return true;
            }
            if (st->screen == GA_SCREEN_CONTROL_CENTER) {
                ga_spring_set_target(&st->cc_spring, 0.0f);
                st->screen = GA_SCREEN_HOME;
                return true;
            }
            if (st->screen != GA_SCREEN_HOME && st->screen != GA_SCREEN_LEGACY_HOME) {
                st->screen = GA_SCREEN_HOME;
                return true;
            }
            return false;
        }
        case GA_ACT_SET_PAGE: {
            int32_t p = act->arg0;
            if (p < 0) p = 0;
            if (p >= st->page_count) p = st->page_count - 1;
            st->current_page = p;
            return true;
        }
        case GA_ACT_LAUNCH_APP: {
            uint64_t app_id = act->id0;
            int32_t idx = ga_catalog_find_by_id(&st->catalog, app_id);
            if (idx < 0) {
                return false;
            }
            if (st->settings.app_lock.enabled && !st->settings.app_lock.unlocked &&
                ga_catalog_is_locked(&st->catalog, (uint32_t)idx)) {
                st->settings.app_lock.pending_app_id = app_id;
                st->prev_screen = st->screen;
                st->screen = GA_SCREEN_APP_LOCK;
                if (st->settings.app_lock.biometric_allowed) {
                    (void)ga_emit_cmd(st, GA_CMD_REQUEST_AUTH, &app_id, sizeof(app_id));
                }
                return true;
            }
            ga_catalog_record_launch(&st->catalog, app_id, now_ns / 1000000);
            ga_launch_zoom_begin(&st->launch_zoom, 1.0f, 24.0f);
            (void)ga_emit_cmd(st, GA_CMD_LAUNCH_APP, &app_id, sizeof(app_id));
            return true;
        }
        case GA_ACT_OPEN_FOLDER: {
            st->open_folder_id = (uint32_t)act->arg0;
            st->prev_screen = st->screen;
            st->screen = GA_SCREEN_FOLDER;
            ga_folder_spring_set_open(&st->folder_spring, true);
            return true;
        }
        case GA_ACT_CLOSE_FOLDER: {
            st->open_folder_id = 0u;
            ga_folder_spring_set_open(&st->folder_spring, false);
            if (st->screen == GA_SCREEN_FOLDER) {
                st->screen = GA_SCREEN_HOME;
            }
            return true;
        }
        case GA_ACT_OPEN_SHORTCUT_MENU: {
            st->shortcut_menu_app_id = act->id0;
            st->prev_screen = st->screen;
            st->screen = GA_SCREEN_SHORTCUT_MENU;
            return true;
        }
        case GA_ACT_SEARCH_QUERY: {
            size_t n = strnlen(act->text, sizeof(st->search_query) - 1u);
            memcpy(st->search_query, act->text, n);
            st->search_query[n] = '\0';
            int64_t t0 = ga_now_monotonic_ns();
            st->search_hit_count = ga_fuzzy_search(&st->catalog, st->search_query,
                                                   GA_SEARCH_DEFAULT, GA_SEARCH_MAX_RESULTS,
                                                   &st->search_scratch, st->search_hits);
            int64_t t1 = ga_now_monotonic_ns();
            if (t1 >= t0) {
                ga_telemetry_record_search_ns(&st->telemetry, (uint64_t)(t1 - t0));
            }
            return true;
        }
        case GA_ACT_TOGGLE_EDIT_MODE: {
            st->edit_mode = (act->arg0 != 0) ? 1u : 0u;
            return true;
        }
        case GA_ACT_LOCATE_APP: {
            st->locating_app_id = act->id0;
            st->locate_elapsed_sec = 0.0f;
            st->screen = GA_SCREEN_HOME;
            return true;
        }
        case GA_ACT_LOOK_PRESET: {
            if (act->arg0 < 0 || act->arg0 >= (int32_t)GA_LOOK_PRESET_COUNT) {
                return false;
            }
            ga_look_apply_preset(&st->look, (uint8_t)act->arg0);
            st->dirty_persist = 1u;
            return true;
        }
        case GA_ACT_LOOK_UNDO:
            return ga_look_undo(&st->look);
        case GA_ACT_LOOK_REDO:
            return ga_look_redo(&st->look);
        case GA_ACT_LOOK_SAVE_DRAFT:
            st->dirty_persist = 1u;
            return ga_look_save_draft(&st->look, (uint32_t)act->arg0, act->text);
        case GA_ACT_LOOK_LOAD_DRAFT:
            st->dirty_persist = 1u;
            return ga_look_load_draft(&st->look, (uint32_t)act->arg0);
        case GA_ACT_CC_SET_PAGE: {
            if (act->arg0 < 0 || act->arg0 >= (int32_t)GA_CC_PAGE_COUNT) {
                return false;
            }
            st->cc.page = (enum ga_cc_page)act->arg0;
            return true;
        }
        case GA_ACT_CC_TOGGLE_TORCH: {
            st->cc.torch = st->cc.torch ? 0u : 1u;
            (void)ga_emit_cmd(st, GA_CMD_TOGGLE_TORCH, &st->cc.torch, sizeof(st->cc.torch));
            return true;
        }
        case GA_ACT_CC_SET_BRIGHTNESS: {
            float v = (act->f0 < 0.0f) ? 0.0f : ((act->f0 > 1.0f) ? 1.0f : act->f0);
            st->cc.brightness = v;
            (void)ga_emit_cmd(st, GA_CMD_SET_BRIGHTNESS, &v, sizeof(v));
            return true;
        }
        case GA_ACT_CC_SET_VOLUME: {
            float v = (act->f0 < 0.0f) ? 0.0f : ((act->f0 > 1.0f) ? 1.0f : act->f0);
            st->cc.volume = v;
            (void)ga_emit_cmd(st, GA_CMD_SET_VOLUME, &v, sizeof(v));
            return true;
        }
        case GA_ACT_CC_EXPAND_SLIDER: {
            if (act->arg0 == 0) st->cc.brightness_expanded = (act->arg1 != 0) ? 1u : 0u;
            else st->cc.volume_expanded = (act->arg1 != 0) ? 1u : 0u;
            return true;
        }
        case GA_ACT_CC_MEDIA_KEY: {
            int32_t key = act->arg0;
            if (key == 0) st->cc.media.playing = st->cc.media.playing ? 0u : 1u;
            (void)ga_emit_cmd(st, GA_CMD_MEDIA_KEY, &key, sizeof(key));
            return true;
        }
        case GA_ACT_WIDGET_EDIT_BEGIN:
            ga_widget_editor_begin(&st->widgets);
            st->prev_screen = st->screen;
            st->screen = GA_SCREEN_WIDGET_EDITOR;
            return true;
        case GA_ACT_WIDGET_EDIT_SWAP:
            ga_widget_editor_swap(&st->widgets);
            return true;
        case GA_ACT_WIDGET_EDIT_CANCEL:
            ga_widget_editor_cancel(&st->widgets);
            st->screen = GA_SCREEN_HOME;
            return true;
        case GA_ACT_WIDGET_EDIT_DONE:
            ga_widget_editor_done(&st->widgets);
            st->dirty_persist = 1u;
            st->screen = GA_SCREEN_HOME;
            return true;
        case GA_ACT_APP_LOCK_SUBMIT_PIN: {
            uint64_t h = ga_hash_pin_str(act->text);
            if (h == st->settings.app_lock.pin_hash) {
                st->settings.app_lock.unlocked = 1u;
                st->settings.app_lock.failed_attempts = 0u;
                uint64_t pending = st->settings.app_lock.pending_app_id;
                st->settings.app_lock.pending_app_id = 0u;
                st->screen = GA_SCREEN_HOME;
                if (pending != 0u) {
                    ga_catalog_record_launch(&st->catalog, pending, now_ns / 1000000);
                    (void)ga_emit_cmd(st, GA_CMD_LAUNCH_APP, &pending, sizeof(pending));
                }
                return true;
            }
            if (st->settings.app_lock.failed_attempts < 255u) {
                st->settings.app_lock.failed_attempts++;
            }
            return false;
        }
        case GA_ACT_CALC_KEY:
            ga_calc_press_key(&st->calc, (char)act->arg0);
            return true;
        case GA_ACT_GALLERY_ZOOM:
            st->gallery.zoom_level = (uint8_t)((act->arg0 < 0) ? 0 : ((act->arg0 > 3) ? 3 : act->arg0));
            return true;
        case GA_ACT_WEATHER_UNIT:
            st->weather.fahrenheit = (act->arg0 != 0) ? 1u : 0u;
            st->dirty_persist = 1u;
            return true;
        case GA_ACT_WELCOME_STEP: {
            int32_t next_p = (int32_t)st->settings.welcome_page + act->arg0;
            if (next_p < 0) next_p = 0;
            if (next_p >= (int32_t)GA_WELCOME_PAGES) {
                st->settings.welcome_page = GA_WELCOME_PAGES - 1u;
                st->settings.welcome_completed = 1u;
                st->dirty_persist = 1u;
                st->screen = GA_SCREEN_HOME;
            } else {
                st->settings.welcome_page = (uint8_t)next_p;
            }
            return true;
        }
        case GA_ACT_CHECK_UPDATE: {
            st->settings.update_feed.state = GA_UPDATE_CHECKING;
            (void)ga_emit_cmd(st, GA_CMD_CHECK_UPDATE, nullptr, 0u);
            return true;
        }
        default:
            return false;
    }
}
