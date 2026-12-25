// SPDX-License-Identifier: GPL-3.0-only
#include "prefsmodel.h"
#include <jni.h>
#include <string.h>

#define HUB(f) Java_org_glassyass_launcher_SettingsHub_##f
#define PREVIEW(f) Java_org_glassyass_launcher_SettingsPreview_##f
#define GLASS(f) Java_org_glassyass_launcher_GlassOptions_##f

static void write_ints(JNIEnv *env, jintArray out, const jint *values, jsize n) {
    if (out && (*env)->GetArrayLength(env, out) >= n)
        (*env)->SetIntArrayRegion(env, out, 0, n, values);
}

JNIEXPORT jboolean JNICALL HUB(resolveMode)(JNIEnv *env, jclass cls, jint mode, jboolean system_dark,
        jint now, jint light, jint night, jintArray theme) {
    (void)cls;
    bool dark = prefs_dark(mode, system_dark, now, light, night);
    if (theme) {
        struct prefs_theme t = prefs_theme(dark);
        jint data[] = {t.ink, t.background, t.fill, t.muted, t.rule, t.fade, t.tint, t.pane, t.stroke,
                       t.selected, t.track_on, t.track_off, t.detail, t.badge, t.preview, t.tabs,
                       t.tab, t.manual_mode};
        write_ints(env, theme, data, sizeof data / sizeof *data);
    }
    return dark;
}

JNIEXPORT jint JNICALL HUB(scheduleTime)(JNIEnv *env, jclass cls, jint hour, jint minute, jint other) {
    (void)env;
    (void)cls;
    return prefs_schedule(hour, minute, other);
}

JNIEXPORT void JNICALL HUB(measurePage)(JNIEnv *env, jclass cls, jintArray out, jint w, jint h,
        jint horizontal, jint vertical, jfloat density, jint pitch, jint smallest_dp, jint width_dp) {
    (void)cls;
    struct prefs_layout p = prefs_layout(w, h, horizontal, vertical, density, pitch, smallest_dp, width_dp);
    jint data[] = {p.margin, p.function_width, p.preview_width, p.preview_height, p.pitch,
                   p.short_edge, p.compact, p.pin_transition, p.nav_width};
    write_ints(env, out, data, sizeof data / sizeof *data);
}

JNIEXPORT void JNICALL PREVIEW(gridChoices)(JNIEnv *env, jclass cls, jintArray out, jint shape,
        jint rows, jboolean changed) {
    (void)cls;
    struct prefs_grid g = prefs_grid(shape, rows, changed);
    jint data[5 + PREFS_COLUMNS + PREFS_ROWS] = {
        g.stored_rows, g.effective_columns, g.first, g.last, g.current
    };
    memcpy(data + 5, g.columns, sizeof g.columns);
    memcpy(data + 5 + PREFS_COLUMNS, g.choices, sizeof g.choices);
    write_ints(env, out, data, sizeof data / sizeof *data);
}

JNIEXPORT jboolean JNICALL PREVIEW(shrinks)(JNIEnv *env, jclass cls, jint initial, jint next) {
    (void)env;
    (void)cls;
    return prefs_shrinks(initial, next);
}

// GlassOptions owns both arrays. Refresh the render variants only on edits,
// so reads from views and render setup need no further JNI calls.
JNIEXPORT jboolean JNICALL GLASS(editOptics)(JNIEnv *env, jclass cls, jintArray values, jintArray state,
        jint action, jint key, jint value) {
    (void)cls;
    enum { FLAGS = 6, WORDS = FLAGS + 2 * PREFS_OPTICS };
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
    (*env)->SetIntArrayRegion(env, values, 0, PREFS_OPTICS, g.values);
    (*env)->SetIntArrayRegion(env, state, 0, WORDS, data);
    return reset_rims;
}
