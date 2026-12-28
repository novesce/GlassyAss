// SPDX-License-Identifier: GPL-3.0-only
#include "gnu23.h"
#include "search.h"
#include "../src/simd/search.h"
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

enum tier { EXACT, PREFIX, CONTAINS, MISS };

struct match {
    double score;
    int32_t index;
    enum tier tier;
};

[[gnu::pure, gnu::always_inline]]
static inline int compare(const struct match *a, const struct match *b) {
    if (a->tier != b->tier)
        return a->tier < b->tier ? -1 : 1;
    if (a->score != b->score)
        return a->score > b->score ? -1 : 1;
    // Preserve locale order even for duplicates.
    return (a->index > b->index) - (a->index < b->index);
}

// Keep the worst hit at the root. Unlike a library sort that may allocate
// a merge buffer, this uses the caller's match space and one saved entry.
static void sift(struct match *hits, int32_t root, int32_t count) {
    struct match saved = hits[root];
    while (root < count / 2) {
        int32_t child = root * 2 + 1;
        if (child + 1 < count && compare(hits + child, hits + child + 1) < 0)
            ++child;
        if (compare(&saved, hits + child) >= 0)
            break;
        hits[root] = hits[child];
        root = child;
    }
    hits[root] = saved;
}

static double score(int64_t now, int64_t last, int32_t uses) {
    if (!last)
        return 0;
    // Clamp future timestamps after a clock adjustment. Unsigned subtraction
    // also handles timestamps on opposite sides of the epoch without overflow.
    uint64_t age = now > last ? (uint64_t)now - (uint64_t)last : 0;
    double hours = (double)age / 3600000.0;
    return (1.0 + log1p(uses > 0 ? uses : 0)) / (1.0 + hours / 24.0);
}

// Share a single KMP prefix table across the batch. Start over at each label
// boundary, including empty labels. These are Java String code units, not bytes.
[[gnu::hot]]
static enum tier kmp(const uint16_t *text, int32_t size, const uint16_t *query,
                     int32_t length, const int32_t *failure) {
    if (size < length)
        return MISS;
    uint16_t first = query[0];
    if (length == 1) {
        if (text[0] == first)
            return size == 1 ? EXACT : PREFIX;
        for (int32_t i = 1; i < size; i++)
            if (text[i] == first)
                return CONTAINS;
        return MISS;
    }
    if (text[0] == first && !memcmp(text, query, (size_t)length * sizeof *query))
        return size == length ? EXACT : PREFIX;
    for (int32_t i = 0, matched = 0; i < size; i++) {
        while (matched && text[i] != query[matched])
            matched = failure[matched - 1];
        if (text[i] == query[matched] && ++matched == length)
            return size == length ? EXACT : i + 1 == length ? PREFIX : CONTAINS;
    }
    return MISS;
}

// Carry the first possible match forward across labels. A scan can skip many
// short labels in one pass. Verify endpoints against the current label before
// accepting even a one-unit match, so concatenation cannot create a hit.
struct search_cursor {
    search_scan scan;
    int32_t next;
};

static inline enum tier classify(struct search_cursor *cursor, struct search_batch b,
                                 int32_t start, int32_t end, const uint16_t *query,
                                 int32_t length, const int32_t *failure) {
    if (end - start < length)
        return MISS;
    if (!cursor->scan)
        return kmp(b.labels + start, end - start, query, length, failure);
    if (cursor->next < start)
        cursor->next = cursor->scan(b.labels, start, b.length - length + 1, query, length);
    int32_t at = cursor->next;
    if (at > end - length)
        return MISS;
    if (length <= 2 || !memcmp(b.labels + at + 1, query + 1, (size_t)(length - 2) * sizeof *query))
        return end - start == length ? EXACT : at == start ? PREFIX : CONTAINS;

    // One false positive per label at most. Fall back to KMP on the suffix
    // to preserve linear worst-case work even for repetitive input.
    return kmp(b.labels + at + 1, end - at - 1, query, length, failure) == MISS ? MISS : CONTAINS;
}

// App Library never ranks by usage. Three stable buckets preserve Android's
// locale order without sorting the matching labels on every keystroke.
static int32_t library_matches(struct search_cursor *cursor, struct search_batch b,
                               const uint16_t *query, int32_t length,
                               const int32_t *failure, int32_t *order, uint8_t *tiers) {
    int32_t count[MISS + 1] = {}, start = 0;
    for (int32_t i = 0; i < b.count; i++) {
        tiers[i] = classify(cursor, b, start, b.ends[i], query, length, failure);
        ++count[tiers[i]];
        start = b.ends[i];
    }
    int32_t next[MISS] = {0, count[EXACT], count[EXACT] + count[PREFIX]};
    for (int32_t i = 0; i < b.count; i++)
        if (tiers[i] < MISS)
            order[next[tiers[i]]++] = i;
    return b.count - count[MISS];
}

static int32_t rank_batch(struct search_batch b, const uint16_t *query, int32_t length,
                          int64_t now, int32_t *order, int32_t *failure, void *work, int32_t limit,
                          int32_t maximum) {
    if (b.count < 0 || b.length < 0 || length < 0 || (b.count && !order) ||
        ((b.opened == nullptr) != (b.uses == nullptr)) || (length && !query) ||
        (length && b.count && !b.ends) || (b.length && !b.labels))
        return SEARCH_INVALID;
    if (length || failure) {
        int32_t start = 0;
        for (int32_t i = 0; i < b.count; i++) {
            if (b.ends[i] < start || b.ends[i] > b.length || b.ends[i] - start > limit)
                return SEARCH_INVALID;
            start = b.ends[i];
        }
        if (start != b.length)
            return SEARCH_INVALID;
    }
    if (!b.count || !maximum || length > b.length)
        return 0;
    if (!length && !b.opened) {
        int32_t count = gnu_min(b.count, maximum);
        for (int32_t i = 0; i < count; i++)
            order[i] = i;
        return count;
    }

    int32_t local[64];
    bool allocate = !failure;
    if (allocate) {
        failure = length <= 64 ? local : calloc((size_t)length, sizeof *failure);
        if (!failure)
            return SEARCH_NOMEM;
    }
    if (length)
        failure[0] = 0;
    for (int32_t i = 1, prefix = 0; i < length; i++) {
        while (prefix && query[i] != query[prefix])
            prefix = failure[prefix - 1];
        if (query[i] == query[prefix])
            prefix++;
        failure[i] = prefix;
    }
    // Below eight possible starts even the narrowest fixed vector won't fit.
    struct search_cursor cursor = {
        .scan = length && b.length - length + 1 >= 8 ? batch_scan() : NULL,
        .next = -1
    };
    if (!b.opened) {
        uint8_t small[512];
        uint8_t *tiers = work ? work : b.count <= (int32_t)sizeof small ? small : malloc((size_t)b.count);
        int32_t found = tiers ? library_matches(&cursor, b, query, length, failure, order, tiers)
                              : SEARCH_NOMEM;
        if (!work && tiers != small)
            free(tiers);
        if (allocate && failure != local)
            free(failure);
        return gnu_min(found, maximum);
    }
    // Home, the shelf and widgets request at most eight rows. A larger
    // window is needed only to refill after a visibility change.
    struct match top[8];
    int capacity = gnu_min(b.count, maximum);
    struct match *hits = work ? work : capacity <= 8 ? top : calloc((size_t)capacity, sizeof *hits);
    if (!hits) {
        if (allocate && failure != local)
            free(failure);
        return SEARCH_NOMEM;
    }
    int32_t count = 0, start = 0;
    for (int32_t i = 0; i < b.count; i++) {
        enum tier tier = EXACT;
        if (length) {
            tier = classify(&cursor, b, start, b.ends[i], query, length, failure);
            start = b.ends[i];
            if (tier == MISS)
                continue;
        }
        double value = score(now, b.opened[i], b.uses[i]);
        struct match hit = {value, i, tier};
        if (count < capacity) {
            hits[count++] = hit;
            if (count == capacity)
                for (int j = count / 2; j > 0; --j) sift(hits, j - 1, count);
        } else if (compare(&hit, hits) < 0) {
            hits[0] = hit;
            sift(hits, 0, count);
        }
    }
    if (allocate && failure != local) free(failure);
    if (count < capacity)
        for (int j = count / 2; j > 0; --j) sift(hits, j - 1, count);
    for (int32_t i = count; i > 0; --i) {
        order[i - 1] = hits[0].index;
        if (i > 1) {
            hits[0] = hits[i - 1];
            sift(hits, 0, i - 1);
        }
    }
    if (!work && hits != top) free(hits);
    return count;
}

int32_t search_rank(struct search_batch b, const uint16_t *query, int32_t length,
                    int64_t now, int32_t *order) {
    return rank_batch(b, query, length, now, order, nullptr, nullptr, INT32_MAX, INT32_MAX);
}

int32_t search_direct(void *buffer, size_t bytes, int32_t length, bool suggest, int64_t now) {
    return search_window(buffer, bytes, nullptr, length, suggest, now, INT32_MAX);
}

int32_t search_window(void *buffer, size_t bytes, const uint16_t *query, int32_t length,
                      bool suggest, int64_t now, int32_t maximum) {
    static_assert(sizeof(struct match) == 16 && alignof(struct match) <= 8, "search hit layout");
    int32_t header[6];
    static_assert(sizeof header == SEARCH_HEADER, "search header layout");
    if (!buffer || ((uintptr_t)buffer & 7) || bytes < sizeof header || bytes > INT32_MAX || maximum < 0)
        return SEARCH_INVALID;
    memcpy(header, buffer, sizeof header);
    int32_t n = header[2], units = header[3], limit = header[4], metrics = header[5];
    bool stream = header[0] == SEARCH_STREAM;
    if (stream && length && !query) return SEARCH_INVALID;
    if ((!stream && header[0] != SEARCH_FORMAT) || header[1] != (int32_t)bytes || n < 0 || units < 0 ||
        limit < 0 || limit > units || length < 0 || length > limit ||
        (metrics != 0 && metrics != 1) || (suggest && !metrics))
        return SEARCH_INVALID;
    // Widen before multiplying and prove the entire layout fits before
    // deriving any addresses. Every section is aligned by construction.
    uint64_t required = search_bytes(n, units, limit, metrics, stream);
    if (required != bytes)
        return SEARCH_INVALID;
    uint8_t *p = (uint8_t *)buffer + SEARCH_HEADER;
    int32_t *order = (int32_t *)p;
    const int32_t *ends = (const int32_t *)(p + 4 * n);
    p += 8 * n;
    const int64_t *opened = suggest ? (const int64_t *)p : nullptr;
    if (metrics) p += 8 * n;
    void *work = stream ? nullptr : p;
    if (metrics && !stream) p += 16 * n;
    const int32_t *uses = suggest ? (const int32_t *)p : nullptr;
    if (metrics) p += 4 * n;
    int32_t *failure = (int32_t *)p;
    p += 4 * limit;
    if (!query) query = (const uint16_t *)p;
    if (!stream) p += 2 * limit;
    const uint16_t *labels = (const uint16_t *)p;
    if (!metrics) work = p + 2 * units;
    struct search_batch b = {n, labels, units, ends, opened, uses};
    return rank_batch(b, query, length, now, order, failure, work, limit, maximum);
}

void search_cells(int out[SC_BINDINGS],struct search_sizes s,bool labels,
                  bool suggestions,int corner,bool glass,int tint) {
    const int cells[SC_COUNT][SC_FIELDS]={
        [SC_SUGGEST]={
            [SC_ICON]=s.icon, [SC_TOP]=s.cell_top, [SC_SIZE]=labels?13:0,
            [SC_LABEL_START]=s.label_inset, [SC_LABEL_END]=s.label_inset,
            [SC_FLAGS]=SC_VERTICAL
        },
        [SC_HISTORY]={
            [SC_ICON]=s.small_icon, [SC_LEFT]=s.elevation, [SC_TOP]=s.elevation,
            [SC_RIGHT]=s.inset, [SC_BOTTOM]=s.elevation, [SC_FILL]=0x33efefef,
            [SC_SIZE]=12, [SC_LABEL_START]=s.elevation, [SC_LIMIT]=s.label_width,
            [SC_FLAGS]=SC_REMEMBER
        },
        [SC_RESULT]={
            [SC_ICON]=s.icon, [SC_TOP]=s.row, [SC_BOTTOM]=s.row, [SC_SIZE]=16,
            [SC_LABEL_START]=s.gap, [SC_FLAGS]=SC_REMEMBER|SC_WRAP_ROW|SC_RELATIVE
        }
    };
    memcpy(out,cells,sizeof cells);
    out[SC_CARD_BOTTOM]=labels?s.gap:0;
    out[SC_HISTORY_TOP]=suggestions?corner:0;
    out[SC_CLEAR_INK]=glass?0xff5e5e62:0xffffffff;
    out[SC_LENS_INK]=glass?-1:tint;
}
