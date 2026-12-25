// SPDX-License-Identifier: GPL-3.0-only
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "atrace.h"

#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef __ANDROID__
#include <dlfcn.h>
typedef void (*pfn_atrace_begin)(const char *);
typedef void (*pfn_atrace_end)(void);
typedef bool (*pfn_atrace_enabled)(void);

static pfn_atrace_begin   g_atrace_begin = nullptr;
static pfn_atrace_end     g_atrace_end = nullptr;
static pfn_atrace_enabled g_atrace_enabled = nullptr;
#endif

static _Atomic bool g_atrace_user_enabled = false;
static _Atomic uint64_t g_atrace_begin_count = 0u;
static _Atomic uint64_t g_atrace_end_count = 0u;

void ga_atrace_init(bool enable) {
    atomic_store_explicit(&g_atrace_user_enabled, enable, memory_order_release);
#ifdef __ANDROID__
    if (enable && g_atrace_begin == nullptr) {
        void *lib = dlopen("libandroid.so", RTLD_NOW | RTLD_LOCAL);
        if (lib != nullptr) {
            g_atrace_begin = (pfn_atrace_begin)dlsym(lib, "ATrace_beginSection");
            g_atrace_end = (pfn_atrace_end)dlsym(lib, "ATrace_endSection");
            g_atrace_enabled = (pfn_atrace_enabled)dlsym(lib, "ATrace_isEnabled");
        }
    }
#endif
}

bool ga_atrace_is_enabled(void) {
    if (!atomic_load_explicit(&g_atrace_user_enabled, memory_order_relaxed)) {
        return false;
    }
#ifdef __ANDROID__
    if (g_atrace_enabled != nullptr) {
        return g_atrace_enabled();
    }
    return g_atrace_begin != nullptr && g_atrace_end != nullptr;
#else
    return false;
#endif
}

void ga_atrace_begin(const char *section_name) {
    if (section_name == nullptr) {
        return;
    }
    atomic_fetch_add_explicit(&g_atrace_begin_count, 1u, memory_order_relaxed);
#ifdef __ANDROID__
    if (ga_atrace_is_enabled() && g_atrace_begin != nullptr) {
        g_atrace_begin(section_name);
    }
#else
    (void)section_name;
#endif
}

void ga_atrace_end(void) {
    atomic_fetch_add_explicit(&g_atrace_end_count, 1u, memory_order_relaxed);
#ifdef __ANDROID__
    if (ga_atrace_is_enabled() && g_atrace_end != nullptr) {
        g_atrace_end();
    }
#endif
}

int64_t ga_now_monotonic_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0;
    }
    return (int64_t)ts.tv_sec * INT64_C(1000000000) + (int64_t)ts.tv_nsec;
}

void ga_telemetry_init(struct ga_telemetry *t) {
    if (t == nullptr) {
        return;
    }
    memset(t, 0, sizeof(*t));
}

void ga_hist_record(struct ga_ring_hist *h, uint64_t value) {
    if (h == nullptr) {
        return;
    }
    h->samples[h->write_pos] = value;
    h->write_pos = (h->write_pos + 1u) % GA_TELEMETRY_HIST_CAP;
    if (h->count < GA_TELEMETRY_HIST_CAP) {
        h->count++;
    }
}

// Zero-allocation in-place heapsort over stack copy of ring histogram
static void ga_sort_u64(uint64_t *a, uint32_t n) {
    if (n <= 1u) {
        return;
    }
    for (int64_t start = (int64_t)(n / 2u) - 1; start >= 0; --start) {
        uint32_t root = (uint32_t)start;
        while (root * 2u + 1u < n) {
            uint32_t child = root * 2u + 1u;
            uint32_t sw = root;
            if (a[sw] < a[child]) sw = child;
            if (child + 1u < n && a[sw] < a[child + 1u]) sw = child + 1u;
            if (sw == root) break;
            uint64_t tmp = a[root];
            a[root] = a[sw];
            a[sw] = tmp;
            root = sw;
        }
    }
    for (uint32_t end = n - 1u; end > 0u; --end) {
        uint64_t tmp = a[end];
        a[end] = a[0];
        a[0] = tmp;
        uint32_t root = 0u;
        while (root * 2u + 1u < end) {
            uint32_t child = root * 2u + 1u;
            uint32_t sw = root;
            if (a[sw] < a[child]) sw = child;
            if (child + 1u < end && a[sw] < a[child + 1u]) sw = child + 1u;
            if (sw == root) break;
            uint64_t t2 = a[root];
            a[root] = a[sw];
            a[sw] = t2;
            root = sw;
        }
    }
}

struct ga_percentiles ga_hist_percentiles(const struct ga_ring_hist *h) {
    struct ga_percentiles out = {0};
    if (h == nullptr || h->count == 0u) {
        return out;
    }
    uint32_t n = (h->count > GA_TELEMETRY_HIST_CAP) ? GA_TELEMETRY_HIST_CAP : h->count;
    uint64_t sorted[GA_TELEMETRY_HIST_CAP];
    memcpy(sorted, h->samples, (size_t)n * sizeof(uint64_t));
    ga_sort_u64(sorted, n);

    uint32_t idx50 = (uint32_t)(((uint64_t)(n - 1u) * 50u) / 100u);
    uint32_t idx95 = (uint32_t)(((uint64_t)(n - 1u) * 95u) / 100u);
    uint32_t idx99 = (uint32_t)(((uint64_t)(n - 1u) * 99u) / 100u);

    out.p50 = sorted[idx50];
    out.p95 = sorted[idx95];
    out.p99 = sorted[idx99];
    out.max_val = sorted[n - 1u];
    out.sample_count = n;
    return out;
}

void ga_telemetry_record_frame_ns(struct ga_telemetry *t, uint64_t ns) {
    if (t != nullptr) {
        ga_hist_record(&t->frame_ns, ns);
    }
}

void ga_telemetry_record_search_ns(struct ga_telemetry *t, uint64_t ns) {
    if (t != nullptr) {
        ga_hist_record(&t->search_ns, ns);
    }
}

void ga_telemetry_set_cold_index_ms(struct ga_telemetry *t, double ms) {
    if (t != nullptr) {
        t->cold_index_ms = ms;
    }
}

static bool ga_parse_kb_field(const char *buf, const char *key, uint64_t *out_kb) {
    if (buf == nullptr || key == nullptr || out_kb == nullptr) {
        return false;
    }
    size_t klen = strlen(key);
    const char *p = buf;
    while (*p != '\0') {
        if (strncmp(p, key, klen) == 0) {
            const char *val = p + klen;
            while (*val == ' ' || *val == '\t') {
                val++;
            }
            char *endp = nullptr;
            unsigned long long num = strtoull(val, &endp, 10);
            if (endp != val) {
                *out_kb = (uint64_t)num;
                return true;
            }
        }
        const char *nl = strchr(p, '\n');
        if (nl == nullptr) {
            break;
        }
        p = nl + 1;
    }
    return false;
}

bool ga_telemetry_parse_proc_mem(const char *smaps_rollup_buf,
                                 const char *status_buf,
                                 struct ga_mem_telemetry *out) {
    if (out == nullptr) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    bool any = false;

    if (smaps_rollup_buf != nullptr) {
        if (ga_parse_kb_field(smaps_rollup_buf, "Rss:", &out->rss_kb)) any = true;
        if (ga_parse_kb_field(smaps_rollup_buf, "Pss:", &out->pss_kb)) any = true;
        if (ga_parse_kb_field(smaps_rollup_buf, "Pss_Anon:", &out->rss_anon_kb)) any = true;
        if (ga_parse_kb_field(smaps_rollup_buf, "Pss_File:", &out->rss_file_kb)) any = true;
        if (ga_parse_kb_field(smaps_rollup_buf, "Dmabuf:", &out->dmabuf_kb)) any = true;
        else if (ga_parse_kb_field(smaps_rollup_buf, "Pss_Shmem:", &out->dmabuf_kb)) any = true;
    }
    if (status_buf != nullptr) {
        if (ga_parse_kb_field(status_buf, "VmRSS:", &out->vm_rss_kb)) any = true;
        if (out->rss_kb == 0u && out->vm_rss_kb > 0u) {
            out->rss_kb = out->vm_rss_kb;
        }
        if (out->rss_anon_kb == 0u) {
            (void)ga_parse_kb_field(status_buf, "RssAnon:", &out->rss_anon_kb);
        }
        if (out->rss_file_kb == 0u) {
            (void)ga_parse_kb_field(status_buf, "RssFile:", &out->rss_file_kb);
        }
        if (out->dmabuf_kb == 0u) {
            (void)ga_parse_kb_field(status_buf, "RssShmem:", &out->dmabuf_kb);
        }
        if (out->pss_kb == 0u && out->rss_kb > 0u) {
            out->pss_kb = out->rss_kb;
        }
    }
    return any;
}

static size_t ga_read_proc_file(const char *path, char *buf, size_t cap) {
    if (buf == nullptr || cap < 2u) {
        return 0u;
    }
    FILE *fp = fopen(path, "r");
    if (fp == nullptr) {
        buf[0] = '\0';
        return 0u;
    }
    size_t n = fread(buf, 1u, cap - 1u, fp);
    buf[n] = '\0';
    fclose(fp);
    return n;
}

bool ga_telemetry_read_proc_mem(struct ga_mem_telemetry *out) {
    if (out == nullptr) {
        return false;
    }
    char smaps_buf[4096];
    char status_buf[4096];
    size_t n1 = ga_read_proc_file("/proc/self/smaps_rollup", smaps_buf, sizeof(smaps_buf));
    size_t n2 = ga_read_proc_file("/proc/self/status", status_buf, sizeof(status_buf));
    if (n1 == 0u && n2 == 0u) {
        memset(out, 0, sizeof(*out));
        return false;
    }
    return ga_telemetry_parse_proc_mem(n1 > 0u ? smaps_buf : nullptr,
                                       n2 > 0u ? status_buf : nullptr,
                                       out);
}
