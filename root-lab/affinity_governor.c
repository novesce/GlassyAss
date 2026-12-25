// SPDX-License-Identifier: GPL-3.0-only
// Isolated C23 big-core sched_setaffinity + cpufreq scaling_governor + /proc/sys sysctl helper.
// Excluded from default APK build.
#define _GNU_SOURCE

#include <errno.h>
#include <fcntl.h>
#include <sched.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <unistd.h>

enum {
    GA_MAX_CPUS = 128,
};

static int ga_pin_cpus(pid_t pid, const int *cpus, int count) {
#if defined(CPU_ZERO) && defined(CPU_SET)
    cpu_set_t mask;
    CPU_ZERO(&mask);
    for (int i = 0; i < count; ++i) {
        if (cpus[i] >= 0 && cpus[i] < CPU_SETSIZE) {
            CPU_SET(cpus[i], &mask);
        }
    }
    return sched_setaffinity(pid, sizeof(mask), &mask);
#else
    unsigned long bits[GA_MAX_CPUS / (8 * (int)sizeof(unsigned long))];
    memset(bits, 0, sizeof(bits));
    for (int i = 0; i < count; ++i) {
        int c = cpus[i];
        if (c >= 0 && c < GA_MAX_CPUS) {
            bits[c / (8 * (int)sizeof(unsigned long))] |=
                (1UL << (c % (8 * (int)sizeof(unsigned long))));
        }
    }
    return (int)syscall(__NR_sched_setaffinity, pid, sizeof(bits), bits);
#endif
}

static bool read_text_file(const char *path, char *buf, size_t cap) {
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return false;
    ssize_t n = read(fd, buf, cap - 1u);
    close(fd);
    if (n <= 0) return false;
    buf[n] = '\0';
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) {
        buf[--n] = '\0';
    }
    return true;
}

static bool write_text_file(const char *path, const char *val, bool dry_run) {
    if (dry_run) {
        printf("[affinity_governor] (dry-run) write %s <- '%s'\n", path, val);
        return true;
    }
    int fd = open(path, O_WRONLY | O_CLOEXEC);
    if (fd < 0) {
        fprintf(stderr, "[affinity_governor] open(%s) failed: %s\n", path, strerror(errno));
        return false;
    }
    size_t len = strlen(val);
    ssize_t wr = write(fd, val, len);
    close(fd);
    if (wr != (ssize_t)len) {
        fprintf(stderr, "[affinity_governor] write(%s) failed: %s\n", path, strerror(errno));
        return false;
    }
    printf("[affinity_governor] wrote %s <- '%s'\n", path, val);
    return true;
}

static int detect_big_cores(int big_ids[GA_MAX_CPUS], long *out_max_khz) {
    long freqs[GA_MAX_CPUS];
    long max_khz = 0;
    int cpu_count = 0;

    for (int cpu = 0; cpu < GA_MAX_CPUS; ++cpu) {
        char path[128];
        char buf[64];
        snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%d/cpufreq/cpuinfo_max_freq", cpu);
        if (!read_text_file(path, buf, sizeof(buf))) {
            if (cpu == 0) break;
            freqs[cpu] = -1;
            continue;
        }
        long khz = strtol(buf, nullptr, 10);
        freqs[cpu] = khz;
        if (khz > max_khz) max_khz = khz;
        cpu_count = cpu + 1;
    }

    int count = 0;
    if (max_khz > 0) {
        // Big cores = CPUs within 95% of peak max frequency.
        long thresh = (max_khz * 95) / 100;
        for (int cpu = 0; cpu < cpu_count; ++cpu) {
            if (freqs[cpu] >= thresh) {
                big_ids[count++] = cpu;
            }
        }
    } else {
        long online = sysconf(_SC_NPROCESSORS_ONLN);
        if (online < 1) online = 1;
        if (online > GA_MAX_CPUS) online = GA_MAX_CPUS;
        for (int cpu = 0; cpu < (int)online; ++cpu) {
            big_ids[count++] = cpu;
        }
    }

    *out_max_khz = max_khz;
    return count;
}

int main(int argc, char **argv) {
    pid_t pid = 0; // 0 = current process
    bool dry_run = false;
    const char *governor = nullptr;
    const char *sysctl_kv = nullptr;

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--dry-run") == 0) {
            dry_run = true;
        } else if (strcmp(argv[i], "--pid") == 0 && i + 1 < argc) {
            pid = (pid_t)strtol(argv[++i], nullptr, 10);
        } else if (strcmp(argv[i], "--governor") == 0 && i + 1 < argc) {
            governor = argv[++i];
        } else if (strcmp(argv[i], "--sysctl") == 0 && i + 1 < argc) {
            sysctl_kv = argv[++i];
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            printf("Usage: %s [--pid <pid>] [--governor <name>] [--sysctl <path=val>] [--dry-run]\n", argv[0]);
            return 0;
        }
    }

    int big_cores[GA_MAX_CPUS];
    long max_khz = 0;
    int big_count = detect_big_cores(big_cores, &max_khz);
    printf("[affinity_governor] detected %d big core(s) (max_freq=%ld kHz):", big_count, max_khz);
    for (int i = 0; i < big_count; ++i) {
        printf(" cpu%d", big_cores[i]);
    }
    printf("\n");

    if (dry_run) {
        printf("[affinity_governor] (dry-run) sched_setaffinity(pid=%d) -> %d big core(s)\n",
               (int)pid, big_count);
    } else if (ga_pin_cpus(pid, big_cores, big_count) < 0) {
        fprintf(stderr, "[affinity_governor] sched_setaffinity(pid=%d) failed: %s\n",
                (int)pid, strerror(errno));
    } else {
        printf("[affinity_governor] pinned pid=%d to %d big core(s)\n", (int)pid, big_count);
    }

    if (governor != nullptr) {
        for (int i = 0; i < big_count; ++i) {
            char path[128];
            char cur[64];
            snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%d/cpufreq/scaling_governor", big_cores[i]);
            if (read_text_file(path, cur, sizeof(cur))) {
                printf("[affinity_governor] cpu%d current governor='%s'\n", big_cores[i], cur);
            }
            write_text_file(path, governor, dry_run);
        }
    }

    if (sysctl_kv != nullptr) {
        const char *eq = strchr(sysctl_kv, '=');
        if (eq != nullptr && eq > sysctl_kv) {
            char key[128];
            size_t klen = (size_t)(eq - sysctl_kv);
            if (klen >= sizeof(key)) klen = sizeof(key) - 1u;
            memcpy(key, sysctl_kv, klen);
            key[klen] = '\0';
            for (size_t i = 0u; i < klen; ++i) {
                if (key[i] == '.') key[i] = '/';
            }
            char path[160];
            snprintf(path, sizeof(path), "/proc/sys/%s", key);
            write_text_file(path, eq + 1, dry_run);
        }
    }

    return 0;
}
