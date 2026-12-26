// SPDX-License-Identifier: GPL-3.0-only
#include "lock_plan.h"
#include "toggle.h"
#include <jni.h>

#define PANEL(f) Java_org_glassyass_launcher_LockPanel_##f

JNIEXPORT jintArray JNICALL PANEL(layoutPlan)(JNIEnv *env, jclass, jfloat density,
        jboolean dark, jint card, jint ink, jint line) {
    jint values[LOCK_LAYOUT_WORDS];
    lock_layout(values, density, dark, card, ink, line);
    jintArray plan = (*env)->NewIntArray(env, LOCK_LAYOUT_WORDS);
    if (plan) (*env)->SetIntArrayRegion(env, plan, 0, LOCK_LAYOUT_WORDS, values);
    return plan;
}

JNIEXPORT jfloatArray JNICALL PANEL(markPlan)(JNIEnv *env, jclass) {
    float commands[LOCK_DRAW_WORDS];
    int n = lock_draw_plan(commands);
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

#define INDICATOR(f) Java_org_glassyass_launcher_LockIndicator_##f

JNIEXPORT jintArray JNICALL INDICATOR(restPlan)(JNIEnv *env, jclass, jdoubleArray off, jdoubleArray on) {
    if (!off || !on || (*env)->GetArrayLength(env, off) < LOCK_FRAME ||
            (*env)->GetArrayLength(env, on) < LOCK_FRAME) return nullptr;
    double frames[2][LOCK_FRAME];
    jint style[LOCK_REST_WORDS];
    lock_rest(frames, style);
    (*env)->SetDoubleArrayRegion(env, off, 0, LOCK_FRAME, frames[0]);
    if ((*env)->ExceptionCheck(env)) return nullptr;
    (*env)->SetDoubleArrayRegion(env, on, 0, LOCK_FRAME, frames[1]);
    if ((*env)->ExceptionCheck(env)) return nullptr;
    jintArray plan = (*env)->NewIntArray(env, LOCK_REST_WORDS);
    if (plan) (*env)->SetIntArrayRegion(env, plan, 0, LOCK_REST_WORDS, style);
    return plan;
}

JNIEXPORT jint JNICALL INDICATOR(drawSample)(
        JNIEnv *env, jclass, jdoubleArray frame, jfloat start, jdouble velocity,
        jboolean on, jfloat fraction) {
    if (!frame || (*env)->GetArrayLength(env, frame) < LOCK_FRAME) return 0;
    struct toggle_frame f = toggle_sample(start, velocity, on, fraction);
    double values[LOCK_FRAME] = {f.position, f.velocity};
    lock_thumb(f.knob, values + 2);
    (*env)->SetDoubleArrayRegion(env, frame, 0, LOCK_FRAME, values);
    return f.index;
}
