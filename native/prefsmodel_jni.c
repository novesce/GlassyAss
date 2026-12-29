// SPDX-License-Identifier: GPL-3.0-only
#include "ported.h"
#include "prefsmodel.h"
#include "setting_plan.h"
#include "look.h"
#include <jni.h>
#include <string.h>

#define HUB(f) Java_org_glassyass_launcher_SettingsHub_##f
#define PREVIEW(f) Java_org_glassyass_launcher_SettingsPreview_##f
#define GLASS(f) Java_org_glassyass_launcher_GlassOptions_##f

static void write_ints(JNIEnv *env, jintArray out, const jint *values, jsize n) {
    if (out && (*env)->GetArrayLength(env, out) >= n)
        (*env)->SetIntArrayRegion(env, out, 0, n, values);
}

static jboolean resolve(JNIEnv *env, jint mode, jboolean system_dark, jint now, jint light, jint night,
                        jintArray theme, jintArray look) {
    bool dark = prefs_dark(mode, system_dark, now, light, night);
    if (theme) {
        struct prefs_theme t = prefs_theme(dark);
        if (look && (*env)->GetArrayLength(env, look) == LK_COUNT) {
            jint header[LK_OFFSET];
            (*env)->GetIntArrayRegion(env, look, 0, LK_OFFSET, header);
            look_theme(&t, header);
        }
        jint data[] = {t.ink, t.background, t.fill, t.muted, t.rule, t.fade, t.tint, t.pane, t.stroke,
                       t.selected, t.track_on, t.track_off, t.detail, t.badge, t.preview, t.tabs,
                       t.tab, t.manual_mode, t.preview_ink};
        write_ints(env, theme, data, (*env)->GetArrayLength(env, theme) >= 19 ? 19 : 18);
    }
    return dark;
}

JNIEXPORT jboolean JNICALL HUB(resolveMode)(JNIEnv *env, jclass, jint mode, jboolean system_dark,
        jint now, jint light, jint night, jintArray theme) {
    return resolve(env, mode, system_dark, now, light, night, theme, NULL);
}

JNIEXPORT jboolean JNICALL HUB(resolvePalette)(JNIEnv *env, jclass, jint mode, jboolean system_dark,
        jint now, jint light, jint night, jintArray theme, jintArray look) {
    return resolve(env, mode, system_dark, now, light, night, theme, look);
}

JNIEXPORT jint JNICALL HUB(scheduleTime)(JNIEnv *, jclass, jint hour, jint minute, jint other) {
    return prefs_schedule(hour, minute, other);
}

JNIEXPORT void JNICALL HUB(measurePage)(JNIEnv *env, jclass, jintArray out, jint w, jint h,
        jint horizontal, jint vertical, jfloat density, jint pitch, jint smallest_dp, jint width_dp) {
    struct prefs_layout p = prefs_layout(w, h, horizontal, vertical, density, pitch, smallest_dp, width_dp);
    jint data[] = {p.margin, p.function_width, p.preview_width, p.preview_height, p.pitch,
                   p.short_edge, p.compact, p.pin_transition, p.nav_width, p.sidebar};
    write_ints(env, out, data, sizeof data / sizeof *data);
}

// Reuse the exact workspace renderer from bridge.c. A column change resets
// the limit, so only opening with a smaller saved row count needs two passes.
JNIEXPORT jint JNICALL PREVIEW(grid)(JNIEnv *, jclass, jintArray, jfloat, jfloatArray);

JNIEXPORT jint JNICALL PREVIEW(editGrid)(JNIEnv *env, jclass cls, jintArray profile, jfloat density,
        jfloatArray rects, jint width, jint height, jintArray tabs, jint action, jint rows, jint initial) {
    if (!profile || (*env)->GetArrayLength(env, profile) != 41 || !rects) return 0;
    jint limit = action == PREFS_ADJUST ? rows : 0;
    (*env)->SetIntArrayRegion(env, profile, 28, 1, &limit);
    jint shape = PREVIEW(grid)(env, cls, profile, density, rects);
    if (action != PREFS_ADJUST) {
        jint data[PREFS_TABS];
        bool limited = prefs_grid_tabs(data, shape, rows, action);
        write_ints(env, tabs, data, 5 + PREFS_COLUMNS + data[3] - data[2] + 1);
        (*env)->SetIntArrayRegion(env, profile, 28, 1, data);
        if (limited) shape = PREVIEW(grid)(env, cls, profile, density, rects);
    }
    int words = port_style_grid_words(shape);
    if (words && port_style_grid_measured(width, height)) {
        jfloat *r = (*env)->GetPrimitiveArrayCritical(env, rects, NULL);
        if (!r) return 0;
        setting_project(r, words, width, height);
        (*env)->ReleasePrimitiveArrayCritical(env, rects, r, 0);
    }
    return prefs_grid_result(shape, initial);
}

// GlassOptions owns both arrays. Refresh the render variants only on edits,
// so reads from views and render setup need no further JNI calls.
JNIEXPORT jint JNICALL GLASS(editOptics)(JNIEnv *env, jclass, jintArray values, jintArray state,
        jint action, jint key, jint value) {
    enum { FLAGS = 6, WORDS = FLAGS + 3 * PREFS_OPTICS };
    if (!values || !state || (*env)->GetArrayLength(env, values) != PREFS_OPTICS ||
            (*env)->GetArrayLength(env, state) != WORDS)
        return false;
    jint data[WORDS];
    (*env)->GetIntArrayRegion(env, state, 0, 3, data);
    struct prefs_glass g = {.preset = data[0], .enabled = data[1], .launcher = data[2]};
    (*env)->GetIntArrayRegion(env, values, 0, PREFS_OPTICS, g.values);
    bool reset_rims = prefs_edit(&g, action, key, value);
    struct prefs_material m = prefs_material(&g);
    data[0] = g.preset;
    data[1] = g.enabled;
    data[2] = g.launcher;
    data[3] = m.launcher;
    data[4] = m.controls;
    data[5] = m.rims;
    memcpy(data + FLAGS, m.blurred, sizeof m.blurred);
    memcpy(data + FLAGS + PREFS_OPTICS, m.sharp, sizeof m.sharp);
    memcpy(data + FLAGS + 2 * PREFS_OPTICS, m.folder, sizeof m.folder);
    // Sliders modify one persisted value. Switches only affect the state
    // packet, so neither path needs to copy the complete tuning array back.
    if (action == PREFS_SLIDER && key > 0 && key < PREFS_OPTICS-1)
        (*env)->SetIntArrayRegion(env, values, key, 1, g.values + key);
    else if (action == PREFS_REDUCE)
        (*env)->SetIntArrayRegion(env, values, PREFS_OPTICS-1, 1, g.values + PREFS_OPTICS-1);
    else if (action == PREFS_RECIPE || action == PREFS_STYLE || action == PREFS_GUIDE_STYLE)
        (*env)->SetIntArrayRegion(env, values, 0, PREFS_OPTICS, g.values);
    (*env)->SetIntArrayRegion(env, state, 0, WORDS, data);
    return prefs_binding(&g, &m, reset_rims);
}

JNIEXPORT jstring JNICALL GLASS(seed)(JNIEnv *env, jclass, jintArray values, jintArray layout,
        jfloat density) {
    jint defaults[PREFS_OPTICS], editor[PREFS_EDITOR_WORDS];
    const char *labels = prefs_editor(defaults, editor, density);
    write_ints(env, values, defaults, PREFS_OPTICS);
    write_ints(env, layout, editor, PREFS_EDITOR_WORDS);
    return (*env)->NewStringUTF(env,labels);
}

JNIEXPORT jstring JNICALL GLASS(planPanel)(JNIEnv *env, jclass, jint preset, jboolean enabled,
        jboolean launcher, jint style, jint reduced, jint mode, jboolean automatic,
        jboolean fine, jboolean pro, jintArray out) {
    struct prefs_glass g = {.preset=preset, .enabled=enabled, .launcher=launcher,
                            .values={[0]=style,[18]=reduced}};
    jint rows[PREFS_ROW_WORDS];
    int n = prefs_rows(rows, &g, mode, fine, pro);
    rows[0] = n;
    write_ints(env, out, rows, n);
    char detail[PREFS_EXPLANATION];
    prefs_explanation(detail,mode,automatic);
    return (*env)->NewStringUTF(env,detail);
}

JNIEXPORT void JNICALL PREVIEW(planCard)(JNIEnv *env, jclass, jboolean style, jboolean first,
        jintArray sky, jintArray colors, jfloatArray icons) {
    struct prefs_card card = prefs_card(style, first);
    jint data[PREFS_SWATCHES + 2] = {card.dock, card.stroke};
    memcpy(data + 2, card.colors, sizeof card.colors);
    jint stops[] = {card.sky[0], card.sky[1], card.sky[2]};
    write_ints(env, sky, stops, port_settings_card_stops(style));
    write_ints(env, colors, data, PREFS_SWATCHES + 2);
    if (icons && (*env)->GetArrayLength(env, icons) >= PREFS_DOCK * 5)
        (*env)->SetFloatArrayRegion(env, icons, 0, PREFS_DOCK * 5, card.icons);
}
