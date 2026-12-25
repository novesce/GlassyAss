// SPDX-License-Identifier: GPL-3.0-only
#include "ringbuf.h"

#include <stdatomic.h>
#include <string.h>

static inline size_t ga_ring_align64(size_t n) {
    return (n + 63u) & ~(size_t)63u;
}

static inline bool ga_is_pow2_u32(uint32_t x) {
    return x != 0u && (x & (x - 1u)) == 0u;
}

size_t ga_ipc_shm_required_bytes(uint32_t ring_cap, uint32_t bulk_cap) {
    if (!ga_is_pow2_u32(ring_cap)) {
        return 0u;
    }
    size_t hdr_bytes = ga_ring_align64(sizeof(struct ga_ipc_shm_header));
    size_t ring_bytes = (size_t)ring_cap * sizeof(struct ga_ipc_slot);
    return hdr_bytes + ring_bytes * 2u + (size_t)bulk_cap;
}

bool ga_ring_init(struct ga_ipc_channel *ch, void *shm_base, size_t shm_bytes,
                  uint32_t ring_cap, uint32_t bulk_cap, bool initialize_header) {
    if (ch == nullptr || shm_base == nullptr) {
        return false;
    }
    if (((uintptr_t)shm_base & 63u) != 0u) {
        return false;
    }
    if (ring_cap == 0u) {
        ring_cap = GA_IPC_RING_CAP;
    }
    if (!ga_is_pow2_u32(ring_cap)) {
        return false;
    }
    size_t needed = ga_ipc_shm_required_bytes(ring_cap, bulk_cap);
    if (needed == 0u || shm_bytes < needed) {
        return false;
    }

    uint8_t *base = (uint8_t *)shm_base;
    size_t hdr_bytes = ga_ring_align64(sizeof(struct ga_ipc_shm_header));
    size_t ring_bytes = (size_t)ring_cap * sizeof(struct ga_ipc_slot);

    struct ga_ipc_shm_header *hdr = (struct ga_ipc_shm_header *)base;
    if (initialize_header) {
        memset(hdr, 0, sizeof(*hdr));
        hdr->magic = GA_IPC_MAGIC;
        hdr->version = GA_IPC_VERSION;
        hdr->ring_capacity = ring_cap;
        hdr->bulk_capacity = bulk_cap;
        atomic_init(&hdr->os_head, 0u);
        atomic_init(&hdr->os_tail, 0u);
        atomic_init(&hdr->c23_head, 0u);
        atomic_init(&hdr->c23_tail, 0u);
        atomic_init(&hdr->hot_path_active, 0u);
        atomic_init(&hdr->hot_path_jni_violations, 0u);
        atomic_init(&hdr->hot_path_alloc_violations, 0u);
    } else {
        if (hdr->magic != GA_IPC_MAGIC || hdr->version != GA_IPC_VERSION) {
            return false;
        }
        if (hdr->ring_capacity != ring_cap || hdr->bulk_capacity != bulk_cap) {
            return false;
        }
    }

    ch->hdr = hdr;
    ch->os_to_c23 = (struct ga_ipc_slot *)(base + hdr_bytes);
    ch->c23_to_os = (struct ga_ipc_slot *)(base + hdr_bytes + ring_bytes);
    ch->bulk = (bulk_cap > 0u) ? (base + hdr_bytes + ring_bytes * 2u) : nullptr;
    ch->ring_cap = ring_cap;
    ch->ring_mask = ring_cap - 1u;
    ch->bulk_cap = bulk_cap;
    return true;
}

static inline bool ga_spsc_push(_Atomic uint32_t *head_ptr, _Atomic uint32_t *tail_ptr,
                                struct ga_ipc_slot *ring, uint32_t cap, uint32_t mask,
                                const struct ga_ipc_slot *slot) {
    uint32_t head = atomic_load_explicit(head_ptr, memory_order_relaxed);
    uint32_t tail = atomic_load_explicit(tail_ptr, memory_order_acquire);
    if ((uint32_t)(head - tail) >= cap) {
        return false;
    }
    ring[head & mask] = *slot;
    atomic_store_explicit(head_ptr, head + 1u, memory_order_release);
    return true;
}

static inline bool ga_spsc_pop(_Atomic uint32_t *head_ptr, _Atomic uint32_t *tail_ptr,
                               const struct ga_ipc_slot *ring, uint32_t mask,
                               struct ga_ipc_slot *out_slot) {
    uint32_t tail = atomic_load_explicit(tail_ptr, memory_order_relaxed);
    uint32_t head = atomic_load_explicit(head_ptr, memory_order_acquire);
    if (head == tail) {
        return false;
    }
    *out_slot = ring[tail & mask];
    atomic_store_explicit(tail_ptr, tail + 1u, memory_order_release);
    return true;
}

static inline uint32_t ga_spsc_pending(const _Atomic uint32_t *head_ptr, const _Atomic uint32_t *tail_ptr) {
    uint32_t head = atomic_load_explicit(head_ptr, memory_order_acquire);
    uint32_t tail = atomic_load_explicit(tail_ptr, memory_order_acquire);
    return (uint32_t)(head - tail);
}

bool ga_ring_push_os(struct ga_ipc_channel *ch, const struct ga_ipc_slot *slot) {
    if (ch == nullptr || ch->hdr == nullptr || ch->os_to_c23 == nullptr || slot == nullptr) {
        return false;
    }
    return ga_spsc_push(&ch->hdr->os_head, &ch->hdr->os_tail, ch->os_to_c23, ch->ring_cap, ch->ring_mask, slot);
}

bool ga_ring_pop_os(struct ga_ipc_channel *ch, struct ga_ipc_slot *out_slot) {
    if (ch == nullptr || ch->hdr == nullptr || ch->os_to_c23 == nullptr || out_slot == nullptr) {
        return false;
    }
    return ga_spsc_pop(&ch->hdr->os_head, &ch->hdr->os_tail, ch->os_to_c23, ch->ring_mask, out_slot);
}

uint32_t ga_ring_pending_os(const struct ga_ipc_channel *ch) {
    if (ch == nullptr || ch->hdr == nullptr) {
        return 0u;
    }
    return ga_spsc_pending(&ch->hdr->os_head, &ch->hdr->os_tail);
}

bool ga_ring_push_c23(struct ga_ipc_channel *ch, const struct ga_ipc_slot *slot) {
    if (ch == nullptr || ch->hdr == nullptr || ch->c23_to_os == nullptr || slot == nullptr) {
        return false;
    }
    return ga_spsc_push(&ch->hdr->c23_head, &ch->hdr->c23_tail, ch->c23_to_os, ch->ring_cap, ch->ring_mask, slot);
}

bool ga_ring_pop_c23(struct ga_ipc_channel *ch, struct ga_ipc_slot *out_slot) {
    if (ch == nullptr || ch->hdr == nullptr || ch->c23_to_os == nullptr || out_slot == nullptr) {
        return false;
    }
    return ga_spsc_pop(&ch->hdr->c23_head, &ch->hdr->c23_tail, ch->c23_to_os, ch->ring_mask, out_slot);
}

uint32_t ga_ring_pending_c23(const struct ga_ipc_channel *ch) {
    if (ch == nullptr || ch->hdr == nullptr) {
        return 0u;
    }
    return ga_spsc_pending(&ch->hdr->c23_head, &ch->hdr->c23_tail);
}
