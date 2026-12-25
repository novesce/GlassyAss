// SPDX-License-Identifier: GPL-3.0-only
// Dynamic ATrace Wrapper, Zero-Allocation Latency Histograms, & /proc Memory Telemetry.
#pragma once

#include "ipc_protocol.h"
#include <stddef.h>
#include <stdint.h>

enum {
    GA_TELEMETRY_HIST_CAP = 1024u,
};

struct ga_ring_hist {
    uint64_t samples[GA_TELEMETRY_HIST_CAP];
    uint32_t write_pos;
    uint32_t count;
};

struct ga_percentiles {
    uint64_t p50;
    uint64_t p95;
    uint64_t p99;
    uint64_t max_val;
    uint32_t sample_count;
};

struct ga_mem_telemetry {
    uint64_t rss_kb;
    uint64_t pss_kb;
    uint64_t dmabuf_kb;
    uint64_t vm_rss_kb;
    uint64_t rss_anon_kb;
    uint64_t rss_file_kb;
};

struct ga_telemetry {
    struct ga_ring_hist frame_ns;
    struct ga_ring_hist search_ns;
    double              cold_index_ms;
    uint64_t            trace_sections_begun;
    uint64_t            trace_sections_ended;
};

// Dynamic ATrace API (no-op on host Linux or when disabled)
void ga_atrace_init(bool enable);
GA_NODISCARD bool ga_atrace_is_enabled(void);
void ga_atrace_begin(const char *section_name);
void ga_atrace_end(void);

// Monotonic clock helper (ns)
GA_NODISCARD int64_t ga_now_monotonic_ns(void);

// Telemetry ring histograms (zero heap allocations)
void ga_telemetry_init(struct ga_telemetry *t);
void ga_hist_record(struct ga_ring_hist *h, uint64_t value);
GA_NODISCARD struct ga_percentiles ga_hist_percentiles(const struct ga_ring_hist *h);
void ga_telemetry_record_frame_ns(struct ga_telemetry *t, uint64_t ns);
void ga_telemetry_record_search_ns(struct ga_telemetry *t, uint64_t ns);
void ga_telemetry_set_cold_index_ms(struct ga_telemetry *t, double ms);

// /proc/self/smaps_rollup & /proc/self/status parser
GA_NODISCARD bool ga_telemetry_read_proc_mem(struct ga_mem_telemetry *out);
GA_NODISCARD bool ga_telemetry_parse_proc_mem(const char *smaps_rollup_buf,
                                              const char *status_buf,
                                              struct ga_mem_telemetry *out);
