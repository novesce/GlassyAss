// SPDX-License-Identifier: GPL-3.0-only
#include "ported.h"
#include "prefsmodel.h"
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
                   p.short_edge, p.compact, p.pin_transition, p.nav_width};
    write_ints(env, out, data, sizeof data / sizeof *data);
}

JNIEXPORT jboolean JNICALL PREVIEW(gridChoices)(JNIEnv *env, jclass, jintArray out, jint shape,
        jint rows, jboolean changed, jint offset) {
    struct prefs_grid g = prefs_grid(shape, rows, changed);
    jint data[5 + PREFS_COLUMNS + PREFS_ROWS] = {
        g.stored_rows, g.effective_columns, g.first, g.last, g.current
    };
    for (int index = 0; index < PREFS_COLUMNS; ++index) data[port_settings_column_index(index)] = g.columns[index];
    for (int row = 0; row < PREFS_ROWS; ++row) data[port_settings_row_index(row)] = g.choices[row];
    write_ints(env, out, data, sizeof data / sizeof *data);
    return port_settings_natural_grid(g.stored_rows, offset);
}

JNIEXPORT jboolean JNICALL PREVIEW(shrinks)(JNIEnv *, jclass, jint initial, jint next) {
    return prefs_shrinks(initial, next);
}

// GlassOptions owns both arrays. Refresh the render variants only on edits,
// so reads from views and render setup need no further JNI calls.
JNIEXPORT jboolean JNICALL GLASS(editOptics)(JNIEnv *env, jclass, jintArray values, jintArray state,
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
    (*env)->SetIntArrayRegion(env, values, 0, PREFS_OPTICS, g.values);
    (*env)->SetIntArrayRegion(env, state, 0, WORDS, data);
    return reset_rims;
}

JNIEXPORT void JNICALL GLASS(planPanel)(JNIEnv *env, jclass, jintArray values, jintArray state,
        jboolean lite, jboolean fine, jboolean pro, jintArray out) {
    if (!values || !state || (*env)->GetArrayLength(env, values) != PREFS_OPTICS ||
        (*env)->GetArrayLength(env, state) < 3) return;
    jint flags[3];
    (*env)->GetIntArrayRegion(env, state, 0, 3, flags);
    struct prefs_glass g = {.preset = flags[0], .enabled = flags[1], .launcher = flags[2]};
    (*env)->GetIntArrayRegion(env, values, 0, PREFS_OPTICS, g.values);
    struct prefs_panel p = prefs_panel(&g, lite, fine, pro);
    jint data[8 + PREFS_TUNING] = {
        p.reset, p.enabled, p.launcher, p.reduced, p.style, p.first, p.second, p.count
    };
    memcpy(data + 8, p.sliders, sizeof p.sliders);
    write_ints(env, out, data, 8 + PREFS_TUNING);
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
