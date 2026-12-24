// SPDX-License-Identifier: GPL-3.0-only
#include "calculator.h"
#include <jni.h>

// Each sheet owns its state. Copy it to aligned storage for the duration of a
// tap, without exposing native pointers or requiring a dismissal callback.
JNIEXPORT jbyteArray JNICALL Java_org_glassyass_launcher_Calculator_newState(JNIEnv *env, jclass type) {
    (void)type;
    struct calculator state;
    calculator_reset(&state);
    jbyteArray bytes = (*env)->NewByteArray(env, sizeof state);
    if (bytes)
        (*env)->SetByteArrayRegion(env, bytes, 0, sizeof state, (const jbyte *)&state);
    return bytes;
}

JNIEXPORT jstring JNICALL Java_org_glassyass_launcher_Calculator_press(JNIEnv *env, jclass type,
                                                                      jbyteArray bytes, jchar key) {
    (void)type;
    struct calculator state;
    if (!bytes || (*env)->GetArrayLength(env, bytes) != (jsize)sizeof state)
        return NULL;
    (*env)->GetByteArrayRegion(env, bytes, 0, sizeof state, (jbyte *)&state);
    if ((*env)->ExceptionCheck(env) || !calculator_press(&state, key))
        return NULL;
    jstring display = (*env)->NewStringUTF(env, state.display);
    if (display)
        (*env)->SetByteArrayRegion(env, bytes, 0, sizeof state, (const jbyte *)&state);
    return display;
}
