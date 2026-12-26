// SPDX-License-Identifier: GPL-3.0-only
#include "surface_plan.h"
#include <jni.h>

#define API(f) Java_org_glassyass_launcher_Surface_##f

JNIEXPORT jint JNICALL API(replayPlan)(JNIEnv *env, jclass, jobject frame, jint count,
        jint width, jint height, jint bw, jint bh, jfloat left, jfloat extra, jboolean glass,
        jint items, jint hosted, jfloatArray out) {
    if (!frame || !out || (*env)->GetDirectBufferCapacity(env, frame) != sizeof(struct dial_buffer) ||
        (*env)->GetArrayLength(env, out) < REPLAY_FLOATS) return 0;
    void *base = (*env)->GetDirectBufferAddress(env, frame);
    if (!base || dial_padding(base)) return 0;
    struct surface_backdrop view = {width, height, bw, bh, left, extra, glass, items, hosted};
    jfloat replay[REPLAY_FLOATS];
    int used = surface_replay(base, count, view, replay);
    if (used) (*env)->SetFloatArrayRegion(env, out, 0, used, replay);
    return used;
}

// Called once per dial at Surface class initialization.
JNIEXPORT jfloatArray JNICALL API(dialPlan)(JNIEnv *env, jclass, jboolean icon) {
    jfloat values[DIAL_PLAN_FLOATS];
    int n = surface_dial(icon, values);
    jfloatArray out = (*env)->NewFloatArray(env, n);
    if (out) (*env)->SetFloatArrayRegion(env, out, 0, n, values);
    return out;
}

JNIEXPORT jint JNICALL API(monthPlan)(JNIEnv *env, jclass, jint offset, jint days, jfloat header,
        jint width, jint height, jfloatArray date, jint ink, jint weekend, jint today,
        jfloatArray cells, jintArray colors) {
    if (!date || !cells || !colors || (*env)->GetArrayLength(env, date) < DIAL_DATE ||
        (*env)->GetArrayLength(env, cells) < MONTH_CELLS * MONTH_STRIDE ||
        (*env)->GetArrayLength(env, colors) < MONTH_CELLS) return 0;
    jfloat roles[DIAL_DATE];
    (*env)->GetFloatArrayRegion(env, date, 0, DIAL_DATE, roles);
    struct surface_month month;
    int n = surface_month(offset, days, header, width, height, roles, ink, weekend, today, &month);
    if (n) {
        (*env)->SetFloatArrayRegion(env, cells, 0, n * MONTH_STRIDE, month.cells);
        (*env)->SetIntArrayRegion(env, colors, 0, n, month.colors);
    }
    return n;
}
