// SPDX-License-Identifier: GPL-3.0-only
#include "feed.h"
#include <jni.h>

#define PAGE(f) Java_org_glassyass_launcher_ZeroPage_##f

JNIEXPORT jint JNICALL PAGE(step)(JNIEnv *env, jclass, jintArray model, jint event, jboolean reduced) {
    if (!model || (*env)->GetArrayLength(env, model) < 3) return 0;
    jint data[3];
    (*env)->GetIntArrayRegion(env, model, 0, 3, data);
    struct feed s = {data[0], data[1], data[2]};
    unsigned effects = feed_step(&s, event, reduced);
    jint result[] = {s.columns, s.clock, s.mode};
    if (effects) (*env)->SetIntArrayRegion(env, model, 0, 3, result);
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
