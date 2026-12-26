// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "ported.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

// Stable hardware inputs only. Free RAM, thermal throttling and temporary
// cpuset restrictions must never switch the renderer during a gesture.
enum render_mode { AUTOMATIC, FULL, FROST, AERO, FAST };
static inline int automatic_mode(bool low_ram, uint64_t bytes, long cpus, int heap_mb, int api) {
    constexpr uint64_t gib = UINT64_C(1) << 30;
    if (bytes ? bytes <= gib : heap_mb > 0 && heap_mb <= 32)
        return FAST;
    if ((bytes && bytes <= 2 * gib) || (heap_mb > 0 && heap_mb <= 64))
        return AERO;
    if (low_ram || (cpus > 0 && cpus <= 2) ||
        (api <= 28 && bytes && bytes <= 3 * gib))
        return FROST;
    return FULL;
}

// Persist the user's choice separately from the hardware recommendation.
// A Full override still respects the smallest scratch memory tiers.
enum { RENDER_LOW = 1 << 6, RENDER_LEGACY = 1 << 7, RENDER_DIRECT = 1 << 8 };
static inline int render_plan(int choice, int automatic, bool reported_low) {
    if (choice < AUTOMATIC || choice > FAST) choice = AUTOMATIC;
    int mode = choice ? choice : automatic;
    bool low = reported_low || automatic == AERO || automatic == FAST || mode != FULL;
    return choice | (mode << 3) | (low ? RENDER_LOW : 0)
        | (!choice && automatic == FAST ? RENDER_LEGACY : 0);
}

// The low nibble is the hardware recommendation. Only read BOOT_COUNT
// when this selection can actually need the driver probe.
enum { PROFILE_TINY = 8, PROFILE_LOW = 16, PROFILE_DRIVER = 32, PROFILE_BOOT = 64 };
static inline bool power_probe_needed(int profile, int plan, bool same_boot) {
    return (profile & PROFILE_DRIVER) && !same_boot && !port_energy_legacy(plan);
}

static inline int power_profile(int automatic, int heap, bool low, bool emulator, int selected) {
    int profile = automatic | (low ? PROFILE_LOW : 0);
    if (automatic == FAST || (heap > 0 && heap <= 64)) profile |= PROFILE_TINY;
    if (automatic != FULL || emulator) profile |= PROFILE_DRIVER;
    if (power_probe_needed(profile, render_plan(selected, automatic, low), false))
        profile |= PROFILE_BOOT;
    return profile;
}

// Zero denotes an unchanged selection. Compare the raw preference before
// normalization so an invalid value is still repaired by the caller.
enum { RENDER_SAVE = 512, RENDER_LAYOUT = 1024, RENDER_REFRESH = 2048 };
static inline int power_selection(int profile, int selected, int previous) {
    if (previous && port_energy_same_choice(selected, port_energy_choice(previous))) return 0;
    int plan = render_plan(selected, port_energy_automatic(profile), profile & PROFILE_LOW);
    int before = port_energy_mode(previous), mode = port_energy_mode(plan);
    if (previous && mode != before && !port_energy_legacy(plan)) {
        plan |= RENDER_LAYOUT;
        if (mode == FAST || port_energy_was_fast(before) || (port_energy_tiny(profile) && (mode == FULL || port_energy_was_full(before))))
            plan |= RENDER_REFRESH;
    }
    return plan;
}

static inline int power_driver(int plan, bool same_boot, bool software, int boot) {
    bool legacy = port_energy_legacy(plan);
    if (legacy || same_boot || software) plan |= RENDER_DIRECT;
    if (port_energy_save_probe(same_boot, port_energy_direct(plan), legacy) && port_energy_boot_valid(boot)) plan |= RENDER_SAVE;
    return plan;
}

static inline bool software_renderer(const char *id) {
    return id && (strcasestr(id, "swiftshader") || strcasestr(id, "llvmpipe") ||
                  strcasestr(id, "softpipe") || strcasestr(id, "software rasterizer"));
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
// Keep the UI gates local to each Home, separate from the worker flags.
enum { POWER_CANVAS = 1, POWER_PRELOAD = 2, POWER_THERMAL = 4 };
struct power_policy { unsigned flags; int permits; };
static inline struct power_policy power_policy(int plan, bool hot, bool hidden, int api) {
    bool low = port_energy_low(plan);
    return (struct power_policy){
        (low ? LOW_MEMORY : 0) | (hot ? HOT : 0) | (hidden ? OFFSCREEN : 0),
        (port_energy_canvas_blocked(hot, hidden) ? 0 : POWER_CANVAS) |
        (port_energy_preload(low, hot, hidden) ? POWER_PRELOAD : 0) |
        (port_energy_thermal_eligible(low) && api >= 29 ? POWER_THERMAL : 0)
    };
}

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

// Software Canvas redraws its children even when only scrollY changed.
// Budget opaque background and transparent rows together, rounded up to
// kernel pages. No cache is a valid plan on a memory-starved device.
enum { CACHE_BACKDROP = 1 << 16 };
static inline uint64_t canvas_budget(uint64_t ram, uint64_t heap, uint64_t available) {
    constexpr uint64_t cap = 4 * 1024 * 1024;
    uint64_t budget = heap / 24;
    if (budget > cap) budget = cap;
    if (budget > available / 8) budget = available / 8;
    if (budget > ram / 192) budget = ram / 192;
    return budget;
}

static inline int canvas_layers(uint64_t budget, long page, int w, int h, int span, int pitch,
                                bool solid) {
    if (page < 1 || page > 65536 || (page & (page - 1)) || w <= 0 || h <= 0) return 0;
    // Linux page sizes are powers of two. Round in bytes to avoid wide
    // division on ARMv7. The bounded budget fits in one 32-bit register.
    uint64_t mask = (uint64_t)page - 1;
    unsigned left = (unsigned)(budget & ~mask);
    uint64_t backdrop = ((uint64_t)w * h * 4 + mask) & ~mask;
    int plan = 0;
    if (!solid && backdrop <= left) {
        left -= (unsigned)backdrop;
        plan = CACHE_BACKDROP;
    }
    if (span < 1 || pitch < 1 || !left) return plan;
    uint64_t per_row = ((uint64_t)span * pitch * 4 + mask) & ~mask;
    if (per_row > left) return plan;
    unsigned rows = left / (unsigned)per_row;
    // With fewer than one full viewport, continually evicting visible
    // rows costs more than drawing them directly.
    unsigned needed = 1u + ((unsigned)h - 1) / pitch;
    if (rows < needed || needed >= CACHE_BACKDROP - 1) return plan;
    return plan | (int)(needed + (rows > needed));
}

static inline int software_layers(uint64_t ram, uint64_t heap, uint64_t available, long page,
                                  int w, int h, int span, int pitch) {
    return canvas_layers(canvas_budget(ram, heap, available), page, w, h, span, pitch, false);
}

// A running trim can fire with plenty of free pages on low-RAM Android.
// Keep at most half the budget, bounded by 1/64 of immediately free RAM.
// Do not assume the kernel can reclaim file cache or swap.
static inline uint64_t compact_budget(uint64_t ram, uint64_t free_ram, uint64_t heap, uint64_t available) {
    uint64_t budget = canvas_budget(ram, heap, available) / 2;
    return budget > free_ram / 64 ? free_ram / 64 : budget;
}

static inline int retained_canvas(uint64_t ram, uint64_t free_ram, uint64_t heap,
                                  uint64_t available, long page, int w, int h) {
    return canvas_layers(compact_budget(ram, free_ram, heap, available), page, w,h,0,0, false);
}

// A constant fill needs no texture. Spend the compact allowance on
// opaque rows instead, even on devices with no room for a wallpaper.
static inline int solid_layers(uint64_t ram, uint64_t free_ram, uint64_t heap, uint64_t available,
                               long page, int w, int h, int span, int pitch) {
    return canvas_layers(compact_budget(ram, free_ram, heap, available), page, w,h,span,pitch, true);
}

// Keep a contiguous band of prerendered rows. For a feasible viewport,
// any band beginning in [lo,hi] covers every visible pixel. Project the
// previous band onto this interval, moving the fewest cached rows possible.
// Handles jumps in either direction without walking the skipped rows.
static inline int canvas_first(int count, int pitch, int capacity, int top, int bottom, int previous) {
    if (capacity < 1 || count <= capacity || pitch < 1 || bottom <= 0) return 0;
    int last = count - capacity;
    int lo = 1 + (bottom - 1) / pitch - capacity;
    int hi = top > 0 ? top / pitch : 0;
    if (lo < 0) lo = 0;
    if (lo > last) lo = last;
    if (hi > last) hi = last;
    if (lo > hi) {
        // At the exact budget boundary two partly visible rows can compete
        // for the last slot. Cache the larger part, draw the other normally.
        int64_t cut = ((int64_t)hi + capacity) * pitch;
        int64_t head = ((int64_t)hi + 1) * pitch - top;
        int64_t tail = bottom - cut;
        return hi + (tail > head || (tail == head && previous > hi));
    }
    return previous < lo ? lo : previous > hi ? hi : previous;
}

// If only one viewport fits, the two partially exposed end rows compete
// for one slot. Keep the previous row until the other covers more pixels.
// Equal coverage at either boundary is a hit. Compute the margin just once
// per band change and let the UI's two comparisons skip all interior calls.
static inline int canvas_margin(int pitch, int capacity, int height) {
    if (pitch <= 0 || capacity <= 0 || height <= 0) return 0;
    int64_t spare = (int64_t)pitch * capacity - height;
    return spare >= 0 && spare < pitch ? (int)((pitch - spare) / 2) : 0;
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
