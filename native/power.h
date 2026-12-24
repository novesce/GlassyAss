// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stdint.h>

// Stable hardware inputs only. Free RAM, thermal throttling and temporary
// cpuset restrictions must never switch the renderer during a gesture.
enum render_mode { AUTOMATIC, FULL, FROST, AERO };
static inline int automatic_mode(bool low_ram, uint64_t bytes, long cpus, int heap_mb, int api) {
    constexpr uint64_t gib = UINT64_C(1) << 30;
    if ((bytes && bytes <= 2 * gib) || (heap_mb > 0 && heap_mb <= 64))
        return AERO;
    if (low_ram || (cpus > 0 && cpus <= 2) ||
        (api <= 28 && bytes && bytes <= 3 * gib))
        return FROST;
    return FULL;
}

// Cap only the offscreen wallpaper, never the UI resolution. Keep its
// aspect ratio by downsampling both dimensions with the same divisor.
static inline int wallpaper_shift(int width, int height, bool tiny) {
    int shift = 0;
    if (width <= 0 || height <= 0) return shift;
    int limit = tiny ? 128 * 1024 : 384 * 1024;
    while ((int64_t)width * height > limit) {
        width = (width >> 1) + (width & 1);
        height = (height >> 1) + (height & 1);
        ++shift;
    }
    return shift;
}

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
