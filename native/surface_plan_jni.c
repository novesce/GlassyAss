// SPDX-License-Identifier: GPL-3.0-only
#include "surface_plan.h"
#include "look.h"
#include <jni.h>

#define API(f) Java_org_glassyass_launcher_Surface_##f

static struct dial_buffer *canvas(JNIEnv *env, jobject frame, int second, jint time,
                                  float tick[DIAL_ANGLES]) {
    if (!frame || (*env)->GetDirectBufferCapacity(env, frame) != sizeof(struct dial_buffer) ||
        second < 0 || second >= 60 || time < 0 || time >= 12 * 60)
        return nullptr;
    void *base = (*env)->GetDirectBufferAddress(env, frame);
    if (!base || dial_padding(base)) return nullptr;
    dial_tick(time, second, tick);
    return base;
}

JNIEXPORT jint JNICALL API(canvasBatch)(JNIEnv *env, jclass, jobject frame, jint result,
        jint width, jint height, jfloat d, jint shade, jboolean editing, jint second, jint time) {
    float tick[DIAL_ANGLES];
    struct dial_buffer *f = canvas(env, frame, second, time, tick);
    struct surface_view view = {width, height, shade, d, editing};
    return surface_batch(f, result, view, tick);
}

JNIEXPORT jint JNICALL API(replayPlan)(JNIEnv *env, jclass, jobject frame, jint count,
        jint width, jint height, jint bw, jint bh, jfloat left, jfloat extra, jboolean glass,
        jint items, jint hosted, jint second, jint time) {
    float tick[DIAL_ANGLES];
    struct dial_buffer *f = canvas(env, frame, second, time, tick);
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

JNIEXPORT jfloatArray JNICALL API(sceneLayout)(JNIEnv *env, jclass, jfloat d, jintArray profile,
        jintArray look, jboolean themed, jboolean labels, jboolean lite, jboolean tiny,
        jboolean refresh, jboolean baking, jboolean optics, jint palette, jint type, jint ww, jint wh) {
    if (!profile || (*env)->GetArrayLength(env, profile) < SURFACE_PROFILE ||
        !look || (*env)->GetArrayLength(env, look) < LK_COUNT) return nullptr;
    jint grid[SURFACE_PROFILE], values[LK_COUNT];
    (*env)->GetIntArrayRegion(env, profile, 0, SURFACE_PROFILE, grid);
    (*env)->GetIntArrayRegion(env, look, 0, LK_COUNT, values);
    struct scene_options options = {themed, labels, lite, tiny, refresh, baking, optics, palette, type, ww, wh};
    float layout[SCENE_LAYOUT];
    surface_scene(d, grid, values, options, layout);
    jfloatArray out = (*env)->NewFloatArray(env, SCENE_LAYOUT);
    if (out) (*env)->SetFloatArrayRegion(env, out, 0, SCENE_LAYOUT, layout);
    return out;
}

JNIEXPORT void JNICALL API(photoCover)(JNIEnv *env, jclass, jint width, jint height,
                                        jint sw, jint sh, jfloatArray layout) {
    float rect[4];
    surface_cover(width, height, sw, sh, rect);
    (*env)->SetFloatArrayRegion(env, layout, 0, 4, rect);
}
