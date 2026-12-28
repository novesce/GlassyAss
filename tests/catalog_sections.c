// SPDX-License-Identifier: GPL-3.0-only
#include "catalog.h"
#include "sections.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TEXT(s) {u##s, sizeof(u##s) / 2 - 1}

enum { M = 8 };
static const struct catalog_text names[M] = {
    TEXT("Tools"), TEXT("Other"), TEXT("Mini"), TEXT("A"), TEXT("A"),
    TEXT("Custom"), TEXT("Mini"), TEXT("Empty")
};
static const int ids[M] = {-2, -1, -3, 0, 1, 100, 101, 102};

// Compare against the original two calls and Java's offsets, including
// aliases, hidden rows, tied install times and the three special cards.
static void compare(int n, int mode, bool hidden, int suggestions, int target) {
    int start = 8 * n, counts = start + 5 * M, order = counts + 12;
    int members = order + M + 3, headings = members + n, offers = headings + n;
    int tail = 5 + 3 * (M + 3), words = offers + n + (n > tail ? n : tail);
    int32_t *old = calloc(offers + 2 * n, sizeof *old);
    int32_t *data = calloc(words, sizeof *data);
    assert(old && data);
    for (int i = 0; i < n; ++i) {
        int32_t *app = data + i * 8;
        app[SEC_FLAGS] = i % 7 == 2 ? SECTION_CONCEALED :
                         i % 9 == 0 ? SECTION_INTERNAL | SECTION_LIBRARY : 0;
        app[SEC_SCAN] = n - 1 - i;
        app[SEC_SCOPE] = i / 2;
        app[SEC_BUCKET] = i / 3;
        app[SEC_LOW] = i % 5;
        app[SEC_SELECTED] = i % 9 == 0 ? SECTION_MINI : ids[i % (M - 1)];
    }
    for (int j = 0; j < M; ++j) data[start + 5 * j] = ids[j];
    memcpy(old, data, counts * sizeof *old);
    const struct catalog_text *name = target < 0 ? nullptr : names + target;
    int selected = catalog_labels(old + start, 5 * M, names, M, name);
    assert(sections_build(old, offers + 2 * n, n, M, mode, selected, hidden, suggestions));

    assert(catalog_sections(data, words - 1, n, names, M, name, mode, hidden, suggestions) < 0);
    int at = catalog_sections(data, words, n, names, M, name, mode, hidden, suggestions);
    assert(at == offers + n);
    int32_t *plan = data + at;
    assert(plan[0] == old[counts]);
    assert(plan[1] == headings && plan[2] == headings + old[counts + 2]);
    assert(plan[3] == offers && plan[4] == old[counts + 3]);
    assert(!memcmp(data + plan[1], old + headings, old[counts + 2] * sizeof *old));
    assert(!memcmp(data + plan[3], old + offers, old[counts + 3] * sizeof *old));
    for (int i = 0; i < old[counts]; ++i) {
        int group = old[order + i], offset = 0, length = 0;
        if (group == SECTION_SUGGEST) length = suggestions < 4 ? suggestions : 4;
        else if (group == SECTION_RECENT) {
            offset = counts + 4;
            length = old[counts + 1];
        } else if (group != SECTION_HIDDEN) {
            int label = start + 5 * group;
            offset = members + old[label + 2];
            length = old[label + 3] - old[label + 2];
        }
        int32_t *row = plan + 5 + 3 * i;
        assert(row[0] == group && row[1] == offset && row[2] == length);
        if (offset) assert(!memcmp(data + row[1], old + offset, length * sizeof *old));
    }
    free(data);
    free(old);
}

// Fill every descriptor with the smallest label set, then rebuild after
// concealing all three apps. No previous range should still be published.
static void full_shelf(void) {
    enum { PLAN = 11 * 3 + 6 * 3 + 15, WORDS = PLAN + 5 + 3 * 6 };
    int32_t data[WORDS] = {};
    for (int i = 0; i < 3; ++i) {
        data[8 * i + SEC_SCAN] = data[8 * i + SEC_SCOPE] = i;
        data[8 * i + SEC_SELECTED] = data[24 + 5 * i] = ids[i];
    }
    assert(catalog_sections(data, WORDS, 3, names, 3, nullptr, SECTION_SHELF, true, 3) == PLAN);
    assert(data[PLAN] == 6 && data[WORDS - 3] == SECTION_HIDDEN && data[WORDS - 1] == 0);
    for (int i = 0; i < 3; ++i) data[8 * i] = SECTION_CONCEALED;
    assert(catalog_sections(data, WORDS, 3, names, 3, nullptr, SECTION_SHELF, true, 0) == PLAN);
    assert(data[PLAN] == 1 && data[PLAN + 5] == SECTION_HIDDEN && data[PLAN + 7] == 0);
    assert(data[PLAN + 1] == data[PLAN + 2] && data[PLAN + 4] == 0);
}

static int sheet(int32_t *out, int words, int32_t *apps, int n, struct catalog_cards prefs) {
    memcpy(out, ids, sizeof ids);
    return catalog_card_sheet(out, words, apps, n, names, M, true, 4, prefs);
}

static void customization(void) {
    // Compare member spans and the independent A-Z rail to an unfiltered
    // shelf. Duplicate titles resolve to the same group only on the shelf.
    enum { N = 31 };
    int32_t apps[N * SEC_APP_WORDS] = {};
    for (int n = 0; n <= N; n++) {
        if (n) {
            int32_t *app = apps + (n - 1) * SEC_APP_WORDS;
            app[SEC_SCAN] = app[SEC_SCOPE] = n - 1;
            app[SEC_SELECTED] = ids[(n - 1) % (M - 1)];
            app[SEC_BUCKET] = n / 3;
            app[SEC_LOW] = n;
        }
        int words = catalog_sheet_size(n, M);
        int32_t *base = malloc(words * sizeof *base), *plan = malloc(words * sizeof *plan);
        assert(base && plan);
        memcpy(base, ids, sizeof ids);
        int full = catalog_sheet(base, words, apps, n, names, M, nullptr, SECTION_SHELF, true, 4);
        assert(full > 0 && sheet(plan, words, apps, n, (struct catalog_cards){}) == full);
        assert(!memcmp(base, plan, full * sizeof *base));
        struct catalog_cards prefs = {.saved = TEXT("100,-5,100,0,+1,999,-4,-6,,,"),
                                      .omitted = TEXT("-2,000,-6,4294967296")};
        assert(sheet(plan, words, apps, n, prefs) > 0);
        int ranks[M + 3], order[M + 3];
        for (int i = 0; i < base[0]; ++i) {
            int g = base[5 + 3*i];
            int id = g < 0 ? g - 3 : ids[g];
            // Duplicate 100 is updated to the current distinct key count
            // (2), tying the next new key. Ties keep discovery order.
            ranks[i] = id == -6 || id == -2 ? -1 : id == -5 ? 1 :
                       id == 100 || id == 0 ? 2 : id == -4 ? 5 : 7;
        }
        assert(plan[0] == sections_visible(ranks, base[0], order));
        for (int i = 0; i < plan[0]; ++i) {
            int *a = base + 5 + order[i]*3, *b = plan + 5 + i*3;
            assert(a[0] == b[0] && a[2] == b[2]);
            if (a[1]) assert(!memcmp(base + a[1], plan + b[1], a[2] * sizeof *a));
        }
        assert(plan[2] - plan[1] == base[2] - base[1]);
        assert(!memcmp(plan + plan[1], base + base[1], (base[2] - base[1]) * sizeof *base));
        prefs.editor = true;
        int size = sheet(plan, words, apps, n, prefs);
        assert(size == 3 * (M + 3));
        int expected[M + 3] = {100, -5, 0, 1, -4, -6};
        int used = 6;
        for (int i = 0; i < base[0] + M; ++i) {
            int g = i < base[0] ? base[5 + i*3] : i - base[0];
            int id = g < 0 ? g - 3 : ids[g], j = 0;
            while (j < used && expected[j] != id) ++j;
            if (j == used) expected[used++] = id;
        }
        assert(used == M + 3);
        for (int i = 0; i < size; i += 3) {
            assert(plan[i] == expected[i/3]);
            assert(plan[i + 1] == (i ? i - 3 : -1));
            assert(plan[i + 2] == (i + 3 < size ? i + 3 : -1));
        }
        prefs = (struct catalog_cards){.editor = true};
        assert(sheet(plan, words, apps, n, prefs) == size);
        assert(plan[0] == -6 && plan[3] == (n ? -4 : -5));
        free(plan);
        free(base);
    }
}

int main(void) {
    full_shelf();
    customization();
    for (int n = 0; n <= 80; ++n)
        for (int mode = SECTION_MANAGE; mode <= SECTION_ASSIGN; ++mode)
            for (int hidden = 0; hidden <= 1; ++hidden)
                for (int suggestions = 0; suggestions <= 8; suggestions += 2)
                    compare(n, mode, hidden, suggestions, mode == SECTION_MANAGE ? 4 : -1);
    int32_t data[128] = {};
    assert(catalog_sections(data, 128, INT_MAX, names, M, nullptr, 0, false, 0) < 0);
    assert(catalog_sections(data, 128, 1, names, INT_MAX, nullptr, 0, false, 0) < 0);
    puts("catalog sections: display spans, headings and offers match Java offsets");
}
