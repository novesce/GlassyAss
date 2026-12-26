// SPDX-License-Identifier: GPL-3.0-only
#include "desk.h"
#include <jni.h>

#define API(f) Java_org_glassyass_launcher_HomeOrder_##f

JNIEXPORT jint JNICALL API(plan)(JNIEnv *env, jclass, jintArray batch, jintArray saved,
        jboolean preload, jboolean add, jboolean has_order, jintArray pins) {
    if (!batch || !saved) return -1;
    int words = (*env)->GetArrayLength(env, batch);
    int length = (*env)->GetArrayLength(env, saved);
    jint result[DESK_BIND_WORDS] = {};
    if (pins) {
        if ((*env)->GetArrayLength(env, pins) < DESK_BIND_WORDS) return -1;
        (*env)->GetIntArrayRegion(env, pins, 0, 1, result);
    }
    jint *order = length ? (*env)->GetIntArrayElements(env, saved, nullptr) : nullptr;
    if (length && !order) return -1;
    jint *data = words ? (*env)->GetIntArrayElements(env, batch, nullptr) : nullptr;
    int size = desk_bind(data, words, order, length, preload, add, has_order, result);
    if (pins && size >= 0) result[DESK_HIDE_COUNT] = desk_hidden(data, words / 3);
    if (data) (*env)->ReleaseIntArrayElements(env, batch, data, size < 0 ? JNI_ABORT : 0);
    if (order) (*env)->ReleaseIntArrayElements(env, saved, order, JNI_ABORT);
    if (pins && size >= 0) (*env)->SetIntArrayRegion(env, pins, 0, DESK_BIND_WORDS, result);
    return size;
}

JNIEXPORT jint JNICALL API(drop)(JNIEnv *env, jclass, jint action, jint count, jint dock,
        jboolean arrange, jint from, jint to, jint from_members, jint to_members, jintArray result) {
    if (!result || (*env)->GetArrayLength(env, result) < DESK_WORDS) return DESK_IGNORE;
    jint edit[DESK_WORDS] = {};
    int kind = desk_drop(action, count, dock, arrange, from, to, from_members, to_members, edit);
    if (kind) (*env)->SetIntArrayRegion(env, result, 0, DESK_WORDS, edit);
    return kind;
}
