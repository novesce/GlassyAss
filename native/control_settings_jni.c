// SPDX-License-Identifier: GPL-3.0-only
#include "control_settings.h"
#include <jni.h>
#include <string.h>

JNIEXPORT void JNICALL Java_org_glassyass_launcher_ControlSettings_options(
        JNIEnv *env, jclass, jintArray out, jfloat density, jint width, jboolean dark, jint ink) {
    struct control_style style = control_style(density,width,dark,ink);
    jint words[24];
    static_assert(sizeof words == sizeof style);
    memcpy(words, &style, sizeof words);
    (*env)->SetIntArrayRegion(env, out, 0, 24, words);
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_ControlSettings_setupStep(
        JNIEnv *, jclass, jint event, jboolean enable, jboolean enabled,
        jboolean wanted, jboolean granted) {
    return control_setup(event, enable, enabled, wanted, granted);
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_ControlSettings_switchFrame(
        JNIEnv *env, jclass, jobject out, jint width, jint height, jfloat density,
        jboolean dark, jboolean rtl, jfloat start, jboolean on, jfloat fraction) {
    struct control_switch f = control_switch_frame(width, height, density, dark, rtl, start, on, fraction);
    if (!out || (*env)->GetDirectBufferCapacity(env,out) != 5 * sizeof(jfloat)) return 0;
    jfloat *values = (*env)->GetDirectBufferAddress(env,out);
    if (!values || (uintptr_t)values % alignof(jfloat)) return 0;
    values[0] = f.progress;
    values[1] = f.left;
    values[2] = f.top;
    values[3] = f.right;
    values[4] = f.bottom;
    return (jint)f.track;
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_ControlSettings_switchFrames(
        JNIEnv *env, jclass, jintArray rows, jint count, jfloat density, jboolean dark) {
    if (!rows || count <= 0 || count > (*env)->GetArrayLength(env,rows)/CONTROL_SLIDE_WORDS) return;
    jint *data = (*env)->GetPrimitiveArrayCritical(env,rows,nullptr);
    if (!data) return;
    control_switch_rows(data,count,density,dark);
    (*env)->ReleasePrimitiveArrayCritical(env,rows,data,0);
}
