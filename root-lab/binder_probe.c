// SPDX-License-Identifier: GPL-3.0-only
// Isolated C23 raw /dev/binder BINDER_VERSION + ServiceManager PING_TRANSACTION probe.
// Excluded from default APK build.
#define _GNU_SOURCE

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

// 64-bit Linux/Android Binder UAPI definitions (self-contained for host & arm64-v8a).
typedef uint64_t binder_size_t;
typedef uint64_t binder_uintptr_t;

struct ga_binder_version {
    int32_t protocol_version;
};

struct ga_binder_write_read {
    binder_size_t    write_size;
    binder_size_t    write_consumed;
    binder_uintptr_t write_buffer;
    binder_size_t    read_size;
    binder_size_t    read_consumed;
    binder_uintptr_t read_buffer;
};

struct ga_binder_transaction_data {
    union {
        uint32_t         handle;
        binder_uintptr_t ptr;
    } target;
    binder_uintptr_t cookie;
    uint32_t         code;
    uint32_t         flags;
    int32_t          sender_pid;
    uint32_t         sender_euid;
    binder_size_t    data_size;
    binder_size_t    offsets_size;
    union {
        struct {
            binder_uintptr_t buffer;
            binder_uintptr_t offsets;
        } ptr;
        uint8_t buf[8];
    } data;
};

enum {
    GA_PING_TRANSACTION = 0x5f504e47u, // '_PNG' = IBinder::PING_TRANSACTION
    GA_BR_NOOP          = 0x720cu,
    GA_BR_TRANSACTION_COMPLETE = 0x7206u,
    GA_BR_REPLY         = 0x7203u,
    GA_BR_FAILED_REPLY  = 0x7211u,
    GA_BR_DEAD_REPLY    = 0x7205u,
};

#define GA_BINDER_WRITE_READ _IOWR('b', 1, struct ga_binder_write_read)
#define GA_BINDER_VERSION    _IOWR('b', 9, struct ga_binder_version)
#define GA_BC_TRANSACTION    _IOW('c', 0, struct ga_binder_transaction_data)

struct ga_bc_tx_packet {
    uint32_t cmd;
    struct ga_binder_transaction_data tx;
};

static int probe_binder(const char *dev_path) {
    int fd = open(dev_path, O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        fprintf(stderr, "[binder_probe] open(%s) failed: %s (expected on non-Android/unprivileged host)\n",
                dev_path, strerror(errno));
        return 1;
    }

    struct ga_binder_version ver = { .protocol_version = 0 };
    if (ioctl(fd, GA_BINDER_VERSION, &ver) < 0) {
        fprintf(stderr, "[binder_probe] BINDER_VERSION ioctl failed: %s\n", strerror(errno));
        close(fd);
        return 2;
    }
    printf("[binder_probe] %s protocol_version=%d\n", dev_path, ver.protocol_version);

    constexpr size_t map_bytes = 128u * 1024u;
    void *mapped = mmap(nullptr, map_bytes, PROT_READ, MAP_PRIVATE, fd, 0);
    if (mapped == MAP_FAILED) {
        fprintf(stderr, "[binder_probe] mmap(%zu) failed: %s\n", map_bytes, strerror(errno));
        close(fd);
        return 3;
    }

    struct ga_bc_tx_packet pkt;
    memset(&pkt, 0, sizeof(pkt));
    pkt.cmd = (uint32_t)GA_BC_TRANSACTION;
    pkt.tx.target.handle = 0u; // ServiceManager handle 0
    pkt.tx.code = GA_PING_TRANSACTION;
    pkt.tx.flags = 0u;

    uint32_t read_buf[64];
    memset(read_buf, 0, sizeof(read_buf));

    struct ga_binder_write_read bwr;
    memset(&bwr, 0, sizeof(bwr));
    bwr.write_size = sizeof(pkt);
    bwr.write_buffer = (binder_uintptr_t)(uintptr_t)&pkt;
    bwr.read_size = sizeof(read_buf);
    bwr.read_buffer = (binder_uintptr_t)(uintptr_t)read_buf;

    int rc = ioctl(fd, GA_BINDER_WRITE_READ, &bwr);
    if (rc < 0) {
        fprintf(stderr, "[binder_probe] ServiceManager PING ioctl failed: %s\n", strerror(errno));
        munmap(mapped, map_bytes);
        close(fd);
        return 4;
    }

    printf("[binder_probe] ServiceManager PING sent: write_consumed=%llu read_consumed=%llu\n",
           (unsigned long long)bwr.write_consumed,
           (unsigned long long)bwr.read_consumed);

    size_t pos = 0u;
    size_t rbytes = (size_t)bwr.read_consumed;
    while (pos + sizeof(uint32_t) <= rbytes) {
        uint32_t cmd = 0u;
        memcpy(&cmd, (const uint8_t *)read_buf + pos, sizeof(cmd));
        pos += sizeof(uint32_t);
        uint32_t code = cmd & 0xffffu;
        if (code == GA_BR_NOOP) {
            printf("[binder_probe]  <- BR_NOOP\n");
        } else if (code == GA_BR_TRANSACTION_COMPLETE) {
            printf("[binder_probe]  <- BR_TRANSACTION_COMPLETE\n");
        } else if (code == GA_BR_REPLY) {
            printf("[binder_probe]  <- BR_REPLY (ServiceManager alive)\n");
            pos += sizeof(struct ga_binder_transaction_data);
        } else if (code == GA_BR_FAILED_REPLY || code == GA_BR_DEAD_REPLY) {
            printf("[binder_probe]  <- BR_ERROR (0x%x)\n", cmd);
        } else {
            printf("[binder_probe]  <- cmd=0x%08x\n", cmd);
            break;
        }
    }

    munmap(mapped, map_bytes);
    close(fd);
    return 0;
}

int main(int argc, char **argv) {
    const char *dev = (argc > 1 && argv[1][0] != '\0') ? argv[1] : "/dev/binder";
    return probe_binder(dev);
}
