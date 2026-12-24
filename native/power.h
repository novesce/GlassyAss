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

// Reuse the stationary rows during shelf slides. Budget two independent
// RGBA targets (Home and the first screenful of icons) up to 6 MiB each.
// Never cache the moving optics. The high bit above the row count is Home.
enum { CACHE_HOME = 1 << 16, LAYER_PIXELS = (6 << 20) / 4 };
// Some 2 GiB devices do not report Android's low-RAM flag. Avoid allocating
// temporary textures there without changing the renderer or worker count.
static inline int slide_layers(struct work_budget budget, uint64_t ram, int w, int h, int span, int pitch) {
    if (!budget.parallel || (ram && ram <= (UINT64_C(2) << 30)) ||
        w < 1 || h < 1 || span < 1 || pitch < 1)
        return 0;
    int rows = 1 + (h - 1) / pitch;
    int available = LAYER_PIXELS / span / pitch;
    if (rows > available) rows = available;
    if (rows >= CACHE_HOME) rows = CACHE_HOME - 1;
    return rows | (w <= LAYER_PIXELS / h ? CACHE_HOME : 0);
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
