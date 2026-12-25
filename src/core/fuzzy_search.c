// SPDX-License-Identifier: GPL-3.0-only
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include "fuzzy_search.h"
#include "../simd/simd_dispatch.h"

#include <string.h>

// Deterministic comparator preserving:
// 1. Higher match score (Exact > Prefix > Word-boundary > Substring > Fuzzy)
// 2. Higher usage count
// 3. More recent open timestamp
// 4. Locale/lexicographical folded label order
static inline bool ga_hit_better(const struct ga_catalog_soa *cat,
                                 struct ga_search_hit a,
                                 struct ga_search_hit b) {
    if (a.score != b.score) {
        return a.score > b.score;
    }
    uint32_t ia = a.app_index;
    uint32_t ib = b.app_index;
    if (cat->use_count[ia] != cat->use_count[ib]) {
        return cat->use_count[ia] > cat->use_count[ib];
    }
    if (cat->opened_ms[ia] != cat->opened_ms[ib]) {
        return cat->opened_ms[ia] > cat->opened_ms[ib];
    }
    const char *la = cat->label_arena + cat->label_off[ia];
    const char *lb = cat->label_arena + cat->label_off[ib];
    int cmp = strcmp(la, lb);
    if (cmp != 0) {
        return cmp < 0;
    }
    return cat->app_id[ia] < cat->app_id[ib];
}

// In-place zero-allocation heapsort on scratch->hits[0..n-1]
static void ga_sort_hits(const struct ga_catalog_soa *cat, struct ga_search_hit *arr, uint32_t n) {
    if (n <= 1u) {
        return;
    }
    // Insertion sort for small slices
    if (n <= 24u) {
        for (uint32_t i = 1u; i < n; ++i) {
            struct ga_search_hit key = arr[i];
            uint32_t j = i;
            while (j > 0u && ga_hit_better(cat, key, arr[j - 1u])) {
                arr[j] = arr[j - 1u];
                j--;
            }
            arr[j] = key;
        }
        return;
    }

    // Build max-heap (where "worse" element is at root so extracting puts best first)
    for (int64_t start = (int64_t)(n / 2u) - 1; start >= 0; --start) {
        uint32_t root = (uint32_t)start;
        while (root * 2u + 1u < n) {
            uint32_t child = root * 2u + 1u;
            uint32_t swap_idx = root;
            if (ga_hit_better(cat, arr[swap_idx], arr[child])) {
                swap_idx = child;
            }
            if (child + 1u < n && ga_hit_better(cat, arr[swap_idx], arr[child + 1u])) {
                swap_idx = child + 1u;
            }
            if (swap_idx == root) {
                break;
            }
            struct ga_search_hit tmp = arr[root];
            arr[root] = arr[swap_idx];
            arr[swap_idx] = tmp;
            root = swap_idx;
        }
    }

    for (uint32_t end = n - 1u; end > 0u; --end) {
        struct ga_search_hit tmp = arr[end];
        arr[end] = arr[0];
        arr[0] = tmp;

        uint32_t root = 0u;
        while (root * 2u + 1u < end) {
            uint32_t child = root * 2u + 1u;
            uint32_t swap_idx = root;
            if (ga_hit_better(cat, arr[swap_idx], arr[child])) {
                swap_idx = child;
            }
            if (child + 1u < end && ga_hit_better(cat, arr[swap_idx], arr[child + 1u])) {
                swap_idx = child + 1u;
            }
            if (swap_idx == root) {
                break;
            }
            struct ga_search_hit t2 = arr[root];
            arr[root] = arr[swap_idx];
            arr[swap_idx] = t2;
            root = swap_idx;
        }
    }
}

uint32_t ga_fuzzy_search(const struct ga_catalog_soa *cat,
                         const char *query,
                         uint32_t flags,
                         uint32_t max_results,
                         struct ga_search_scratch *scratch,
                         struct ga_search_hit *out_hits) {
    if (cat == nullptr || scratch == nullptr || out_hits == nullptr || max_results == 0u || cat->count == 0u) {
        return 0u;
    }

    char folded_q[GA_MAX_LABEL_BYTES];
    uint32_t qlen = 0u;
    if (query != nullptr && query[0] != '\0') {
        size_t raw_len = strnlen(query, GA_MAX_LABEL_BYTES - 1u);
        qlen = ga_fold_utf8_ascii(query, raw_len, folded_q, sizeof(folded_q));
        // Trim leading/trailing spaces
        uint32_t start = 0u;
        while (start < qlen && folded_q[start] == ' ') {
            start++;
        }
        uint32_t end = qlen;
        while (end > start && folded_q[end - 1u] == ' ') {
            end--;
        }
        if (start > 0u) {
            memmove(folded_q, folded_q + start, end - start);
        }
        qlen = end - start;
        folded_q[qlen] = '\0';
    } else {
        folded_q[0] = '\0';
    }

    uint64_t q_char_mask = ga_compute_char_mask(folded_q, qlen);
    uint64_t q_bigram_mask = ga_compute_bigram_mask(folded_q, qlen);

    // Filter candidates with prefetching and bitmask pruning above TUNED_FUZZY_PRUNE_CUTOFF
    const bool include_hidden = (flags & GA_SEARCH_INCLUDE_HIDDEN) != 0u;
    const bool work_only = (flags & GA_SEARCH_WORK_ONLY) != 0u;
    const bool games_only = (flags & GA_SEARCH_GAMES_ONLY) != 0u;
    const bool pre_prune = (qlen > 0u) && (cat->count > TUNED_FUZZY_PRUNE_CUTOFF);

    uint32_t cand_count = 0u;
    for (uint32_t i = 0u; i < cat->count; ++i) {
        if (i + TUNED_PREFETCH_LOOKAHEAD < cat->count) {
            __builtin_prefetch(&cat->char_mask[i + TUNED_PREFETCH_LOOKAHEAD], 0, 1);
            __builtin_prefetch(&cat->flags[i + TUNED_PREFETCH_LOOKAHEAD], 0, 1);
        }
        if (!include_hidden && ga_catalog_is_hidden(cat, i)) {
            continue;
        }
        if (work_only && (cat->flags[i] & GA_APP_FLAG_WORK_PROFILE) == 0u) {
            continue;
        }
        if (games_only && (cat->flags[i] & GA_APP_FLAG_GAME) == 0u) {
            continue;
        }
        if (pre_prune && (cat->char_mask[i] & q_char_mask) != q_char_mask) {
            continue;
        }
        scratch->candidates[cand_count++] = i;
    }

    if (cand_count == 0u) {
        return 0u;
    }

    // Dispatch batch scoring through runtime-selected SIMD kernel
    const struct ga_simd_ops *ops = ga_simd_get_ops();
    ops->fuzzy_score(folded_q, qlen, q_char_mask, q_bigram_mask,
                     cat->label_arena, cat->label_off, cat->label_len,
                     cat->char_mask, cat->bigram_mask,
                     scratch->candidates, cand_count, scratch->scores);

    uint32_t hit_count = 0u;
    const bool usage_mode = (qlen == 0u) && ((flags & GA_SEARCH_SORT_USAGE) != 0u);
    for (uint32_t i = 0u; i < cand_count; ++i) {
        int32_t sc = scratch->scores[i];
        if (sc > 0) {
            uint32_t app_idx = scratch->candidates[i];
            if (usage_mode) {
                sc = 1 + (int32_t)(cat->use_count[app_idx] > 100000u ? 100000u : cat->use_count[app_idx]);
            }
            scratch->hits[hit_count++] = (struct ga_search_hit){
                .app_index = app_idx,
                .score = sc,
            };
        }
    }

    if (hit_count == 0u) {
        return 0u;
    }

    ga_sort_hits(cat, scratch->hits, hit_count);

    uint32_t out_n = (hit_count < max_results) ? hit_count : max_results;
    memcpy(out_hits, scratch->hits, (size_t)out_n * sizeof(struct ga_search_hit));
    return out_n;
}
