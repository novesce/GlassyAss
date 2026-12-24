// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <stdint.h>

// Java supplies only visible items, in locale order. Each end is an exclusive
// UTF-16 offset into the concatenated folded labels. An empty query needs no
// label data. Omit both usage arrays to retain the input order within a tier.
struct search_batch {
    int32_t count;
    const uint16_t *labels;
    int32_t length;
    const int32_t *ends;
    const int64_t *opened; // Unix milliseconds, zero for never
    const int32_t *uses;
};

enum { SEARCH_INVALID = -1, SEARCH_NOMEM = -2 };

// Write at most batch.count original indices into order. Returns the number
// written, or a negative error above. No input is retained between calls.
int32_t search_rank(struct search_batch batch, const uint16_t *query, int32_t length,
                    int64_t now, int32_t *order);
