// SPDX-License-Identifier: GPL-3.0-only
// Pure C23 High-Refresh Frame Pacing Engine (AChoreographer, ADPF APerformanceHint,
// Thread Priority, Adaptive 60/90/120/144Hz Detection, VSync Deadline Prediction).
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "pacing.h"

#include <dlfcn.h>
#include <pthread.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>

#ifdef __ANDROID__
#include <android/choreographer.h>
#include <android/performance_hint.h>
#include <sys/syscall.h>
#endif

static constexpr int64_t GA_NS_PER_SEC = 1000000000LL;

// Dynamically resolved Choreographer & ADPF signatures
typedef void *(*ga_pfn_chor_get)(void);
typedef void  (*ga_pfn_chor_cb64)(int64_t frameTimeNanos, void *data);
typedef void  (*ga_pfn_chor_cb32)(long frameTimeNanos, void *data);
typedef void  (*ga_pfn_chor_post64)(void *choreographer, ga_pfn_chor_cb64 cb, void *data);
typedef void  (*ga_pfn_chor_post32)(void *choreographer, ga_pfn_chor_cb32 cb, void *data);

typedef void *(*ga_pfn_adpf_get_mgr)(void);
typedef void *(*ga_pfn_adpf_create)(void *mgr, const int32_t *tids, size_t size, int64_t initial_target_ns);
typedef int   (*ga_pfn_adpf_update_target)(void *session, int64_t target_ns);
typedef int   (*ga_pfn_adpf_report_actual)(void *session, int64_t actual_ns);
typedef void  (*ga_pfn_adpf_close)(void *session);

GA_NODISCARD int64_t ga_pacing_now_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    return (int64_t)ts.tv_sec * GA_NS_PER_SEC + (int64_t)ts.tv_nsec;
}

bool ga_pacing_configure_thread(enum ga_thread_role role) {
    const char *name = (role == GA_THREAD_RENDER) ? "ga-render" : "ga-worker";
    int nice_val = (role == GA_THREAD_RENDER) ? -8 : 10;

    int r1 = pthread_setname_np(pthread_self(), name);
    // Note: setpriority with negative nice may return EACCES in unprivileged containers,
    // which is expected and safe to handle gracefully while still succeeding on Android/CAP_SYS_NICE.
    (void)setpriority(PRIO_PROCESS, 0, nice_val);
    return (r1 == 0);
}

GA_NODISCARD uint32_t ga_pacing_quantize_hz(int64_t period_ns) GA_UNSEQUENCED {
    if (period_ns <= 0) return 60u;
    // Period boundaries:
    //   144Hz = 6.944ms, 120Hz = 8.333ms, 90Hz = 11.111ms, 60Hz = 16.667ms
    // Midpoints in ns:
    //   144/120 -> 7.638ms (7638888ns)
    //   120/90  -> 9.722ms (9722222ns)
    //   90/60   -> 13.888ms (13888888ns)
    if (period_ns <= 7638888LL) return 144u;
    if (period_ns <= 9722222LL) return 120u;
    if (period_ns <= 13888888LL) return 90u;
    return 60u;
}

static void ga_pacing_apply_hz(struct ga_pacing_engine *p, uint32_t hz) {
    if (hz != 60u && hz != 90u && hz != 120u && hz != 144u) hz = 60u;
    p->stats.detected_hz = hz;
    p->stats.vsync_period_ns = GA_NS_PER_SEC / (int64_t)hz;
    // Target CPU+GPU work budget = 75% of VSync period for thermal & scheduling headroom
    p->stats.target_work_ns = (p->stats.vsync_period_ns * 3LL) / 4LL;

    if (p->perf_session && p->fn_adpf_update_target) {
        ga_pfn_adpf_update_target fn;
        memcpy(&fn, &p->fn_adpf_update_target, sizeof(fn));
        (void)fn(p->perf_session, p->stats.target_work_ns);
    }
}

static void ga_chor_trampoline64(int64_t frame_time_ns, void *data) {
    struct ga_pacing_engine *p = (struct ga_pacing_engine *)data;
    if (p) ga_pacing_on_vsync(p, frame_time_ns);
}

static void ga_chor_trampoline32(long frame_time_ns, void *data) {
    struct ga_pacing_engine *p = (struct ga_pacing_engine *)data;
    if (p) ga_pacing_on_vsync(p, (int64_t)frame_time_ns);
}

GA_NODISCARD bool ga_pacing_init(struct ga_pacing_engine *p,
                                 uint32_t initial_hz,
                                 const int32_t *render_tids,
                                 size_t tid_count) {
    if (!p) return false;
    memset(p, 0, sizeof(*p));

    if (initial_hz == 0u) initial_hz = 60u;
    ga_pacing_apply_hz(p, initial_hz);
    p->smoothed_period_ns = p->stats.vsync_period_ns;

#ifdef __ANDROID__
    p->libandroid = dlopen("libandroid.so", RTLD_NOW | RTLD_LOCAL);
    if (p->libandroid) {
        p->fn_chor_get    = dlsym(p->libandroid, "AChoreographer_getInstance");
        p->fn_chor_post64 = dlsym(p->libandroid, "AChoreographer_postFrameCallback64");
        p->fn_chor_post32 = dlsym(p->libandroid, "AChoreographer_postFrameCallback");
        p->stats.choreographer_64 = (p->fn_chor_post64 != nullptr);

        if (p->fn_chor_get) {
            ga_pfn_chor_get get_fn;
            memcpy(&get_fn, &p->fn_chor_get, sizeof(get_fn));
            p->choreographer = get_fn();
        }

        // Runtime-gated ADPF APerformanceHint (Android API 33+, safe no-op on API < 33)
        p->fn_adpf_get_mgr       = dlsym(p->libandroid, "APerformanceHint_getManager");
        p->fn_adpf_create        = dlsym(p->libandroid, "APerformanceHint_createSession");
        p->fn_adpf_update_target = dlsym(p->libandroid, "APerformanceHint_updateTargetWorkDuration");
        p->fn_adpf_report_actual = dlsym(p->libandroid, "APerformanceHint_reportActualWorkDuration");
        p->fn_adpf_close         = dlsym(p->libandroid, "APerformanceHint_closeSession");

        if (p->fn_adpf_get_mgr && p->fn_adpf_create && p->fn_adpf_report_actual) {
            ga_pfn_adpf_get_mgr get_mgr;
            memcpy(&get_mgr, &p->fn_adpf_get_mgr, sizeof(get_mgr));
            p->perf_manager = get_mgr();
            if (p->perf_manager) {
                int32_t self_tid = (int32_t)syscall(SYS_gettid);
                const int32_t *tids = (render_tids && tid_count > 0u) ? render_tids : &self_tid;
                size_t cnt = (render_tids && tid_count > 0u) ? tid_count : 1u;
                ga_pfn_adpf_create create_fn;
                memcpy(&create_fn, &p->fn_adpf_create, sizeof(create_fn));
                p->perf_session = create_fn(p->perf_manager, tids, cnt, p->stats.target_work_ns);
                p->stats.adpf_active = (p->perf_session != nullptr);
            }
        }
    }
#else
    (void)render_tids;
    (void)tid_count;
#endif

    int64_t now = ga_pacing_now_ns();
    p->stats.next_vsync_ns = now + p->stats.vsync_period_ns;
    p->stats.render_deadline_ns = p->stats.next_vsync_ns - (p->stats.vsync_period_ns / 8LL);
    return true;
}

void ga_pacing_destroy(struct ga_pacing_engine *p) {
    if (!p) return;
    if (p->perf_session && p->fn_adpf_close) {
        ga_pfn_adpf_close close_fn;
        memcpy(&close_fn, &p->fn_adpf_close, sizeof(close_fn));
        close_fn(p->perf_session);
    }
    if (p->libandroid) {
        dlclose(p->libandroid);
    }
    memset(p, 0, sizeof(*p));
}

bool ga_pacing_request_vsync(struct ga_pacing_engine *p,
                             ga_vsync_cb_fn cb,
                             void *user_ctx) {
    if (!p) return false;
    p->user_cb = cb;
    p->user_ctx = user_ctx;
    p->callback_pending = true;

#ifdef __ANDROID__
    if (!p->choreographer && p->fn_chor_get) {
        ga_pfn_chor_get get_fn;
        memcpy(&get_fn, &p->fn_chor_get, sizeof(get_fn));
        p->choreographer = get_fn();
    }
    if (p->choreographer) {
        if (p->fn_chor_post64) {
            ga_pfn_chor_post64 post64;
            memcpy(&post64, &p->fn_chor_post64, sizeof(post64));
            post64(p->choreographer, ga_chor_trampoline64, p);
            return true;
        }
        if (p->fn_chor_post32) {
            ga_pfn_chor_post32 post32;
            memcpy(&post32, &p->fn_chor_post32, sizeof(post32));
            post32(p->choreographer, ga_chor_trampoline32, p);
            return true;
        }
    }
#endif
    (void)ga_chor_trampoline64;
    (void)ga_chor_trampoline32;
    return true;
}

void ga_pacing_on_vsync(struct ga_pacing_engine *p, int64_t vsync_time_ns) {
    if (!p) return;
    p->callback_pending = false;

    if (p->last_vsync_ns > 0 && vsync_time_ns > p->last_vsync_ns) {
        int64_t dt = vsync_time_ns - p->last_vsync_ns;
        // Filter out idle pauses (> 50ms) before adapting refresh rate
        if (dt >= 4000000LL && dt <= 50000000LL) {
            // Fast EMA adaptation: 0.75 * old + 0.25 * new
            p->smoothed_period_ns = (p->smoothed_period_ns * 3LL + dt) / 4LL;
            uint32_t new_hz = ga_pacing_quantize_hz(p->smoothed_period_ns);
            if (new_hz != p->stats.detected_hz) {
                ga_pacing_apply_hz(p, new_hz);
            }
        }
    }

    p->last_vsync_ns = vsync_time_ns;
    p->stats.next_vsync_ns = vsync_time_ns + p->stats.vsync_period_ns;
    // Leave 12.5% safety margin before next VSync for SurfaceFlinger latch
    p->stats.render_deadline_ns = p->stats.next_vsync_ns - (p->stats.vsync_period_ns / 8LL);

    if (p->user_cb) {
        ga_vsync_cb_fn cb = p->user_cb;
        void *ctx = p->user_ctx;
        cb(vsync_time_ns, ctx);
    }
}

void ga_pacing_begin_frame(struct ga_pacing_engine *p, int64_t now_ns) {
    if (!p) return;
    p->frame_start_ns = (now_ns > 0) ? now_ns : ga_pacing_now_ns();
}

void ga_pacing_end_frame(struct ga_pacing_engine *p, int64_t now_ns) {
    if (!p) return;
    int64_t end_ns = (now_ns > 0) ? now_ns : ga_pacing_now_ns();
    int64_t work_ns = (end_ns > p->frame_start_ns) ? (end_ns - p->frame_start_ns) : 0LL;

    p->stats.last_frame_work_ns = work_ns;
    p->stats.total_frames++;
    if (p->stats.total_frames == 1u) {
        p->stats.ema_frame_work_ns = work_ns;
    } else {
        p->stats.ema_frame_work_ns = (p->stats.ema_frame_work_ns * 7LL + work_ns) / 8LL;
    }
    if (work_ns > p->stats.max_frame_work_ns) {
        p->stats.max_frame_work_ns = work_ns;
    }

    // Jank threshold = 1.25x VSync period
    int64_t jank_thresh = (p->stats.vsync_period_ns * 5LL) / 4LL;
    if (work_ns > jank_thresh) {
        p->stats.jank_frames++;
    }

    // Report actual work duration to ADPF session on Android API 33+
    if (p->perf_session && p->fn_adpf_report_actual && work_ns > 0) {
        ga_pfn_adpf_report_actual report_fn;
        memcpy(&report_fn, &p->fn_adpf_report_actual, sizeof(report_fn));
        (void)report_fn(p->perf_session, work_ns);
    }
}

GA_NODISCARD struct ga_pacing_stats ga_pacing_get_stats(const struct ga_pacing_engine *p) GA_REPRODUCIBLE {
    struct ga_pacing_stats empty = {0};
    return p ? p->stats : empty;
}
