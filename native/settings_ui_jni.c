// SPDX-License-Identifier: GPL-3.0-only
#include "settings_ui.h"
#include "home.h"
#include "look.h"
#include <jni.h>

#define HUB(f) Java_org_glassyass_launcher_SettingsHub_##f

JNIEXPORT jint JNICALL HUB(gridOptions)(JNIEnv *env, jclass, jintArray out, jintArray tabs, jint columns) {
    if (!out || !tabs || (*env)->GetArrayLength(env, tabs) < PREFS_TABS) return 0;
    jint data[PREFS_TABS], choices[UI_GRID_WORDS];
    (*env)->GetIntArrayRegion(env, tabs, 0, PREFS_TABS, data);
    int count = settings_grid_options(choices, data, columns);
    int words = count * UI_TAB_WORDS;
    if (!count || (*env)->GetArrayLength(env, out) < words) return 0;
    (*env)->SetIntArrayRegion(env, out, 0, words, choices);
    return count;
}

JNIEXPORT jint JNICALL HUB(shortcutChanges)(JNIEnv *env, jclass, jbyteArray states, jfloatArray alpha) {
    if (!states || !alpha || (*env)->GetArrayLength(env, alpha) < 2) return 0;
    jsize n = (*env)->GetArrayLength(env, states);
    jbyte *items = (*env)->GetByteArrayElements(env, states, nullptr);
    if (!items) return 0;
    struct setting_bulk b = settings_shortcuts(items, n);
    (*env)->ReleaseByteArrayElements(env, states, items, 0);
    jfloat opacity[] = {b.hide_alpha, b.show_alpha};
    (*env)->SetFloatArrayRegion(env, alpha, 0, 2, opacity);
    return b.hide | (b.show << 1);
}

JNIEXPORT jint JNICALL HUB(sizePreview)(JNIEnv *env, jclass, jintArray out, jint edge, jint pitch,
        jfloat density, jboolean compact, jint progress, jint font, jboolean fixed, jboolean hidden,
        jint saved, jint saved_font, jboolean live, jboolean user, jboolean tracking, jboolean release,
        jint width, jint height, jint displayed, jint displayed_font) {
    if (!out || (*env)->GetArrayLength(env, out) < 4) return 0;
    struct setting_size s = setting_size(progress, saved, live, user, tracking, release);
    struct setting_size t = setting_text_size(font, saved_font, live, user, tracking, release);
    struct cell_metrics m = cell_metrics(edge, pitch, density, compact, s.percent, fixed, hidden);
    float label = look_label_size(m.label, t.percent);
    jint sizes[] = {m.icon, 0, s.percent, t.percent};
    __builtin_memcpy(&sizes[1], &label, sizeof label);
    (*env)->SetIntArrayRegion(env, out, 0, 4, sizes);
    return settings_preview_flags(s, t, m.icon, width, height, hidden, displayed, displayed_font);
}

JNIEXPORT void JNICALL HUB(planDrawing)(JNIEnv *env, jclass, jintArray pixels, jfloatArray shapes,
        jfloat density) {
    if (!pixels || !shapes || (*env)->GetArrayLength(env, pixels) < UI_METRICS ||
        (*env)->GetArrayLength(env, shapes) < UI_ART_WORDS) return;
    jint px[UI_METRICS];
    jfloat art[UI_ART_WORDS];
    settings_drawing(px, art, density);
    (*env)->SetIntArrayRegion(env, pixels, 0, UI_METRICS, px);
    (*env)->SetFloatArrayRegion(env, shapes, 0, UI_ART_WORDS, art);
}

JNIEXPORT void JNICALL HUB(planChecks)(JNIEnv *env, jclass, jfloatArray out, jintArray sizes,
        jfloat density) {
    enum { DIMENSIONS = 2 * SET_EFFECT_COUNT, WORDS = UI_CHECK_ROW * SET_EFFECT_COUNT };
    if (!out || !sizes || (*env)->GetArrayLength(env, out) < WORDS ||
        (*env)->GetArrayLength(env, sizes) < DIMENSIONS) return;
    jint measured[DIMENSIONS];
    jfloat points[WORDS];
    (*env)->GetIntArrayRegion(env, sizes, 0, DIMENSIONS, measured);
    settings_checks(points, measured, density);
    (*env)->SetFloatArrayRegion(env, out, 0, WORDS, points);
}
