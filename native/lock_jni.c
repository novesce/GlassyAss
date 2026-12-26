// SPDX-License-Identifier: GPL-3.0-only
#include "indicator.h"
#include "toggle.h"
#include <jni.h>

#define PANEL(f) Java_org_glassyass_launcher_LockPanel_##f

JNIEXPORT jfloatArray JNICALL PANEL(markPlan)(JNIEnv *env, jclass) {
    float commands[LOCK_MARK_WORDS];
    int n = lock_marks(commands);
    jfloatArray plan = (*env)->NewFloatArray(env, n);
    if (plan) (*env)->SetFloatArrayRegion(env, plan, 0, n, commands);
    return plan;
}

JNIEXPORT void JNICALL PANEL(rowPlan)(JNIEnv *env, jclass, jbyteArray plan,
        jint count, jint split, jboolean picker) {
    if (!plan || count <= 0 || count > (*env)->GetArrayLength(env, plan) ||
            split < 0 || split > count) return;
    jbyte *rows = (*env)->GetPrimitiveArrayCritical(env, plan, NULL);
    if (rows) {
        lock_rows(rows, count, split, picker);
        (*env)->ReleasePrimitiveArrayCritical(env, plan, rows, 0);
    }
}

JNIEXPORT void JNICALL PANEL(overlayPlan)(JNIEnv *env, jclass, jintArray plan,
        jfloat density, jboolean rtl, jint w, jint h) {
    if (!plan || (*env)->GetArrayLength(env, plan) < LOCK_OVERLAY_WORDS ||
            !(density > 0 && density < 1024) || (unsigned)w > 0x1fffffff ||
            (unsigned)h > 0x1fffffff) return;
    jint v[LOCK_OVERLAY_WORDS];
    (*env)->GetIntArrayRegion(env, plan, 0, 5, v);
    if ((*env)->ExceptionCheck(env)) return;
    for (int i = 0; i < 5; ++i)
        if (v[i] < -0x1fffffff || v[i] > 0x1fffffff) return;
    lock_overlay(v, density, rtl, w, h);
    (*env)->SetIntArrayRegion(env, plan, 5, LOCK_OVERLAY_WORDS - 5, v + 5);
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_LockIndicator_drawSample(
        JNIEnv *env, jclass, jdoubleArray frame, jfloat start, jdouble velocity,
        jboolean on, jfloat fraction) {
    if (!frame || (*env)->GetArrayLength(env, frame) < 6) return 0;
    struct toggle_frame f = toggle_sample(start, velocity, on, fraction);
    double values[6] = {f.position, f.velocity};
    lock_thumb(f.knob, values + 2);
    (*env)->SetDoubleArrayRegion(env, frame, 0, 6, values);
    return f.index;
}
