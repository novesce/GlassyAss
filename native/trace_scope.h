// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// The regular APK resolves these once when the VM loads libglassyass.
// The Legacy APK and host-only JNI tests do not depend on Android tracing.
struct trace_hooks {
    bool (*enabled)(void);
    void (*begin)(const char *);
    void (*end)(void);
};

#if defined(__ANDROID__) || defined(TEST_TRACE_SCOPE)
extern struct trace_hooks trace_hooks;

static inline bool trace_open(const char *label) {
    if (__builtin_expect(!trace_hooks.enabled || !trace_hooks.enabled(), 1)) return false;
    trace_hooks.begin(label);
    return true;
}

static inline void trace_close(const bool *active) {
    // Use the entry snapshot. Capture can stop between begin and end.
    if (__builtin_expect(*active, 0)) trace_hooks.end();
}

#define TRACE_SCOPE(name) \
    [[gnu::cleanup(trace_close)]] const bool trace_active = trace_open("GlassyAss/" name)
#else
#define TRACE_SCOPE(name) ((void)0)
#endif
