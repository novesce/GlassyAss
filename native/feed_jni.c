// SPDX-License-Identifier: GPL-3.0-only
#include "feed.h"
#include <jni.h>
#include <string.h>

#define PAGE(f) Java_org_glassyass_launcher_ZeroPage_##f

JNIEXPORT jint JNICALL PAGE(step)(JNIEnv *env, jclass, jintArray model, jint event, jboolean reduced) {
    // Preserve the three-word state interface. The full page also carries
    // the ranked count, six presentation words and five measured inputs.
    enum { PLAN = 4, METRICS = 10, WORDS = 15 };
    static_assert(sizeof(struct feed_plan) == (METRICS - PLAN) * sizeof(jint));
    static_assert(sizeof(struct feed_metrics) == (WORDS - METRICS) * sizeof(jint));
    int n = model ? (*env)->GetArrayLength(env, model) : 0;
    if (n < 3) return 0;
    jint data[WORDS];
    (*env)->GetIntArrayRegion(env, model, 0, n >= WORDS ? WORDS : 3, data);
    struct feed s = {data[0], data[1], data[2]};
    unsigned effects = feed_step(&s, event, reduced);
    if (!effects) return 0;
    data[0] = s.columns;
    data[1] = s.clock;
    data[2] = s.mode;
    if (n >= WORDS) {
        struct feed_metrics m;
        memcpy(&m, data + METRICS, sizeof m);
        struct feed_plan p = feed_plan(s, event, effects, m);
        memcpy(data + PLAN, &p, sizeof p);
    }
    (*env)->SetIntArrayRegion(env, model, 0, n >= WORDS ? METRICS : 3, data);
    return effects;
}

JNIEXPORT jint JNICALL PAGE(tiles)(JNIEnv *env, jclass, jintArray model, jint ranked,
                                   jint capacity, jbyteArray apps) {
    if (!model || (*env)->GetArrayLength(env, model) < 4) return FEED_SEARCH;
    int n = apps ? (*env)->GetArrayLength(env, apps) : 0;
    jbyte *data = n ? (*env)->GetByteArrayElements(env, apps, nullptr) : nullptr;
    if (n && !data) return FEED_SEARCH;
    struct feed_tiles t = feed_tiles(ranked, capacity, (const uint8_t *)data, n);
    if (data) (*env)->ReleaseByteArrayElements(env, apps, data, JNI_ABORT);
    (*env)->SetIntArrayRegion(env, model, 3, 1, &t.count);
    return t.clock_target;
}
