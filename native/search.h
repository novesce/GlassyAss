// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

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

// Native byte order, eight-byte aligned. Six int32 words: format, byte count,
// item count, label units, query capacity, metrics flag. Then order and ends,
// optional opened/hits/uses, KMP table, query, labels, and (without metrics)
// one byte per item for stable buckets. All text lengths count UTF-16 units.
// STREAM borrows the Java query, keeps no hit vector, and stores uses
// directly after opened. The library still has one tier byte per row.
enum { SEARCH_FORMAT = 0x53495801, SEARCH_STREAM = 0x53495802, SEARCH_HEADER = 24 };
static inline int64_t search_bytes(int n, int units, int limit, bool metrics, bool stream) {
    return SEARCH_HEADER + (metrics ? (stream ? 20LL : 36LL) : 9LL) * n
        + (stream ? 4LL : 6LL) * limit + 2LL * units;
}
int32_t search_direct(void *buffer, size_t bytes, int32_t length, bool suggest, int64_t now);
// Same layout and order, optionally reading the folded query directly from
// the caller. A bounded overlay only needs the first maximum matches.
int32_t search_window(void *buffer, size_t bytes, const uint16_t *query, int32_t length,
                      bool suggest, int64_t now, int32_t maximum);
