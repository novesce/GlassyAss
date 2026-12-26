// SPDX-License-Identifier: GPL-3.0-only
#include "control_settings.h"
#include <jni.h>

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_ControlSettings_setupStep(
        JNIEnv *, jclass, jint event, jboolean enable, jboolean enabled,
        jboolean wanted, jboolean granted) {
    return control_setup(event, enable, enabled, wanted, granted);
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_ControlSettings_switchFrame(
        JNIEnv *env, jclass, jobject out, jint width, jint height, jfloat density,
        jboolean dark, jboolean rtl, jfloat start, jboolean on, jfloat fraction) {
    struct control_switch f = control_switch_frame(width, height, density, dark, rtl, start, on, fraction);
    if ((*env)->GetDirectBufferCapacity(env,out) != 5 * sizeof(jfloat)) return 0;
    jfloat *values = (*env)->GetDirectBufferAddress(env,out);
    if (!values) return 0;
    values[0] = f.progress;
    values[1] = f.left;
    values[2] = f.top;
    values[3] = f.right;
    values[4] = f.bottom;
    return (jint)f.track;
}
