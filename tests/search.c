// SPDX-License-Identifier: GPL-3.0-only
#include "search.h"
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <string.h>

#define DAY INT64_C(86400000)
#define NOW (DAY * 20000)

static void suggestions(void) {
    int64_t times[] = {0, NOW, NOW - DAY, NOW + DAY, NOW, NOW - 20 * DAY, 0};
    int32_t uses[] = {999, 1, 10, 1, 2, 1000000, 0};
    struct search_batch b = {.count = 7, .opened = times, .uses = uses};
    int32_t order[7];
    // Today's two launches beat yesterday's ten. Future timestamps tie
    // with today's, and both never-opened entries remain last in input order.
    int32_t expected[] = {4, 2, 1, 3, 5, 0, 6};
    assert(search_rank(b, NULL, 0, NOW, order) == 7);
    assert(!memcmp(order, expected, sizeof expected));
    b.opened = NULL;
    b.uses = NULL;
    assert(search_rank(b, NULL, 0, NOW, order) == 7);
    for (int i = 0; i < 7; i++)
        assert(order[i] == i);

    int64_t extreme[] = {INT64_MIN, 0, INT64_MAX, INT64_MAX};
    int32_t counts[] = {INT32_MAX, 0, INT32_MIN, 0};
    b = (struct search_batch){.count = 4, .opened = extreme, .uses = counts};
    assert(search_rank(b, NULL, 0, INT64_MAX, order) == 4);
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
    int32_t order[7] = {0};
    uint16_t query[] = {'a', 'a'};
    int32_t ranked[] = {4, 2, 5, 1, 0};
    assert(search_rank(b, query, 1, NOW, order) == 5);
    assert(!memcmp(order, ranked, sizeof ranked));
    assert(search_rank(b, query, 2, NOW, order) == 0); // no cross-label matches
    b.opened = NULL;
    b.uses = NULL;
    int32_t stable[] = {2, 4, 1, 5, 0};
    assert(search_rank(b, query, 1, NOW, order) == 5);
    assert(!memcmp(order, stable, sizeof stable));

    // Embedded NUL, a supplementary character and CJK. Match like Java
    // String.contains even when the query contains just one surrogate.
    uint16_t labels[] = {0, 0xd83d, 0xde03, 0x4e2d, 0xd83d, 0xde03, 0, 0xd83d, 0xde03};
    int32_t cuts[] = {4, 6, 9};
    b = (struct search_batch){3, labels, 9, cuts, NULL, NULL};
    assert(search_rank(b, labels, 3, NOW, order) == 2 && order[0] == 2 && order[1] == 0);
    assert(search_rank(b, labels + 1, 2, NOW, order) == 3);
    assert(order[0] == 1 && order[1] == 0 && order[2] == 2);
    assert(search_rank(b, labels + 2, 1, NOW, order) == 3);
    assert(search_rank(b, labels + 3, 1, NOW, order) == 1 && order[0] == 0);
}

static void boundaries(void) {
    uint16_t q[] = {1, 2};
    int32_t ends[] = {1, 2}, out[] = {17, 18};
    struct search_batch b = {0};
    assert(search_rank(b, NULL, 0, 0, NULL) == 0);
    assert(search_rank(b, q, 1, 0, NULL) == 0);
    b = (struct search_batch){2, q, 2, ends, NULL, NULL};
    assert(search_rank(b, NULL, 1, 0, out) == SEARCH_INVALID);
    assert(search_rank(b, q, -1, 0, out) == SEARCH_INVALID);
    assert(search_rank(b, q, 1, 0, NULL) == SEARCH_INVALID);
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
    b.labels = NULL;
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
        struct search_batch b = {n, text, size, ends, enabled ? opened : NULL, enabled ? uses : NULL};
        assert(search_rank(b, q, length, NOW, order) == hits);
        assert(!memcmp(order, expected, hits * sizeof *order));
    }
}

static void large_library(void) {
    enum { N = 1000, WIDTH = 80 };
    uint16_t text[N * WIDTH] = {0}, q[WIDTH] = {0};
    int32_t ends[N], order[N];
    for (int i = 0; i < N; ++i) {
        ends[i] = (i + 1) * WIDTH;
        if (i % 2 == 0)
            text[i * WIDTH] = 1;
    }
    struct search_batch b = {N, text, N * WIDTH, ends, NULL, NULL};
    assert(search_rank(b, q, WIDTH - 1, 0, order) == N);
    for (int i = 0; i < N / 2; ++i) {
        assert(order[i] == i * 2 + 1);
        assert(order[i + N / 2] == i * 2);
    }
}

int main(void) {
    suggestions();
    matching();
    boundaries();
    differential();
    large_library();
    return 0;
}
