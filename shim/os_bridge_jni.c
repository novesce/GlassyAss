// SPDX-License-Identifier: GPL-3.0-only
#include "os_bridge_jni.h"

#include <stdatomic.h>
#include <stddef.h>
#include <string.h>

#ifdef __ANDROID__
#include <jni.h>
#endif

// Frozen binary layout parity checks against OsBridge.java ByteBuffer offsets.
_Static_assert(sizeof(struct ga_ipc_shm_header) == GA_IPC_SHM_HEADER_BYTES,
               "ga_ipc_shm_header size must equal 512 bytes");
_Static_assert(sizeof(struct ga_ipc_slot) == GA_IPC_SLOT_BYTES,
               "ga_ipc_slot size must equal 320 bytes");
_Static_assert(offsetof(struct ga_ipc_shm_header, os_head) == 64u,
               "os_head offset must match 64");
_Static_assert(offsetof(struct ga_ipc_shm_header, os_tail) == 128u,
               "os_tail offset must match 128");
_Static_assert(offsetof(struct ga_ipc_shm_header, c23_head) == 192u,
               "c23_head offset must match 192");
_Static_assert(offsetof(struct ga_ipc_shm_header, c23_tail) == 256u,
               "c23_tail offset must match 256");
_Static_assert(offsetof(struct ga_ipc_shm_header, hot_path_active) == 320u,
               "hot_path_active offset must match 320");
_Static_assert(sizeof(struct ga_app_wire_record) == 384u,
               "ga_app_wire_record size must equal 384 bytes");
_Static_assert(sizeof(struct ga_icon_wire_record) == 64u,
               "ga_icon_wire_record size must equal 64 bytes");

enum {
    GA_BRIDGE_PATH_CAP = 512u,
};

static uint8_t *g_shm_base = nullptr;
static size_t   g_shm_size = 0u;
static _Atomic uint32_t g_cmd_seq = 0u;
static _Atomic uint32_t g_evt_seq = 0u;
static char g_files_dir[GA_BRIDGE_PATH_CAP];
static char g_cache_dir[GA_BRIDGE_PATH_CAP];

#ifdef __ANDROID__
static JavaVM   *g_jvm = nullptr;
static jobject   g_bridge_obj = nullptr;
static jmethodID g_drain_mid = nullptr;
#else
static ga_os_bridge_mock_drain_fn g_mock_drain = nullptr;
static void *g_mock_ctx = nullptr;
#endif

static void ga_copy_path(char dst[GA_BRIDGE_PATH_CAP], const char *src) {
    if (src == nullptr) {
        dst[0] = '\0';
        return;
    }
    size_t len = strlen(src);
    if (len >= GA_BRIDGE_PATH_CAP) {
        len = GA_BRIDGE_PATH_CAP - 1u;
    }
    memcpy(dst, src, len);
    dst[len] = '\0';
}

static bool ga_init_shm_region(void *base, size_t size) {
    if (base == nullptr || size < GA_IPC_TOTAL_BYTES) {
        return false;
    }
    g_shm_base = (uint8_t *)base;
    g_shm_size = size;

    struct ga_ipc_shm_header *hdr = (struct ga_ipc_shm_header *)g_shm_base;
    memset(hdr, 0, sizeof(*hdr));
    hdr->magic = GA_IPC_MAGIC;
    hdr->version = GA_IPC_VERSION;
    hdr->ring_capacity = GA_IPC_RING_CAP;
    hdr->bulk_capacity = GA_IPC_BULK_BYTES;
    atomic_init(&hdr->os_head, 0u);
    atomic_init(&hdr->os_tail, 0u);
    atomic_init(&hdr->c23_head, 0u);
    atomic_init(&hdr->c23_tail, 0u);
    atomic_init(&hdr->hot_path_active, 0u);
    atomic_init(&hdr->hot_path_jni_violations, 0u);
    atomic_init(&hdr->hot_path_alloc_violations, 0u);
    atomic_store_explicit(&g_cmd_seq, 0u, memory_order_relaxed);
    atomic_store_explicit(&g_evt_seq, 0u, memory_order_relaxed);
    return true;
}

struct ga_ipc_shm_header *ga_os_bridge_shm(void) {
    return (struct ga_ipc_shm_header *)g_shm_base;
}

struct ga_ipc_slot *ga_os_bridge_os_ring(void) {
    if (g_shm_base == nullptr) return nullptr;
    return (struct ga_ipc_slot *)(g_shm_base + GA_IPC_OS_RING_OFFSET);
}

struct ga_ipc_slot *ga_os_bridge_c23_ring(void) {
    if (g_shm_base == nullptr) return nullptr;
    return (struct ga_ipc_slot *)(g_shm_base + GA_IPC_C23_RING_OFFSET);
}

uint8_t *ga_os_bridge_bulk(void) {
    if (g_shm_base == nullptr) return nullptr;
    return g_shm_base + GA_IPC_BULK_OFFSET;
}

const char *ga_os_bridge_files_dir(void) {
    return g_files_dir;
}

const char *ga_os_bridge_cache_dir(void) {
    return g_cache_dir;
}

bool ga_os_bridge_is_bound(void) {
    return g_shm_base != nullptr && g_shm_size >= GA_IPC_TOTAL_BYTES;
}

void ga_os_bridge_enter_hot_path(void) {
    struct ga_ipc_shm_header *hdr = ga_os_bridge_shm();
    if (hdr != nullptr) {
        atomic_fetch_add_explicit(&hdr->hot_path_active, 1u, memory_order_acq_rel);
    }
}

void ga_os_bridge_leave_hot_path(void) {
    struct ga_ipc_shm_header *hdr = ga_os_bridge_shm();
    if (hdr != nullptr) {
        uint32_t prev = atomic_load_explicit(&hdr->hot_path_active, memory_order_acquire);
        if (prev > 0u) {
            atomic_fetch_sub_explicit(&hdr->hot_path_active, 1u, memory_order_acq_rel);
        }
    }
}

bool ga_os_bridge_push_cmd(
    uint16_t type,
    uint16_t flags,
    uint32_t bulk_offset,
    uint32_t bulk_length,
    const void *payload,
    size_t payload_len) {
    struct ga_ipc_shm_header *hdr = ga_os_bridge_shm();
    struct ga_ipc_slot *ring = ga_os_bridge_c23_ring();
    if (hdr == nullptr || ring == nullptr) {
        return false;
    }

    uint32_t head = atomic_load_explicit(&hdr->c23_head, memory_order_relaxed);
    uint32_t tail = atomic_load_explicit(&hdr->c23_tail, memory_order_acquire);
    if ((head - tail) >= GA_IPC_RING_CAP) {
        return false;
    }

    struct ga_ipc_slot *slot = &ring[head & (GA_IPC_RING_CAP - 1u)];
    slot->type = type;
    slot->flags = flags;
    slot->seq = atomic_fetch_add_explicit(&g_cmd_seq, 1u, memory_order_relaxed) + 1u;
    slot->bulk_offset = bulk_offset;
    slot->bulk_length = bulk_length;
    memset(slot->payload, 0, sizeof(slot->payload));
    if (payload != nullptr && payload_len > 0u) {
        size_t copy = payload_len < sizeof(slot->payload) ? payload_len : sizeof(slot->payload);
        memcpy(slot->payload, payload, copy);
    }

    atomic_store_explicit(&hdr->c23_head, head + 1u, memory_order_release);
    return true;
}

bool ga_os_bridge_push_os_event(
    uint16_t type,
    uint16_t flags,
    uint32_t bulk_offset,
    uint32_t bulk_length,
    const void *payload,
    size_t payload_len) {
    struct ga_ipc_shm_header *hdr = ga_os_bridge_shm();
    struct ga_ipc_slot *ring = ga_os_bridge_os_ring();
    if (hdr == nullptr || ring == nullptr) {
        return false;
    }

    uint32_t head = atomic_load_explicit(&hdr->os_head, memory_order_relaxed);
    uint32_t tail = atomic_load_explicit(&hdr->os_tail, memory_order_acquire);
    if ((head - tail) >= GA_IPC_RING_CAP) {
        return false;
    }

    struct ga_ipc_slot *slot = &ring[head & (GA_IPC_RING_CAP - 1u)];
    slot->type = type;
    slot->flags = flags;
    slot->seq = atomic_fetch_add_explicit(&g_evt_seq, 1u, memory_order_relaxed) + 1u;
    slot->bulk_offset = bulk_offset;
    slot->bulk_length = bulk_length;
    memset(slot->payload, 0, sizeof(slot->payload));
    if (payload != nullptr && payload_len > 0u) {
        size_t copy = payload_len < sizeof(slot->payload) ? payload_len : sizeof(slot->payload);
        memcpy(slot->payload, payload, copy);
    }

    atomic_store_explicit(&hdr->os_head, head + 1u, memory_order_release);
    return true;
}

bool ga_os_bridge_pop_event(struct ga_ipc_slot *out_slot) {
    struct ga_ipc_shm_header *hdr = ga_os_bridge_shm();
    struct ga_ipc_slot *ring = ga_os_bridge_os_ring();
    if (hdr == nullptr || ring == nullptr || out_slot == nullptr) {
        return false;
    }

    uint32_t tail = atomic_load_explicit(&hdr->os_tail, memory_order_relaxed);
    uint32_t head = atomic_load_explicit(&hdr->os_head, memory_order_acquire);
    if (tail == head) {
        return false;
    }

    *out_slot = ring[tail & (GA_IPC_RING_CAP - 1u)];
    atomic_store_explicit(&hdr->os_tail, tail + 1u, memory_order_release);
    return true;
}

int32_t ga_os_bridge_flush_commands(void) {
    struct ga_ipc_shm_header *hdr = ga_os_bridge_shm();
    if (hdr == nullptr) {
        return -1;
    }

    // Strict zero-JNI-on-hot-path invariant check.
    if (atomic_load_explicit(&hdr->hot_path_active, memory_order_acquire) != 0u) {
        atomic_fetch_add_explicit(&hdr->hot_path_jni_violations, 1u, memory_order_relaxed);
        return -1;
    }

    uint32_t head = atomic_load_explicit(&hdr->c23_head, memory_order_acquire);
    uint32_t tail = atomic_load_explicit(&hdr->c23_tail, memory_order_acquire);
    if (head == tail) {
        return 0;
    }

#ifdef __ANDROID__
    if (g_jvm == nullptr || g_bridge_obj == nullptr || g_drain_mid == nullptr) {
        return -1;
    }
    JNIEnv *env = nullptr;
    bool attached = false;
    jint rc = (*g_jvm)->GetEnv(g_jvm, (void **)&env, JNI_VERSION_1_6);
    if (rc == JNI_EDETACHED) {
        if ((*g_jvm)->AttachCurrentThread(g_jvm, &env, nullptr) != JNI_OK) {
            return -1;
        }
        attached = true;
    } else if (rc != JNI_OK || env == nullptr) {
        return -1;
    }

    (*env)->CallVoidMethod(env, g_bridge_obj, g_drain_mid);
    if ((*env)->ExceptionCheck(env)) {
        (*env)->ExceptionClear(env);
    }
    if (attached) {
        (*g_jvm)->DetachCurrentThread(g_jvm);
    }
    return 1;
#else
    if (g_mock_drain != nullptr) {
        g_mock_drain(g_mock_ctx);
    }
    return 1;
#endif
}

bool ga_os_bridge_bind_host_mock(
    void *buffer,
    size_t buffer_bytes,
    const char *files_dir,
    const char *cache_dir,
    ga_os_bridge_mock_drain_fn mock_drain,
    void *mock_ctx) {
#ifdef __ANDROID__
    (void)mock_drain;
    (void)mock_ctx;
#else
    g_mock_drain = mock_drain;
    g_mock_ctx = mock_ctx;
#endif
    ga_copy_path(g_files_dir, files_dir);
    ga_copy_path(g_cache_dir, cache_dir);
    return ga_init_shm_region(buffer, buffer_bytes);
}

void ga_os_bridge_unbind(void) {
    g_shm_base = nullptr;
    g_shm_size = 0u;
    g_files_dir[0] = '\0';
    g_cache_dir[0] = '\0';
#ifndef __ANDROID__
    g_mock_drain = nullptr;
    g_mock_ctx = nullptr;
#endif
}

#ifdef __ANDROID__
JNIEXPORT jint JNICALL Java_org_glassyass_launcher_OsBridge_nativeBindIpc(
    JNIEnv *env,
    jobject thiz,
    jobject direct_buf,
    jstring files_dir,
    jstring cache_dir) {
    if (env == nullptr || thiz == nullptr || direct_buf == nullptr) {
        return -1;
    }

    void *addr = (*env)->GetDirectBufferAddress(env, direct_buf);
    jlong cap = (*env)->GetDirectBufferCapacity(env, direct_buf);
    if (addr == nullptr || cap < (jlong)GA_IPC_TOTAL_BYTES) {
        return -2;
    }

    if (!ga_init_shm_region(addr, (size_t)cap)) {
        return -3;
    }

    if (files_dir != nullptr) {
        const char *fs = (*env)->GetStringUTFChars(env, files_dir, nullptr);
        if (fs != nullptr) {
            ga_copy_path(g_files_dir, fs);
            (*env)->ReleaseStringUTFChars(env, files_dir, fs);
        }
    }
    if (cache_dir != nullptr) {
        const char *cs = (*env)->GetStringUTFChars(env, cache_dir, nullptr);
        if (cs != nullptr) {
            ga_copy_path(g_cache_dir, cs);
            (*env)->ReleaseStringUTFChars(env, cache_dir, cs);
        }
    }

    if ((*env)->GetJavaVM(env, &g_jvm) != JNI_OK) {
        return -4;
    }
    if (g_bridge_obj != nullptr) {
        (*env)->DeleteGlobalRef(env, g_bridge_obj);
        g_bridge_obj = nullptr;
    }
    g_bridge_obj = (*env)->NewGlobalRef(env, thiz);
    jclass cls = (*env)->GetObjectClass(env, thiz);
    if (cls != nullptr) {
        g_drain_mid = (*env)->GetMethodID(env, cls, "drainOsCommands", "()V");
        (*env)->DeleteLocalRef(env, cls);
    }
    return (g_bridge_obj != nullptr && g_drain_mid != nullptr) ? 0 : -5;
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_OsBridge_nativePushEvent(
    JNIEnv *env,
    jobject thiz,
    jint type,
    jint flags,
    jint bulk_offset,
    jint bulk_length,
    jbyteArray payload) {
    (void)thiz;
    uint8_t local[GA_IPC_PAYLOAD_BYTES];
    size_t len = 0u;

    if (env != nullptr && payload != nullptr) {
        jsize n = (*env)->GetArrayLength(env, payload);
        if (n > 0) {
            len = (size_t)n < sizeof(local) ? (size_t)n : sizeof(local);
            (*env)->GetByteArrayRegion(env, payload, 0, (jsize)len, (jbyte *)local);
        }
    }

    bool ok = ga_os_bridge_push_os_event(
        (uint16_t)(type & 0xffff),
        (uint16_t)(flags & 0xffff),
        (uint32_t)bulk_offset,
        (uint32_t)bulk_length,
        len > 0u ? local : nullptr,
        len);
    return ok ? 0 : -1;
}
#endif
