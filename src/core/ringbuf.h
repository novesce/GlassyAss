// SPDX-License-Identifier: GPL-3.0-only
// Lock-Free SPSC IPC Ring Buffer over Shared Memory Header + Slot Arrays.
#pragma once

#include "ipc_protocol.h"
#include <stddef.h>
#include <stdint.h>

struct ga_ipc_channel {
    struct ga_ipc_shm_header *hdr;
    struct ga_ipc_slot       *os_to_c23;
    struct ga_ipc_slot       *c23_to_os;
    uint8_t                  *bulk;
    uint32_t                  ring_cap;
    uint32_t                  ring_mask;
    uint32_t                  bulk_cap;
};

GA_NODISCARD size_t ga_ipc_shm_required_bytes(uint32_t ring_cap, uint32_t bulk_cap) GA_UNSEQUENCED;

GA_NODISCARD bool ga_ring_init(struct ga_ipc_channel *ch, void *shm_base, size_t shm_bytes,
                               uint32_t ring_cap, uint32_t bulk_cap, bool initialize_header);

// OS -> C23 ring (OS bridge is sole producer, C23 engine is sole consumer)
GA_NODISCARD bool ga_ring_push_os(struct ga_ipc_channel *ch, const struct ga_ipc_slot *slot);
GA_NODISCARD bool ga_ring_pop_os(struct ga_ipc_channel *ch, struct ga_ipc_slot *out_slot);
GA_NODISCARD uint32_t ga_ring_pending_os(const struct ga_ipc_channel *ch);

// C23 -> OS ring (C23 engine is sole producer, OS bridge is sole consumer)
GA_NODISCARD bool ga_ring_push_c23(struct ga_ipc_channel *ch, const struct ga_ipc_slot *slot);
GA_NODISCARD bool ga_ring_pop_c23(struct ga_ipc_channel *ch, struct ga_ipc_slot *out_slot);
GA_NODISCARD uint32_t ga_ring_pending_c23(const struct ga_ipc_channel *ch);
