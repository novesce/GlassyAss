// SPDX-License-Identifier: GPL-3.0-only
#include "sections.h"
#include <jni.h>

#define CATALOG(f) Java_org_glassyass_launcher_Catalog_##f
#define SHELF(f) Java_org_glassyass_launcher_LibraryShelf_##f

JNIEXPORT jboolean JNICALL CATALOG(prepareSections)(JNIEnv *env, jclass cls, jintArray rows) {
    (void)cls;
    if (!rows) return JNI_FALSE;
    jsize words = (*env)->GetArrayLength(env, rows);
    jint *data = (*env)->GetIntArrayElements(env, rows, NULL);
    if (!data) return JNI_FALSE;
    bool ok = sections_prepare(data, words);
    (*env)->ReleaseIntArrayElements(env, rows, data, ok ? 0 : JNI_ABORT);
    return ok;
}

JNIEXPORT jboolean JNICALL CATALOG(buildSections)(JNIEnv *env, jclass cls, jintArray batch,
        jint n, jint m, jint mode, jint target, jboolean hidden, jint suggestions) {
    (void)cls;
    if (!batch) return JNI_FALSE;
    jsize words = (*env)->GetArrayLength(env, batch);
    jint *data = (*env)->GetIntArrayElements(env, batch, NULL);
    if (!data) return JNI_FALSE;
    bool ok = sections_build(data, words, n, m, mode, target, hidden, suggestions);
    (*env)->ReleaseIntArrayElements(env, batch, data, ok ? 0 : JNI_ABORT);
    return ok;
}

JNIEXPORT void JNICALL SHELF(measureRail)(JNIEnv *env, jclass cls, jfloatArray out, jint count,
        jint available, jint full, jint pitch, jint inset) {
    (void)cls;
    struct sections_rail rail = sections_measure(count, available, full, pitch, inset);
    jfloat values[] = {rail.step, rail.origin};
    (*env)->SetFloatArrayRegion(env, out, 0, 2, values);
}

JNIEXPORT jint JNICALL SHELF(touchRail)(JNIEnv *env, jclass cls, jint action, jfloat y,
        jfloat step, jint count, jint last, jint ascent, jint pitch) {
    (void)env;
    (void)cls;
    return sections_touch(action, y, step, count, last, ascent, pitch);
}

JNIEXPORT jint JNICALL SHELF(jumpRail)(JNIEnv *env, jclass cls, jintArray positions,
        jint current, jboolean forward) {
    (void)cls;
    if (!positions) return -1;
    jsize count = (*env)->GetArrayLength(env, positions);
    if (!count) return -1;
    jint *data = (*env)->GetIntArrayElements(env, positions, NULL);
    if (!data) return -1;
    int row = sections_jump(data, count, current, forward);
    (*env)->ReleaseIntArrayElements(env, positions, data, JNI_ABORT);
    return row;
}
