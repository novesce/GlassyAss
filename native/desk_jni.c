// SPDX-License-Identifier: GPL-3.0-only
#include "desk.h"
#include "routes.h"
#include <jni.h>

#define API(f) Java_org_glassyass_launcher_HomeOrder_##f

JNIEXPORT jint JNICALL API(plan)(JNIEnv *env, jclass, jintArray batch, jintArray saved,
        jboolean preload, jboolean add, jboolean has_order, jintArray pins) {
    if (!batch || !saved) return -1;
    int words = (*env)->GetArrayLength(env, batch);
    int length = (*env)->GetArrayLength(env, saved);
    jint result[DESK_BIND_WORDS] = {};
    if (pins) {
        if ((*env)->GetArrayLength(env, pins) < DESK_BIND_WORDS) return -1;
        (*env)->GetIntArrayRegion(env, pins, 0, 1, result);
    }
    jint *order = length ? (*env)->GetIntArrayElements(env, saved, nullptr) : nullptr;
    if (length && !order) return -1;
    jint *data = words ? (*env)->GetIntArrayElements(env, batch, nullptr) : nullptr;
    int size = desk_bind(data, words, order, length, preload, add, has_order, result);
    if (pins && size >= 0) result[DESK_HIDE_COUNT] = desk_hidden(data, words / 3);
    if (data) (*env)->ReleaseIntArrayElements(env, batch, data, size < 0 ? JNI_ABORT : 0);
    if (order) (*env)->ReleaseIntArrayElements(env, saved, order, JNI_ABORT);
    if (pins && size >= 0) (*env)->SetIntArrayRegion(env, pins, 0, DESK_BIND_WORDS, result);
    return size;
}

JNIEXPORT jint JNICALL API(drop)(JNIEnv *env, jclass, jint action, jint count, jint dock,
        jboolean arrange, jint from, jint to, jint from_members, jint to_members, jintArray result) {
    if (!result || (*env)->GetArrayLength(env, result) < DESK_WORDS) return DESK_IGNORE;
    jint edit[DESK_WORDS] = {};
    int kind = desk_drop(action, count, dock, arrange, from, to, from_members, to_members, edit);
    if (kind) (*env)->SetIntArrayRegion(env, result, 0, DESK_WORDS, edit);
    return kind;
}

// LaunchZoom keeps the existing curve and draw record. Return the row offset
// and the exact ARGB paint together: a translucent color cannot round-trip
// through a float. No additional transfer or object per sampled frame.
JNIEXPORT jlong JNICALL Java_org_glassyass_launcher_LaunchZoom_paintFrame(
        JNIEnv *env, jclass, jfloatArray frame, jlong previous, jfloat t, jint fill) {
    if (!frame || (*env)->GetArrayLength(env, frame) != RZ_WORDS || !(t >= 0 && t <= 1)) return -1;
    static_assert(ROUTE_STRIDE == 11 && ROUTE_HEADER == 5);
    float curve[Z_PARAMS], row[ROUTE_STRIDE];
    (*env)->GetFloatArrayRegion(env, frame, RZ_CURVE, Z_PARAMS, curve);
    if ((*env)->ExceptionCheck(env)) return -1;
    int pos = route_zoom_tick(curve, (int)((uint64_t)previous >> 32), t, row);
    if (pos < 0) return -1;
    int ms = (pos - ROUTE_HEADER) / ROUTE_STRIDE;
    struct launch_layers layers = launch_layers(ms, curve[Z_MINI], fill, (int)row[5], (int)row[6]);
    // Black with an eight-bit alpha and both signed opaque fills are exact.
    row[5] = layers.backdrop;
    // The surface alpha has already gone into the paint. Reuse its slot for
    // icon opacity so ordinary launches stop copying icon bounds after fade.
    row[6] = layers.icon_alpha;
    (*env)->SetFloatArrayRegion(env, frame, ROUTE_HEADER, layers.icon_alpha ? ROUTE_STRIDE : 7, row);
    return ((jlong)pos << 32) | layers.surface;
}
