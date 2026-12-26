// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Borrowed UTF-16, never NUL-terminated. Empty strings may have a null pointer.
struct catalog_text {
    const uint16_t *data;
    int length;
};

// Null filters denotes the suggestions-only index (no query or labels).
// Measure first, then pack the exact direct buffer consumed by search_direct.
int catalog_search_size(const struct catalog_text *filters, int count, bool metrics);
bool catalog_search_pack(void *buffer, size_t bytes, const struct catalog_text *filters,
                         int count, bool metrics);

// Four consecutive vectors: sorted keys, discovered keys, preference scopes
// and ICU headings. Fill only the identity columns of sections.h.
bool catalog_inventory(int32_t *rows, size_t words, const struct catalog_text *columns, int count);
// Each label points to its first occurrence. Return the matching target, -1
// for none or -2 on failure.
int catalog_labels(int32_t *rows, size_t words, const struct catalog_text *names, int count,
                   const struct catalog_text *target);

struct catalog_order {
    int32_t *saved;              // desk.h slot stream
    struct catalog_text *names;  // titles by original slot, borrowed from JSON
    int words, slots, titles;
};
enum { CATALOG_INVALID = -1, CATALOG_NOMEM = -2 };
// Decode the launcher's saved schema in-place. Other dialects are normalized
// by Android's JSON reader. On success release the result with catalog_free.
int catalog_decode(struct catalog_order *out, uint16_t *json, int length,
                   const struct catalog_text *keys, int count);
void catalog_free(struct catalog_order *order);
