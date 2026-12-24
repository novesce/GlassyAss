// SPDX-License-Identifier: GPL-3.0-only
#include "desk.h"
#include <jni.h>

#define API(f) Java_org_glassyass_launcher_HomeOrder_##f

JNIEXPORT jint JNICALL API(plan)(JNIEnv *env, jclass cls, jintArray batch, jintArray saved,
                                jboolean preload, jboolean add, jboolean has_order) {
    (void)cls;
    if (!batch || !saved) return -1;
    int words = (*env)->GetArrayLength(env, batch);
    int length = (*env)->GetArrayLength(env, saved);
    if (!words) return 0;
    jint *order = length ? (*env)->GetIntArrayElements(env, saved, NULL) : NULL;
    if (length && !order) return -1;
    jint *data = (*env)->GetIntArrayElements(env, batch, NULL);
    int size = desk_plan(data, words, order, length, preload, add, has_order);
    if (data) (*env)->ReleaseIntArrayElements(env, batch, data, size < 0 ? JNI_ABORT : 0);
    if (order) (*env)->ReleaseIntArrayElements(env, saved, order, JNI_ABORT);
    return size;
}

JNIEXPORT jint JNICALL API(drop)(JNIEnv *env, jclass cls, jint action, jint count, jint dock,
        jboolean arrange, jint from, jint to, jint from_members, jint to_members, jintArray result) {
    (void)cls;
    if (!result || (*env)->GetArrayLength(env, result) < DESK_WORDS) return DESK_IGNORE;
    jint edit[DESK_WORDS] = {0};
    int kind = desk_drop(action, count, dock, arrange, from, to, from_members, to_members, edit);
    if (kind) (*env)->SetIntArrayRegion(env, result, 0, DESK_WORDS, edit);
    return kind;
}
