// SPDX-License-Identifier: GPL-3.0-only
#include "memoryplan.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>
#include <uchar.h>

#define TEXT(s) ((struct memory_text){u##s, (int32_t)(sizeof(u##s) / sizeof(char16_t) - 1)})
#define MIB (UINT64_C(1024) * 1024)

static void vectors(void) {
    const struct memory_text package = TEXT("org.test"), name = TEXT("Main"), empty = TEXT("");
    const struct memory_text absent = {nullptr, -1};
    const uint16_t special[] = {'A', 0, 0xd83d, 0xde03, 0xd800, 0xffff};
    assert(memory_hash(0, (struct memory_text){special, 6}) == UINT64_C(0xd00ed9fefd2bb542));
    assert(memory_hash(0, absent) == UINT64_C(0xfffffefffffffe4d));
    assert(memory_hash(0, empty) == 0);
    assert(memory_hash(memory_hash(0, TEXT("a")), TEXT("bc")) !=
           memory_hash(memory_hash(0, TEXT("ab")), TEXT("c")));

    struct memory_icons ids = {0x7f000001, -1, INT32_MIN, 10023};
    const int64_t update = INT64_C(1700000000001);
    struct icon_key a = memory_application(package, name, empty, false, update, ids);
    struct icon_key b = memory_application(package, name, empty, true, update, ids);
    assert(a.activity == UINT64_C(0x230efa4e97f73310));
    assert(a.activity == b.activity && a.revision == UINT64_C(0xc66b8890ac1eb23e));
    assert(b.revision == UINT64_C(0x82179472611d52d3));

    struct icon_key s = memory_shortcut(TEXT("Forecast"), TEXT("weather_icon"), 1);
    assert(s.activity == UINT64_C(0xcf80aefba1da6e6e));
    assert(s.revision == UINT64_C(0xee6041f3febbd0d8));
    struct icon_key t = memory_shortcut(TEXT("Forecast"), TEXT("weather_icon"), 2);
    assert(t.activity == s.activity && t.revision != s.revision);
    t = memory_shortcut(TEXT("Forecast"), empty, 1);
    assert(t.activity == s.activity && t.revision != s.revision);
    assert(icon_cache_key(s.activity, s.revision, false).activity !=
           icon_cache_key(s.activity, s.revision, true).activity);
}

static void changes(void) {
    struct memory_text package = TEXT("org.test"), name = TEXT("Launch"), style = TEXT("x");
    struct memory_icons ids = {12, 14, 19, 20000};
    struct icon_key base = memory_application(package, name, style, false, 8, ids);
    struct icon_key changed[] = {
        memory_application(package, name, style, false, 9, ids),
        memory_application(package, name, style, true, 8, ids),
        memory_application(package, name, TEXT("X"), false, 8, ids),
        memory_application(package, name, (struct memory_text){nullptr, -1}, false, 8, ids),
        memory_application(package, name, TEXT(""), false, 8, ids),
        memory_application(package, name, style, false, 8, (struct memory_icons){13, 14, 19, 20000}),
        memory_application(package, name, style, false, 8, (struct memory_icons){12, 15, 19, 20000}),
        memory_application(package, name, style, false, 8, (struct memory_icons){12, 14, 20, 20000}),
        memory_application(package, name, style, false, 8, (struct memory_icons){12, 14, 19, 20001}),
    };
    for (size_t i = 0; i < sizeof changed / sizeof *changed; i++) {
        assert(base.activity == changed[i].activity && base.revision != changed[i].revision);
        for (size_t j = 0; j < i; j++)
            assert(changed[j].revision != changed[i].revision);
    }
    struct icon_key other = memory_application(package, TEXT("Alias"), style, false, 8, ids);
    assert(base.activity != other.activity && base.revision != other.revision);
    other = memory_application(TEXT("Org.test"), name, style, false, 8, ids);
    assert(base.activity != other.activity && base.revision != other.revision);
}

static void reuse(void) {
    int64_t keys[2 * MEMORYPLAN_BATCH], old[2 * MEMORYPLAN_BATCH];
    for (int i = 0; i < 2 * MEMORYPLAN_BATCH; ++i)
        keys[i] = old[i] = INT64_MIN + i;
    assert(memory_reuse(keys, nullptr, 0, ~0u) == 0);
    old[2] = keys[0]; // different activity
    old[5]++;         // different revision
    for (unsigned n = 0; n <= MEMORYPLAN_BATCH; ++n)
        for (unsigned bits = 0; bits < (1u << MEMORYPLAN_BATCH); ++bits)
            assert(memory_reuse(keys, old, n, bits) == (bits & ((1u << n) - 1u) & ~6u));
}

static void windows(void) {
    assert(memory_window(0, 64 * MIB) == 0);
    assert(memory_window(513, UINT64_MAX) == 0);
    assert(memory_window(UINT32_MAX, UINT64_MAX) == 0);
    assert(memory_window(512, 0) == 1);
    assert(memory_window(256, 32 * MIB) == 1);
    assert(memory_window(256, 128 * MIB) == 2);
    assert(memory_window(512, UINT64_MAX) == MEMORYPLAN_BATCH);
    assert(memory_window(128, 64 * MIB) == 4);
    assert(memory_window(128, 64 * MIB - 1) == 3);
    assert(memory_window(48, 64 * MIB) == MEMORYPLAN_BATCH);
    for (unsigned edge = 1; edge <= 512; edge++) {
        uint64_t plane = 4 * edge * edge;
        unsigned previous = 0;
        for (unsigned mb = 1; mb <= 512; mb++) {
            uint64_t budget = mb * MIB / 256;
            unsigned n = memory_window(edge, mb * MIB);
            assert(n >= previous && n >= 1 && n <= MEMORYPLAN_BATCH);
            assert(n == 1 || plane * n <= budget);
            assert(n == MEMORYPLAN_BATCH || plane * (n + 1) > budget);
            previous = n;
        }
    }
    assert(memory_staging(0, true) == 0);
    assert(memory_staging(32 * MIB, true) == 2 * MIB);
    assert(memory_staging(64 * MIB, true) == 4 * MIB);
    assert(memory_staging(UINT64_MAX, true) == 4 * MIB);
    assert(memory_staging(128 * MIB, false) == 16 * MIB);
    assert(memory_staging(UINT64_MAX, false) == ICON_CACHE_LIMIT);
}

static void icon_edges(void) {
    for (int mb = 8; mb <= 1024; mb *= 2)
        for (int apps = 0; apps < 4096; apps += 7)
            for (int dpi = 120; dpi <= 640; dpi += 20) {
                int64_t heap = mb * MIB;
                float density = dpi / 160.f;
                int cap = (int)floor((double)(76.f * density) + .5);
                int budget = heap / 9 < (32 << 20) ? (int)(heap / 9) : 32 << 20;
                int side = (int)sqrt(budget / 4.f / (apps ? apps : 1));
                if (side < 48) side = 48;
                if (side > cap) side = cap;
                assert(memory_icon_edge(heap, density, apps, false, false) == side);
                assert(memory_icon_edge(heap, density, apps, true, true) == (side < 64 ? side : 64));
                assert(memory_icon_edge(heap, density, apps, false, true) == (side < 80 ? side : 80));
            }
}

int main(void) {
    icon_edges();
    vectors();
    changes();
    windows();
    reuse();
    puts("memoryplan: cache keys and bitmap windows passed");
    return 0;
}
