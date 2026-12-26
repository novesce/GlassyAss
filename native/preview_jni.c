// SPDX-License-Identifier: GPL-3.0-only
#include "preview.h"
#include "look.h"
#include <stddef.h>
#include <jni.h>

#define API(f) Java_org_glassyass_launcher_SettingsPreview_##f

JNIEXPORT void JNICALL API(metrics)(JNIEnv *env, jclass, jintArray out, jint edge, jint pitch,
        jfloat density, jboolean compact, jint percent, jboolean fixed, jboolean hidden) {
    struct cell_metrics m = cell_metrics(edge, pitch, density, compact, percent, fixed, hidden);
    jint sizes[] = {m.icon, m.label};
    (*env)->SetIntArrayRegion(env, out, 0, 2, sizes);
}

JNIEXPORT jint JNICALL API(layoutTiles)(JNIEnv *env, jclass, jfloatArray out, jint width,
        jint height, jint columns, jint widgets) {
    jfloat tiles[PREVIEW_WORDS * PREVIEW_TILES];
    int n = preview_tiles(tiles, width, height, columns, widgets);
    (*env)->SetFloatArrayRegion(env, out, 0, PREVIEW_WORDS * n, tiles);
    return n * PREVIEW_WORDS;
}

JNIEXPORT void JNICALL API(frame)(JNIEnv *env, jclass, jfloatArray out, jint width,
        jint height, jint effect, jfloat progress) {
    if (!out || (*env)->GetArrayLength(env, out) < PREVIEW_FRAME) return;
    jfloat values[PREVIEW_FRAME];
    preview_frame(values, width, height, effect, progress);
    (*env)->SetFloatArrayRegion(env, out, 0, PREVIEW_FRAME, values);
}

JNIEXPORT jlong JNICALL API(advanceFrame)(JNIEnv *env, jclass, jfloatArray out, jint width,
        jint height, jint effect, jfloat progress) {
    if (!out || (*env)->GetArrayLength(env, out) < PREVIEW_FRAME) return 0;
    jfloat values[PREVIEW_FRAME], previous[PREVIEW_FRAME];
    (*env)->GetFloatArrayRegion(env, out, 0, PREVIEW_FRAME, previous);
    preview_frame(values, width, height, effect, progress);
    uint64_t actions = preview_actions(previous, values);
    if (actions) (*env)->SetFloatArrayRegion(env, out, 0, PREVIEW_FRAME, values);
    return actions;
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_LookPreview_planScene(JNIEnv *env, jclass,
        jintArray attrs, jfloatArray coords, jintArray draft, jintArray defaults, jint area, jint key,
        jint width, jint height, jint sky_w, jint sky_h, jfloat density, jboolean night, jboolean lite) {
    enum { META = 3, BASE = 8, COLORS = LK_DIAL - LK_INK };
    static_assert(offsetof(struct preview_scene, attrs) == META * sizeof(jint));
    static_assert(offsetof(struct preview_scene, coords) - offsetof(struct preview_scene, sky_top)
                  == BASE * sizeof(jfloat));
    if (!attrs) {
        jfloat backing[PV_CHIP];
        preview_chip(backing, width, height, sky_w, sky_h, density);
        if (coords && (*env)->GetArrayLength(env, coords) >= PV_CHIP)
            (*env)->SetFloatArrayRegion(env, coords, 0, PV_CHIP, backing);
        return 0;
    }
    if (!coords || !draft || !defaults || (*env)->GetArrayLength(env, draft) < LK_OFFSET ||
        (*env)->GetArrayLength(env, defaults) < COLORS ||
        (*env)->GetArrayLength(env, attrs) < META + PV_MAX * PV_ATTRS ||
        (*env)->GetArrayLength(env, coords) < BASE + PV_MAX * PV_COORDS) return 0;
    jint v[LK_OFFSET], colors[COLORS];
    (*env)->GetIntArrayRegion(env, draft, 0, LK_OFFSET, v);
    (*env)->GetIntArrayRegion(env, defaults, 0, COLORS, colors);
    struct preview_theme theme = {};
    if (preview_settings(area, key)) {
        theme.panel = look_contrast(v, LK_PANEL, night ? 0xff000000 : 0xfff2f1f6);
        theme.card = look_contrast(v, LK_CARD, night ? 0xff1c1c1e : 0xffffffff);
        theme.ink = look_contrast(v, LK_TEXT, night ? 0xffffffff : 0xff000000);
    }
    struct preview_sample sample = {width, height, sky_w, sky_h, area, key, density, lite};
    struct preview_scene plan;
    int n = preview_look(&plan, sample, v, colors, theme);
    jint commands[META + PV_MAX * PV_ATTRS];
    jfloat geometry[BASE + PV_MAX * PV_COORDS];
    __builtin_memcpy(commands, &plan, (META + n * PV_ATTRS) * sizeof(jint));
    __builtin_memcpy(geometry, (const char *)&plan + offsetof(struct preview_scene, sky_top),
                     (BASE + n * PV_COORDS) * sizeof(jfloat));
    (*env)->SetIntArrayRegion(env, attrs, 0, META + n * PV_ATTRS, commands);
    (*env)->SetFloatArrayRegion(env, coords, 0, BASE + n * PV_COORDS, geometry);
    return n;
}
