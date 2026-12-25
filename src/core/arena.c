// SPDX-License-Identifier: GPL-3.0-only
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "arena.h"

#include <stdatomic.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

// ---------------------------------------------------------------------------
// Hot-Path Allocation Guard
// ---------------------------------------------------------------------------
// Pure atomic hot-path depth counter (zero ELF TLS / __tls_get_addr for Android API 26 Bionic)
static _Atomic uint32_t g_hot_path_global_active = 0u;
static _Atomic uint64_t g_hot_path_alloc_violations = 0u;
static _Atomic(struct ga_ipc_shm_header *) g_hot_path_shm = nullptr;

static inline size_t ga_page_size(void) {
    long ps = sysconf(_SC_PAGESIZE);
    return (ps > 0) ? (size_t)ps : 4096u;
}

static inline size_t ga_align_up(size_t val, size_t align) {
    if (align == 0u || (align & (align - 1u)) != 0u) {
        align = TUNED_CACHELINE_ALIGN;
    }
    size_t mask = align - 1u;
    if (val > SIZE_MAX - mask) {
        return SIZE_MAX;
    }
    return (val + mask) & ~mask;
}

void ga_hot_path_bind_shm(struct ga_ipc_shm_header *shm) {
    atomic_store_explicit(&g_hot_path_shm, shm, memory_order_release);
    if (shm != nullptr) {
        uint32_t active = atomic_load_explicit(&g_hot_path_global_active, memory_order_acquire);
        atomic_store_explicit(&shm->hot_path_active, active, memory_order_release);
        uint64_t v = atomic_load_explicit(&g_hot_path_alloc_violations, memory_order_acquire);
        atomic_store_explicit(&shm->hot_path_alloc_violations, v, memory_order_release);
    }
}

void ga_hot_path_enter(void) {
    uint32_t next = atomic_fetch_add_explicit(&g_hot_path_global_active, 1u, memory_order_acq_rel) + 1u;
    struct ga_ipc_shm_header *shm = atomic_load_explicit(&g_hot_path_shm, memory_order_acquire);
    if (shm != nullptr) {
        atomic_store_explicit(&shm->hot_path_active, next, memory_order_release);
    }
}

void ga_hot_path_exit(void) {
    uint32_t prev = atomic_load_explicit(&g_hot_path_global_active, memory_order_acquire);
    while (prev > 0u) {
        if (atomic_compare_exchange_weak_explicit(&g_hot_path_global_active, &prev, prev - 1u,
                                                  memory_order_acq_rel, memory_order_acquire)) {
            struct ga_ipc_shm_header *shm = atomic_load_explicit(&g_hot_path_shm, memory_order_acquire);
            if (shm != nullptr) {
                atomic_store_explicit(&shm->hot_path_active, prev - 1u, memory_order_release);
            }
            break;
        }
    }
}

bool ga_hot_path_is_active(void) {
    return atomic_load_explicit(&g_hot_path_global_active, memory_order_acquire) > 0u;
}

void ga_hot_path_record_alloc_violation(void) {
    uint64_t next = atomic_fetch_add_explicit(&g_hot_path_alloc_violations, 1u, memory_order_acq_rel) + 1u;
    struct ga_ipc_shm_header *shm = atomic_load_explicit(&g_hot_path_shm, memory_order_acquire);
    if (shm != nullptr) {
        atomic_store_explicit(&shm->hot_path_alloc_violations, next, memory_order_release);
    }
}

uint64_t ga_hot_path_alloc_violations(void) {
    return atomic_load_explicit(&g_hot_path_alloc_violations, memory_order_acquire);
}

void ga_hot_path_reset_violations(void) {
    atomic_store_explicit(&g_hot_path_alloc_violations, 0u, memory_order_release);
    struct ga_ipc_shm_header *shm = atomic_load_explicit(&g_hot_path_shm, memory_order_acquire);
    if (shm != nullptr) {
        atomic_store_explicit(&shm->hot_path_alloc_violations, 0u, memory_order_release);
    }
}

// ---------------------------------------------------------------------------
// Linear Arena
// ---------------------------------------------------------------------------
bool ga_arena_init(struct ga_arena *arena, size_t capacity) {
    if (arena == nullptr) {
        return false;
    }
    if (ga_hot_path_is_active()) {
        ga_hot_path_record_alloc_violation();
    }
    memset(arena, 0, sizeof(*arena));
    size_t ps = ga_page_size();
    size_t req = (capacity == 0u) ? (size_t)TUNED_ARENA_SLAB_BYTES : capacity;
    size_t cap = ga_align_up(req, ps);
    if (cap == SIZE_MAX || cap == 0u) {
        return false;
    }

    void *mem = mmap(nullptr, cap, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (mem == MAP_FAILED) {
        return false;
    }
    (void)madvise(mem, cap, MADV_WILLNEED);

    arena->base = (uint8_t *)mem;
    arena->capacity = cap;
    arena->offset = 0u;
    arena->peak = 0u;
    arena->page_size = ps;
    arena->trimmed = false;
    return true;
}

void ga_arena_destroy(struct ga_arena *arena) {
    if (arena == nullptr || arena->base == nullptr) {
        return;
    }
    (void)munmap(arena->base, arena->capacity);
    memset(arena, 0, sizeof(*arena));
}

void *ga_arena_alloc(struct ga_arena *arena, size_t size, size_t align) {
    if (arena == nullptr || arena->base == nullptr || size == 0u) {
        return nullptr;
    }
    size_t eff_align = (align == 0u) ? 16u : align;
    size_t start = ga_align_up(arena->offset, eff_align);
    if (start == SIZE_MAX || size > arena->capacity || start > arena->capacity - size) {
        return nullptr;
    }
    arena->offset = start + size;
    if (arena->offset > arena->peak) {
        arena->peak = arena->offset;
    }
    arena->trimmed = false;
    return arena->base + start;
}

void *ga_arena_alloc_aligned64(struct ga_arena *arena, size_t size) {
    return ga_arena_alloc(arena, size, TUNED_CACHELINE_ALIGN);
}

void *ga_arena_calloc(struct ga_arena *arena, size_t count, size_t elem_size, size_t align) {
    if (count == 0u || elem_size == 0u || count > SIZE_MAX / elem_size) {
        return nullptr;
    }
    size_t total = count * elem_size;
    void *ptr = ga_arena_alloc(arena, total, align);
    if (ptr != nullptr) {
        memset(ptr, 0, total);
    }
    return ptr;
}

void ga_arena_reset(struct ga_arena *arena) {
    if (arena == nullptr) {
        return;
    }
    arena->offset = 0u;
}

void ga_arena_trim(struct ga_arena *arena) {
    if (arena == nullptr || arena->base == nullptr) {
        return;
    }
    size_t keep = ga_align_up(arena->offset, arena->page_size);
    if (keep < arena->capacity) {
        (void)madvise(arena->base + keep, arena->capacity - keep, MADV_DONTNEED);
    }
    arena->trimmed = (arena->offset == 0u);
}

void ga_arena_activate(struct ga_arena *arena) {
    if (arena == nullptr || arena->base == nullptr) {
        return;
    }
    size_t active_len = (arena->peak > 0u) ? ga_align_up(arena->peak, arena->page_size) : arena->capacity;
    if (active_len > arena->capacity) {
        active_len = arena->capacity;
    }
    (void)madvise(arena->base, active_len, MADV_WILLNEED);
    arena->trimmed = false;
}

size_t ga_arena_used(const struct ga_arena *arena) {
    return (arena != nullptr) ? arena->offset : 0u;
}

size_t ga_arena_remaining(const struct ga_arena *arena) {
    return (arena != nullptr && arena->capacity >= arena->offset) ? (arena->capacity - arena->offset) : 0u;
}

// ---------------------------------------------------------------------------
// Fixed-Size Slab Pool
// ---------------------------------------------------------------------------
bool ga_slab_pool_init(struct ga_slab_pool *pool, size_t item_size, size_t item_align, size_t slab_bytes) {
    if (pool == nullptr || item_size == 0u) {
        return false;
    }
    if (ga_hot_path_is_active()) {
        ga_hot_path_record_alloc_violation();
    }
    memset(pool, 0, sizeof(*pool));
    size_t ps = ga_page_size();
    size_t eff_align = (item_align < TUNED_CACHELINE_ALIGN) ? TUNED_CACHELINE_ALIGN : item_align;
    if ((eff_align & (eff_align - 1u)) != 0u) {
        eff_align = TUNED_CACHELINE_ALIGN;
    }
    size_t stride = ga_align_up(item_size, eff_align);
    if (stride == SIZE_MAX || stride > UINT32_MAX) {
        return false;
    }

    size_t req_bytes = (slab_bytes == 0u) ? (size_t)TUNED_ARENA_SLAB_BYTES : slab_bytes;
    size_t mapped = ga_align_up(req_bytes, ps);
    if (mapped == SIZE_MAX || mapped < stride + eff_align + sizeof(uint32_t)) {
        mapped = ga_align_up(stride * 16u + eff_align + 64u, ps);
    }

    // Reserve space at start of slab for uint32_t freelist indices + 64B alignment padding
    size_t max_items = mapped / (stride + sizeof(uint32_t));
    if (max_items == 0u) {
        return false;
    }
    size_t meta_bytes = ga_align_up(max_items * sizeof(uint32_t), eff_align);
    while (max_items > 0u && meta_bytes + max_items * stride > mapped) {
        max_items--;
        meta_bytes = ga_align_up(max_items * sizeof(uint32_t), eff_align);
    }
    if (max_items == 0u || max_items > UINT32_MAX - 1u) {
        return false;
    }

    void *mem = mmap(nullptr, mapped, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (mem == MAP_FAILED) {
        return false;
    }
    (void)madvise(mem, mapped, MADV_WILLNEED);

    pool->base = (uint8_t *)mem;
    pool->mapped_bytes = mapped;
    pool->page_size = ps;
    pool->item_size = (uint32_t)stride;
    pool->capacity = (uint32_t)max_items;
    pool->high_water = 0u;
    pool->in_use = 0u;
    pool->free_head = UINT32_MAX;
    pool->next_idx = (uint32_t *)mem;
    pool->items_base = (uint8_t *)mem + meta_bytes;
    pool->trimmed = false;
    return true;
}

void ga_slab_pool_destroy(struct ga_slab_pool *pool) {
    if (pool == nullptr || pool->base == nullptr) {
        return;
    }
    (void)munmap(pool->base, pool->mapped_bytes);
    memset(pool, 0, sizeof(*pool));
}

void *ga_slab_alloc(struct ga_slab_pool *pool) {
    if (pool == nullptr || pool->base == nullptr) {
        return nullptr;
    }
    uint32_t idx;
    if (pool->free_head != UINT32_MAX) {
        idx = pool->free_head;
        pool->free_head = pool->next_idx[idx];
    } else if (pool->high_water < pool->capacity) {
        idx = pool->high_water++;
    } else {
        return nullptr;
    }
    pool->in_use++;
    pool->trimmed = false;
    return pool->items_base + (size_t)idx * pool->item_size;
}

void ga_slab_free(struct ga_slab_pool *pool, void *ptr) {
    if (pool == nullptr || pool->base == nullptr || ptr == nullptr) {
        return;
    }
    const uint8_t *p = (const uint8_t *)ptr;
    if (p < pool->items_base) {
        return;
    }
    size_t diff = (size_t)(p - pool->items_base);
    if (diff % pool->item_size != 0u) {
        return;
    }
    size_t idx = diff / pool->item_size;
    if (idx >= pool->high_water || pool->in_use == 0u) {
        return;
    }
    pool->next_idx[idx] = pool->free_head;
    pool->free_head = (uint32_t)idx;
    pool->in_use--;
}

void ga_slab_reset(struct ga_slab_pool *pool) {
    if (pool == nullptr) {
        return;
    }
    pool->high_water = 0u;
    pool->in_use = 0u;
    pool->free_head = UINT32_MAX;
}

void ga_slab_trim(struct ga_slab_pool *pool) {
    if (pool == nullptr || pool->base == nullptr) {
        return;
    }
    if (pool->in_use == 0u) {
        pool->high_water = 0u;
        pool->free_head = UINT32_MAX;
        (void)madvise(pool->base, pool->mapped_bytes, MADV_DONTNEED);
        pool->trimmed = true;
    } else {
        size_t used_end = (size_t)(pool->items_base - pool->base) + (size_t)pool->high_water * pool->item_size;
        size_t keep = ga_align_up(used_end, pool->page_size);
        if (keep < pool->mapped_bytes) {
            (void)madvise(pool->base + keep, pool->mapped_bytes - keep, MADV_DONTNEED);
        }
    }
}

void ga_slab_activate(struct ga_slab_pool *pool) {
    if (pool == nullptr || pool->base == nullptr) {
        return;
    }
    (void)madvise(pool->base, pool->mapped_bytes, MADV_WILLNEED);
    pool->trimmed = false;
}

uint32_t ga_slab_in_use(const struct ga_slab_pool *pool) {
    return (pool != nullptr) ? pool->in_use : 0u;
}

uint32_t ga_slab_capacity(const struct ga_slab_pool *pool) {
    return (pool != nullptr) ? pool->capacity : 0u;
}
