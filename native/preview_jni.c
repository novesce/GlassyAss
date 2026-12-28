// SPDX-License-Identifier: GPL-3.0-only
#include "preview.h"
#include "look.h"
#include "custom.h"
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
    if (!attrs || !coords || !draft || !defaults || (*env)->GetArrayLength(env, draft) < LK_OFFSET ||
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

// The original channel commands occupy at most 36 bits. Keep the ramp
// sources above them, so one edit transfers just the updated HSV triple.
JNIEXPORT jlong JNICALL Java_org_glassyass_launcher_ColorPicker_editColor(JNIEnv *env, jclass,
        jfloatArray hsv, jint channel, jint progress, jfloatArray incoming) {
    if (!hsv || (*env)->GetArrayLength(env, hsv) < 3 || channel < -1 || channel > 2) return 0;
    if (channel < 0 && (!incoming || (*env)->GetArrayLength(env, incoming) < 3)) return 0;
    jfloat before[3], input[3];
    (*env)->GetFloatArrayRegion(env, hsv, 0, 3, before);
    if (channel < 0) (*env)->GetFloatArrayRegion(env, incoming, 0, 3, input);
    struct custom_picker p = custom_picker(channel < 0 ? input : before, channel, progress);
    uint64_t ramps = preview_ramps(before, p.hsv, channel >= 0);
    p.changed &= CUSTOM_HUE | CUSTOM_SATURATION | CUSTOM_BRIGHTNESS;
    (*env)->SetFloatArrayRegion(env, hsv, 0, 3, p.hsv);
    return (jlong)((ramps << 36) | custom_picker_updates(&p));
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_LookPreview_planChips(JNIEnv *env, jclass,
        jfloatArray out, jintArray sizes, jint count, jint sw, jint sh, jfloat density) {
    static_assert(LK_CLAY + 1 + LK_IMAGE <= PV_CHIPS);
    if (!out || !sizes || count <= 0 || count > PV_CHIPS ||
        (*env)->GetArrayLength(env, sizes) < 2 * count ||
        (*env)->GetArrayLength(env, out) < PV_CHIP * count) return;
    jint pairs[2 * PV_CHIPS];
    jfloat data[PV_CHIP * PV_CHIPS];
    (*env)->GetIntArrayRegion(env, sizes, 0, 2 * count, pairs);
    preview_chips(data, pairs, count, sw, sh, density);
    (*env)->SetFloatArrayRegion(env, out, 0, PV_CHIP * count, data);
}
