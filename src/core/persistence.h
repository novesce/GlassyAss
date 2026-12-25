// SPDX-License-Identifier: GPL-3.0-only
// Binary State Serialization, Atomic Disk Persistence, Backup/Restore, & Schema Migration.
#pragma once

#include "ipc_protocol.h"
#include <stddef.h>
#include <stdint.h>

struct ga_launcher_state;

struct ga_persist_header {
    alignas(64) uint32_t magic; // GA_PERSIST_MAGIC
    uint32_t version;       // GA_PERSIST_VERSION (2) or v1 (1)
    uint32_t payload_bytes;
    uint32_t flags;         // bit0=backup_archive
    uint64_t checksum;      // FNV-1a 64-bit over payload
    uint64_t timestamp_ms;
    uint32_t reserved[8];
};
_Static_assert(sizeof(struct ga_persist_header) == 64u, "ga_persist_header must be 64B");

// Minimal v1 schema for deterministic migration testing & upgrades
struct ga_persist_v1_payload {
    uint8_t  grid_cols;
    uint8_t  grid_rows;
    int8_t   grid_row_offset;
    uint8_t  appearance_mode;
    uint8_t  render_mode;
    uint8_t  glass_enabled;
    uint8_t  launcher_glass;
    uint8_t  icon_pack_mode;
    int32_t  optics[19];
    uint32_t dock_pin_count;
    uint64_t dock_pins[GA_MAX_DOCK_PINS];
};

GA_NODISCARD uint64_t ga_fnv1a64(const void *data, size_t len) GA_REPRODUCIBLE;

GA_NODISCARD size_t ga_persist_required_bytes(void) GA_UNSEQUENCED;

GA_NODISCARD size_t ga_persist_serialize(const struct ga_launcher_state *state,
                                         uint8_t *buf, size_t buf_cap);

GA_NODISCARD bool ga_persist_deserialize(struct ga_launcher_state *state,
                                         const uint8_t *buf, size_t buf_len);

// Atomic temp-file + fsync + rename persistence
GA_NODISCARD bool ga_persist_save_atomic(const struct ga_launcher_state *state, const char *path);
GA_NODISCARD bool ga_persist_load(struct ga_launcher_state *state, const char *path);

// Full single-file Backup & Restore API
GA_NODISCARD bool ga_persist_backup_to_file(const struct ga_launcher_state *state, const char *backup_path);
GA_NODISCARD bool ga_persist_restore_from_file(struct ga_launcher_state *state, const char *backup_path);

// Schema migrations (v1 binary blob & legacy key=value SharedPreferences export)
GA_NODISCARD bool ga_persist_migrate_v1(struct ga_launcher_state *state,
                                        const uint8_t *v1_buf, size_t v1_len);
GA_NODISCARD bool ga_persist_migrate_legacy_kv(struct ga_launcher_state *state,
                                               const char *kv_text, size_t kv_len);
