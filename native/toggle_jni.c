// SPDX-License-Identifier: GPL-3.0-only
#include "toggle.h"
#include <jni.h>

#define API(f) Java_org_glassyass_launcher_LockIndicator_##f

JNIEXPORT jint JNICALL API(configure)(JNIEnv *env, jclass cls, jintArray light, jintArray dark) {
    (void)cls;
    jint colors[TOGGLE_COLORS];
    toggle_track(false, colors);
    (*env)->SetIntArrayRegion(env, light, 0, TOGGLE_COLORS, colors);
    if ((*env)->ExceptionCheck(env)) return 0;
    toggle_track(true, colors);
    (*env)->SetIntArrayRegion(env, dark, 0, TOGGLE_COLORS, colors);
    return TOGGLE_DURATION_MS;
}

JNIEXPORT jint JNICALL API(sample)(JNIEnv *env, jclass cls, jdoubleArray frame,
        jfloat start, jdouble velocity, jboolean on, jfloat fraction) {
    (void)cls;
    struct toggle_frame f = toggle_sample(start, velocity, on, fraction);
    jdouble values[] = {f.position, f.velocity, f.knob};
    (*env)->SetDoubleArrayRegion(env, frame, 0, 3, values);
    return f.index;
}
