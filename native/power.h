// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum resource_flag { LOW_MEMORY = 1, HOT = 2, OFFSCREEN = 4 };
struct work_budget {
    unsigned spare, prefetch;
    bool parallel;
};

static inline struct work_budget work_budget(unsigned flags) {
    // Reuse scratch across adjacent renders. Do not populate speculative
    // file pages or start more threads during power or memory constraints.
    unsigned spare = flags & OFFSCREEN ? 0 : flags & LOW_MEMORY ? 512u << 10 : 3u << 20;
    return (struct work_budget){spare, flags ? 0 : 4u << 20, !flags};
}

#ifdef __ANDROID__
#include <stdatomic.h>
extern atomic_uint render_flags;
static inline struct work_budget current_budget(void) {
    return work_budget(atomic_load_explicit(&render_flags, memory_order_relaxed));
}
#else
static inline struct work_budget current_budget(void) { return work_budget(0); }
#endif
