// SPDX-License-Identifier: GPL-3.0-only
// Zero-Allocation SIMD-Dispatched Fuzzy Search & Ranking Engine.
#pragma once

#include "catalog_soa.h"
#include <stddef.h>
#include <stdint.h>

enum ga_search_flags : uint32_t {
    GA_SEARCH_DEFAULT        = 0u,
    GA_SEARCH_INCLUDE_HIDDEN = 1u << 0,
    GA_SEARCH_WORK_ONLY      = 1u << 1,
    GA_SEARCH_GAMES_ONLY     = 1u << 2,
    GA_SEARCH_SORT_USAGE     = 1u << 3,
};

struct ga_search_hit {
    uint32_t app_index;
    int32_t  score;
};

struct ga_search_scratch {
    alignas(TUNED_CACHELINE_ALIGN) uint32_t candidates[GA_MAX_APPS];
    int32_t              scores[GA_MAX_APPS];
    struct ga_search_hit hits[GA_MAX_APPS];
};

GA_NODISCARD uint32_t ga_fuzzy_search(const struct ga_catalog_soa *cat,
                                      const char *query,
                                      uint32_t flags,
                                      uint32_t max_results,
                                      struct ga_search_scratch *scratch,
                                      struct ga_search_hit *out_hits);
