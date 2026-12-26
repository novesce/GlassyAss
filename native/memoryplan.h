// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "icon_cache.h"

enum { MEMORYPLAN_BATCH = 12 };

// Opaque Java UTF-16 code units. Null and the empty string have distinct lengths.
struct memory_text {
    const uint16_t *units;
    int32_t length; // -1 for null
};

struct memory_icons {
    int32_t resolved, activity, application, uid;
};

uint64_t memory_hash(uint64_t seed, struct memory_text field);
struct icon_key memory_application(struct memory_text package, struct memory_text name,
                                   struct memory_text style, bool explicit_package,
                                   int64_t stamp, struct memory_icons icons);
struct icon_key memory_shortcut(struct memory_text id, struct memory_text style, int version);
// Return only requested rows with both fields present and unchanged.
unsigned memory_reuse(const int64_t *keys, const int64_t *previous, unsigned rows, unsigned requested);
int memory_icon_edge(int64_t heap, float density, int apps, bool fast, bool tiny);
unsigned memory_window(unsigned edge, uint64_t heap);
size_t memory_staging(uint64_t heap, bool constrained);
