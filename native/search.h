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

// Immutable per-overlay records. Keep literal, relative and weighted label
// layout distinct so the same cell binder works with RTL and hidden captions.
enum search_cell { SC_SUGGEST, SC_HISTORY, SC_RESULT, SC_COUNT };
enum search_field {
    SC_ICON, SC_LEFT, SC_TOP, SC_RIGHT, SC_BOTTOM, SC_FILL, SC_SIZE, SC_LABEL_START,
    SC_LABEL_END, SC_LIMIT, SC_FLAGS, SC_FIELDS
};
enum { SC_VERTICAL=1, SC_REMEMBER=2, SC_WRAP_ROW=4, SC_RELATIVE=8 };
struct search_sizes {
    int icon, cell_top, label_width, inset, elevation, small_icon, label_inset, gap, row;
};
enum { SC_CARD_BOTTOM=SC_COUNT*SC_FIELDS, SC_HISTORY_TOP, SC_CLEAR_INK, SC_LENS_INK,
       SC_BINDINGS };
void search_cells(int out[SC_BINDINGS],struct search_sizes sizes,bool labels,
                  bool suggestions,int corner,bool glass,int tint);
