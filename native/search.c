// SPDX-License-Identifier: GPL-3.0-only
#include "search.h"
#include <math.h>
#include <stddef.h>
#include <stdlib.h>

enum tier { EXACT, PREFIX, CONTAINS, MISS };

struct match {
    double score;
    int32_t index;
    enum tier tier;
};

static int compare(const void *left, const void *right) {
    const struct match *a = left, *b = right;
    if (a->tier != b->tier)
        return a->tier < b->tier ? -1 : 1;
    if (a->score != b->score)
        return a->score > b->score ? -1 : 1;
    // qsort need not be stable. Preserve the locale order even for duplicates.
    return (a->index > b->index) - (a->index < b->index);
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
static enum tier classify(const uint16_t *text, int32_t size, const uint16_t *query,
                          int32_t length, const int32_t *failure) {
    if (size < length)
        return MISS;
    for (int32_t i = 0, matched = 0; i < size; i++) {
        while (matched && text[i] != query[matched])
            matched = failure[matched - 1];
        if (text[i] == query[matched] && ++matched == length)
            return size == length ? EXACT : i + 1 == length ? PREFIX : CONTAINS;
    }
    return MISS;
}

// App Library never ranks by usage. Three stable buckets preserve Android's
// locale order without sorting the matching labels on every keystroke.
static int32_t library_matches(struct search_batch b, const uint16_t *query, int32_t length,
                               const int32_t *failure, int32_t *order) {
    uint8_t local[512];
    uint8_t *tiers = b.count <= (int32_t)sizeof local ? local : malloc((size_t)b.count);
    if (!tiers)
        return SEARCH_NOMEM;
    int32_t count[MISS + 1] = {0}, start = 0;
    for (int32_t i = 0; i < b.count; i++) {
        tiers[i] = classify(b.labels + start, b.ends[i] - start, query, length, failure);
        ++count[tiers[i]];
        start = b.ends[i];
    }
    int32_t next[MISS] = {0, count[EXACT], count[EXACT] + count[PREFIX]};
    for (int32_t i = 0; i < b.count; i++)
        if (tiers[i] < MISS)
            order[next[tiers[i]]++] = i;
    if (tiers != local)
        free(tiers);
    return b.count - count[MISS];
}

int32_t search_rank(struct search_batch b, const uint16_t *query, int32_t length,
                    int64_t now, int32_t *order) {
    if (b.count < 0 || b.length < 0 || length < 0 || (b.count && !order) ||
        ((b.opened == NULL) != (b.uses == NULL)) || (length && !query) ||
        (length && b.count && !b.ends) || (b.length && !b.labels))
        return SEARCH_INVALID;
    if (length) {
        int32_t start = 0;
        for (int32_t i = 0; i < b.count; i++) {
            if (b.ends[i] < start || b.ends[i] > b.length)
                return SEARCH_INVALID;
            start = b.ends[i];
        }
        if (start != b.length)
            return SEARCH_INVALID;
    }
    if (!b.count || length > b.length)
        return 0;
    if (!length && !b.opened) {
        for (int32_t i = 0; i < b.count; i++)
            order[i] = i;
        return b.count;
    }

    int32_t local[64];
    int32_t *failure = length <= 64 ? local : calloc((size_t)length, sizeof *failure);
    if (!failure)
        return SEARCH_NOMEM;
    failure[0] = 0;
    for (int32_t i = 1, prefix = 0; i < length; i++) {
        while (prefix && query[i] != query[prefix])
            prefix = failure[prefix - 1];
        if (query[i] == query[prefix])
            prefix++;
        failure[i] = prefix;
    }
    if (!b.opened) {
        int32_t found = library_matches(b, query, length, failure, order);
        if (failure != local)
            free(failure);
        return found;
    }
    struct match *hits = calloc((size_t)b.count, sizeof *hits);
    if (!hits) {
        if (failure != local)
            free(failure);
        return SEARCH_NOMEM;
    }
    int32_t count = 0, start = 0;
    for (int32_t i = 0; i < b.count; i++) {
        enum tier tier = EXACT;
        if (length) {
            tier = classify(b.labels + start, b.ends[i] - start, query, length, failure);
            start = b.ends[i];
            if (tier == MISS)
                continue;
        }
        double value = score(now, b.opened[i], b.uses[i]);
        hits[count++] = (struct match){value, i, tier};
    }
    if (failure != local)
        free(failure);
    qsort(hits, (size_t)count, sizeof *hits, compare);
    for (int32_t i = 0; i < count; i++)
        order[i] = hits[i].index;
    free(hits);
    return count;
}
