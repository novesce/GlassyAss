// SPDX-License-Identifier: GPL-3.0-only
#include "sections.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

enum { MAX = 73, LABELS = 10 };
#define WORDS(n) ((n) * 12 + LABELS * 6 + 15)
static const int ids[] = {-2, -1, -3, 0, 2, 7, 100, 103, 250, INT32_MAX};
static const int names[] = {0, 1, 2, 3, 3, 5, 6, 7, 2, 9}; // Localized and legacy duplicates.

static uint32_t rng = 1234;
static uint32_t next(void) {
    rng = 1664525U * rng + 1013904223U;
    return rng;
}

static void append(int *list, int *size, int value) {
    for (int i = 0; i < *size; i++)
        if (list[i] == value) return;
    list[(*size)++] = value;
}

static void compare(int n) {
    int32_t data[WORDS(MAX)];
    memset(data, 0x5a, sizeof data);
    int32_t *labels = data + n * SEC_APP_WORDS;
    int32_t *counts = labels + LABELS * SEC_LABEL_WORDS;
    int32_t *recent = counts + 4, *order = recent + 8;
    int32_t *members = order + LABELS + 3, *headings = members + n, *offers = headings + n;
    for (int i = 0; i < LABELS; ++i) {
        labels[i * SEC_LABEL_WORDS + SEC_ID] = ids[i];
        labels[i * SEC_LABEL_WORDS + SEC_LABEL] = names[i];
    }

    int group[MAX], size[LABELS] = {};
    int64_t times[MAX];
    for (int i = 0; i < n; ++i) {
        int32_t *a = data + i * SEC_APP_WORDS;
        a[SEC_FLAGS] = next() % 17 & 15;
        a[SEC_AUTO] = 7;
        int other = next() % (i + 1);
        a[SEC_SCAN] = data[other * SEC_APP_WORDS + SEC_SCAN];
        data[other * SEC_APP_WORDS + SEC_SCAN] = i;
        a[SEC_SCOPE] = next() % (n / 3 + 1);
        a[SEC_BUCKET] = next() % 4;
        int64_t values[] = {INT64_MIN, -1, 0, 1, UINT32_MAX, INT64_MAX, INT64_C(4294967296)};
        times[i] = values[next() % 7];
        a[SEC_LOW] = (int32_t)times[i];
        a[SEC_HIGH] = (int32_t)((uint64_t)times[i] >> 32);
    }
    assert(sections_prepare(data, n * SEC_APP_WORDS));
    int visible = 0, nh = 0, last = -1, nr = 0;
    int expected_headings[MAX], expected_recent[MAX];
    for (int i = 0; i < n; ++i) {
        int32_t *a = data + i * SEC_APP_WORDS;
        int f = a[SEC_FLAGS];
        assert(a[SEC_AUTO] == ((f & 1) ? ((f & 6) ? -3 : -2) : 7));
        int choice = next() % (LABELS + 3);
        a[SEC_SELECTED] = choice < LABELS ? ids[choice] :
            choice == LABELS ? 999 : choice == LABELS + 1 ? INT32_MIN : a[SEC_AUTO];
        group[i] = -1;
        if (f & SECTION_CONCEALED) continue;
        group[i] = 1;
        for (int j = 0; j < LABELS; ++j)
            if (ids[j] == a[SEC_SELECTED]) group[i] = names[j];
        ++size[group[i]];
        if (a[SEC_BUCKET] != last) expected_headings[nh++] = visible;
        last = a[SEC_BUCKET];
        ++visible;
        if (!(f & SECTION_INTERNAL)) {
            // Independently sort the complete set before truncation.
            int pos = nr++;
            while (pos && times[i] > times[expected_recent[pos - 1]]) {
                expected_recent[pos] = expected_recent[pos - 1];
                --pos;
            }
            expected_recent[pos] = i;
        }
    }
    for (int mode = SECTION_MANAGE; mode <= SECTION_ASSIGN; mode++) {
        int target = names[next() % LABELS];
        bool hidden = next() % 3 == 0, suggest = visible && next() % 3 != 0;
        assert(sections_build(data, WORDS(n), n, LABELS, mode, target, hidden, suggest));
        int expected[LABELS + 3], count = 0;
        bool shelf = mode == SECTION_SHELF;
        if (shelf) {
            if (suggest) append(expected, &count, -3);
            if (nr) append(expected, &count, -1);
            if (size[2]) append(expected, &count, 2);
            assert(counts[SEC_HEADINGS] == nh);
            assert(!memcmp(headings, expected_headings, nh * sizeof(int)));
            assert(counts[SEC_RECENTS] == (nr > 8 ? 8 : nr));
            assert(!memcmp(recent, expected_recent, counts[SEC_RECENTS] * sizeof(int)));
        }
        for (int j = 6; j < LABELS; ++j)
            if (!shelf || size[names[j]]) append(expected, &count, names[j]);
        for (int i = 0; i < n; ++i) {
            int j = group[data[i * SEC_APP_WORDS + SEC_SCAN]];
            if (j >= 0) append(expected, &count, j);
        }
        if (mode == SECTION_ASSIGN)
            for (int j = 0; j < LABELS; ++j) append(expected, &count, names[j]);
        if (shelf && hidden) append(expected, &count, -2);
        assert(count == counts[SEC_GROUPS]);
        assert(!memcmp(expected, order, count * sizeof(int)));
        for (int j = 0; j < LABELS; ++j) {
            int idx[MAX], len = 0;
            for (int i = 0; i < n; ++i) {
                if (group[i] != j) continue;
                if (shelf && j == 2 && (data[i * SEC_APP_WORDS + SEC_FLAGS] & SECTION_LIBRARY)) {
                    memmove(idx + 1, idx, len * sizeof(int));
                    idx[0] = i;
                    ++len;
                } else idx[len++] = i;
            }
            int start = labels[j * SEC_LABEL_WORDS + SEC_BEGIN];
            assert(labels[j * SEC_LABEL_WORDS + SEC_END] == start + len);
            assert(!memcmp(idx, members + start, len * sizeof(int)));
        }
        int offered = 0;
        for (int i = 0; i < n; ++i) {
            if (group[i] < 0 || group[i] == target) continue;
            int k = 0;
            for (; k < i; ++k)
                if (group[k] >= 0 && group[k] != target &&
                    data[k * SEC_APP_WORDS + SEC_SCOPE] == data[i * SEC_APP_WORDS + SEC_SCOPE]) break;
            if (k == i) assert(offers[offered++] == i);
        }
        assert(counts[SEC_OFFERS] == offered);
    }
}

static void invalid(void) {
    int32_t data[WORDS(1)] = {};
    assert(!sections_prepare(nullptr, 8));
    assert(!sections_prepare(data, 7));
    assert(!sections_build(data, WORDS(1), 1, LABELS, 0, -1, false, 0));
    assert(!sections_build(data, WORDS(1), INT32_MAX, INT32_MAX, 1, -1, false, 0));
    for (int i = 0; i < LABELS; i++) {
        data[8 + 5 * i] = ids[i];
        data[9 + 5 * i] = names[i];
    }
    assert(sections_build(data, WORDS(1), 1, LABELS, 1, -1, true, 1));
    assert(!sections_build(data, WORDS(1) - 1, 1, LABELS, 1, -1, true, 1));
    // A newly created category after a legacy INT_MAX id can wrap to 100.
    data[8 + 5 * 8] = INT32_MAX;
    data[8 + 5 * 9] = 101;
    data[SEC_SELECTED] = 101;
    assert(sections_build(data, WORDS(1), 1, LABELS, 1, -1, false, 0));
    assert(data[8 + 5 * 9 + SEC_END] == 1);
    data[SEC_SCOPE] = 1;
    assert(!sections_build(data, WORDS(1), 1, LABELS, 1, -1, true, 1));
    data[SEC_SCOPE] = 0;
    data[SEC_SCAN] = -1;
    assert(!sections_build(data, WORDS(1), 1, LABELS, 1, -1, true, 1));
    data[SEC_SCAN] = 0;
    data[9] = LABELS;
    assert(!sections_build(data, WORDS(1), 1, LABELS, 1, -1, true, 1));
}

static void rail(void) {
    struct sections_rail r = sections_measure(10, 100, 200, 14, 1);
    assert(r.step == 14 && r.origin == 29);
    r = sections_measure(30, 121, 80, 14, 1);
    assert(r.step == 121.f / 30 && r.origin == 0);
    assert(sections_touch(0, 1, 0, 3, -1, 8, 10) == SECTION_REJECT);
    assert(sections_touch(0, -.1f, 10, 3, -1, 8, 10) == SECTION_REJECT);
    assert(sections_touch(0, 30, 10, 3, -1, 8, 10) == SECTION_REJECT);
    assert(sections_touch(2, 30, 10, 3, -1, 8, 10) == SECTION_KEEP);
    assert(sections_touch(0, 10, 10, 3, -1, 8, 10) == 1);
    assert(sections_touch(2, 17.99f, 10, 3, 0, 8, 10) == 1);
    assert(sections_touch(2, 18, 10, 3, 0, 8, 10) == SECTION_KEEP);
    assert(sections_touch(2, 22, 10, 3, 2, 8, 10) == SECTION_KEEP);
    assert(sections_touch(2, NAN, 10, 3, 2, 8, 10) == SECTION_KEEP);
    assert(sections_touch(1, 12, 10, 3, 2, 8, 10) == SECTION_RESET);
    assert(sections_touch(3, 12, 10, 3, 2, 8, 10) == SECTION_RESET);
    int32_t rows[] = {0, 3, 4, 5, 13, 21};
    for (int n = 0; n <= 6; ++n)
        for (int i = -1; i < 25; ++i) {
            int prev = -1, after = -1;
            for (int k = 0; k < n; ++k) {
                if (rows[k] < i) prev = rows[k];
                if (rows[k] > i && after < 0) after = rows[k];
            }
            assert(sections_jump(rows, n, i, true) == after);
            assert(sections_jump(rows, n, i, false) == prev);
        }
}

int main(void) {
    int32_t ranks[] = {9,-1,3,0,3}, visible[5];
    assert(sections_visible(ranks, 5, visible) == 4);
    assert(visible[0] == 3 && visible[1] == 2 && visible[2] == 4 && visible[3] == 0);
    assert(sections_visible(ranks + 1, 1, visible) == 0);
    invalid();
    rail();
    for (int i = 0; i < 5000; ++i) compare(i % (MAX + 1));
    puts("sections: grouping, discovery, visibility, recents, membership and index rail passed");
}
