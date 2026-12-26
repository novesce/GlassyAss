// SPDX-License-Identifier: GPL-3.0-only
#include "custom.h"
#include "look.h"
#include <jni.h>

#define PICKER(f) Java_org_glassyass_launcher_ColorPicker_##f

JNIEXPORT jint JNICALL PICKER(parseHex)(JNIEnv *env, jclass, jstring value) {
    if (!value) return 0;
    jsize n = (*env)->GetStringLength(env, value);
    if (n != 6 && n != CUSTOM_HEX) return 0;
    jchar text[CUSTOM_HEX];
    (*env)->GetStringRegion(env, value, 0, n, text);
    return custom_parse(text, n);
}

JNIEXPORT jstring JNICALL PICKER(code)(JNIEnv *env, jclass, jint color) {
    char code[CUSTOM_HEX + 1] = {};
    custom_code(code, color);
    return (*env)->NewStringUTF(env, code);
}

// Fill the accessibility descriptions for a whole palette in one trip.
JNIEXPORT void JNICALL PICKER(descriptions)(JNIEnv *env, jclass, jintArray colors, jobjectArray out) {
    if (!colors || !out) return;
    jsize n = (*env)->GetArrayLength(env, colors);
    if (n != (*env)->GetArrayLength(env, out)) return;
    jint chunk[18];
    for (jsize i = 0; i < n;) {
        int count = n - i > 18 ? 18 : n - i;
        (*env)->GetIntArrayRegion(env, colors, i, count, chunk);
        for (int j = 0; j < count; ++j) {
            jstring label = PICKER(code)(env, NULL, chunk[j]);
            if (!label) return;
            (*env)->SetObjectArrayElement(env, out, i++, label);
            (*env)->DeleteLocalRef(env, label);
            if ((*env)->ExceptionCheck(env)) return;
        }
    }
}

JNIEXPORT jint JNICALL PICKER(planColor)(JNIEnv *env, jclass, jfloatArray hsv, jint channel,
        jint progress, jintArray bars, jfloatArray saturation, jfloatArray brightness) {
    if (!hsv || !bars || !saturation || !brightness || (*env)->GetArrayLength(env, hsv) < 3 ||
        (*env)->GetArrayLength(env, bars) < 3 || (*env)->GetArrayLength(env, saturation) < 3 ||
        (*env)->GetArrayLength(env, brightness) < 3) return 0;
    float values[3];
    (*env)->GetFloatArrayRegion(env, hsv, 0, 3, values);
    struct custom_picker p = custom_picker(values, channel, progress);
    if (channel >= 0) (*env)->SetFloatArrayRegion(env, hsv, 0, 3, p.hsv);
    (*env)->SetIntArrayRegion(env, bars, 0, 3, p.progress);
    if (p.changed & CUSTOM_SAT_RAMP) (*env)->SetFloatArrayRegion(env, saturation, 0, 3, p.saturation);
    if (p.changed & CUSTOM_VALUE_RAMP) (*env)->SetFloatArrayRegion(env, brightness, 0, 3, p.brightness);
    return p.changed;
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_Customize_measureEditor(JNIEnv *env, jclass,
        jintArray out, jint width, jint height, jint insets, jfloat density, jfloat font_scale) {
    if (!out || (*env)->GetArrayLength(env, out) < 3) return;
    struct custom_layout p = custom_layout(width, height, insets, density, font_scale);
    jint data[] = {p.columns, p.pinned, p.height};
    (*env)->SetIntArrayRegion(env, out, 0, 3, data);
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_Customize_planGrid(JNIEnv *env, jclass,
        jintArray out, jint size, jint columns, jint selected, jint sample_base) {
    enum { WORDS = 5 };
    struct custom_cell cells[CUSTOM_CELLS];
    jint data[CUSTOM_CELLS * WORDS];
    static_assert(sizeof cells == sizeof data);
    if (!out || !custom_grid(cells, size, columns, selected, sample_base) ||
        (*env)->GetArrayLength(env, out) < size * WORDS) return;
    __builtin_memcpy(data, cells, size * sizeof *cells);
    (*env)->SetIntArrayRegion(env, out, 0, size * WORDS, data);
}

// Build once when the page changes. Slider motion stays on the existing
// applyDraft transaction and never needs to transfer these descriptors again.
JNIEXPORT void JNICALL Java_org_glassyass_launcher_Customize_planControls(JNIEnv *env, jclass,
        jintArray out, jintArray draft, jint area, jint flags, jint overrides, jint page,
        jint slot, jboolean active, jintArray defaults, jobjectArray labels) {
    enum { PANEL = 4 + 5 * CUSTOM_SLIDERS, WORDS = PANEL + 3 * LK_DIAL, COLORS = LK_DIAL - LK_INK };
    static_assert(sizeof(struct custom_panel) == PANEL * sizeof(jint));
    if (!out || (*env)->GetArrayLength(env, out) < WORDS ||
        !draft || (*env)->GetArrayLength(env, draft) != LK_COUNT ||
        !defaults || (*env)->GetArrayLength(env, defaults) < COLORS ||
        !labels || (*env)->GetArrayLength(env, labels) < LK_DIAL) return;
    LookValues live;
    jint colors[COLORS], data[WORDS] = {};
    (*env)->GetIntArrayRegion(env, draft, 0, LK_COUNT, live);
    (*env)->GetIntArrayRegion(env, defaults, 0, COLORS, colors);
    struct custom_panel p = custom_panel(live, area, flags, overrides);
    __builtin_memcpy(data, &p, sizeof p);
    struct custom_swatch rows[CUSTOM_SWATCHES];
    int count = custom_swatches(rows, live, colors, page, area, flags, slot, active);
    for (int i = 0; i < count; ++i) {
        struct custom_swatch s = rows[i];
        int at = PANEL + 3 * s.key;
        data[at] = s.value;
        data[at + 1] = s.op;
        data[at + 2] = s.reset;
        jstring label = s.automatic ? NULL : PICKER(code)(env, NULL, s.value);
        if (!label && !s.automatic) return;
        (*env)->SetObjectArrayElement(env, labels, s.key, label);
        if (label) (*env)->DeleteLocalRef(env, label);
        if ((*env)->ExceptionCheck(env)) return;
    }
    (*env)->SetIntArrayRegion(env, out, 0, WORDS, data);
}
