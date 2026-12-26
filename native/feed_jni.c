// SPDX-License-Identifier: GPL-3.0-only
#include "feed.h"
#include "control_layout.h"
#include "ported.h"
#include <jni.h>
#include <stddef.h>

#define PAGE(f) Java_org_glassyass_launcher_ZeroPage_##f

// Once measured, the page reuses the 16-word header. Both spans stay
// immutable even when switching between view, edit and picker.
struct page {
    struct feed state;
    int count;
    struct feed_plan plan;
    struct feed_metrics metrics;
    int span;
    struct zero_span two, four;
};
static_assert(sizeof(struct page) == sizeof(struct zero_layout));
static_assert(offsetof(struct page, two) == offsetof(struct zero_layout, two));
static_assert(offsetof(struct page, plan) == 16 && offsetof(struct page, metrics) == 40);

static struct page *page(JNIEnv *env, jobject layout) {
    if (!layout || (*env)->GetDirectBufferCapacity(env, layout) != sizeof(struct page)) return nullptr;
    return (*env)->GetDirectBufferAddress(env, layout);
}

JNIEXPORT jint JNICALL PAGE(step)(JNIEnv *env, jclass, jobject layout, jint event,
                                   jboolean reduced, jboolean night) {
    struct page *p = page(env, layout);
    if (!p) return 0;
    unsigned effects = feed_step(&p->state, event, reduced);
    if (!effects) return 0;
    p->metrics.night = night;
    p->plan = feed_plan(p->state, event, effects, p->metrics);
    p->span = port_feed_span_offset(p->plan.flags & FEED_WIDE ? 37 : 16, 0);
    return feed_commands(effects, &p->plan);
}

JNIEXPORT jint JNICALL PAGE(tiles)(JNIEnv *env, jclass, jobject layout, jint ranked, jbyteArray apps) {
    struct page *p = page(env, layout);
    if (!p) return FEED_SEARCH;
    int n = apps ? (*env)->GetArrayLength(env, apps) : 0;
    jbyte *data = n ? (*env)->GetByteArrayElements(env, apps, nullptr) : nullptr;
    if (n && !data) return FEED_SEARCH;
    const struct zero_span *span = p->plan.flags & FEED_WIDE ? &p->four : &p->two;
    struct feed_tiles t = feed_tiles(ranked, span->count, (const uint8_t *)data, n);
    if (data) (*env)->ReleaseByteArrayElements(env, apps, data, JNI_ABORT);
    p->count = t.count;
    return t.clock_target;
}
