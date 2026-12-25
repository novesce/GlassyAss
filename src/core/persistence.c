// SPDX-License-Identifier: GPL-3.0-only
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "persistence.h"
#include "launcher_state.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

// Version 2 complete persistent payload (all user settings, look, CC, widgets, layout, weather)
struct ga_persist_v2_payload {
    struct ga_settings_state       settings;
    struct ga_look_snapshot        look_current;
    struct ga_look_draft           look_drafts[GA_MAX_LOOK_DRAFTS];
    struct ga_custom_texture_slot  custom_textures[GA_MAX_CUSTOM_TEXTURES];
    struct ga_control_center_state cc;
    struct ga_widget_slot          widgets[GA_HOME_WIDGET_SLOTS];

    // Layout & catalog user state
    uint32_t                folder_count;
    uint32_t                next_folder_id;
    struct ga_folder        folders[GA_MAX_FOLDERS];
    uint32_t                dock_pin_count;
    uint64_t                dock_pins[GA_MAX_DOCK_PINS];
    uint32_t                home_slot_count;
    struct ga_home_slot     home_slots[GA_MAX_HOME_SLOTS];
    uint32_t                icon_override_count;
    struct ga_icon_override icon_overrides[GA_MAX_ICON_OVERRIDES];
    uint32_t                hidden_id_count;
    uint64_t                hidden_ids[GA_MAX_APPS];
    uint32_t                locked_id_count;
    uint64_t                locked_ids[GA_MAX_APPS];

    // Weather cached cities & unit preference
    struct ga_weather_state weather;
};

uint64_t ga_fnv1a64(const void *data, size_t len) {
    const uint8_t *p = (const uint8_t *)data;
    uint64_t h = UINT64_C(14695981039346656037);
    for (size_t i = 0u; i < len; ++i) {
        h ^= (uint64_t)p[i];
        h *= UINT64_C(1099511628211);
    }
    return h;
}

size_t ga_persist_required_bytes(void) {
    return sizeof(struct ga_persist_header) + sizeof(struct ga_persist_v2_payload);
}

static uint64_t ga_wall_time_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_REALTIME, &ts) != 0) {
        return 0u;
    }
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)(ts.tv_nsec / 1000000L);
}

static void ga_pack_v2(const struct ga_launcher_state *st, struct ga_persist_v2_payload *out) {
    memset(out, 0, sizeof(*out));
    out->settings = st->settings;
    out->look_current = st->look.current;
    memcpy(out->look_drafts, st->look.drafts, sizeof(out->look_drafts));
    memcpy(out->custom_textures, st->look.custom_textures, sizeof(out->custom_textures));
    out->cc = st->cc;
    memcpy(out->widgets, st->widgets.slots, sizeof(out->widgets));

    out->folder_count = st->catalog.folder_count;
    out->next_folder_id = st->catalog.next_folder_id;
    memcpy(out->folders, st->catalog.folders, sizeof(out->folders));
    out->dock_pin_count = st->catalog.dock_pin_count;
    memcpy(out->dock_pins, st->catalog.dock_pins, sizeof(out->dock_pins));
    out->home_slot_count = st->catalog.home_slot_count;
    memcpy(out->home_slots, st->catalog.home_slots, sizeof(out->home_slots));
    out->icon_override_count = st->catalog.icon_override_count;
    memcpy(out->icon_overrides, st->catalog.icon_overrides, sizeof(out->icon_overrides));
    out->hidden_id_count = st->catalog.hidden_id_count;
    memcpy(out->hidden_ids, st->catalog.hidden_ids, sizeof(out->hidden_ids));
    out->locked_id_count = st->catalog.locked_id_count;
    memcpy(out->locked_ids, st->catalog.locked_ids, sizeof(out->locked_ids));

    out->weather = st->weather;
}

static void ga_unpack_v2(struct ga_launcher_state *st, const struct ga_persist_v2_payload *in) {
    st->settings = in->settings;
    st->look.current = in->look_current;
    memcpy(st->look.drafts, in->look_drafts, sizeof(st->look.drafts));
    memcpy(st->look.custom_textures, in->custom_textures, sizeof(st->look.custom_textures));
    st->look.undo_ring[0] = st->look.current;
    st->look.undo_pos = 0u;
    st->look.undo_avail = 0u;
    st->look.redo_avail = 0u;

    st->cc = in->cc;
    memcpy(st->widgets.slots, in->widgets, sizeof(st->widgets.slots));
    st->widgets.active = 0u;

    st->catalog.folder_count = (in->folder_count <= GA_MAX_FOLDERS) ? in->folder_count : GA_MAX_FOLDERS;
    st->catalog.next_folder_id = (in->next_folder_id > 0u) ? in->next_folder_id : 1u;
    memcpy(st->catalog.folders, in->folders, sizeof(st->catalog.folders));

    st->catalog.dock_pin_count = (in->dock_pin_count <= GA_MAX_DOCK_PINS) ? in->dock_pin_count : GA_MAX_DOCK_PINS;
    memcpy(st->catalog.dock_pins, in->dock_pins, sizeof(st->catalog.dock_pins));

    st->catalog.home_slot_count = (in->home_slot_count <= GA_MAX_HOME_SLOTS) ? in->home_slot_count : GA_MAX_HOME_SLOTS;
    memcpy(st->catalog.home_slots, in->home_slots, sizeof(st->catalog.home_slots));

    st->catalog.icon_override_count =
        (in->icon_override_count <= GA_MAX_ICON_OVERRIDES) ? in->icon_override_count : GA_MAX_ICON_OVERRIDES;
    memcpy(st->catalog.icon_overrides, in->icon_overrides, sizeof(st->catalog.icon_overrides));

    st->catalog.hidden_id_count = (in->hidden_id_count <= GA_MAX_APPS) ? in->hidden_id_count : GA_MAX_APPS;
    memcpy(st->catalog.hidden_ids, in->hidden_ids, sizeof(st->catalog.hidden_ids));

    st->catalog.locked_id_count = (in->locked_id_count <= GA_MAX_APPS) ? in->locked_id_count : GA_MAX_APPS;
    memcpy(st->catalog.locked_ids, in->locked_ids, sizeof(st->catalog.locked_ids));

    // Recompute hidden/locked bitsets against currently loaded catalog apps
    memset(st->catalog.hidden_bits, 0, sizeof(st->catalog.hidden_bits));
    for (uint32_t i = 0u; i < st->catalog.hidden_id_count; ++i) {
        int32_t idx = ga_catalog_find_by_id(&st->catalog, st->catalog.hidden_ids[i]);
        if (idx >= 0) {
            st->catalog.hidden_bits[(uint32_t)idx >> 6] |= (UINT64_C(1) << ((uint32_t)idx & 63u));
        }
    }
    memset(st->catalog.locked_bits, 0, sizeof(st->catalog.locked_bits));
    for (uint32_t i = 0u; i < st->catalog.locked_id_count; ++i) {
        int32_t idx = ga_catalog_find_by_id(&st->catalog, st->catalog.locked_ids[i]);
        if (idx >= 0) {
            st->catalog.locked_bits[(uint32_t)idx >> 6] |= (UINT64_C(1) << ((uint32_t)idx & 63u));
        }
    }

    st->weather = in->weather;
    st->dirty_persist = 0u;
}

size_t ga_persist_serialize(const struct ga_launcher_state *state, uint8_t *buf, size_t buf_cap) {
    if (state == nullptr || buf == nullptr) {
        return 0u;
    }
    size_t total = ga_persist_required_bytes();
    if (buf_cap < total) {
        return 0u;
    }

    struct ga_persist_v2_payload *payload =
        (struct ga_persist_v2_payload *)(buf + sizeof(struct ga_persist_header));
    ga_pack_v2(state, payload);

    struct ga_persist_header hdr = {0};
    hdr.magic = GA_PERSIST_MAGIC;
    hdr.version = GA_PERSIST_VERSION;
    hdr.payload_bytes = (uint32_t)sizeof(struct ga_persist_v2_payload);
    hdr.flags = 0u;
    hdr.checksum = ga_fnv1a64(payload, sizeof(struct ga_persist_v2_payload));
    hdr.timestamp_ms = ga_wall_time_ms();
    memcpy(buf, &hdr, sizeof(hdr));
    return total;
}

bool ga_persist_migrate_v1(struct ga_launcher_state *state, const uint8_t *v1_buf, size_t v1_len) {
    if (state == nullptr || v1_buf == nullptr || v1_len < sizeof(struct ga_persist_v1_payload)) {
        return false;
    }
    struct ga_persist_v1_payload v1;
    memcpy(&v1, v1_buf, sizeof(v1));

    state->settings.grid_cols = v1.grid_cols;
    state->settings.grid_rows = v1.grid_rows;
    state->settings.grid_row_offset = v1.grid_row_offset;
    state->settings.appearance_mode = v1.appearance_mode;
    state->settings.render_mode = v1.render_mode;
    state->settings.glass_enabled = v1.glass_enabled;
    state->settings.launcher_glass = v1.launcher_glass;
    state->settings.icon_pack_mode = v1.icon_pack_mode;
    memcpy(state->settings.optics, v1.optics, sizeof(v1.optics));

    state->catalog.dock_pin_count =
        (v1.dock_pin_count <= GA_MAX_DOCK_PINS) ? v1.dock_pin_count : GA_MAX_DOCK_PINS;
    memcpy(state->catalog.dock_pins, v1.dock_pins, sizeof(v1.dock_pins));
    state->dirty_persist = 1u;
    return true;
}

bool ga_persist_deserialize(struct ga_launcher_state *state, const uint8_t *buf, size_t buf_len) {
    if (state == nullptr || buf == nullptr || buf_len < sizeof(struct ga_persist_header)) {
        return false;
    }
    struct ga_persist_header hdr;
    memcpy(&hdr, buf, sizeof(hdr));
    if (hdr.magic != GA_PERSIST_MAGIC) {
        return false;
    }
    if (sizeof(struct ga_persist_header) + (size_t)hdr.payload_bytes > buf_len) {
        return false;
    }

    const uint8_t *payload = buf + sizeof(struct ga_persist_header);
    uint64_t calc = ga_fnv1a64(payload, hdr.payload_bytes);
    if (calc != hdr.checksum) {
        return false;
    }

    if (hdr.version == 1u) {
        return ga_persist_migrate_v1(state, payload, hdr.payload_bytes);
    }
    if (hdr.version != GA_PERSIST_VERSION || hdr.payload_bytes != sizeof(struct ga_persist_v2_payload)) {
        return false;
    }

    const struct ga_persist_v2_payload *v2 = (const struct ga_persist_v2_payload *)payload;
    ga_unpack_v2(state, v2);
    return true;
}

static bool ga_write_all_fd(int fd, const uint8_t *data, size_t len) {
    size_t written = 0u;
    while (written < len) {
        ssize_t n = write(fd, data + written, len - written);
        if (n <= 0) {
            return false;
        }
        written += (size_t)n;
    }
    return true;
}

static bool ga_save_file_impl(const struct ga_launcher_state *state, const char *path, uint32_t flags) {
    if (state == nullptr || path == nullptr || path[0] == '\0') {
        return false;
    }
    size_t total = ga_persist_required_bytes();
    uint8_t *buf = (uint8_t *)malloc(total);
    if (buf == nullptr) {
        return false;
    }
    size_t written_len = ga_persist_serialize(state, buf, total);
    if (written_len != total) {
        free(buf);
        return false;
    }
    if (flags != 0u) {
        struct ga_persist_header hdr;
        memcpy(&hdr, buf, sizeof(hdr));
        hdr.flags = flags;
        memcpy(buf, &hdr, sizeof(hdr));
    }

    char tmp_path[512];
    int n = snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", path);
    if (n <= 0 || (size_t)n >= sizeof(tmp_path)) {
        free(buf);
        return false;
    }

    int fd = open(tmp_path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) {
        free(buf);
        return false;
    }

    bool ok = ga_write_all_fd(fd, buf, total) && (fsync(fd) == 0);
    if (close(fd) != 0) {
        ok = false;
    }
    free(buf);

    if (!ok) {
        (void)unlink(tmp_path);
        return false;
    }
    if (rename(tmp_path, path) != 0) {
        (void)unlink(tmp_path);
        return false;
    }
    return true;
}

bool ga_persist_save_atomic(const struct ga_launcher_state *state, const char *path) {
    return ga_save_file_impl(state, path, 0u);
}

bool ga_persist_load(struct ga_launcher_state *state, const char *path) {
    if (state == nullptr || path == nullptr || path[0] == '\0') {
        return false;
    }
    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        return false;
    }
    struct stat st_buf;
    if (fstat(fd, &st_buf) != 0 || st_buf.st_size < (off_t)sizeof(struct ga_persist_header) ||
        st_buf.st_size > (off_t)(16 * 1024 * 1024)) {
        close(fd);
        return false;
    }
    size_t sz = (size_t)st_buf.st_size;
    uint8_t *buf = (uint8_t *)malloc(sz);
    if (buf == nullptr) {
        close(fd);
        return false;
    }
    size_t got = 0u;
    while (got < sz) {
        ssize_t r = read(fd, buf + got, sz - got);
        if (r <= 0) {
            break;
        }
        got += (size_t)r;
    }
    close(fd);

    bool ok = (got == sz) && ga_persist_deserialize(state, buf, sz);
    free(buf);
    return ok;
}

bool ga_persist_backup_to_file(const struct ga_launcher_state *state, const char *backup_path) {
    return ga_save_file_impl(state, backup_path, 1u);
}

bool ga_persist_restore_from_file(struct ga_launcher_state *state, const char *backup_path) {
    return ga_persist_load(state, backup_path);
}

bool ga_persist_migrate_legacy_kv(struct ga_launcher_state *state, const char *kv_text, size_t kv_len) {
    if (state == nullptr || kv_text == nullptr || kv_len == 0u) {
        return false;
    }
    bool applied_any = false;
    size_t pos = 0u;
    while (pos < kv_len) {
        size_t line_end = pos;
        while (line_end < kv_len && kv_text[line_end] != '\n' && kv_text[line_end] != '\r') {
            line_end++;
        }
        size_t line_len = line_end - pos;
        if (line_len > 0u && line_len < 256u) {
            char line[256];
            memcpy(line, kv_text + pos, line_len);
            line[line_len] = '\0';
            char *eq = strchr(line, '=');
            if (eq != nullptr && eq != line) {
                *eq = '\0';
                const char *k = line;
                const char *v = eq + 1;
                if (strcmp(k, "columns") == 0) {
                    state->settings.grid_cols = (uint8_t)strtoul(v, nullptr, 10);
                    applied_any = true;
                } else if (strcmp(k, "rows") == 0) {
                    state->settings.grid_rows = (uint8_t)strtoul(v, nullptr, 10);
                    applied_any = true;
                } else if (strcmp(k, "row_offset") == 0) {
                    state->settings.grid_row_offset = (int8_t)strtol(v, nullptr, 10);
                    applied_any = true;
                } else if (strcmp(k, "appearance") == 0) {
                    state->settings.appearance_mode = (uint8_t)strtoul(v, nullptr, 10);
                    applied_any = true;
                } else if (strcmp(k, "render_mode") == 0) {
                    state->settings.render_mode = (uint8_t)strtoul(v, nullptr, 10);
                    applied_any = true;
                } else if (strcmp(k, "glass_enabled") == 0) {
                    state->settings.glass_enabled = (strtoul(v, nullptr, 10) != 0u) ? 1u : 0u;
                    applied_any = true;
                } else if (strcmp(k, "launcher_glass") == 0) {
                    state->settings.launcher_glass = (strtoul(v, nullptr, 10) != 0u) ? 1u : 0u;
                    applied_any = true;
                } else if (strcmp(k, "icon_pack") == 0) {
                    state->settings.icon_pack_mode = (uint8_t)strtoul(v, nullptr, 10);
                    applied_any = true;
                } else if (strcmp(k, "cc_side") == 0) {
                    state->cc.handle_side = (uint8_t)strtoul(v, nullptr, 10);
                    applied_any = true;
                } else if (strcmp(k, "cc_opacity") == 0) {
                    state->cc.handle_opacity = strtof(v, nullptr);
                    applied_any = true;
                } else if (strcmp(k, "fahrenheit") == 0) {
                    state->weather.fahrenheit = (strtoul(v, nullptr, 10) != 0u) ? 1u : 0u;
                    applied_any = true;
                } else if (strncmp(k, "optics_", 7) == 0) {
                    unsigned long idx = strtoul(k + 7, nullptr, 10);
                    if (idx < GA_OPTICS_COUNT) {
                        state->settings.optics[idx] = (int32_t)strtol(v, nullptr, 10);
                        applied_any = true;
                    }
                }
            }
        }
        pos = line_end + 1u;
    }
    if (applied_any) {
        state->dirty_persist = 1u;
    }
    return applied_any;
}
