// SPDX-License-Identifier: GPL-3.0-only
#include "catalog.h"
#include "desk.h"
#include "find.h"
#include "sections.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void snapshot(void) {
    uint16_t ids[73];
    struct catalog_text columns[4 * 73];
    int32_t batch[8 * 73], expected[8 * 73];
    for (int n = 0; n <= 73; ++n) {
        memset(expected, 0, sizeof expected);
        memset(batch, 0xa5, sizeof batch);
        for (int i = 0; i < n; ++i) {
            ids[i] = (uint16_t)(0xd800 + i);
            columns[i] = columns[2*n-1-i] = (struct catalog_text){ids + i, 1};
            columns[2*n+i] = (struct catalog_text){ids + i/2, 1};
            columns[3*n+i] = (struct catalog_text){ids + i%5, 1};
            int *src = batch + 3*n + 5*i, *row = expected + 8*i;
            src[0] = i % 2;
            src[1] = i % 3 == 0 ? 2 : i % 3 == 1 ? 4 : 0;
            row[0] = src[0] | src[1];
            row[1] = src[2] = i-4;
            row[5] = src[3] = INT32_MIN+i;
            row[6] = src[4] = ~i;
        }
        assert(catalog_inventory(expected, 8*n, columns, n));
        assert(sections_prepare(expected, 8*n));
        assert(catalog_snapshot(batch, 8*n, columns, n));
        assert(!memcmp(batch, expected, 8*n*sizeof(int32_t)));
        assert(!catalog_snapshot(batch, 8*n+1, columns, n));
    }
}

static void restore(void) {
    int saved[] = {6, ~4, 0, 2, 4, 2, 1};
    for (int mask = 0; mask < 64; ++mask)
        for (int mode = 0; mode < 8; ++mode) {
            bool add = mode & 1, order = mode & 2;
            int length = mode & 4 ? 7 : 0;
            int batch[18] = {}, old[18], pins = 2, meta[DESK_BIND_WORDS] = {2};
            bool preserve = false;
            for (int i = 0; i < 6; ++i)
                batch[i] = (mask >> i & 1 ? DESK_CONCEALED | DESK_MINI_HIDDEN : 0)
                    | (i % 2 ? DESK_NEW : 0) | (i == 5 ? DESK_HIDDEN : 0);
            for (int i = 0; i < length; ++i)
                if (saved[i] >= 0 && saved[i] < 6 && (batch[saved[i]] & DESK_MINI_HIDDEN))
                    preserve = true;
            memcpy(old, batch, sizeof old);
            int n = desk_plan_pins(old, 18, saved, length, false, add, order, &pins);
            assert(desk_bind(batch, 18, saved, length, false, add, order, meta) == n);
            assert(meta[0] == pins && meta[1] == preserve && meta[2] == (!length && !order));
            int count = desk_hidden(batch, 6), j = 0;
            for (int i = 0; i < 6; ++i)
                if ((old[i] & 10) == 10) assert(batch[j++] == i);
            assert(j == count && !memcmp(batch+6, old+6, n*sizeof(int)));
        }
}

static void display(void) {
    int ids[8], out[FIND_BIND_WORDS], flags[FIND_WORDS];
    struct find_display prev = {}, ref = {};
    for (int t = 0; t < 100; ++t) {
        int n = t%9, first = n < 3 ? n : 3;
        for (int i = 0; i < n; ++i) ids[i] = (i+t)%11;
        find_rows(flags, &ref, ids, first, n, t&1);
        find_bind(out, &prev, ids, first, n, t&1, t&2);
        assert(!memcmp(out, flags, 3*sizeof(int)));
        int count = flags[1];
        assert(out[FIND_SOURCE] == (count ? 0 : -1));
        assert(out[FIND_DIVIDERS] == (count ? count-1 : 0));
        for (int i = 0; i <= count; ++i)
            assert(out[3+i] == ((t&2) || !(flags[3+i]&1) ? -1 : 50*(i%5)));
        for (int cols = 1; cols <= 4; ++cols) {
            int end = n < 2*cols ? n : 2*cols;
            find_suggestions(out, n < cols ? n : cols, end, 97);
            int rows = 0;
            for (int j = 0; j < end; j += cols, ++rows) {
                int *p = out + 1 + 3*rows;
                assert(p[0] == (j == 0 && end > cols ? cols : end));
                assert(p[1] == (j ? 0 : 97) && p[2] == (j != 0));
            }
            assert(out[0] == rows);
        }
    }
}

int main(void) {
    snapshot();
    restore();
    display();
    puts("inventory batches passed");
}
