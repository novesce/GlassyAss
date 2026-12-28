// SPDX-License-Identifier: GPL-3.0-only
#include "lock_plan.h"
#include "lock_controls.h"
#include "toggle.h"
#include <jni.h>

#define PANEL(f) Java_org_glassyass_launcher_LockPanel_##f

JNIEXPORT jintArray JNICALL PANEL(layoutPlan)(JNIEnv *env, jclass, jfloat density,
        jboolean dark, jint card, jint ink, jint line, jobjectArray profiles) {
    jint values[LOCK_LAYOUT_SIZE];
    float corners[4][8];
    lock_panel(values, corners, density, dark, card, ink, line);
    for (int i = 0; i < 4; ++i) {
        jfloatArray row = (*env)->GetObjectArrayElement(env, profiles, i);
        if (!row) return nullptr;
        (*env)->SetFloatArrayRegion(env, row, 0, 8, corners[i]);
        if ((*env)->ExceptionCheck(env)) return nullptr;
    }
    jintArray plan = (*env)->NewIntArray(env, LOCK_LAYOUT_SIZE);
    if (plan) (*env)->SetIntArrayRegion(env, plan, 0, LOCK_LAYOUT_SIZE, values);
    return plan;
}

JNIEXPORT jbyteArray JNICALL PANEL(markPlan)(JNIEnv *env, jclass, jfloatArray table, jobjectArray bindings,
        jbyteArray indicators) {
    jbyte columns[LOCK_SHARED_BYTES];
    lock_shared(columns);
    for (int i = 0; i < LOCK_SHARED_BYTES / LOCK_ROW_STYLES; ++i) {
        jbyteArray col = (*env)->GetObjectArrayElement(env, bindings, i);
        if (!col) return nullptr;
        (*env)->SetByteArrayRegion(env, col, 0, LOCK_ROW_STYLES, columns + i * LOCK_ROW_STYLES);
        if ((*env)->ExceptionCheck(env)) return nullptr;
    }
    jbyte code[LOCK_DRAW_WORDS];
    float palette[LI_VALUES] = {};
    int n = lock_glyphs(code, palette);
    jbyte controls[LI_BYTES];
    int used = lock_indicator_art(code, n, palette, controls);
    if (!used) return nullptr;
    (*env)->SetByteArrayRegion(env, indicators, 0, used, controls);
    if ((*env)->ExceptionCheck(env)) return nullptr;
    (*env)->SetFloatArrayRegion(env, table, 0, LI_VALUES, palette);
    if ((*env)->ExceptionCheck(env)) return nullptr;
    jbyteArray plan = (*env)->NewByteArray(env, n);
    if (plan) (*env)->SetByteArrayRegion(env, plan, 0, n, code);
    return plan;
}

JNIEXPORT void JNICALL PANEL(selectionPlan)(JNIEnv *env, jclass, jintArray plan,
        jint page, jint n, jint row, jboolean locked) {
    jint values[LD_WORDS];
    lock_decision(values, page, n, row, locked, false, false);
    (*env)->SetIntArrayRegion(env, plan, 0, LD_WORDS, values);
}

JNIEXPORT void JNICALL PANEL(rowPlan)(JNIEnv *env, jclass, jbyteArray plan,
        jint previous, jint count) {
    if (!plan || previous < 0 || count <= 0 || count == previous ||
        gnu_max(previous, count) > (*env)->GetArrayLength(env, plan)) return;
    jbyte *rows = (*env)->GetPrimitiveArrayCritical(env, plan, nullptr);
    if (rows) {
        lock_search_rows(rows, previous, count);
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

JNIEXPORT void JNICALL INDICATOR(restPlan)(JNIEnv *env, jclass, jdoubleArray off, jdoubleArray on) {
    double frames[2][LOCK_FRAME + 3];
    lock_switches(frames);
    (*env)->SetDoubleArrayRegion(env, off, 0, LOCK_FRAME + 3, frames[0]);
    if (!(*env)->ExceptionCheck(env))
        (*env)->SetDoubleArrayRegion(env, on, 0, LOCK_FRAME + 3, frames[1]);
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

#define BACKGROUND(f) Java_org_glassyass_launcher_ControlBackground_##f

JNIEXPORT void JNICALL BACKGROUND(crop)(JNIEnv *env, jclass, jfloatArray out,
        jint w, jint h, jint sw, jint sh) {
    float bounds[4];
    background_crop(bounds, w, h, sw, sh);
    (*env)->SetFloatArrayRegion(env, out, 0, 4, bounds);
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_ControlEdgeWindow_drag(
        JNIEnv *, jclass, jint side, jfloat x, jfloat y, jfloat downX, jfloat downY, jint slop) {
    return overlay_drag(side, x, y, downX, downY, slop);
}
