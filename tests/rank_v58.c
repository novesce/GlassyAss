// SPDX-License-Identifier: GPL-3.0-only
#include "catalog.h"
#include "sections.h"
#include "search.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define T(s) {u##s, sizeof(u##s) / 2 - 1}

static void components(void) {
    struct catalog_text cols[] = {
        T("p/A"), T("h/Library"), T("p/B"), T("h/GamePicks"), T("h/Q"),
        T("p/B"), T("h/Q"), T("h/GamePicks"), T("p/A"), T("h/Library"),
        T("A"), T("A"), T("B"), T("C"), T("C")
    };
    int32_t rows[5 * SEC_APP_WORDS] = {};
    assert(catalog_components(rows, 40, cols, 5, (struct catalog_text)T("h")));
    int scan[] = {2,4,3,0,1}, scope[] = {0,1,0,3,4}, group[] = {0,-3,0,-3,-2};
    for (int i = 0; i < 5; ++i) {
        assert(rows[8*i+SEC_SCAN] == scan[i]);
        assert(rows[8*i+SEC_SCOPE] == scope[i]);
        assert(rows[8*i+SEC_AUTO] == group[i]);
    }
}

static void sheets(int n) {
    const struct catalog_text labels[] = {T("U"), T("O"), T("M"), T("M"), T("A"), T("B")};
    int ids[] = {-2,-1,-3,0,100,101};
    int words = catalog_sheet_size(n, 6);
    int old = 11*n + 51 + (n < 32 ? 32 : n);
    int32_t *a = calloc(old, sizeof *a), *b = malloc(words * sizeof *b);
    assert(a && b);
    for (int i = 0; i < n; ++i) {
        int32_t *app = a + 8*i;
        app[SEC_FLAGS] = i%5 == 1 ? SECTION_CONCEALED : i%4 == 0 ? SECTION_LIBRARY : 0;
        app[SEC_SCOPE] = i/3;
        app[SEC_SCAN] = n-i-1;
        app[SEC_BUCKET] = i/7;
        app[SEC_LOW] = i%9;
        app[SEC_SELECTED] = ids[i%6];
    }
    for (int i = 0; i < 6; ++i) a[8*n+5*i] = ids[i];
    for (int mode = 0; mode < 3; ++mode) {
        const struct catalog_text *target = mode == SECTION_MANAGE ? labels+3 : nullptr;
        memcpy(b, ids, sizeof ids);
        int size = catalog_sheet(b, words, a, n, labels, 6, target, mode, true, 8);
        int32_t *copy = malloc(old * sizeof *copy);
        assert(copy);
        memcpy(copy, a, old * sizeof *copy);
        int plan = catalog_sections(copy, old, n, labels, 6, target, mode, true, 8);
        assert(size > 0 && size == catalog_compact(copy, plan));
        assert(!memcmp(copy, b, size * sizeof *b));
        free(copy);
    }
    free(a);
    free(b);
}

static void ranking(void) {
    enum { N = 1025 };
    struct catalog_text pool[] = {T("a"), T("baa"), T("a\0b"), T("aab"), T(""), T("zz")};
    struct catalog_text filters[N];
    for (int i = 0; i < N; ++i) filters[i] = pool[i%6];
    int bytes = catalog_stream(nullptr, 0, filters, N, true);
    assert(catalog_search_size(filters, N, true) - bytes == 16*N + 6);
    uint8_t *p = malloc(bytes);
    assert(p && catalog_stream(p, bytes, filters, N, true) == bytes);
    int32_t *order = (void *)(p + SEARCH_HEADER);
    int64_t *opened = (void *)(order + 2*N);
    int32_t *uses = (void *)(opened + N);
    for (int i = 0; i < N; ++i) {
        opened[i] = i%5 == 0 ? 0 : i%17*3600000LL;
        uses[i] = i%7;
    }
    for (int q = 0; q < 6; ++q) {
        int32_t full[N];
        struct search_batch b = {N, (void *)(uses + N + 3), order[2*N-1], order+N, opened, uses};
        int count = search_rank(b, pool[q].data, pool[q].length, 30000000, full);
        int limits[] = {0,1,4,8,9,N};
        for (int i = 0; i < 6; ++i) {
            int k = search_window(p, bytes, pool[q].data, pool[q].length, true, 30000000, limits[i]);
            assert(k == (count < limits[i] ? count : limits[i]));
            assert(!memcmp(order, full, k * sizeof *order));
        }
    }
    free(p);
}

int main(void) {
    components();
    for (int i = 0; i < 100; ++i) sheets(i);
    sheets(4097);
    ranking();
    puts("rank: component scopes, sheet layouts and bounded rankings match");
}
