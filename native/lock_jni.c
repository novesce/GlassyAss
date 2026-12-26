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

JNIEXPORT jbyteArray JNICALL PANEL(markPlan)(JNIEnv *env, jclass, jfloatArray table, jobjectArray bindings) {
    jbyte columns[LOCK_SHARED_BYTES];
    lock_shared(columns);
    for (int i = 0; i < LOCK_SHARED_BYTES / LOCK_ROW_STYLES; ++i) {
        jbyteArray col = (*env)->GetObjectArrayElement(env, bindings, i);
        if (!col) return nullptr;
        (*env)->SetByteArrayRegion(env, col, 0, LOCK_ROW_STYLES, columns + i * LOCK_ROW_STYLES);
        if ((*env)->ExceptionCheck(env)) return nullptr;
    }
    jbyte code[LOCK_DRAW_WORDS];
    float palette[LOCK_PALETTE] = {};
    int n = lock_glyphs(code, palette);
    (*env)->SetFloatArrayRegion(env, table, 0, LOCK_PALETTE, palette);
    if ((*env)->ExceptionCheck(env)) return nullptr;
    jbyteArray plan = (*env)->NewByteArray(env, n);
    if (plan) (*env)->SetByteArrayRegion(env, plan, 0, n, code);
    return plan;
}

JNIEXPORT void JNICALL PANEL(selectionPlan)(JNIEnv *env, jclass, jintArray plan,
        jint n, jboolean locked, jboolean picker, jboolean all) {
    jint values[LOCK_SELECTION_WORDS];
    lock_selection(values, n, locked, picker, all);
    (*env)->SetIntArrayRegion(env, plan, 0, LOCK_SELECTION_WORDS, values);
}

JNIEXPORT void JNICALL PANEL(rowPlan)(JNIEnv *env, jclass, jbyteArray plan,
        jint count, jint split, jboolean picker, jintArray layout, jint n, jboolean locked, jint line) {
    if (layout) {
        jint values[LOCK_LAYOUT_SIZE];
        lock_summary(values, n, locked, line);
        (*env)->SetIntArrayRegion(env, layout, LOCK_SUMMARY, LOCK_SCALE - LOCK_SUMMARY,
                                  values + LOCK_SUMMARY);
        if ((*env)->ExceptionCheck(env)) return;
    }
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

JNIEXPORT jintArray JNICALL BACKGROUND(previewPlan)(JNIEnv *env, jclass, jint count,
        jint height, jfloat density) {
    jint values[BACKGROUND_WORDS];
    int n = background_preview(values, count, height, density);
    jintArray plan = (*env)->NewIntArray(env, n);
    if (plan) (*env)->SetIntArrayRegion(env, plan, 0, n, values);
    return plan;
}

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
