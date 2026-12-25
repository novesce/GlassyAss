// SPDX-License-Identifier: GPL-3.0-only
// End-to-end host integration test linking main_native.c + ALL C23 subsystems.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

extern bool ga_app_host_integration_verify(bool standalone_legacy, uint32_t frames,
                                           uint64_t *out_alloc_violations,
                                           uint64_t *out_jni_violations,
                                           double *out_frame_p99_ms);

int main(void) {
    uint64_t alloc_v = 999u, jni_v = 999u;
    double p99_ms = 0.0;

    // 1. Full GlassyAss C23 launcher end-to-end 30-frame run with swipe gesture
    assert(ga_app_host_integration_verify(false, 30u, &alloc_v, &jni_v, &p99_ms));
    assert(alloc_v == 0u);
    assert(jni_v == 0u);
    printf("Integration (Regular Home, 30 frames): p99=%.3f ms, hot_alloc_violations=%llu, hot_jni_violations=%llu\n",
           p99_ms, (unsigned long long)alloc_v, (unsigned long long)jni_v);

    // 2. Standalone Legacy Home C23 end-to-end 30-frame run
    alloc_v = 999u;
    jni_v = 999u;
    p99_ms = 0.0;
    assert(ga_app_host_integration_verify(true, 30u, &alloc_v, &jni_v, &p99_ms));
    assert(alloc_v == 0u);
    assert(jni_v == 0u);
    printf("Integration (Standalone Legacy Home, 30 frames): p99=%.3f ms, hot_alloc_violations=%llu, hot_jni_violations=%llu\n",
           p99_ms, (unsigned long long)alloc_v, (unsigned long long)jni_v);

    puts("ALL END-TO-END C23 INTEGRATION TESTS PASSED!");
    return 0;
}
