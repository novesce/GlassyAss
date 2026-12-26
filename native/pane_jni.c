// SPDX-License-Identifier: GPL-3.0-only
#include "pane.h"
#include <jni.h>
#include <string.h>

// The caller selects the blurred, sharp or pre-diffused folder record.
// Copy only that slice. No pointer into the preference array escapes.
JNIEXPORT jboolean JNICALL Java_org_glassyass_launcher_GlassOptions_planPane(
        JNIEnv *env, jclass, jintArray state, jint offset, jintArray result,
        jint width, jint height, jfloat density, jint flags, jint fill, jint minimum) {
    if (!state || !result || offset < 0 ||
        (*env)->GetArrayLength(env, state) - PREFS_OPTICS < offset ||
        (*env)->GetArrayLength(env, result) != PANE_WORDS) return false;
    struct pane_sample sample;
    (*env)->GetIntArrayRegion(env, state, offset, PREFS_OPTICS, sample.optics);
    if (!pane_prepare(&sample, width, height, density, flags, fill, minimum)) return false;
    jint words[PANE_WORDS];
    memcpy(words, &sample, sizeof words);
    (*env)->SetIntArrayRegion(env, result, 0, PANE_WORDS, words);
    return true;
}
