// SPDX-License-Identifier: GPL-3.0-only
#include "surface_plan.h"
#include "look.h"
#include "material.h"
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
JNIEXPORT jfloatArray JNICALL API(dialPlan)(JNIEnv *env, jclass, jfloatArray metrics) {
    if (!metrics || (*env)->GetArrayLength(env, metrics) < DIAL_CENTERS) return nullptr;
    jfloat centers[DIAL_CENTERS], values[FACE_WORDS];
    (*env)->GetFloatArrayRegion(env, metrics, 0, DIAL_CENTERS, centers);
    surface_faces(centers, values);
    jfloatArray out = (*env)->NewFloatArray(env, FACE_WORDS);
    if (out) (*env)->SetFloatArrayRegion(env, out, 0, FACE_WORDS, values);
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
        jboolean refresh, jboolean baking, jboolean optics, jint palette, jint type, jint ww, jint wh, jfloat caption_scale) {
    if (!profile || (*env)->GetArrayLength(env, profile) < SURFACE_PROFILE ||
        !look || (*env)->GetArrayLength(env, look) < LK_COUNT) return nullptr;
    jint grid[SURFACE_PROFILE], values[LK_COUNT];
    (*env)->GetIntArrayRegion(env, profile, 0, SURFACE_PROFILE, grid);
    (*env)->GetIntArrayRegion(env, look, 0, LK_COUNT, values);
    struct scene_options options = {themed, labels, lite, tiny, refresh, baking, optics, palette, type, ww, wh, caption_scale};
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

JNIEXPORT jintArray JNICALL API(screenPlan)(JNIEnv *env, jclass, jint width, jint height,
        jint top, jint bottom, jint left, jint right, jint columns, jint smallest, jint dp,
        jboolean hinge, jboolean rtl, jboolean labels, jboolean flexible, jint percent,
        jint slots, jint transition, jint paging, jint touch, jint rows, jint offset,
        jfloat density, jfloat measured) {
    struct surface_screen screen = {width, height, top, bottom, left, right, columns, smallest, dp,
        hinge, rtl, labels, flexible, percent, slots, transition, paging, touch, rows, offset, density, measured};
    jint words[SURFACE_SCREEN];
    surface_profile(screen, words);
    jintArray out = (*env)->NewIntArray(env, SURFACE_SCREEN);
    if (out) (*env)->SetIntArrayRegion(env, out, 0, SURFACE_SCREEN, words);
    return out;
}

JNIEXPORT void JNICALL API(brushPlan)(JNIEnv *env, jclass, jintArray result, jintArray look,
        jintArray defaults, jintArray base, jintArray ink, jint style, jint mode,
        jboolean night, jboolean lens, jboolean reduced) {
    enum { SWATCHES = LK_WIDGET_INK - LK_INK + 1 };
    if (!result || (*env)->GetArrayLength(env, result) != SURFACE_BRUSHES ||
        !look || (*env)->GetArrayLength(env, look) < LK_COUNT ||
        !defaults || (*env)->GetArrayLength(env, defaults) < SWATCHES ||
        !base || (*env)->GetArrayLength(env, base) < HOME_COLORS ||
        !ink || (*env)->GetArrayLength(env, ink) < INK_COUNT) return;
    jint v[LK_COUNT], colors[SWATCHES], home[HOME_COLORS], paints[INK_COUNT], out[SURFACE_BRUSHES];
    (*env)->GetIntArrayRegion(env, look, 0, LK_COUNT, v);
    (*env)->GetIntArrayRegion(env, defaults, 0, SWATCHES, colors);
    (*env)->GetIntArrayRegion(env, base, 0, HOME_COLORS, home);
    (*env)->GetIntArrayRegion(env, ink, 0, INK_COUNT, paints);
    struct surface_material material = {style, mode, night, lens, reduced};
    surface_brushes(v, colors, home, paints, material, out);
    (*env)->SetIntArrayRegion(env, result, 0, SURFACE_BRUSHES, out);
}
