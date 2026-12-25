// SPDX-License-Identifier: GPL-3.0-only
// Pure C23 High-Refresh Frame Pacing Engine:
// AChoreographer (postFrameCallback64 + fallback), Thread Naming/Priority,
// Runtime-Gated APerformanceHint (ADPF), Adaptive 60/90/120/144Hz Detection,
// VSync Deadline Prediction, and Jank Telemetry.
#pragma once

#include "../core/ipc_protocol.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum ga_thread_role : uint8_t {
    GA_THREAD_RENDER = 0, // "ga-render", nice -8
    GA_THREAD_WORKER = 1, // "ga-worker", nice +10
};

typedef void (*ga_vsync_cb_fn)(int64_t frame_time_ns, void *user_ctx);

struct ga_pacing_stats {
    uint32_t detected_hz;         // Quantized bucket: 60, 90, 120, or 144
    int64_t  vsync_period_ns;     // Current VSync interval in ns
    int64_t  target_work_ns;      // ADPF target CPU+GPU work budget (75% of VSync)
    int64_t  next_vsync_ns;       // Predicted next VSync timestamp
    int64_t  render_deadline_ns;  // Predicted submission deadline before next VSync
    int64_t  last_frame_work_ns;  // Most recent frame actual CPU work duration
    int64_t  ema_frame_work_ns;   // Exponentially smoothed work duration
    int64_t  max_frame_work_ns;   // Peak observed work duration
    uint64_t total_frames;
    uint64_t jank_frames;         // Frames exceeding 1.25x VSync period
    bool     adpf_active;         // True if APerformanceHintSession is live (API 33+)
    bool     choreographer_64;    // True if postFrameCallback64 is active (API 29+)
};

struct ga_pacing_engine {
    // Dynamic library handle & resolved ADPF / Choreographer handles
    void    *libandroid;
    void    *choreographer;
    void    *perf_manager;
    void    *perf_session;

    // Function pointers resolved via dlsym (zero hard API 29/33 link dependency)
    void    *fn_chor_get;
    void    *fn_chor_post64;
    void    *fn_chor_post32;
    void    *fn_adpf_get_mgr;
    void    *fn_adpf_create;
    void    *fn_adpf_update_target;
    void    *fn_adpf_report_actual;
    void    *fn_adpf_close;

    // Frame callback
    ga_vsync_cb_fn user_cb;
    void          *user_ctx;
    bool           callback_pending;

    // Timing & adaptive refresh state
    int64_t  last_vsync_ns;
    int64_t  smoothed_period_ns;
    int64_t  frame_start_ns;
    struct ga_pacing_stats stats;
};

// Monotonic clock helper (CLOCK_MONOTONIC in nanoseconds)
GA_NODISCARD int64_t ga_pacing_now_ns(void);

// Thread naming ("ga-render" / "ga-worker") & nice priority (-8 / +10)
bool ga_pacing_configure_thread(enum ga_thread_role role);

// Quantize raw VSync period (ns) to nearest standard refresh bucket (60 / 90 / 120 / 144 Hz)
GA_NODISCARD uint32_t ga_pacing_quantize_hz(int64_t period_ns) GA_UNSEQUENCED;

// Lifecycle
GA_NODISCARD bool ga_pacing_init(struct ga_pacing_engine *p,
                                 uint32_t initial_hz,
                                 const int32_t *render_tids,
                                 size_t tid_count);
void ga_pacing_destroy(struct ga_pacing_engine *p);

// Request next VSync callback via AChoreographer (or immediate arm on host)
bool ga_pacing_request_vsync(struct ga_pacing_engine *p,
                             ga_vsync_cb_fn cb,
                             void *user_ctx);

// Process a VSync tick (invoked by AChoreographer callback on Android or host test simulator)
void ga_pacing_on_vsync(struct ga_pacing_engine *p, int64_t vsync_time_ns);

// Frame work measurement + ADPF actual work reporting (ZERO allocations!)
void ga_pacing_begin_frame(struct ga_pacing_engine *p, int64_t now_ns);
void ga_pacing_end_frame(struct ga_pacing_engine *p, int64_t now_ns);

// Query current pacing statistics & predicted deadline
GA_NODISCARD struct ga_pacing_stats ga_pacing_get_stats(const struct ga_pacing_engine *p) GA_REPRODUCIBLE;
