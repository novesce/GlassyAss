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

JNIEXPORT jint JNICALL API(replayPlan)(JNIEnv *env, jclass, jobject frame, jint count,
        jint width, jint height, jint bw, jint bh, jboolean glass,
        jint items, jint hosted, jint second, jint time) {
    float tick[DIAL_ANGLES];
    struct dial_buffer *f = canvas(env, frame, second, time, tick);
    if (!f) return 0;
    const float *meta = f->draw[MAX_COMMANDS - 1].words;
    struct surface_backdrop view = {width, height, bw, bh, meta[17], meta[18], glass, items, hosted};
    return surface_folder(f, count, view, tick);
}

// One pair of plans per Surface, after measuring the actual Android face.
JNIEXPORT jfloatArray JNICALL API(dialPlan)(JNIEnv *env, jclass, jboolean icon, jfloatArray metrics) {
    if (!metrics || (*env)->GetArrayLength(env, metrics) < DIAL_CENTERS) return nullptr;
    jfloat centers[DIAL_CENTERS], values[DIAL_RENDER_FLOATS];
    (*env)->GetFloatArrayRegion(env, metrics, 0, DIAL_CENTERS, centers);
    int n = surface_dial_render(icon, centers, values);
    jfloatArray out = (*env)->NewFloatArray(env, n);
    if (out) (*env)->SetFloatArrayRegion(env, out, 0, n, values);
    return out;
}

JNIEXPORT jint JNICALL API(monthPlan)(JNIEnv *env, jclass, jint offset, jint days, jfloat header,
        jint width, jint height, jfloatArray data) {
    if (!data || (*env)->GetArrayLength(env, data) < CALENDAR_WORDS) return 0;
    jfloat date[DIAL_DATE], plan[CALENDAR_WORDS] = {};
    (*env)->GetFloatArrayRegion(env, data, 0, DIAL_DATE, date);
    int n = surface_calendar(offset, days, header, width, height, date, plan);
    if (n) (*env)->SetFloatArrayRegion(env, data, 0, CALENDAR_WORDS, plan);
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
