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

JNIEXPORT jlong JNICALL PICKER(planColor)(JNIEnv *env, jclass, jfloatArray hsv, jint channel,
        jint progress, jfloatArray saturation, jfloatArray brightness) {
    if (!hsv || !saturation || !brightness || (*env)->GetArrayLength(env, hsv) < 3 ||
        (*env)->GetArrayLength(env, saturation) < 3 ||
        (*env)->GetArrayLength(env, brightness) < 3) return 0;
    float values[3];
    (*env)->GetFloatArrayRegion(env, hsv, 0, 3, values);
    struct custom_picker p = custom_picker(values, channel, progress);
    if (channel >= 0) (*env)->SetFloatArrayRegion(env, hsv, 0, 3, p.hsv);
    if (p.changed & CUSTOM_SAT_RAMP) (*env)->SetFloatArrayRegion(env, saturation, 0, 3, p.saturation);
    if (p.changed & CUSTOM_VALUE_RAMP) (*env)->SetFloatArrayRegion(env, brightness, 0, 3, p.brightness);
    return custom_picker_updates(&p);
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
    jint data[CUSTOM_CELLS * CUSTOM_CELL_WORDS];
    if (!out || !custom_grid(data, size, columns, selected, sample_base) ||
        (*env)->GetArrayLength(env, out) < size * CUSTOM_CELL_WORDS) return;
    (*env)->SetIntArrayRegion(env, out, 0, size * CUSTOM_CELL_WORDS, data);
}

// Build once when the page changes. Slider motion stays on the existing
// applyDraft transaction and never needs to transfer these descriptors again.
JNIEXPORT jint JNICALL Java_org_glassyass_launcher_Customize_planControls(JNIEnv *env, jclass,
        jintArray out, jintArray draft, jint area, jint flags, jint overrides, jint page,
        jint slot, jboolean active, jintArray defaults, jobjectArray labels, jint columns) {
    enum { COLORS = LK_DIAL - LK_INK };
    if (!out || (*env)->GetArrayLength(env, out) < CUSTOM_PAGE_WORDS ||
        !draft || (*env)->GetArrayLength(env, draft) != LK_COUNT || (unsigned)area >= LK_AREAS ||
        !defaults || (*env)->GetArrayLength(env, defaults) < COLORS ||
        !labels || (*env)->GetArrayLength(env, labels) < LK_DIAL) return 0;
    LookValues live;
    jint colors[COLORS], data[CUSTOM_PAGE_WORDS];
    (*env)->GetIntArrayRegion(env, draft, 0, page == LK_MOTION ? LK_OFFSET : LK_COUNT, live);
    struct custom_panel p = {};
    struct custom_swatch rows[CUSTOM_SWATCHES];
    int count = 0, first;
    if (page != LK_MOTION) {
        (*env)->GetIntArrayRegion(env, defaults, 0, COLORS, colors);
        p = custom_panel(live, area, flags, overrides);
        count = custom_swatches(rows, live, colors, page, area, flags, slot, active);
    }
    int words = custom_page(data, live, &p, rows, count, page, columns, flags, slot, active, &first);
    if (!words) return 0;
    for (int i = 0; i < count; ++i) {
        struct custom_swatch s = rows[i];
        jstring label = s.automatic ? NULL : PICKER(code)(env, NULL, s.value);
        if (!label && !s.automatic) return 0;
        (*env)->SetObjectArrayElement(env, labels, s.key, label);
        if (label) (*env)->DeleteLocalRef(env, label);
        if ((*env)->ExceptionCheck(env)) return 0;
    }
    (*env)->SetIntArrayRegion(env, out, 0, words, data);
    return first;
}
