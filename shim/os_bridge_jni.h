// SPDX-License-Identifier: GPL-3.0-only
// Minimal C23 JNIEnv* C Vtable Bridge (Zero Hot-Path JNI, Lock-Free SPSC IPC).
#pragma once

#include "../src/core/ipc_protocol.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    GA_IPC_SHM_HEADER_BYTES = 512u,
    GA_IPC_SLOT_BYTES       = 320u,
    GA_IPC_OS_RING_OFFSET   = GA_IPC_SHM_HEADER_BYTES,
    GA_IPC_C23_RING_OFFSET  = GA_IPC_OS_RING_OFFSET + GA_IPC_RING_CAP * GA_IPC_SLOT_BYTES,
    GA_IPC_BULK_OFFSET      = GA_IPC_C23_RING_OFFSET + GA_IPC_RING_CAP * GA_IPC_SLOT_BYTES,
    GA_IPC_TOTAL_BYTES      = GA_IPC_BULK_OFFSET + GA_IPC_BULK_BYTES,
};

typedef void (*ga_os_bridge_mock_drain_fn)(void *ctx);

// Accessors for the single pre-allocated IPC ByteBuffer.
GA_NODISCARD struct ga_ipc_shm_header *ga_os_bridge_shm(void);
GA_NODISCARD struct ga_ipc_slot       *ga_os_bridge_os_ring(void);
GA_NODISCARD struct ga_ipc_slot       *ga_os_bridge_c23_ring(void);
GA_NODISCARD uint8_t                  *ga_os_bridge_bulk(void);
GA_NODISCARD const char               *ga_os_bridge_files_dir(void);
GA_NODISCARD const char               *ga_os_bridge_cache_dir(void);
GA_NODISCARD bool                      ga_os_bridge_is_bound(void);

// Hot-path bracket helpers (setting hot_path_active > 0 blocks all JNI calls).
void ga_os_bridge_enter_hot_path(void);
void ga_os_bridge_leave_hot_path(void);

// Lock-free SPSC ring operations.
GA_NODISCARD bool ga_os_bridge_push_cmd(
    uint16_t type,
    uint16_t flags,
    uint32_t bulk_offset,
    uint32_t bulk_length,
    const void *payload,
    size_t payload_len);

GA_NODISCARD bool ga_os_bridge_pop_event(struct ga_ipc_slot *out_slot);

// Internal/host event push into os_to_c23 ring.
GA_NODISCARD bool ga_os_bridge_push_os_event(
    uint16_t type,
    uint16_t flags,
    uint32_t bulk_offset,
    uint32_t bulk_length,
    const void *payload,
    size_t payload_len);

// Strictly OFF hot paths: verifies hot_path_active == 0 (recording a violation
// if non-zero) and invokes OsBridge.drainOsCommands() ONLY when c23_to_os is non-empty.
// Returns: >0 if drain triggered, 0 if queue empty, -1 if unbound or hot-path violation.
GA_NODISCARD int32_t ga_os_bridge_flush_commands(void);

// Host/unit-test mock binding (no-op JNI replacement on non-Android hosts).
GA_NODISCARD bool ga_os_bridge_bind_host_mock(
    void *buffer,
    size_t buffer_bytes,
    const char *files_dir,
    const char *cache_dir,
    ga_os_bridge_mock_drain_fn mock_drain,
    void *mock_ctx);

void ga_os_bridge_unbind(void);
