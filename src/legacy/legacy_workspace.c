// SPDX-License-Identifier: GPL-3.0-only
#include "legacy_workspace.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static const struct ga_legacy_palette GA_LEGACY_PALETTES[GA_LEGACY_PALETTE_COUNT] = {
    { "Original",   0xff0a142cu, 0xffe0f5ffu },
    { "Midnight",   0xff101932u, 0xffa3c7ffu },
    { "Lagoon",     0xff093a39u, 0xff9aefd4u },
    { "Orchid",     0xff392456u, 0xffe2c5ffu },
    { "Terracotta", 0xff572d27u, 0xffffc49bu },
    { "Graphite",   0xff17181du, 0xffd0d4dfu },
};

int32_t ga_legacy_plan(
    int32_t width_dp,
    int32_t height_dp,
    int32_t density_q8,
    int32_t heap_mb) GA_UNSEQUENCED {
    unsigned columns = width_dp < 288 ? 3u : width_dp < 460 ? 4u : width_dp < 540 ? 5u :
                       width_dp < 640 ? 6u : width_dp < 720 ? 7u : 8u;
    unsigned dp = (height_dp < 360 || width_dp < 288) ? 36u : 52u;
    unsigned scale = density_q8 < 64 ? 64u : density_q8 > 2048 ? 2048u : (unsigned)density_q8;
    unsigned px = (scale * dp + 128u) >> 8;
    unsigned max_px = heap_mb < 24 ? 48u : 80u;
    if (px < 20u) px = 20u;
    if (px > max_px) px = max_px;
    unsigned kb = heap_mb < 16 ? 128u : heap_mb < 32 ? 256u : heap_mb < 64 ? 512u : 1024u;
    unsigned count = kb >> (px <= 32u ? 2u : px <= 45u ? 3u : px <= 64u ? 4u : 5u);
    if (count > 96u) count = 96u;
    return (int32_t)(columns | (px << 8) | (count << 16));
}

struct ga_legacy_palette ga_legacy_palette_get(int32_t palette_idx) GA_UNSEQUENCED {
    if (palette_idx < 0) palette_idx = 0;
    if (palette_idx >= (int32_t)GA_LEGACY_PALETTE_COUNT) {
        palette_idx = (int32_t)GA_LEGACY_PALETTE_COUNT - 1;
    }
    return GA_LEGACY_PALETTES[palette_idx];
}

static inline int32_t ga_dp(const struct ga_legacy_state *st, int32_t n) {
    return (int32_t)lroundf((float)n * st->density);
}

static void ga_copy_str(char *dst, size_t cap, const char *src) {
    if (cap == 0u) return;
    if (src == nullptr) {
        dst[0] = '\0';
        return;
    }
    size_t len = strlen(src);
    if (len >= cap) len = cap - 1u;
    memcpy(dst, src, len);
    dst[len] = '\0';
}

static void ga_copy_lower(char *dst, size_t cap, const char *src) {
    if (cap == 0u) return;
    if (src == nullptr) {
        dst[0] = '\0';
        return;
    }
    size_t i = 0u;
    while (src[i] != '\0' && i + 1u < cap) {
        dst[i] = (char)tolower((unsigned char)src[i]);
        ++i;
    }
    dst[i] = '\0';
}

static bool ga_pkg_ends_with(const char *component, const char *suffix) {
    const char *slash = strchr(component, '/');
    size_t pkg_len = slash != nullptr ? (size_t)(slash - component) : strlen(component);
    size_t suf_len = strlen(suffix);
    if (pkg_len < suf_len) return false;
    return memcmp(component + (pkg_len - suf_len), suffix, suf_len) == 0;
}

static bool ga_is_pinned(const struct ga_legacy_state *st, const char *component) {
    for (uint32_t i = 0u; i < st->pin_count; ++i) {
        if (strcmp(st->pins[i], component) == 0) {
            return true;
        }
    }
    return false;
}

static void ga_rebuild_pins_and_desktop(struct ga_legacy_state *st) {
    // Re-resolve pin_app_idx against currently installed apps and drop vanished apps
    // while keeping pins order identical to Workspace.showPins().
    char kept_pins[GA_LEGACY_MAX_PINS][GA_MAX_COMPONENT_BYTES];
    uint16_t kept_idx[GA_LEGACY_MAX_PINS];
    uint32_t kept = 0u;

    for (uint32_t p = 0u; p < st->pin_count && kept < GA_LEGACY_MAX_PINS; ++p) {
        if (st->pins[p][0] == '\0') continue;
        for (uint32_t a = 0u; a < st->all_count; ++a) {
            if (strcmp(st->all[a].component, st->pins[p]) == 0) {
                ga_copy_str(kept_pins[kept], GA_MAX_COMPONENT_BYTES, st->pins[p]);
                kept_idx[kept] = (uint16_t)a;
                ++kept;
                break;
            }
        }
    }

    st->pin_count = kept;
    for (uint32_t i = 0u; i < kept; ++i) {
        ga_copy_str(st->pins[i], GA_MAX_COMPONENT_BYTES, kept_pins[i]);
        st->pin_app_idx[i] = kept_idx[i];
    }

    // Build desktop list = all apps NOT in pins.
    st->desktop_count = 0u;
    for (uint32_t a = 0u; a < st->all_count; ++a) {
        if (!ga_is_pinned(st, st->all[a].component)) {
            st->desktop_idx[st->desktop_count++] = (uint16_t)a;
        }
    }
}

void ga_legacy_init(
    struct ga_legacy_state *st,
    int32_t width_px,
    int32_t height_px,
    float density,
    int32_t heap_mb,
    int32_t api_level) {
    if (st == nullptr) return;
    memset(st, 0, sizeof(*st));

    st->width_px = width_px > 0 ? width_px : 320;
    st->height_px = height_px > 0 ? height_px : 480;
    st->density = density > 0.1f ? density : 1.0f;
    st->heap_mb = heap_mb > 0 ? heap_mb : 64;
    st->api_level = api_level > 0 ? api_level : 26;

    int32_t w_dp = (int32_t)lroundf((float)st->width_px / st->density);
    int32_t h_dp = (int32_t)lroundf((float)st->height_px / st->density);
    int32_t density_q8 = (int32_t)lroundf(st->density * 256.0f);
    int32_t sizes = ga_legacy_plan(w_dp, h_dp, density_q8, st->heap_mb);

    st->auto_cols = sizes & 255;
    st->edge_px = (sizes >> 8) & 255;
    st->cache_limit = (sizes >> 16) & 255;
    st->icon_dp = (st->height_px < ga_dp(st, 360) || st->width_px < ga_dp(st, 288)) ? 36 : 52;

    st->early_canvas = (st->api_level == 1 || st->api_level == 2);
    st->softkeys_available = ga_legacy_softkeys_supported(st->api_level);

    ga_legacy_apply_style(st, 0, 0, 100, true, 0);
    ga_legacy_show_page(st, 0, false);
}

void ga_legacy_apply_style(
    struct ga_legacy_state *st,
    int32_t palette,
    int32_t requested_cols,
    int32_t scale_pct,
    bool show_labels,
    int32_t grid_height_px) {
    if (st == nullptr) return;

    if (palette < 0) palette = 0;
    if (palette >= (int32_t)GA_LEGACY_PALETTE_COUNT) {
        palette = (int32_t)GA_LEGACY_PALETTE_COUNT - 1;
    }
    st->palette = palette;
    st->requested_cols = requested_cols;
    st->scale_pct = scale_pct > 0 ? scale_pct : 100;
    st->show_labels = show_labels;

    int32_t dp50 = ga_dp(st, 50);
    if (dp50 < 1) dp50 = 1;
    int32_t max_cols = st->width_px / dp50;
    if (max_cols < 2) max_cols = 2;

    if (requested_cols == 0) {
        st->columns = st->auto_cols;
    } else {
        int32_t c = requested_cols;
        if (c < 2) c = 2;
        if (c > max_cols) c = max_cols;
        st->columns = c;
    }

    int32_t denom = st->columns > 4 ? st->columns : 4;
    int32_t max_side = (st->width_px - ga_dp(st, 16)) / denom - ga_dp(st, 6);
    int32_t min_side = ga_dp(st, 24);
    if (max_side < min_side) max_side = min_side;

    st->icon_side = ga_dp(st, st->icon_dp) * st->scale_pct / 100;
    if (requested_cols != 0 || st->scale_pct != 100) {
        if (st->icon_side > max_side) st->icon_side = max_side;
    }
    if (st->icon_side < 1) st->icon_side = 1;

    if (grid_height_px > 0) {
        st->grid_height_px = grid_height_px;
    }
    if (st->grid_height_px > 0) {
        int32_t row_div = st->icon_side + ga_dp(st, 36);
        if (row_div < 1) row_div = 1;
        int32_t rows = st->grid_height_px / row_div;
        if (rows < 1) rows = 1;
        if (rows > 7) rows = 7;
        st->rows = rows;
        int32_t ch = st->grid_height_px / rows;
        int32_t min_ch = st->icon_side + ga_dp(st, 28);
        st->cell_height = ch > min_ch ? ch : min_ch;
        st->page_size = st->rows * st->columns;
    } else {
        st->rows = 1;
        st->cell_height = st->icon_side + ga_dp(st, 32);
        st->page_size = st->columns;
    }

    if (st->page_size < 1) st->page_size = 1;
    ga_legacy_show_page(st, st->first, st->library);
}

// In-place binary insertion sort (zero allocations, stable, fast for <= 512 apps).
static void ga_sort_apps(struct ga_legacy_app *apps, uint32_t count) {
    for (uint32_t i = 1u; i < count; ++i) {
        struct ga_legacy_app key = apps[i];
        uint32_t j = i;
        while (j > 0u && strcmp(apps[j - 1u].search_lower, key.search_lower) > 0) {
            apps[j] = apps[j - 1u];
            --j;
        }
        apps[j] = key;
    }
}

void ga_legacy_seed_pins(struct ga_legacy_state *st) {
    if (st == nullptr) return;
    static const char *const ROLES[4] = { "dialer", "messaging", "browser", "camera" };
    static const char *const DOTS[4]  = { ".dialer", ".messaging", ".browser", ".camera" };

    st->pin_count = 0u;
    for (uint32_t r = 0u; r < 4u && st->pin_count < GA_LEGACY_MAX_PINS; ++r) {
        for (uint32_t a = 0u; a < st->all_count; ++a) {
            const char *comp = st->all[a].component;
            bool match = ga_pkg_ends_with(comp, DOTS[r]);
            if (!match && r == 1u) {
                match = ga_pkg_ends_with(comp, ".mms");
            } else if (!match && r == 2u) {
                match = ga_pkg_ends_with(comp, ".chrome");
            } else if (!match && r == 3u) {
                match = ga_pkg_ends_with(comp, ".camera2");
            }
            (void)ROLES[r];
            if (match && !ga_is_pinned(st, comp)) {
                ga_copy_str(st->pins[st->pin_count], GA_MAX_COMPONENT_BYTES, comp);
                st->pin_app_idx[st->pin_count] = (uint16_t)a;
                st->pin_count++;
                break;
            }
        }
    }
    ga_rebuild_pins_and_desktop(st);
    ga_legacy_show_page(st, st->first, st->library);
}

void ga_legacy_set_saved_pins(
    struct ga_legacy_state *st,
    const char (*pins)[GA_MAX_COMPONENT_BYTES],
    uint32_t pin_count) {
    if (st == nullptr) return;
    st->has_saved_pins = true;
    st->pin_count = 0u;
    if (pins != nullptr) {
        uint32_t n = pin_count < GA_LEGACY_MAX_PINS ? pin_count : GA_LEGACY_MAX_PINS;
        for (uint32_t i = 0u; i < n; ++i) {
            if (pins[i][0] != '\0' && !ga_is_pinned(st, pins[i])) {
                ga_copy_str(st->pins[st->pin_count], GA_MAX_COMPONENT_BYTES, pins[i]);
                st->pin_count++;
            }
        }
    }
    ga_rebuild_pins_and_desktop(st);
    ga_legacy_show_page(st, st->first, st->library);
}

void ga_legacy_set_apps(
    struct ga_legacy_state *st,
    const struct ga_legacy_app_input *apps,
    uint32_t count) {
    if (st == nullptr) return;
    st->generation++;
    st->icon_cache_count = 0u;
    st->all_count = 0u;

    if (apps != nullptr) {
        for (uint32_t i = 0u; i < count && st->all_count < GA_LEGACY_MAX_APPS; ++i) {
            if (apps[i].component == nullptr || apps[i].component[0] == '\0') {
                continue;
            }
            struct ga_legacy_app *dst = &st->all[st->all_count++];
            dst->app_id = apps[i].app_id;
            ga_copy_str(dst->component, GA_MAX_COMPONENT_BYTES, apps[i].component);
            const char *lbl = (apps[i].label != nullptr && apps[i].label[0] != '\0')
                ? apps[i].label : apps[i].component;
            ga_copy_str(dst->name, GA_MAX_LABEL_BYTES, lbl);
            ga_copy_lower(dst->search_lower, GA_MAX_LABEL_BYTES, dst->name);
        }
    }

    ga_sort_apps(st->all, st->all_count);

    if (!st->has_saved_pins) {
        ga_legacy_seed_pins(st);
    } else {
        ga_rebuild_pins_and_desktop(st);
        ga_legacy_show_page(st, st->first, st->library);
    }
}

enum ga_legacy_pin_result ga_legacy_toggle_pin(
    struct ga_legacy_state *st,
    const char *component) {
    if (st == nullptr || component == nullptr || component[0] == '\0') {
        return GA_PIN_INVALID;
    }

    // Check if already pinned -> remove.
    for (uint32_t i = 0u; i < st->pin_count; ++i) {
        if (strcmp(st->pins[i], component) == 0) {
            for (uint32_t j = i + 1u; j < st->pin_count; ++j) {
                ga_copy_str(st->pins[j - 1u], GA_MAX_COMPONENT_BYTES, st->pins[j]);
                st->pin_app_idx[j - 1u] = st->pin_app_idx[j];
            }
            st->pin_count--;
            st->has_saved_pins = true;
            ga_rebuild_pins_and_desktop(st);
            ga_legacy_show_page(st, st->first, st->library);
            return GA_PIN_REMOVED;
        }
    }

    // Verify component exists in catalog before checking cap.
    bool found = false;
    for (uint32_t a = 0u; a < st->all_count; ++a) {
        if (strcmp(st->all[a].component, component) == 0) {
            found = true;
            break;
        }
    }
    if (!found) {
        return GA_PIN_INVALID;
    }

    // Enforce max 4 dock pins (matching Workspace.toggle()).
    if (st->pin_count >= GA_LEGACY_MAX_PINS) {
        return GA_PIN_FULL;
    }

    ga_copy_str(st->pins[st->pin_count], GA_MAX_COMPONENT_BYTES, component);
    st->pin_count++;
    st->has_saved_pins = true;
    ga_rebuild_pins_and_desktop(st);
    ga_legacy_show_page(st, st->first, st->library);
    return GA_PIN_ADDED;
}

static void ga_trim_lower_query(const char *src, char *dst, size_t cap) {
    if (cap == 0u) return;
    if (src == nullptr) {
        dst[0] = '\0';
        return;
    }
    const char *s = src;
    while (*s != '\0' && isspace((unsigned char)*s)) ++s;
    size_t len = strlen(s);
    while (len > 0u && isspace((unsigned char)s[len - 1u])) --len;
    if (len >= cap) len = cap - 1u;
    for (size_t i = 0u; i < len; ++i) {
        dst[i] = (char)tolower((unsigned char)s[i]);
    }
    dst[len] = '\0';
}

void ga_legacy_show_page(struct ga_legacy_state *st, int32_t offset, bool vertical) {
    if (st == nullptr) return;
    st->library = vertical;

    char needle[GA_MAX_LABEL_BYTES];
    ga_trim_lower_query(st->search_query, needle, sizeof(needle));

    st->match_count = 0u;
    if (st->library) {
        for (uint32_t a = 0u; a < st->all_count; ++a) {
            if (needle[0] == '\0' || strstr(st->all[a].search_lower, needle) != nullptr) {
                st->match_idx[st->match_count++] = (uint16_t)a;
            }
        }
    } else {
        for (uint32_t d = 0u; d < st->desktop_count; ++d) {
            st->match_idx[st->match_count++] = st->desktop_idx[d];
        }
    }

    int32_t ps = st->page_size > 0 ? st->page_size : 1;
    int32_t total = ((int32_t)st->match_count + ps - 1) / ps;
    if (total < 1) total = 1;

    int32_t current = 0;
    if (!st->library) {
        int32_t page_idx = offset / ps;
        if (page_idx < 0) page_idx = 0;
        if (page_idx > total - 1) page_idx = total - 1;
        current = page_idx;
    }

    st->total_pages = total;
    st->current_page = current;
    st->first = current * ps;
    st->prev_visible = (current > 0);
    st->next_visible = (!st->library && current + 1 < total);

    if (st->library) {
        ga_copy_str(st->page_label, sizeof(st->page_label), "Back to Home");
    } else if (total == 1) {
        ga_copy_str(st->page_label, sizeof(st->page_label), "Search");
    } else {
        snprintf(st->page_label, sizeof(st->page_label),
                 "%d / %d   \xc2\xb7   Search", current + 1, total);
    }

    if (st->all_count == 0u) {
        ga_copy_str(st->empty_label, sizeof(st->empty_label), "No apps installed");
    } else if (st->library) {
        ga_copy_str(st->empty_label, sizeof(st->empty_label), "No matching apps");
    } else {
        ga_copy_str(st->empty_label, sizeof(st->empty_label), "Hold a pin to unpin");
    }
}

void ga_legacy_filter_search(struct ga_legacy_state *st, const char *query) {
    if (st == nullptr) return;
    ga_copy_str(st->search_query, sizeof(st->search_query), query != nullptr ? query : "");
    ga_legacy_show_page(st, 0, true);
}

enum ga_legacy_gesture_action ga_legacy_gesture(
    struct ga_legacy_state *st,
    enum ga_legacy_touch_action action,
    float x,
    float y) {
    if (st == nullptr) return GA_GESTURE_NONE;

    if (action == GA_LTOUCH_DOWN) {
        st->down_x = x;
        st->down_y = y;
        st->gesture_cancelled = false;
        return GA_GESTURE_NONE;
    }
    if (action == GA_LTOUCH_CANCEL) {
        st->gesture_cancelled = false;
        return GA_GESTURE_NONE;
    }
    if (st->gesture_cancelled) {
        if (action == GA_LTOUCH_UP) {
            st->gesture_cancelled = false;
        }
        return GA_GESTURE_CONSUMED;
    }

    if (!st->library && (action == GA_LTOUCH_MOVE || action == GA_LTOUCH_UP)) {
        float dx = x - st->down_x;
        float dy = y - st->down_y;
        float horiz_thresh = (float)ga_dp(st, 32);
        float up_thresh = (float)ga_dp(st, 36);

        bool swipe = fabsf(dx) > horiz_thresh && fabsf(dx) > fabsf(dy);
        bool up = (dy < -up_thresh) && (-dy > fabsf(dx));
        if (swipe || up) {
            st->gesture_cancelled = (action == GA_LTOUCH_MOVE);
            if (up) {
                ga_legacy_show_page(st, 0, true);
                return GA_GESTURE_OPEN_LIBRARY;
            }
            int32_t next_off = st->first + (dx < 0.0f ? st->page_size : -st->page_size);
            ga_legacy_show_page(st, next_off, false);
            return dx < 0.0f ? GA_GESTURE_NEXT_PAGE : GA_GESTURE_PREV_PAGE;
        }
    }

    return GA_GESTURE_NONE;
}

bool ga_legacy_motion_ready(
    int32_t api_level,
    bool low_ram,
    int32_t heap_mb,
    int32_t cpus,
    uint64_t total_ram_bytes,
    bool low_memory,
    bool power_save,
    float animator_scale,
    float transition_scale,
    bool for_launch) GA_UNSEQUENCED {
    if (api_level < 21) return false;
    if (low_ram || heap_mb < 96 || cpus < 2) return false;
    if (total_ram_bytes <= (1ULL << 30) || low_memory) return false;
    if (power_save) return false;
    if (!(animator_scale > 0.0f)) return false;
    if (for_launch && !(transition_scale > 0.0f)) return false;
    return true;
}

bool ga_legacy_softkeys_supported(int32_t api_level) GA_UNSEQUENCED {
    return api_level >= 3;
}

void ga_legacy_reset(struct ga_legacy_state *st) {
    if (st == nullptr) return;
    st->search_query[0] = '\0';
    st->search_focused = false;
    ga_legacy_show_page(st, 0, false);
}

bool ga_legacy_back(struct ga_legacy_state *st) {
    if (st == nullptr) return false;
    if (!st->search_focused && st->search_query[0] == '\0' && !st->library && st->first == 0) {
        return false;
    }
    ga_legacy_reset(st);
    return true;
}

void ga_legacy_trim(struct ga_legacy_state *st) {
    if (st == nullptr) return;
    st->icon_cache_count = 0u;
    st->generation++;
}

uint32_t ga_legacy_visible_count(const struct ga_legacy_state *st) GA_REPRODUCIBLE {
    if (st == nullptr) return 0u;
    if (st->library) {
        return st->match_count;
    }
    if ((uint32_t)st->first >= st->match_count) {
        return 0u;
    }
    uint32_t rem = st->match_count - (uint32_t)st->first;
    uint32_t ps = st->page_size > 0 ? (uint32_t)st->page_size : 1u;
    return rem < ps ? rem : ps;
}
