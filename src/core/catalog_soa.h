// SPDX-License-Identifier: GPL-3.0-only
// Cache-Line Aligned Structure-of-Arrays (SoA) App Catalog.
// Strictly zero heap allocations during scroll, search, or render.
#pragma once

#include "ipc_protocol.h"
#include <stddef.h>
#include <stdint.h>

enum {
    GA_CATALOG_LABEL_ARENA_BYTES   = GA_MAX_APPS * 64u,
    GA_CATALOG_DISPLAY_ARENA_BYTES = GA_MAX_APPS * 64u,
    GA_CATALOG_COMP_ARENA_BYTES    = GA_MAX_APPS * 128u,
    GA_MAX_HOME_SLOTS              = 512u,
    GA_MAX_ICON_OVERRIDES          = 256u,
    GA_MAX_ICON_OVERRIDE_SPEC      = 64u,
    GA_MAX_SHORTCUT_POOL           = 1024u,
    GA_MAX_SHORTCUT_ID_BYTES       = 64u,
};

_Static_assert((GA_MAX_APPS % TUNED_SOA_CHUNK_WIDTH) == 0u,
               "GA_MAX_APPS must be a multiple of TUNED_SOA_CHUNK_WIDTH");

enum ga_app_flag : uint32_t {
    GA_APP_FLAG_SYSTEM       = 1u << 0,
    GA_APP_FLAG_GAME         = 1u << 1,
    GA_APP_FLAG_WORK_PROFILE = 1u << 2,
    GA_APP_FLAG_MINI_APP     = 1u << 3,
    GA_APP_FLAG_EXPORTED     = 1u << 4,
};

enum ga_home_slot_kind : uint8_t {
    GA_HOME_SLOT_EMPTY  = 0,
    GA_HOME_SLOT_APP    = 1,
    GA_HOME_SLOT_FOLDER = 2,
};

struct ga_folder {
    uint32_t folder_id;
    uint16_t member_count;
    uint16_t page;
    uint16_t grid_slot;
    uint8_t  active;
    uint8_t  reserved;
    char     title[GA_MAX_LABEL_BYTES];
    uint64_t member_app_ids[GA_MAX_FOLDER_ITEMS];
    uint32_t member_indices[GA_MAX_FOLDER_ITEMS];
};

struct ga_home_slot {
    uint8_t  kind;      // enum ga_home_slot_kind
    uint8_t  page;
    uint16_t cell;
    uint32_t reserved;
    uint64_t target_id; // app_id or folder_id
};

struct ga_icon_override {
    uint64_t app_id;
    char     spec[GA_MAX_ICON_OVERRIDE_SPEC]; // "ws:..." or "pack:..."
    uint8_t  active;
    uint8_t  reserved[7];
};

struct ga_app_shortcut {
    uint64_t app_id;
    uint32_t flags;
    uint32_t rank;
    char     shortcut_id[GA_MAX_SHORTCUT_ID_BYTES];
    char     label[GA_MAX_LABEL_BYTES];
};

struct ga_catalog_soa {
    alignas(TUNED_CACHELINE_ALIGN) uint32_t count;
    uint32_t padded_count; // Rounded up to TUNED_SOA_CHUNK_WIDTH
    uint32_t label_arena_used;
    uint32_t display_arena_used;
    uint32_t comp_arena_used;
    uint32_t next_folder_id;
    uint32_t generation;

    // 64B-aligned SoA hot columns
    alignas(TUNED_CACHELINE_ALIGN) uint64_t app_id[GA_MAX_APPS];
    alignas(TUNED_CACHELINE_ALIGN) uint64_t revision[GA_MAX_APPS];
    alignas(TUNED_CACHELINE_ALIGN) uint32_t user_serial[GA_MAX_APPS];
    alignas(TUNED_CACHELINE_ALIGN) uint32_t flags[GA_MAX_APPS];
    alignas(TUNED_CACHELINE_ALIGN) int32_t  category[GA_MAX_APPS];
    alignas(TUNED_CACHELINE_ALIGN) uint32_t badge_count[GA_MAX_APPS];
    alignas(TUNED_CACHELINE_ALIGN) int64_t  install_time[GA_MAX_APPS];
    alignas(TUNED_CACHELINE_ALIGN) int64_t  opened_ms[GA_MAX_APPS];
    alignas(TUNED_CACHELINE_ALIGN) uint32_t use_count[GA_MAX_APPS];
    alignas(TUNED_CACHELINE_ALIGN) int32_t  atlas_slot[GA_MAX_APPS];

    alignas(TUNED_CACHELINE_ALIGN) uint32_t label_off[GA_MAX_APPS];
    alignas(TUNED_CACHELINE_ALIGN) uint16_t label_len[GA_MAX_APPS];
    alignas(TUNED_CACHELINE_ALIGN) uint32_t display_off[GA_MAX_APPS];
    alignas(TUNED_CACHELINE_ALIGN) uint16_t display_len[GA_MAX_APPS];
    alignas(TUNED_CACHELINE_ALIGN) uint32_t comp_off[GA_MAX_APPS];
    alignas(TUNED_CACHELINE_ALIGN) uint16_t comp_len[GA_MAX_APPS];

    alignas(TUNED_CACHELINE_ALIGN) uint64_t char_mask[GA_MAX_APPS];
    alignas(TUNED_CACHELINE_ALIGN) uint64_t bigram_mask[GA_MAX_APPS];

    // Hidden & Locked bitsets (indexed by app slot, preserved by app_id across re-ingest)
    alignas(TUNED_CACHELINE_ALIGN) uint64_t hidden_bits[GA_MAX_APPS / 64u];
    alignas(TUNED_CACHELINE_ALIGN) uint64_t locked_bits[GA_MAX_APPS / 64u];

    // Stable app_id sets for hidden/locked preservation across catalog rescans
    uint64_t hidden_ids[GA_MAX_APPS];
    uint32_t hidden_id_count;
    uint64_t locked_ids[GA_MAX_APPS];
    uint32_t locked_id_count;

    // Folders, Dock pins, Home icon slots, Custom icon overrides, Shortcuts
    struct ga_folder        folders[GA_MAX_FOLDERS];
    uint32_t                folder_count;
    uint64_t                dock_pins[GA_MAX_DOCK_PINS];
    uint32_t                dock_pin_count;
    struct ga_home_slot     home_slots[GA_MAX_HOME_SLOTS];
    uint32_t                home_slot_count;
    struct ga_icon_override icon_overrides[GA_MAX_ICON_OVERRIDES];
    uint32_t                icon_override_count;
    struct ga_app_shortcut  shortcuts[GA_MAX_SHORTCUT_POOL];
    uint32_t                shortcut_count;

    // Packed string arenas
    alignas(TUNED_CACHELINE_ALIGN) char label_arena[GA_CATALOG_LABEL_ARENA_BYTES];
    alignas(TUNED_CACHELINE_ALIGN) char display_arena[GA_CATALOG_DISPLAY_ARENA_BYTES];
    alignas(TUNED_CACHELINE_ALIGN) char comp_arena[GA_CATALOG_COMP_ARENA_BYTES];
};

// Text folding & bloom signature helpers (shared with fuzzy_search)
GA_NODISCARD uint32_t ga_fold_utf8_ascii(const char *src, size_t src_len, char *dst, size_t dst_cap);
GA_NODISCARD uint64_t ga_compute_char_mask(const char *folded, size_t len) GA_REPRODUCIBLE;
GA_NODISCARD uint64_t ga_compute_bigram_mask(const char *folded, size_t len) GA_REPRODUCIBLE;

void ga_catalog_init(struct ga_catalog_soa *cat);
void ga_catalog_clear(struct ga_catalog_soa *cat);

GA_NODISCARD uint32_t ga_catalog_ingest_batch(struct ga_catalog_soa *cat,
                                              const struct ga_app_wire_record *records,
                                              uint32_t count,
                                              bool replace_all);

GA_NODISCARD int32_t ga_catalog_find_by_id(const struct ga_catalog_soa *cat, uint64_t app_id);

void ga_catalog_apply_badges(struct ga_catalog_soa *cat,
                             const uint64_t *app_ids,
                             const uint32_t *counts,
                             uint32_t n);

GA_NODISCARD bool ga_catalog_toggle_hidden(struct ga_catalog_soa *cat, uint64_t app_id);
GA_NODISCARD bool ga_catalog_is_hidden(const struct ga_catalog_soa *cat, uint32_t idx);

GA_NODISCARD bool ga_catalog_toggle_locked(struct ga_catalog_soa *cat, uint64_t app_id);
GA_NODISCARD bool ga_catalog_is_locked(const struct ga_catalog_soa *cat, uint32_t idx);

GA_NODISCARD int32_t ga_catalog_create_folder(struct ga_catalog_soa *cat,
                                              const char *title,
                                              uint16_t page,
                                              uint64_t first_app_id,
                                              uint64_t second_app_id);

GA_NODISCARD bool ga_catalog_merge_into_folder(struct ga_catalog_soa *cat,
                                               uint32_t folder_id,
                                               uint64_t app_id);

GA_NODISCARD bool ga_catalog_remove_from_folder(struct ga_catalog_soa *cat,
                                                uint32_t folder_id,
                                                uint64_t app_id);

GA_NODISCARD bool ga_catalog_pin_dock(struct ga_catalog_soa *cat, uint64_t app_id);
GA_NODISCARD bool ga_catalog_unpin_dock(struct ga_catalog_soa *cat, uint64_t app_id);

GA_NODISCARD bool ga_catalog_set_icon_override(struct ga_catalog_soa *cat,
                                               uint64_t app_id,
                                               const char *spec);
GA_NODISCARD const char *ga_catalog_get_icon_override(const struct ga_catalog_soa *cat, uint64_t app_id);

void ga_catalog_record_launch(struct ga_catalog_soa *cat, uint64_t app_id, int64_t now_ms);

GA_NODISCARD uint32_t ga_catalog_set_shortcuts(struct ga_catalog_soa *cat,
                                               uint64_t app_id,
                                               const struct ga_app_shortcut *shortcuts,
                                               uint32_t count);
GA_NODISCARD uint32_t ga_catalog_get_shortcuts(const struct ga_catalog_soa *cat,
                                               uint64_t app_id,
                                               struct ga_app_shortcut *out_shortcuts,
                                               uint32_t max_out);
