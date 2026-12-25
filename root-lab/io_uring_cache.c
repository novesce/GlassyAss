// SPDX-License-Identifier: GPL-3.0-only
// Isolated C23 raw-syscall io_uring async icon/scene cache reader with pread fallback.
// Excluded from default APK build. Zero external liburing dependency.
#define _GNU_SOURCE

#include <errno.h>
#include <fcntl.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#ifndef __NR_io_uring_setup
#define __NR_io_uring_setup 425
#endif
#ifndef __NR_io_uring_enter
#define __NR_io_uring_enter 426
#endif

// Linux kernel UAPI io_uring ABI structures.
enum {
    GA_IORING_OFF_SQ_RING = 0ULL,
    GA_IORING_OFF_CQ_RING = 0x8000000ULL,
    GA_IORING_OFF_SQES    = 0x10000000ULL,
    GA_IORING_ENTER_GETEVENTS = 1u,
    GA_IORING_OP_READ     = 22u,
};

struct ga_io_sqring_offsets {
    uint32_t head;
    uint32_t tail;
    uint32_t ring_mask;
    uint32_t ring_entries;
    uint32_t flags;
    uint32_t dropped;
    uint32_t array;
    uint32_t resv1;
    uint64_t user_addr;
};

struct ga_io_cqring_offsets {
    uint32_t head;
    uint32_t tail;
    uint32_t ring_mask;
    uint32_t ring_entries;
    uint32_t overflow;
    uint32_t cqes;
    uint32_t flags;
    uint32_t resv1;
    uint64_t user_addr;
};

struct ga_io_uring_params {
    uint32_t sq_entries;
    uint32_t cq_entries;
    uint32_t flags;
    uint32_t sq_thread_cpu;
    uint32_t sq_thread_idle;
    uint32_t features;
    uint32_t wq_fd;
    uint32_t resv[3];
    struct ga_io_sqring_offsets sq_off;
    struct ga_io_cqring_offsets cq_off;
};

struct ga_io_uring_sqe {
    uint8_t  opcode;
    uint8_t  flags;
    uint16_t ioprio;
    int32_t  fd;
    uint64_t off;
    uint64_t addr;
    uint32_t len;
    uint32_t rw_flags;
    uint64_t user_data;
    uint16_t buf_index;
    uint16_t personality;
    int32_t  splice_fd_in;
    uint64_t addr3;
    uint64_t pad2;
};
_Static_assert(sizeof(struct ga_io_uring_sqe) == 64u, "io_uring_sqe must be 64B");

struct ga_io_uring_cqe {
    uint64_t user_data;
    int32_t  res;
    uint32_t flags;
};
_Static_assert(sizeof(struct ga_io_uring_cqe) == 16u, "io_uring_cqe must be 16B");

struct ga_uring {
    int      ring_fd;
    bool     available;
    void    *sq_ring;
    size_t   sq_ring_sz;
    void    *cq_ring;
    size_t   cq_ring_sz;
    struct ga_io_uring_sqe *sqes;
    size_t   sqes_sz;

    _Atomic uint32_t *sq_tail;
    uint32_t *sq_mask;
    uint32_t *sq_array;

    _Atomic uint32_t *cq_head;
    _Atomic uint32_t *cq_tail;
    uint32_t *cq_mask;
    struct ga_io_uring_cqe *cqes;
};

static bool ga_uring_init(struct ga_uring *u, uint32_t entries) {
    memset(u, 0, sizeof(*u));
    u->ring_fd = -1;

    struct ga_io_uring_params p;
    memset(&p, 0, sizeof(p));

    long fd = syscall(__NR_io_uring_setup, entries, &p);
    if (fd < 0) {
        return false;
    }
    u->ring_fd = (int)fd;
    u->sq_ring_sz = p.sq_off.array + p.sq_entries * sizeof(uint32_t);
    u->cq_ring_sz = p.cq_off.cqes + p.cq_entries * sizeof(struct ga_io_uring_cqe);
    u->sqes_sz = p.sq_entries * sizeof(struct ga_io_uring_sqe);

    u->sq_ring = mmap(nullptr, u->sq_ring_sz, PROT_READ | PROT_WRITE,
                      MAP_SHARED | MAP_POPULATE, u->ring_fd, (off_t)GA_IORING_OFF_SQ_RING);
    u->cq_ring = mmap(nullptr, u->cq_ring_sz, PROT_READ | PROT_WRITE,
                      MAP_SHARED | MAP_POPULATE, u->ring_fd, (off_t)GA_IORING_OFF_CQ_RING);
    u->sqes = mmap(nullptr, u->sqes_sz, PROT_READ | PROT_WRITE,
                   MAP_SHARED | MAP_POPULATE, u->ring_fd, (off_t)GA_IORING_OFF_SQES);
    if (u->sq_ring == MAP_FAILED || u->cq_ring == MAP_FAILED || u->sqes == MAP_FAILED) {
        if (u->sq_ring != MAP_FAILED && u->sq_ring != nullptr) munmap(u->sq_ring, u->sq_ring_sz);
        if (u->cq_ring != MAP_FAILED && u->cq_ring != nullptr) munmap(u->cq_ring, u->cq_ring_sz);
        if (u->sqes != MAP_FAILED && u->sqes != nullptr) munmap(u->sqes, u->sqes_sz);
        close(u->ring_fd);
        u->ring_fd = -1;
        return false;
    }

    uint8_t *sqb = (uint8_t *)u->sq_ring;
    uint8_t *cqb = (uint8_t *)u->cq_ring;
    u->sq_tail  = (_Atomic uint32_t *)(sqb + p.sq_off.tail);
    u->sq_mask  = (uint32_t *)(sqb + p.sq_off.ring_mask);
    u->sq_array = (uint32_t *)(sqb + p.sq_off.array);
    u->cq_head  = (_Atomic uint32_t *)(cqb + p.cq_off.head);
    u->cq_tail  = (_Atomic uint32_t *)(cqb + p.cq_off.tail);
    u->cq_mask  = (uint32_t *)(cqb + p.cq_off.ring_mask);
    u->cqes     = (struct ga_io_uring_cqe *)(cqb + p.cq_off.cqes);
    u->available = true;
    return true;
}

static void ga_uring_destroy(struct ga_uring *u) {
    if (!u->available) return;
    munmap(u->sqes, u->sqes_sz);
    munmap(u->cq_ring, u->cq_ring_sz);
    munmap(u->sq_ring, u->sq_ring_sz);
    close(u->ring_fd);
    memset(u, 0, sizeof(*u));
    u->ring_fd = -1;
}

static ssize_t ga_uring_read_file(struct ga_uring *u, int fd, void *buf, size_t len, uint64_t offset) {
    if (!u->available) {
        return pread(fd, buf, len, (off_t)offset);
    }

    uint32_t tail = atomic_load_explicit(u->sq_tail, memory_order_relaxed);
    uint32_t idx = tail & *u->sq_mask;
    struct ga_io_uring_sqe *sqe = &u->sqes[idx];
    memset(sqe, 0, sizeof(*sqe));
    sqe->opcode = GA_IORING_OP_READ;
    sqe->fd = fd;
    sqe->off = offset;
    sqe->addr = (uint64_t)(uintptr_t)buf;
    sqe->len = (uint32_t)len;
    sqe->user_data = 1u;

    u->sq_array[idx] = idx;
    atomic_store_explicit(u->sq_tail, tail + 1u, memory_order_release);

    long entered = syscall(__NR_io_uring_enter, u->ring_fd, 1u, 1u,
                           GA_IORING_ENTER_GETEVENTS, nullptr, (size_t)0);
    if (entered < 0) {
        return pread(fd, buf, len, (off_t)offset);
    }

    uint32_t chead = atomic_load_explicit(u->cq_head, memory_order_acquire);
    uint32_t ctail = atomic_load_explicit(u->cq_tail, memory_order_acquire);
    if (chead == ctail) {
        return pread(fd, buf, len, (off_t)offset);
    }
    struct ga_io_uring_cqe cqe = u->cqes[chead & *u->cq_mask];
    atomic_store_explicit(u->cq_head, chead + 1u, memory_order_release);
    if (cqe.res < 0) {
        errno = -cqe.res;
        return -1;
    }
    return (ssize_t)cqe.res;
}

static uint64_t fnv1a_bytes(const uint8_t *data, size_t n) {
    uint64_t h = 0xcbf29ce484222325ULL;
    for (size_t i = 0u; i < n; ++i) {
        h = (h ^ data[i]) * 0x100000001b3ULL;
    }
    return h;
}

int main(int argc, char **argv) {
    struct ga_uring ring;
    bool ok = ga_uring_init(&ring, 32u);
    printf("[io_uring_cache] backend=%s\n", ok ? "io_uring" : "pread-fallback");

    if (argc < 2) {
        printf("Usage: %s <cache-file> [more-files...]\n", argv[0]);
        ga_uring_destroy(&ring);
        return 0;
    }

    constexpr size_t max_read = 256u * 1024u;
    uint8_t *buf = malloc(max_read);
    if (buf == nullptr) {
        ga_uring_destroy(&ring);
        return 1;
    }

    for (int i = 1; i < argc; ++i) {
        int fd = open(argv[i], O_RDONLY | O_CLOEXEC);
        if (fd < 0) {
            fprintf(stderr, "[io_uring_cache] open(%s): %s\n", argv[i], strerror(errno));
            continue;
        }
        struct stat st;
        size_t want = max_read;
        if (fstat(fd, &st) == 0 && st.st_size > 0 && (size_t)st.st_size < want) {
            want = (size_t)st.st_size;
        }
        struct timespec t0, t1;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        ssize_t n = ga_uring_read_file(&ring, fd, buf, want, 0u);
        clock_gettime(CLOCK_MONOTONIC, &t1);
        close(fd);
        if (n < 0) {
            fprintf(stderr, "[io_uring_cache] read(%s): %s\n", argv[i], strerror(errno));
            continue;
        }
        double us = (double)(t1.tv_sec - t0.tv_sec) * 1e6 + (double)(t1.tv_nsec - t0.tv_nsec) * 1e-3;
        printf("[io_uring_cache] %s: %zd bytes in %.1f us (fnv64=0x%016llx)\n",
               argv[i], n, us, (unsigned long long)fnv1a_bytes(buf, (size_t)n));
    }

    free(buf);
    ga_uring_destroy(&ring);
    return 0;
}
