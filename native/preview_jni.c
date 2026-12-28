// SPDX-License-Identifier: GPL-3.0-only
#include "preview.h"
#include "material.h"
#include "preview_welcome.h"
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
        jint width, jint height, jint sky_w, jint sky_h, jfloat density, jboolean night, jboolean lite,
        jfloatArray matrix, jint previous_filter) {
    enum { COLORS = LK_DIAL - LK_INK };
    static_assert(offsetof(struct preview_scene, attrs) == PV_META * sizeof(jint));
    static_assert(offsetof(struct preview_scene, coords) - offsetof(struct preview_scene, sky_top)
                  == PV_BASE * sizeof(jfloat));
    if (!matrix || (*env)->GetArrayLength(env, matrix) < PV_MATRIX ||
        !attrs || !coords || !draft || !defaults || (*env)->GetArrayLength(env, draft) < LK_OFFSET ||
        (*env)->GetArrayLength(env, defaults) < COLORS ||
        (*env)->GetArrayLength(env, attrs) < PV_META + PV_MAX * PV_ATTRS ||
        (*env)->GetArrayLength(env, coords) < PV_BASE + PV_MAX * PV_COORDS) return 0;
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
    int32_t tint = v[LK_ICON] ?: colors[LK_ICON - LK_INK];
    preview_paint(&plan, n, v[LK_ICON_MODE], tint);
    if (plan.filter && plan.filter != previous_filter) {
        jfloat values[PV_MATRIX];
        material_filter(values, v[LK_ICON_MODE], tint);
        (*env)->SetFloatArrayRegion(env, matrix, 0, PV_MATRIX, values);
    }
    jint commands[PV_META + PV_MAX * PV_ATTRS];
    jfloat geometry[PV_BASE + PV_MAX * PV_COORDS];
    __builtin_memcpy(commands, &plan, (PV_META + n * PV_ATTRS) * sizeof(jint));
    __builtin_memcpy(geometry, (const char *)&plan + offsetof(struct preview_scene, sky_top),
                     (PV_BASE + n * PV_COORDS) * sizeof(jfloat));
    (*env)->SetIntArrayRegion(env, attrs, 0, PV_META + n * PV_ATTRS, commands);
    (*env)->SetFloatArrayRegion(env, coords, 0, PV_BASE + n * PV_COORDS, geometry);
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

// Welcome gets the guide, localized-copy keys, picker geometry and tap
// destinations together once. Changing slides never rebinds the locales.
JNIEXPORT jstring JNICALL Java_org_glassyass_launcher_Welcome_initialize(JNIEnv *env, jclass,
        jintArray guide, jintArray plan, jboolean home, jboolean only_language, jfloat density) {
    enum { GUIDE_SIZE = SET_GUIDE_PAGES * SET_GUIDE_BOUND };
    if (!guide || !plan || (*env)->GetArrayLength(env, guide) < GUIDE_SIZE ||
        (*env)->GetArrayLength(env, plan) < W_WORDS) return nullptr;
    struct setting_guide_page pages[SET_GUIDE_PAGES];
    jint rows[GUIDE_SIZE], data[W_WORDS];
    char copy[W_COPY_BYTES];
    if (!preview_welcome_copy(copy, sizeof copy)) return nullptr;
    setting_guide(pages, home, GUIDE_WALLPAPER, GUIDE_ICON_SIZE);
    setting_guide_bindings(rows, pages);
    preview_welcome_plan(data, density, only_language);
    (*env)->SetIntArrayRegion(env, guide, 0, GUIDE_SIZE, rows);
    (*env)->SetIntArrayRegion(env, plan, 0, W_WORDS, data);
    return (*env)->NewStringUTF(env, copy);
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_Welcome_planSizes(JNIEnv *env, jclass,
        jintArray out, jint edge, jint pitch, jfloat density, jboolean compact, jint font, jboolean labels) {
    if (!out || (*env)->GetArrayLength(env, out) < W_SIZE_WORDS) return;
    jint sizes[W_SIZE_WORDS];
    preview_welcome_sizes(sizes, edge, pitch, density, compact, font, labels);
    (*env)->SetIntArrayRegion(env, out, 0, W_SIZE_WORDS, sizes);
}
