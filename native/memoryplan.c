// SPDX-License-Identifier: GPL-3.0-only
#include "memoryplan.h"
#include "gnu23.h"
#include "ported.h"
#include <math.h>

#define OFFSET UINT64_C(0xcbf29ce484222325)
#define PRIME UINT64_C(0x100000001b3)

// Match Java long overflow, including sign extension of null lengths and IDs.
// This is the cache's existing field-wise hash, not a hash of encoded bytes.
uint64_t memory_hash(uint64_t seed, struct memory_text field) {
    uint64_t h = (seed ^ (uint64_t)field.length) * PRIME;
    for (int32_t i = 0; i < field.length; ++i)
        h = (h ^ field.units[i]) * PRIME;
    return h;
}

struct icon_key memory_application(struct memory_text package, struct memory_text name,
                                   struct memory_text style, bool explicit_package,
                                   int64_t stamp, struct memory_icons icons) {
    // The Java boundary rejects foreign resolve packages. An explicit match
    // still contributes its own field, unlike an absent resolve package.
    struct memory_text resolved = explicit_package ? package : (struct memory_text){nullptr, -1};
    uint64_t id = memory_hash(memory_hash(OFFSET, package), name);
    uint64_t revision = memory_hash(memory_hash((uint64_t)stamp, name), package);
    revision = memory_hash(memory_hash(revision, resolved), style);
    revision = revision * PRIME + icons.resolved;
    revision = revision * PRIME + icons.activity;
    revision = revision * PRIME + icons.application;
    revision = revision * PRIME + icons.uid;
    return (struct icon_key){id, revision};
}

struct icon_key memory_shortcut(struct memory_text id, struct memory_text style, int version) {
    return (struct icon_key){memory_hash(OFFSET, id), memory_hash(memory_hash(version, style), id)};
}

unsigned memory_reuse(const int64_t *keys, const int64_t *previous, unsigned rows, unsigned requested) {
    unsigned mask = requested & ((1u << gnu_min(rows, (unsigned)MEMORYPLAN_BATCH)) - 1u);
    for (unsigned bits = mask; bits; bits &= bits - 1) {
        unsigned i = __builtin_ctz(bits);
        if (keys[2 * i] != previous[2 * i] || keys[2 * i + 1] != previous[2 * i + 1])
            mask &= ~(1u << i);
    }
    return mask;
}

// Match the Android scan exactly: narrow to int before the budget cap,
// divide in binary32, then widen for Math.sqrt, including on 32-bit ARM.
int memory_icon_edge(int64_t heap, float density, int apps, bool fast, bool tiny) {
    int budget = gnu_min(32 * 1024 * 1024, (int)(heap / 9));
    float pixels = port_scan_pixels(budget) / gnu_max(1, apps);
    int side = pixels > 0 ? (int)sqrt((double)pixels) : 0;
    int edge = gnu_min(port_scan_dp(76.f, density), gnu_max(48, side));
    return fast ? port_scan_fast_edge(edge) : tiny ? port_scan_tiny_edge(edge) : edge;
}

unsigned memory_window(unsigned edge, uint64_t heap) {
    if (!edge || edge > 512)
        return 0;
    // Directory misses allocate nothing. Allow a single destination for
    // hits even when it would exceed the speculative budget.
    uint64_t count = (heap / 256) / (4u * edge * edge);
    if (!count)
        return 1;
    return count < MEMORYPLAN_BATCH ? (unsigned)count : MEMORYPLAN_BATCH;
}

size_t memory_staging(uint64_t heap, bool constrained) {
    // Also cap the total size of images held by the worker for deferred
    // writes, even when Home abandons its references during a rescan.
    uint64_t bytes = heap / (constrained ? 16 : 8);
    size_t ceiling = constrained ? 4u << 20 : ICON_CACHE_LIMIT;
    return bytes < ceiling ? (size_t)bytes : ceiling;
}
