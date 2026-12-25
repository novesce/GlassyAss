// SPDX-License-Identifier: GPL-3.0-only
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include "catalog_soa.h"

#include <string.h>

static inline void ga_bitset_set(uint64_t *bits, uint32_t idx) {
    bits[idx >> 6] |= (UINT64_C(1) << (idx & 63u));
}

static inline void ga_bitset_clear(uint64_t *bits, uint32_t idx) {
    bits[idx >> 6] &= ~(UINT64_C(1) << (idx & 63u));
}

static inline bool ga_bitset_get(const uint64_t *bits, uint32_t idx) {
    return (bits[idx >> 6] & (UINT64_C(1) << (idx & 63u))) != 0u;
}

static inline bool ga_id_set_contains(const uint64_t *ids, uint32_t count, uint64_t id) {
    for (uint32_t i = 0u; i < count; ++i) {
        if (ids[i] == id) {
            return true;
        }
    }
    return false;
}

static inline bool ga_id_set_toggle(uint64_t *ids, uint32_t *count, uint32_t cap, uint64_t id) {
    for (uint32_t i = 0u; i < *count; ++i) {
        if (ids[i] == id) {
            ids[i] = ids[*count - 1u];
            (*count)--;
            return false; // now cleared
        }
    }
    if (*count < cap) {
        ids[(*count)++] = id;
        return true; // now set
    }
    return false;
}

// Lightweight UTF-8 Latin-1 accent & ASCII case folder (zero allocations)
uint32_t ga_fold_utf8_ascii(const char *src, size_t src_len, char *dst, size_t dst_cap) {
    if (src == nullptr || dst == nullptr || dst_cap == 0u) {
        return 0u;
    }
    size_t out = 0u;
    size_t i = 0u;
    while (i < src_len && out + 1u < dst_cap) {
        unsigned char c = (unsigned char)src[i];
        if (c == '\0') {
            break;
        }
        if (c < 0x80u) {
            if (c >= 'A' && c <= 'Z') {
                c = (unsigned char)(c + ('a' - 'A'));
            }
            dst[out++] = (char)c;
            i++;
            continue;
        }
        // Fold common UTF-8 Latin-1 Supplement (0xC3 0x80..0xBF) to base ASCII
        if (c == 0xC3u && i + 1u < src_len) {
            unsigned char b = (unsigned char)src[i + 1u];
            char folded = '\0';
            if ((b >= 0x80u && b <= 0x85u) || (b >= 0xA0u && b <= 0xA5u)) folded = 'a';
            else if (b == 0x87u || b == 0xA7u) folded = 'c';
            else if ((b >= 0x88u && b <= 0x8Bu) || (b >= 0xA8u && b <= 0xABu)) folded = 'e';
            else if ((b >= 0x8Cu && b <= 0x8Fu) || (b >= 0xACu && b <= 0xAFu)) folded = 'i';
            else if (b == 0x91u || b == 0xB1u) folded = 'n';
            else if ((b >= 0x92u && b <= 0x96u) || b == 0x98u || (b >= 0xB2u && b <= 0xB6u) || b == 0xB8u) folded = 'o';
            else if ((b >= 0x99u && b <= 0x9Cu) || (b >= 0xB9u && b <= 0xBCu)) folded = 'u';
            else if (b == 0x9Du || b == 0xBDu || b == 0xBFu) folded = 'y';
            if (folded != '\0') {
                dst[out++] = folded;
                i += 2u;
                continue;
            }
        }
        // Preserve raw UTF-8 byte for non-Latin scripts so exact/substring match still works
        dst[out++] = (char)c;
        i++;
    }
    dst[out] = '\0';
    return (uint32_t)out;
}

static inline uint32_t ga_char_bucket(unsigned char c) {
    if (c >= 'a' && c <= 'z') return (uint32_t)(c - 'a');
    if (c >= '0' && c <= '9') return 26u + (uint32_t)(c - '0');
    return 36u + ((uint32_t)(c * 29u) % 28u);
}

uint64_t ga_compute_char_mask(const char *folded, size_t len) {
    uint64_t mask = 0u;
    for (size_t i = 0u; i < len; ++i) {
        unsigned char c = (unsigned char)folded[i];
        if (c == '\0') break;
        mask |= (UINT64_C(1) << (ga_char_bucket(c) & 63u));
    }
    return mask;
}

uint64_t ga_compute_bigram_mask(const char *folded, size_t len) {
    if (folded == nullptr || len < 2u) {
        return 0u;
    }
    uint64_t mask = 0u;
    for (size_t i = 0u; i + 1u < len; ++i) {
        uint32_t h = ((uint32_t)(unsigned char)folded[i] * 31u) ^
                     ((uint32_t)(unsigned char)folded[i + 1u] * 131u);
        mask |= (UINT64_C(1) << (h & 63u));
    }
    return mask;
}

void ga_catalog_init(struct ga_catalog_soa *cat) {
    if (cat == nullptr) {
        return;
    }
    memset(cat, 0, sizeof(*cat));
    cat->next_folder_id = 1u;
    for (uint32_t i = 0u; i < GA_MAX_APPS; ++i) {
        cat->atlas_slot[i] = -1;
        cat->category[i] = -1;
    }
}

void ga_catalog_clear(struct ga_catalog_soa *cat) {
    if (cat == nullptr) {
        return;
    }
    cat->count = 0u;
    cat->padded_count = 0u;
    cat->label_arena_used = 0u;
    cat->display_arena_used = 0u;
    cat->comp_arena_used = 0u;
    memset(cat->hidden_bits, 0, sizeof(cat->hidden_bits));
    memset(cat->locked_bits, 0, sizeof(cat->locked_bits));
    memset(cat->char_mask, 0, sizeof(cat->char_mask));
    memset(cat->bigram_mask, 0, sizeof(cat->bigram_mask));
    for (uint32_t i = 0u; i < GA_MAX_APPS; ++i) {
        cat->atlas_slot[i] = -1;
        cat->category[i] = -1;
    }
}

int32_t ga_catalog_find_by_id(const struct ga_catalog_soa *cat, uint64_t app_id) {
    if (cat == nullptr || app_id == 0u) {
        return -1;
    }
    for (uint32_t i = 0u; i < cat->count; ++i) {
        if (cat->app_id[i] == app_id) {
            return (int32_t)i;
        }
    }
    return -1;
}

static void ga_catalog_refresh_folder_indices(struct ga_catalog_soa *cat) {
    for (uint32_t f = 0u; f < GA_MAX_FOLDERS; ++f) {
        struct ga_folder *fld = &cat->folders[f];
        if (!fld->active) {
            continue;
        }
        for (uint16_t m = 0u; m < fld->member_count; ++m) {
            int32_t idx = ga_catalog_find_by_id(cat, fld->member_app_ids[m]);
            fld->member_indices[m] = (idx >= 0) ? (uint32_t)idx : UINT32_MAX;
        }
    }
}

static bool ga_catalog_append_string(char *arena, uint32_t arena_cap, uint32_t *used,
                                     const char *src, uint32_t src_len,
                                     uint32_t *out_off, uint16_t *out_len) {
    if (*used + src_len + 1u > arena_cap) {
        return false;
    }
    uint32_t off = *used;
    if (src_len > 0u) {
        memcpy(arena + off, src, src_len);
    }
    arena[off + src_len] = '\0';
    *used = off + src_len + 1u;
    *out_off = off;
    *out_len = (uint16_t)src_len;
    return true;
}

uint32_t ga_catalog_ingest_batch(struct ga_catalog_soa *cat,
                                 const struct ga_app_wire_record *records,
                                 uint32_t count,
                                 bool replace_all) {
    if (cat == nullptr || records == nullptr) {
        return 0u;
    }
    if (replace_all) {
        ga_catalog_clear(cat);
    }

    uint32_t ingested = 0u;
    char folded_buf[GA_MAX_LABEL_BYTES];

    for (uint32_t r = 0u; r < count; ++r) {
        const struct ga_app_wire_record *rec = &records[r];
        if (rec->app_id == 0u) {
            continue;
        }

        int32_t existing = ga_catalog_find_by_id(cat, rec->app_id);
        uint32_t slot;
        if (existing >= 0) {
            slot = (uint32_t)existing;
        } else {
            if (cat->count >= GA_MAX_APPS) {
                break;
            }
            slot = cat->count++;
            cat->opened_ms[slot] = 0;
            cat->use_count[slot] = 0u;
            cat->atlas_slot[slot] = -1;
        }

        size_t disp_len = strnlen(rec->label, GA_MAX_LABEL_BYTES);
        size_t comp_len = strnlen(rec->component, GA_MAX_COMPONENT_BYTES);
        uint32_t fold_len = ga_fold_utf8_ascii(rec->label, disp_len, folded_buf, sizeof(folded_buf));

        uint32_t l_off = 0u, d_off = 0u, c_off = 0u;
        uint16_t l_len = 0u, d_len = 0u, c_len = 0u;

        bool ok_l = ga_catalog_append_string(cat->label_arena, GA_CATALOG_LABEL_ARENA_BYTES,
                                             &cat->label_arena_used, folded_buf, fold_len, &l_off, &l_len);
        bool ok_d = ga_catalog_append_string(cat->display_arena, GA_CATALOG_DISPLAY_ARENA_BYTES,
                                             &cat->display_arena_used, rec->label, (uint32_t)disp_len, &d_off, &d_len);
        bool ok_c = ga_catalog_append_string(cat->comp_arena, GA_CATALOG_COMP_ARENA_BYTES,
                                             &cat->comp_arena_used, rec->component, (uint32_t)comp_len, &c_off, &c_len);
        if (!ok_l || !ok_d || !ok_c) {
            if (existing < 0) {
                cat->count--;
            }
            break;
        }

        cat->app_id[slot]      = rec->app_id;
        cat->revision[slot]    = rec->revision;
        cat->user_serial[slot] = rec->user_serial;
        cat->flags[slot]       = rec->flags;
        cat->category[slot]    = (int32_t)rec->category;
        cat->badge_count[slot] = rec->badge_count;
        cat->install_time[slot]= rec->install_time;

        cat->label_off[slot]   = l_off;
        cat->label_len[slot]   = l_len;
        cat->display_off[slot] = d_off;
        cat->display_len[slot] = d_len;
        cat->comp_off[slot]    = c_off;
        cat->comp_len[slot]    = c_len;

        cat->char_mask[slot]   = ga_compute_char_mask(folded_buf, fold_len);
        cat->bigram_mask[slot] = ga_compute_bigram_mask(folded_buf, fold_len);

        if (ga_id_set_contains(cat->hidden_ids, cat->hidden_id_count, rec->app_id)) {
            ga_bitset_set(cat->hidden_bits, slot);
        } else {
            ga_bitset_clear(cat->hidden_bits, slot);
        }
        if (ga_id_set_contains(cat->locked_ids, cat->locked_id_count, rec->app_id)) {
            ga_bitset_set(cat->locked_bits, slot);
        } else {
            ga_bitset_clear(cat->locked_bits, slot);
        }

        ingested++;
    }

    // Pad tail chunk to TUNED_SOA_CHUNK_WIDTH with inert zero masks for branchless SIMD loops
    uint32_t padded = (cat->count + (TUNED_SOA_CHUNK_WIDTH - 1u)) & ~(TUNED_SOA_CHUNK_WIDTH - 1u);
    if (padded > GA_MAX_APPS) {
        padded = GA_MAX_APPS;
    }
    for (uint32_t i = cat->count; i < padded; ++i) {
        cat->app_id[i] = 0u;
        cat->char_mask[i] = 0u;
        cat->bigram_mask[i] = 0u;
        cat->label_off[i] = 0u;
        cat->label_len[i] = 0u;
    }
    cat->padded_count = padded;
    cat->generation++;
    ga_catalog_refresh_folder_indices(cat);
    return ingested;
}

void ga_catalog_apply_badges(struct ga_catalog_soa *cat,
                             const uint64_t *app_ids,
                             const uint32_t *counts,
                             uint32_t n) {
    if (cat == nullptr || app_ids == nullptr || counts == nullptr) {
        return;
    }
    for (uint32_t i = 0u; i < n; ++i) {
        int32_t idx = ga_catalog_find_by_id(cat, app_ids[i]);
        if (idx >= 0) {
            cat->badge_count[idx] = counts[i];
        }
    }
}

bool ga_catalog_toggle_hidden(struct ga_catalog_soa *cat, uint64_t app_id) {
    if (cat == nullptr || app_id == 0u) {
        return false;
    }
    bool now_hidden = ga_id_set_toggle(cat->hidden_ids, &cat->hidden_id_count, GA_MAX_APPS, app_id);
    int32_t idx = ga_catalog_find_by_id(cat, app_id);
    if (idx >= 0) {
        if (now_hidden) {
            ga_bitset_set(cat->hidden_bits, (uint32_t)idx);
        } else {
            ga_bitset_clear(cat->hidden_bits, (uint32_t)idx);
        }
    }
    return now_hidden;
}

bool ga_catalog_is_hidden(const struct ga_catalog_soa *cat, uint32_t idx) {
    if (cat == nullptr || idx >= cat->count) {
        return false;
    }
    return ga_bitset_get(cat->hidden_bits, idx);
}

bool ga_catalog_toggle_locked(struct ga_catalog_soa *cat, uint64_t app_id) {
    if (cat == nullptr || app_id == 0u) {
        return false;
    }
    bool now_locked = ga_id_set_toggle(cat->locked_ids, &cat->locked_id_count, GA_MAX_APPS, app_id);
    int32_t idx = ga_catalog_find_by_id(cat, app_id);
    if (idx >= 0) {
        if (now_locked) {
            ga_bitset_set(cat->locked_bits, (uint32_t)idx);
        } else {
            ga_bitset_clear(cat->locked_bits, (uint32_t)idx);
        }
    }
    return now_locked;
}

bool ga_catalog_is_locked(const struct ga_catalog_soa *cat, uint32_t idx) {
    if (cat == nullptr || idx >= cat->count) {
        return false;
    }
    return ga_bitset_get(cat->locked_bits, idx);
}

int32_t ga_catalog_create_folder(struct ga_catalog_soa *cat,
                                 const char *title,
                                 uint16_t page,
                                 uint64_t first_app_id,
                                 uint64_t second_app_id) {
    if (cat == nullptr) {
        return -1;
    }
    for (uint32_t f = 0u; f < GA_MAX_FOLDERS; ++f) {
        if (!cat->folders[f].active) {
            struct ga_folder *fld = &cat->folders[f];
            memset(fld, 0, sizeof(*fld));
            fld->folder_id = cat->next_folder_id++;
            if (fld->folder_id == 0u) {
                fld->folder_id = cat->next_folder_id++;
            }
            fld->page = page;
            fld->active = 1u;
            if (title != nullptr && title[0] != '\0') {
                size_t n = strnlen(title, GA_MAX_LABEL_BYTES - 1u);
                memcpy(fld->title, title, n);
                fld->title[n] = '\0';
            } else {
                memcpy(fld->title, "Folder", 7u);
            }
            if (first_app_id != 0u) {
                fld->member_app_ids[fld->member_count] = first_app_id;
                int32_t idx = ga_catalog_find_by_id(cat, first_app_id);
                fld->member_indices[fld->member_count] = (idx >= 0) ? (uint32_t)idx : UINT32_MAX;
                fld->member_count++;
            }
            if (second_app_id != 0u && second_app_id != first_app_id) {
                fld->member_app_ids[fld->member_count] = second_app_id;
                int32_t idx = ga_catalog_find_by_id(cat, second_app_id);
                fld->member_indices[fld->member_count] = (idx >= 0) ? (uint32_t)idx : UINT32_MAX;
                fld->member_count++;
            }
            cat->folder_count++;
            return (int32_t)fld->folder_id;
        }
    }
    return -1;
}

bool ga_catalog_merge_into_folder(struct ga_catalog_soa *cat, uint32_t folder_id, uint64_t app_id) {
    if (cat == nullptr || folder_id == 0u || app_id == 0u) {
        return false;
    }
    for (uint32_t f = 0u; f < GA_MAX_FOLDERS; ++f) {
        struct ga_folder *fld = &cat->folders[f];
        if (!fld->active || fld->folder_id != folder_id) {
            continue;
        }
        for (uint16_t m = 0u; m < fld->member_count; ++m) {
            if (fld->member_app_ids[m] == app_id) {
                return true; // Already a member
            }
        }
        if (fld->member_count >= GA_MAX_FOLDER_ITEMS) {
            return false;
        }
        fld->member_app_ids[fld->member_count] = app_id;
        int32_t idx = ga_catalog_find_by_id(cat, app_id);
        fld->member_indices[fld->member_count] = (idx >= 0) ? (uint32_t)idx : UINT32_MAX;
        fld->member_count++;
        return true;
    }
    return false;
}

bool ga_catalog_remove_from_folder(struct ga_catalog_soa *cat, uint32_t folder_id, uint64_t app_id) {
    if (cat == nullptr || folder_id == 0u || app_id == 0u) {
        return false;
    }
    for (uint32_t f = 0u; f < GA_MAX_FOLDERS; ++f) {
        struct ga_folder *fld = &cat->folders[f];
        if (!fld->active || fld->folder_id != folder_id) {
            continue;
        }
        for (uint16_t m = 0u; m < fld->member_count; ++m) {
            if (fld->member_app_ids[m] == app_id) {
                for (uint16_t k = m; k + 1u < fld->member_count; ++k) {
                    fld->member_app_ids[k] = fld->member_app_ids[k + 1u];
                    fld->member_indices[k] = fld->member_indices[k + 1u];
                }
                fld->member_count--;
                if (fld->member_count == 0u) {
                    fld->active = 0u;
                    if (cat->folder_count > 0u) {
                        cat->folder_count--;
                    }
                }
                return true;
            }
        }
    }
    return false;
}

bool ga_catalog_pin_dock(struct ga_catalog_soa *cat, uint64_t app_id) {
    if (cat == nullptr || app_id == 0u) {
        return false;
    }
    for (uint32_t i = 0u; i < cat->dock_pin_count; ++i) {
        if (cat->dock_pins[i] == app_id) {
            return true;
        }
    }
    if (cat->dock_pin_count >= GA_MAX_DOCK_PINS) {
        return false;
    }
    cat->dock_pins[cat->dock_pin_count++] = app_id;
    return true;
}

bool ga_catalog_unpin_dock(struct ga_catalog_soa *cat, uint64_t app_id) {
    if (cat == nullptr || app_id == 0u) {
        return false;
    }
    for (uint32_t i = 0u; i < cat->dock_pin_count; ++i) {
        if (cat->dock_pins[i] == app_id) {
            for (uint32_t k = i; k + 1u < cat->dock_pin_count; ++k) {
                cat->dock_pins[k] = cat->dock_pins[k + 1u];
            }
            cat->dock_pin_count--;
            cat->dock_pins[cat->dock_pin_count] = 0u;
            return true;
        }
    }
    return false;
}

bool ga_catalog_set_icon_override(struct ga_catalog_soa *cat, uint64_t app_id, const char *spec) {
    if (cat == nullptr || app_id == 0u) {
        return false;
    }
    // Empty or null spec removes override
    if (spec == nullptr || spec[0] == '\0') {
        for (uint32_t i = 0u; i < GA_MAX_ICON_OVERRIDES; ++i) {
            if (cat->icon_overrides[i].active && cat->icon_overrides[i].app_id == app_id) {
                cat->icon_overrides[i].active = 0u;
                cat->icon_overrides[i].app_id = 0u;
                cat->icon_overrides[i].spec[0] = '\0';
                if (cat->icon_override_count > 0u) {
                    cat->icon_override_count--;
                }
                return true;
            }
        }
        return false;
    }

    int32_t free_slot = -1;
    for (uint32_t i = 0u; i < GA_MAX_ICON_OVERRIDES; ++i) {
        if (cat->icon_overrides[i].active && cat->icon_overrides[i].app_id == app_id) {
            size_t n = strnlen(spec, GA_MAX_ICON_OVERRIDE_SPEC - 1u);
            memcpy(cat->icon_overrides[i].spec, spec, n);
            cat->icon_overrides[i].spec[n] = '\0';
            return true;
        }
        if (!cat->icon_overrides[i].active && free_slot < 0) {
            free_slot = (int32_t)i;
        }
    }
    if (free_slot < 0) {
        return false;
    }
    struct ga_icon_override *ov = &cat->icon_overrides[free_slot];
    ov->app_id = app_id;
    size_t n = strnlen(spec, GA_MAX_ICON_OVERRIDE_SPEC - 1u);
    memcpy(ov->spec, spec, n);
    ov->spec[n] = '\0';
    ov->active = 1u;
    cat->icon_override_count++;
    return true;
}

const char *ga_catalog_get_icon_override(const struct ga_catalog_soa *cat, uint64_t app_id) {
    if (cat == nullptr || app_id == 0u) {
        return nullptr;
    }
    for (uint32_t i = 0u; i < GA_MAX_ICON_OVERRIDES; ++i) {
        if (cat->icon_overrides[i].active && cat->icon_overrides[i].app_id == app_id) {
            return cat->icon_overrides[i].spec;
        }
    }
    return nullptr;
}

void ga_catalog_record_launch(struct ga_catalog_soa *cat, uint64_t app_id, int64_t now_ms) {
    int32_t idx = ga_catalog_find_by_id(cat, app_id);
    if (idx >= 0) {
        cat->opened_ms[idx] = now_ms;
        if (cat->use_count[idx] < UINT32_MAX) {
            cat->use_count[idx]++;
        }
    }
}

uint32_t ga_catalog_set_shortcuts(struct ga_catalog_soa *cat,
                                  uint64_t app_id,
                                  const struct ga_app_shortcut *shortcuts,
                                  uint32_t count) {
    if (cat == nullptr || app_id == 0u) {
        return 0u;
    }
    // Compact out existing shortcuts for this app_id
    uint32_t write = 0u;
    for (uint32_t i = 0u; i < cat->shortcut_count; ++i) {
        if (cat->shortcuts[i].app_id != app_id) {
            if (write != i) {
                cat->shortcuts[write] = cat->shortcuts[i];
            }
            write++;
        }
    }
    cat->shortcut_count = write;

    if (shortcuts == nullptr || count == 0u) {
        return 0u;
    }
    uint32_t added = 0u;
    uint32_t limit = (count > GA_MAX_SHORTCUTS) ? GA_MAX_SHORTCUTS : count;
    for (uint32_t i = 0u; i < limit && cat->shortcut_count < GA_MAX_SHORTCUT_POOL; ++i) {
        cat->shortcuts[cat->shortcut_count] = shortcuts[i];
        cat->shortcuts[cat->shortcut_count].app_id = app_id;
        cat->shortcut_count++;
        added++;
    }
    return added;
}

uint32_t ga_catalog_get_shortcuts(const struct ga_catalog_soa *cat,
                                  uint64_t app_id,
                                  struct ga_app_shortcut *out_shortcuts,
                                  uint32_t max_out) {
    if (cat == nullptr || app_id == 0u || out_shortcuts == nullptr || max_out == 0u) {
        return 0u;
    }
    uint32_t found = 0u;
    for (uint32_t i = 0u; i < cat->shortcut_count && found < max_out; ++i) {
        if (cat->shortcuts[i].app_id == app_id) {
            out_shortcuts[found++] = cat->shortcuts[i];
        }
    }
    return found;
}
