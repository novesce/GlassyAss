// SPDX-License-Identifier: GPL-3.0-only
#include "control_settings.h"
#include <jni.h>
#include <string.h>

JNIEXPORT void JNICALL Java_org_glassyass_launcher_ControlSettings_options(
        JNIEnv *env, jclass, jintArray out, jfloat density, jint width) {
    if (!out || (*env)->GetArrayLength(env, out) < 17) return;
    struct control_options metrics = control_options(density, width);
    jint words[17];
    static_assert(sizeof words == sizeof metrics);
    memcpy(words, &metrics, sizeof words);
    (*env)->SetIntArrayRegion(env, out, 0, 17, words);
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
        JNIEnv *env, jclass, jobject rows, jint count, jfloat density, jboolean dark) {
    if (!rows || count <= 0 ||
        (*env)->GetDirectBufferCapacity(env,rows) < (jlong)count*(jlong)sizeof(struct control_slide)) return;
    void *data = (*env)->GetDirectBufferAddress(env,rows);
    if (data) control_slides(data,count,density,dark);
}
