// SPDX-License-Identifier: GPL-3.0-only
#include "search.h"
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define DAY INT64_C(86400000)
#define NOW (DAY * 20000)

// Pack the same native-order sections as Catalog.SearchIndex. Reuse the
// allocation for a blank search, then the actual query, then a repeat.
static void direct(struct search_batch b, const uint16_t *q, int length,
                   const int32_t *expected, int hits) {
    int n = b.count, max = 0;
    for (int i = 0; i < n; ++i) {
        int width = b.ends[i] - (i ? b.ends[i - 1] : 0);
        if (width > max) max = width;
    }
    if (length > max) {
        assert(!hits);
        return;
    }
    int offset = SEARCH_HEADER + 8 * n;
    int query = offset + (b.opened ? 28 * n : 0) + 4 * max;
    int labels = query + 2 * max;
    int bytes = labels + b.length * 2 + (b.opened ? 0 : n);
    uint8_t *data = malloc(bytes);
    assert(data);
    int32_t header[] = {SEARCH_FORMAT, bytes, n, b.length, max, !!b.opened};
    memcpy(data, header, sizeof header);
    memcpy(data + SEARCH_HEADER + 4 * n, b.ends, 4 * n);
    if (b.opened) {
        memcpy(data + offset, b.opened, 8 * n);
        memcpy(data + offset + 24 * n, b.uses, 4 * n);
    }
    memcpy(data + labels, b.labels, 2 * b.length);
    assert(search_direct(data, bytes, 0, false, NOW) == n);
    if (length) memcpy(data + query, q, 2 * length);
    for (int i = 0; i < 2; ++i) {
        assert(search_direct(data, bytes, length, !!b.opened, NOW) == hits);
        assert(!memcmp(data + SEARCH_HEADER, expected, hits * sizeof *expected));
        assert(search_direct(data, bytes, length, false, NOW) == hits);
    }
    // Home passes UTF-16 independently of the legacy inline query. The
    // visible prefix must match the full reference even after a rerank.
    memset(data + query, 0xff, max * 2);
    for (int k = 0; k <= 9; ++k) {
        int shown = hits < k ? hits : k;
        assert(search_window(data, bytes, q, length, !!b.opened, NOW, k) == shown);
        assert(!memcmp(data + SEARCH_HEADER, expected, shown * sizeof *expected));
    }
    assert(search_window(data, bytes, q, length, !!b.opened, NOW, n) == hits);
    assert(!memcmp(data + SEARCH_HEADER, expected, hits * sizeof *expected));
    assert(!memcmp(data + labels, b.labels, 2 * b.length));
    free(data);
}

static void bad_buffers(void) {
    alignas(8) uint8_t data[80] = {};
    int32_t header[] = {SEARCH_FORMAT, 73, 3, 5, 2, 0};
    int32_t ends[] = {2, 3, 5};
    memcpy(data, header, sizeof header);
    memcpy(data + 36, ends, sizeof ends);
    assert(search_direct(data, 73, 2, false, 0) == 2);
    assert(search_window(data, 73, nullptr, 2, false, 0, -1) == SEARCH_INVALID);
    assert(search_direct(nullptr, 73, 2, false, 0) == SEARCH_INVALID);
    assert(search_direct(data + 1, 73, 2, false, 0) == SEARCH_INVALID);
    assert(search_direct(data, 23, 0, false, 0) == SEARCH_INVALID);
    assert(search_direct(data, 72, 0, false, 0) == SEARCH_INVALID);
    assert(search_direct(data, SIZE_MAX, 0, false, 0) == SEARCH_INVALID);
    assert(search_direct(data, 73, -1, false, 0) == SEARCH_INVALID);
    assert(search_direct(data, 73, 3, false, 0) == SEARCH_INVALID);
    assert(search_direct(data, 73, 0, true, 0) == SEARCH_INVALID);
    for (int i = 0; i < 6; ++i) {
        int32_t bad = INT_MAX;
        memcpy(data + i * 4, &bad, 4);
        assert(search_direct(data, 73, 1, false, 0) == SEARCH_INVALID);
        memcpy(data, header, sizeof header);
    }
    // Even an empty query cannot authorize a bogus label or nonmonotone end.
    int32_t bad[] = {-1, 1, 5};
    for (int i = 0; i < 3; ++i) {
        memcpy(data + 40, &bad[i], 4);
        assert(search_direct(data, 73, 0, false, 0) == SEARCH_INVALID);
    }
    int32_t empty[] = {SEARCH_FORMAT, SEARCH_HEADER, 0, 0, 0, 0};
    memcpy(data, empty, sizeof empty);
    assert(search_direct(data, SEARCH_HEADER, 0, false, 0) == 0);
}

static void suggestions(void) {
    int64_t times[] = {0, NOW, NOW - DAY, NOW + DAY, NOW, NOW - 20 * DAY, 0};
    int32_t uses[] = {999, 1, 10, 1, 2, 1000000, 0};
    struct search_batch b = {.count = 7, .opened = times, .uses = uses};
    int32_t order[7];
    // Today's two launches beat yesterday's ten. Future timestamps tie
    // with today's, and both never-opened entries remain last in input order.
    int32_t expected[] = {4, 2, 1, 3, 5, 0, 6};
    assert(search_rank(b, nullptr, 0, NOW, order) == 7);
    assert(!memcmp(order, expected, sizeof expected));
    int32_t empty_ends[7] = {};
    uint16_t unused = 0;
    b.ends = empty_ends;
    b.labels = &unused;
    direct(b, nullptr, 0, expected, 7);
    b.opened = nullptr;
    b.uses = nullptr;
    assert(search_rank(b, nullptr, 0, NOW, order) == 7);
    for (int i = 0; i < 7; i++)
        assert(order[i] == i);

    int64_t extreme[] = {INT64_MIN, 0, INT64_MAX, INT64_MAX};
    int32_t counts[] = {INT32_MAX, 0, INT32_MIN, 0};
    b = (struct search_batch){.count = 4, .opened = extreme, .uses = counts};
    assert(search_rank(b, nullptr, 0, INT64_MAX, order) == 4);
    assert(order[0] == 2 && order[1] == 3 && order[2] == 0 && order[3] == 1);
}

static void matching(void) {
    // "ba", "ab", "a", "", "a", "ab", "b". Score breaks ties only
    // within a tier. An empty query is a suggestion request, not a prefix.
    uint16_t text[] = {'b','a', 'a','b', 'a', 'a', 'a','b', 'b'};
    int32_t ends[] = {2, 4, 5, 5, 6, 8, 9};
    int64_t opened[] = {NOW, 0, 0, 0, NOW, NOW, NOW};
    int32_t uses[] = {100, 0, 0, 0, 1, 4, 5};
    struct search_batch b = {7, text, 9, ends, opened, uses};
    int32_t order[7] = {};
    uint16_t query[] = {'a', 'a'};
    int32_t ranked[] = {4, 2, 5, 1, 0};
    assert(search_rank(b, query, 1, NOW, order) == 5);
    assert(!memcmp(order, ranked, sizeof ranked));
    assert(search_rank(b, query, 2, NOW, order) == 0); // no cross-label matches
    b.opened = nullptr;
    b.uses = nullptr;
    int32_t stable[] = {2, 4, 1, 5, 0};
    assert(search_rank(b, query, 1, NOW, order) == 5);
    assert(!memcmp(order, stable, sizeof stable));

    // Embedded NUL, a supplementary character and CJK. Match like Java
    // String.contains even when the query contains just one surrogate.
    uint16_t labels[] = {0, 0xd83d, 0xde03, 0x4e2d, 0xd83d, 0xde03, 0, 0xd83d, 0xde03};
    int32_t cuts[] = {4, 6, 9};
    b = (struct search_batch){3, labels, 9, cuts, nullptr, nullptr};
    assert(search_rank(b, labels, 3, NOW, order) == 2 && order[0] == 2 && order[1] == 0);
    assert(search_rank(b, labels + 1, 2, NOW, order) == 3);
    assert(order[0] == 1 && order[1] == 0 && order[2] == 2);
    assert(search_rank(b, labels + 2, 1, NOW, order) == 3);
    direct(b, labels + 2, 1, order, 3);
    assert(search_rank(b, labels, 3, NOW, order) == 2);
    direct(b, labels, 3, order, 2);
    assert(search_rank(b, labels + 3, 1, NOW, order) == 1 && order[0] == 0);
}

static void boundaries(void) {
    uint16_t q[] = {1, 2};
    int32_t ends[] = {1, 2}, out[] = {17, 18};
    struct search_batch b = {};
    assert(search_rank(b, nullptr, 0, 0, nullptr) == 0);
    assert(search_rank(b, q, 1, 0, nullptr) == 0);
    b = (struct search_batch){2, q, 2, ends, nullptr, nullptr};
    assert(search_rank(b, nullptr, 1, 0, out) == SEARCH_INVALID);
    assert(search_rank(b, q, -1, 0, out) == SEARCH_INVALID);
    assert(search_rank(b, q, 1, 0, nullptr) == SEARCH_INVALID);
    ends[0] = -1;
    assert(search_rank(b, q, 1, 0, out) == SEARCH_INVALID);
    ends[0] = 2;
    ends[1] = 1;
    assert(search_rank(b, q, 1, 0, out) == SEARCH_INVALID);
    ends[1] = 3;
    assert(search_rank(b, q, 1, 0, out) == SEARCH_INVALID);
    ends[0] = ends[1] = 0;
    assert(search_rank(b, q, 1, 0, out) == SEARCH_INVALID);
    b.length = 0;
    b.labels = nullptr;
    assert(search_rank(b, q, 1, 0, out) == 0);
    b.uses = ends;
    assert(search_rank(b, q, 1, 0, out) == SEARCH_INVALID);
    assert(out[0] == 17 && out[1] == 18);
}

static uint32_t next(void) {
    static uint32_t seed = 31;
    seed = seed * 1664525u + 1013904223u;
    return seed >> 8;
}

// Independent brute-force substring scan and stable insertion sort.
static void differential(void) {
    enum { N = 64, WIDTH = 24 };
    uint16_t text[N * WIDTH], q[WIDTH];
    int32_t ends[N], uses[N], order[N], expected[N], tier[N];
    int64_t opened[N];
    double scores[N];
    for (int trial = 0; trial < 3000; trial++) {
        int n = next() % N + 1, length = next() % 10, size = 0, hits = 0;
        int enabled = next() % 2;
        for (int j = 0; j < length; j++)
            q[j] = next() % 3;
        for (int i = 0; i < n; i++) {
            int start = size, width = next() % WIDTH;
            for (int j = 0; j < width; j++)
                text[size++] = next() % 3;
            ends[i] = size;
            uses[i] = next() % 20;
            opened[i] = next() % 3 ? NOW - (next() % 10) * DAY : 0;
            int pos = 0;
            while (pos + length <= width && memcmp(text + start + pos, q, length * sizeof *q))
                pos++;
            if (pos + length > width)
                continue;
            tier[i] = !length || length == width ? 0 : pos == 0 ? 1 : 2;
            scores[i] = enabled && opened[i] ? (1 + log1p(uses[i])) / (1 + (NOW - opened[i]) / DAY) : 0;
            int at = hits++;
            while (at > 0) {
                int other = expected[at - 1];
                if (tier[other] < tier[i] || (tier[other] == tier[i] && scores[other] >= scores[i]))
                    break;
                expected[at--] = other;
            }
            expected[at] = i;
        }
        struct search_batch b = {n, text, size, ends, enabled ? opened : nullptr, enabled ? uses : nullptr};
        assert(search_rank(b, q, length, NOW, order) == hits);
        assert(!memcmp(order, expected, hits * sizeof *order));
        direct(b, q, length, expected, hits);
    }
}

static void large_library(void) {
    enum { N = 1000, WIDTH = 80 };
    uint16_t text[N * WIDTH] = {}, q[WIDTH] = {};
    int32_t ends[N], order[N];
    for (int i = 0; i < N; ++i) {
        ends[i] = (i + 1) * WIDTH;
        if (i % 2 == 0)
            text[i * WIDTH] = 1;
    }
    struct search_batch b = {N, text, N * WIDTH, ends, nullptr, nullptr};
    assert(search_rank(b, q, WIDTH - 1, 0, order) == N);
    direct(b, q, WIDTH - 1, order, N);
    for (int i = 0; i < N / 2; ++i) {
        assert(order[i] == i * 2 + 1);
        assert(order[i + N / 2] == i * 2);
    }
}

static void cells(void) {
    for (int bits=0;bits<8;++bits) for (int pitch=32;pitch<=224;pitch+=3) {
        bool labels=bits&1,suggest=bits&2,glass=bits&4;
        struct search_sizes size={96,(pitch-96)/2,pitch+1,13,7,33,21,20,23};
        int ui[SC_BINDINGS];
        search_cells(ui,size,labels,suggest,39,glass,0x66101010);
        int expected[]={
            96,0,(pitch-96)/2,0,0,0,labels?13:0,21,21,0,1,
            33,7,7,13,7,0x33efefef,12,7,0,pitch+1,2,
            96,0,23,0,23,0,16,20,0,0,2|4|8,
            labels?20:0,suggest?39:0,glass?(int)0xff5e5e62:-1,glass?-1:0x66101010
        };
        static_assert(sizeof expected==sizeof ui);
        assert(!memcmp(ui,expected,sizeof ui));
    }
}

int main(void) {
    cells();
    bad_buffers();
    suggestions();
    matching();
    boundaries();
    differential();
    large_library();
    return 0;
}
