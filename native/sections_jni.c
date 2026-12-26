// SPDX-License-Identifier: GPL-3.0-only
#include "sections.h"
#include <jni.h>

#define SHELF(f) Java_org_glassyass_launcher_LibraryShelf_##f

JNIEXPORT void JNICALL SHELF(measureRail)(JNIEnv *env, jclass, jfloatArray out, jint count,
        jint available, jint full, jint pitch, jint inset) {
    struct sections_rail rail = sections_measure(count, available, full, pitch, inset);
    jfloat values[] = {rail.step, rail.origin};
    (*env)->SetFloatArrayRegion(env, out, 0, 2, values);
}

JNIEXPORT jint JNICALL SHELF(touchRail)(JNIEnv *, jclass, jint action, jfloat y,
        jfloat step, jint count, jint last, jint ascent, jint pitch) {
    return sections_touch(action, y, step, count, last, ascent, pitch);
}

JNIEXPORT jint JNICALL SHELF(jumpRail)(JNIEnv *env, jclass, jintArray positions,
        jint current, jboolean forward) {
    if (!positions) return -1;
    jsize count = (*env)->GetArrayLength(env, positions);
    if (!count) return -1;
    jint *data = (*env)->GetIntArrayElements(env, positions, nullptr);
    if (!data) return -1;
    int row = sections_jump(data, count, current, forward);
    (*env)->ReleaseIntArrayElements(env, positions, data, JNI_ABORT);
    return row;
}
