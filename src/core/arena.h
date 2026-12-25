// SPDX-License-Identifier: GPL-3.0-only
// Linear Arena, Fixed-Size Slab Pool, and Zero-Allocation Hot-Path Guard.
#pragma once

#include "ipc_protocol.h"
#include <stddef.h>
#include <stdint.h>

// ---------------------------------------------------------------------------
// 1. Hot-Path Allocation Guard
// Tracks active render/scroll/input hot paths and records any forbidden heap
// allocation violation. Optionally mirrors counters to the IPC shared header.
// ---------------------------------------------------------------------------
void ga_hot_path_bind_shm(struct ga_ipc_shm_header *shm);
void ga_hot_path_enter(void);
void ga_hot_path_exit(void);
GA_NODISCARD bool ga_hot_path_is_active(void);
void ga_hot_path_record_alloc_violation(void);
GA_NODISCARD uint64_t ga_hot_path_alloc_violations(void);
void ga_hot_path_reset_violations(void);

// ---------------------------------------------------------------------------
// 2. Linear Arena backed by mmap(MAP_PRIVATE | MAP_ANONYMOUS)
// ---------------------------------------------------------------------------
struct ga_arena {
    alignas(TUNED_CACHELINE_ALIGN) uint8_t *base;
    size_t   capacity;
    size_t   offset;
    size_t   peak;
    size_t   page_size;
    bool     trimmed;
};

GA_NODISCARD bool ga_arena_init(struct ga_arena *arena, size_t capacity);
void ga_arena_destroy(struct ga_arena *arena);
GA_NODISCARD void *ga_arena_alloc(struct ga_arena *arena, size_t size, size_t align);
GA_NODISCARD void *ga_arena_alloc_aligned64(struct ga_arena *arena, size_t size);
GA_NODISCARD void *ga_arena_calloc(struct ga_arena *arena, size_t count, size_t elem_size, size_t align);
void ga_arena_reset(struct ga_arena *arena);
void ga_arena_trim(struct ga_arena *arena);
void ga_arena_activate(struct ga_arena *arena);
GA_NODISCARD size_t ga_arena_used(const struct ga_arena *arena);
GA_NODISCARD size_t ga_arena_remaining(const struct ga_arena *arena);

// ---------------------------------------------------------------------------
// 3. Fixed-Size Slab Pool backed by mmap(MAP_PRIVATE | MAP_ANONYMOUS)
// O(1) alloc/free with zero heap allocations on hot paths.
// ---------------------------------------------------------------------------
struct ga_slab_pool {
    alignas(TUNED_CACHELINE_ALIGN) uint8_t  *base;
    size_t    mapped_bytes;
    size_t    page_size;
    uint32_t  item_size;
    uint32_t  capacity;
    uint32_t  high_water;
    uint32_t  in_use;
    uint32_t  free_head; // UINT32_MAX when freelist empty
    uint32_t *next_idx;  // Stored inside the mapped region before item payload
    uint8_t  *items_base;
    bool      trimmed;
};

GA_NODISCARD bool ga_slab_pool_init(struct ga_slab_pool *pool, size_t item_size, size_t item_align,
                                    size_t slab_bytes);
void ga_slab_pool_destroy(struct ga_slab_pool *pool);
GA_NODISCARD void *ga_slab_alloc(struct ga_slab_pool *pool);
void ga_slab_free(struct ga_slab_pool *pool, void *ptr);
void ga_slab_reset(struct ga_slab_pool *pool);
void ga_slab_trim(struct ga_slab_pool *pool);
void ga_slab_activate(struct ga_slab_pool *pool);
GA_NODISCARD uint32_t ga_slab_in_use(const struct ga_slab_pool *pool);
GA_NODISCARD uint32_t ga_slab_capacity(const struct ga_slab_pool *pool);
