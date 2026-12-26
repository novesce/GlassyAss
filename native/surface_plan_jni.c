// SPDX-License-Identifier: GPL-3.0-only
#include "surface_plan.h"
#include <jni.h>
#include "ported.h"

#define API(f) Java_org_glassyass_launcher_Surface_##f

static struct dial_buffer *canvas(JNIEnv *env, jobject frame, int second, jfloatArray angles,
                                  float tick[DIAL_ANGLES]) {
    if (!frame || (*env)->GetDirectBufferCapacity(env, frame) != sizeof(struct dial_buffer) ||
        !angles || (*env)->GetArrayLength(env, angles) < DIAL_MINUTE || second < 0 || second >= 60)
        return nullptr;
    void *base = (*env)->GetDirectBufferAddress(env, frame);
    if (!base || dial_padding(base)) return nullptr;
    (*env)->GetFloatArrayRegion(env, angles, port_surface_clock_tick(second), DIAL_ANGLES, tick);
    return base;
}

JNIEXPORT jint JNICALL API(canvasBatch)(JNIEnv *env, jclass, jobject frame, jint result,
        jint width, jint height, jfloat d, jint shade, jboolean editing, jint second, jfloatArray angles) {
    float tick[DIAL_ANGLES];
    struct dial_buffer *f = canvas(env, frame, second, angles, tick);
    struct surface_view view = {width, height, shade, d, editing};
    return surface_batch(f, result, view, tick);
}

JNIEXPORT jint JNICALL API(replayPlan)(JNIEnv *env, jclass, jobject frame, jint count,
        jint width, jint height, jint bw, jint bh, jfloat left, jfloat extra, jboolean glass,
        jint items, jint hosted, jint second, jfloatArray angles) {
    float tick[DIAL_ANGLES];
    struct dial_buffer *f = canvas(env, frame, second, angles, tick);
    struct surface_backdrop view = {width, height, bw, bh, left, extra, glass, items, hosted};
    return surface_folder(f, count, view, tick);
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

JNIEXPORT jfloatArray JNICALL API(sceneLayout)(JNIEnv *env, jclass, jint w, jint h, jfloat d,
        jboolean themed, jintArray profile) {
    if (!profile || (*env)->GetArrayLength(env, profile) < SURFACE_PROFILE) return nullptr;
    jint grid[SURFACE_PROFILE];
    (*env)->GetIntArrayRegion(env, profile, 0, SURFACE_PROFILE, grid);
    float layout[SURFACE_LAYOUT];
    surface_layout(w, h, d, themed, grid, layout);
    jfloatArray out = (*env)->NewFloatArray(env, SURFACE_LAYOUT);
    if (out) (*env)->SetFloatArrayRegion(env, out, 0, SURFACE_LAYOUT, layout);
    return out;
}
