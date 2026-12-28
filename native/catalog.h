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

// Measure with a null buffer, then pack a SEARCH_STREAM for JNI queries.
int catalog_stream(void *buffer, size_t bytes, const struct catalog_text *filters, int count, bool metrics);

// Three vectors: flattened keys, discovery keys (consumed), ICU headings.
bool catalog_components(int32_t *rows, size_t words, struct catalog_text *columns, int count,
                        struct catalog_text launcher);

// Four consecutive vectors: sorted keys, discovered keys, preference scopes
// and ICU headings. Fill only the identity columns of sections.h.
bool catalog_inventory(int32_t *rows, size_t words, const struct catalog_text *columns, int count);
// Expand the five scan fields staged at the tail of the existing rows.
bool catalog_snapshot(int32_t *rows, size_t words, const struct catalog_text *columns, int count);
// Each label points to its first occurrence. Return the matching target, -1
// for none or -2 on failure.
int catalog_labels(int32_t *rows, size_t words, const struct catalog_text *names, int count,
                   const struct catalog_text *target);

// Bind label identities and build the sheet in one pass across JNI. The
// last n scratch words of sections_build double as the presentation plan.
// Reserve max(n, CAT_HEADER + CAT_STRIDE * (m + SEC_EXTRA)) words there.
// Returns its absolute word offset or -1. All ranges refer to this batch.
enum { CAT_GROUPS, CAT_HEADINGS, CAT_HEADINGS_END, CAT_OFFERS, CAT_OFFER_COUNT, CAT_HEADER };
enum { CAT_GROUP, CAT_OFFSET, CAT_LENGTH, CAT_STRIDE };
int catalog_sections(int32_t *data, size_t words, int n, const struct catalog_text *names, int m,
                     const struct catalog_text *target, int mode, bool hidden, int suggestions);

// Sheet workspace excludes the immutable scan. Label IDs are dense in
// its first m words on input. Returns the compacted length or -1.
int catalog_sheet_size(int n, int m);
int catalog_sheet(int32_t *work, size_t words, const int32_t *apps, int n,
                  const struct catalog_text *names, int m, const struct catalog_text *target,
                  int mode, bool hidden, int suggestions);

// The shelf uses exact preference keys. The layout editor also lists
// omitted and empty categories, with a pair of move targets per position.
struct catalog_cards {
    struct catalog_text saved, omitted;
    bool editor;
};
enum { CARD_ID, CARD_UP, CARD_DOWN, CARD_WORDS };
int catalog_card_sheet(int32_t *work, size_t words, const int32_t *apps, int n,
                       const struct catalog_text *names, int m, bool hidden, int suggestions,
                       struct catalog_cards cards);

// Compact a successful catalog_sections result in place. Return its word count.
int catalog_compact(int32_t *data, int plan);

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
