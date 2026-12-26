// SPDX-License-Identifier: GPL-3.0-only
#include "catalog.h"
#include "desk.h"
#include "search.h"
#include "sections.h"
#include <assert.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#define TEXT(s) {u##s, sizeof(u##s) / 2 - 1}
#define LENGTH(a) ((int)(sizeof(a) / sizeof(*(a))))

static void search(void) {
    const uint16_t odd[] = {0xd800, 0, 'x'};
    struct catalog_text filters[] = {TEXT(""), TEXT("x"), {odd, 3}, TEXT("xx"), TEXT("x")};
    for (int metrics = 0; metrics <= 1; ++metrics) {
        int n = LENGTH(filters);
        int bytes = catalog_search_size(filters, n, metrics);
        assert(bytes == SEARCH_HEADER + (metrics ? 36 : 9) * n + 6 * 3 + 2 * 7);
        uint8_t *data = calloc(1, bytes + 1);
        assert(data);
        assert(!catalog_search_pack(data, bytes - 1, filters, n, metrics));
        assert(!catalog_search_pack(data + 1, bytes, filters, n, metrics));
        assert(catalog_search_pack(data, bytes, filters, n, metrics));
        int32_t *order = (int32_t *)(data + SEARCH_HEADER);
        int32_t ends[] = {0, 1, 4, 6, 7};
        assert(!memcmp(order + n, ends, sizeof ends));
        uint16_t *query = (uint16_t *)(data + SEARCH_HEADER + (metrics ? 36 : 8) * n + 4 * 3);
        memcpy(query, odd, sizeof odd);
        assert(search_direct(data, bytes, 3, metrics, 0) == 1 && order[0] == 2);
        *query = 'x';
        assert(search_direct(data, bytes, 1, false, 0) == 4);
        assert(!memcmp(order, (int32_t[]){1, 4, 3, 2}, 4 * sizeof(int32_t)));
        assert(search_direct(data, bytes, 0, metrics, 0) == n);
        free(data);
    }
    alignas(8) uint8_t empty[SEARCH_HEADER + 36 * 3] = {};
    assert(catalog_search_pack(empty, SEARCH_HEADER, nullptr, 0, false));
    assert(search_direct(empty, SEARCH_HEADER, 0, false, 0) == 0);
    assert(catalog_search_pack(empty, sizeof empty, nullptr, 3, true));
    assert(search_direct(empty, sizeof empty, 0, true, 0) == 3);
    assert(catalog_search_size(nullptr, INT_MAX, true) < 0);
    assert(catalog_search_size(nullptr, -1, false) < 0);
    filters[0] = (struct catalog_text){odd, INT_MAX};
    assert(catalog_search_size(filters, 1, false) < 0);
    filters[0] = (struct catalog_text){nullptr, 1};
    assert(catalog_search_size(filters, 1, true) < 0);
}

static void inventory(void) {
    struct catalog_text columns[] = {
        TEXT("p/Aa"), TEXT("p/BB"), TEXT("q/C"), TEXT("q/D"),
        TEXT("q/C"), TEXT("p/BB"), TEXT("q/D"), TEXT("p/Aa"),
        TEXT("p"), TEXT("p"), TEXT("q/C"), TEXT("q/D"),
        TEXT("A"), TEXT("B"), TEXT("B"), TEXT("A")
    };
    int32_t rows[4 * SEC_APP_WORDS] = {SECTION_INTERNAL | SECTION_LIBRARY};
    assert(catalog_inventory(rows, LENGTH(rows), columns, 4));
    assert(sections_prepare(rows, LENGTH(rows)));
    assert(rows[SEC_AUTO] == SECTION_MINI);
    for (int i = 0; i < 4; ++i) {
        int32_t *row = rows + i * SEC_APP_WORDS;
        assert(row[SEC_SCAN] == ((int[]){2, 1, 3, 0})[i]);
        assert(row[SEC_SCOPE] == ((int[]){0, 0, 2, 3})[i]);
        assert(row[SEC_BUCKET] == ((int[]){0, 1, 1, 0})[i]);
    }
    columns[4] = (struct catalog_text)TEXT("missing");
    assert(!catalog_inventory(rows, LENGTH(rows), columns, 4));
    assert(!catalog_inventory(rows, LENGTH(rows) - 1, columns, 4));
    assert(catalog_inventory(nullptr, 0, nullptr, 0));
    struct catalog_text names[] = {TEXT("Aa"), TEXT("BB"), TEXT("Aa"), TEXT("Aa\0")};
    int32_t labels[4 * SEC_LABEL_WORDS] = {};
    assert(catalog_labels(labels, LENGTH(labels), names, 4, names + 2) == 0);
    assert(labels[SEC_LABEL_WORDS + SEC_LABEL] == 1);
    assert(labels[2 * SEC_LABEL_WORDS + SEC_LABEL] == 0);
    assert(labels[3 * SEC_LABEL_WORDS + SEC_LABEL] == 3);
    assert(catalog_labels(labels, LENGTH(labels), names, 4, nullptr) == -1);
    assert(catalog_labels(labels, 1, names, 4, nullptr) == -2);
}

static void order(void) {
    const struct catalog_text keys[] = {TEXT("a/A"), TEXT("b/B"), TEXT("c/C"), TEXT("d/D")};
    uint16_t json[] = u"[ \"gone\",{\"apps\":[\"a\\/A\",\"c/C\",\"x\",\"b/B\"],"
                      u"\"name\":\"\\uD800\\u0000\\n\\\"hi\"}, {\"name\":\"bad\"},"
                      u"{\"apps\":[]}, \"d/D\",\"a/A\"]";
    struct catalog_order out = {};
    assert(!catalog_decode(&out, json, LENGTH(json) - 1, keys, 4));
    int32_t expected[] = {4, ~4, 0, 2, 4, 1, 4, ~0, 3, 0};
    assert(out.slots == 6 && out.words == LENGTH(expected));
    assert(!memcmp(out.saved, expected, sizeof expected));
    uint16_t title[] = {0xd800, 0, '\n', '"', 'h', 'i'};
    assert(out.titles == 2 && !out.names[0].data && out.names[1].length == LENGTH(title));
    assert(!memcmp(out.names[1].data, title, sizeof title));
    int32_t batch[12] = {};
    assert(desk_plan(batch, 12, out.saved, out.words, true, false, false) == 4);
    assert(!memcmp(batch + 4, (int32_t[]){0, 2, 1, 3}, 4 * sizeof(int32_t)));
    memset(batch, 0, sizeof batch);
    batch[2] = DESK_CONCEALED;
    int pins = 3;
    assert(desk_plan_pins(batch, 12, out.saved, out.words, false, true, true, &pins) == 5);
    assert(pins == 1 && !memcmp(batch + 4, (int32_t[]){~1, 2, 0, 1, 3}, 5 * sizeof(int32_t)));
    catalog_free(&out);
    uint16_t empty[] = u"[]";
    assert(!catalog_decode(&out, empty, 2, nullptr, 0) && !out.words && !out.slots);
    catalog_free(&out);
    uint16_t bad[][32] = {u"[", u"[1]", u"[\"\\u0x00\"]", u"[\"x\",]", u"[{\"apps\":[[]]}]",
                          u"[{\"name\":\"a\",\"other\":0}]", u"[\"\\", u"[\"\\u12"};
    for (int i = 0; i < LENGTH(bad); ++i) {
        int length = 0;
        while (bad[i][length]) ++length;
        assert(catalog_decode(&out, bad[i], length, keys, 4) == CATALOG_INVALID);
    }
}

// Exercise growth after a long run of loose slots, followed by sparse
// titles, unnamed folders and a duplicate key (last scan entry wins).
static void large_order(void) {
    struct catalog_text keys[] = {TEXT("x"), TEXT("x")};
    uint16_t json[4096] = {'['};
    int pos = 1;
    for (int i = 0; i < 512; ++i) {
        memcpy(json + pos, u"\"x\",", 4 * sizeof *json);
        pos += 4;
    }
    const uint16_t tail[] = u"{\"name\":\"\",\"apps\":[]},{\"apps\":[\"x\"]},"
                            u"{\"apps\":[],\"name\":\"last\"},\"gone\"]";
    memcpy(json + pos, tail, sizeof tail);
    int length = pos + LENGTH(tail) - 1;
    struct catalog_order out = {};
    assert(!catalog_decode(&out, json, length, keys, 2));
    assert(out.words == 517 && out.slots == 516 && out.titles == 515);
    for (int i = 0; i < 512; ++i) assert(out.saved[i] == 1 && !out.names[i].data);
    assert(out.names[512].data && !out.names[512].length && !out.names[513].data);
    assert(out.names[514].length == 4 && !memcmp(out.names[514].data, u"last", 8));
    assert(out.saved[516] == 2);
    catalog_free(&out);
    for (int i = 0; i < length; ++i)
        assert(catalog_decode(&out, json, i, keys, 2) == CATALOG_INVALID);
}

int main(void) {
    search();
    inventory();
    order();
    large_order();
}
