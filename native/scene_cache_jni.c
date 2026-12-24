// SPDX-License-Identifier: GPL-3.0-only
#include "scene_cache.h"
#include <android/bitmap.h>
#include <jni.h>

JNIEXPORT jboolean JNICALL Java_org_glassyass_launcher_Home_sceneHint(
    JNIEnv *env, jclass cls, jstring directory, jintArray key, jintArray size) {
    (void)cls;
    if (!directory || !key || !size || (*env)->GetArrayLength(env, size) != 3) return JNI_FALSE;
    jsize count = (*env)->GetArrayLength(env, key);
    if (count < 1 || (size_t)count > SCENE_CACHE_KEYS) return JNI_FALSE;
    const char *dir = (*env)->GetStringUTFChars(env, directory, NULL);
    if (!dir) return JNI_FALSE;
    jint words[SCENE_CACHE_KEYS], dimensions[3];
    bool ok = scene_hint(dir, words, (size_t)count, dimensions);
    (*env)->ReleaseStringUTFChars(env, directory, dir);
    if (ok) {
        (*env)->SetIntArrayRegion(env, key, 0, count, words);
        if (!(*env)->ExceptionCheck(env))
            (*env)->SetIntArrayRegion(env, size, 0, 3, dimensions);
    }
    return ok;
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_Surface_sharedRows(
    JNIEnv *env, jclass cls, jobject bg, jobject glass) {
    (void)cls;
    AndroidBitmapInfo a, b;
    if (!bg || !glass || (*env)->IsSameObject(env, bg, glass) ||
        AndroidBitmap_getInfo(env, bg, &a) || AndroidBitmap_getInfo(env, glass, &b) ||
        a.format != ANDROID_BITMAP_FORMAT_RGBA_8888 || b.format != a.format)
        return 0;
    struct scene_plane x = {NULL, a.width, a.height, a.stride, (size_t)a.stride * a.height};
    struct scene_plane y = {NULL, b.width, b.height, b.stride, (size_t)b.stride * b.height};
    unsigned rows = 0;
    if (!AndroidBitmap_lockPixels(env, bg, &x.pixels)) {
        if (!AndroidBitmap_lockPixels(env, glass, &y.pixels)) {
            rows = scene_shared_rows(x, y);
            AndroidBitmap_unlockPixels(env, glass);
        }
        AndroidBitmap_unlockPixels(env, bg);
    }
    return (jint)rows;
}

JNIEXPORT jboolean JNICALL Java_org_glassyass_launcher_Home_sceneCache(
    JNIEnv *env, jclass cls, jstring directory, jintArray key, jobject bg, jobject glass, jboolean store) {
    (void)cls;
    if (!directory || !key || !bg || !glass || (*env)->IsSameObject(env, bg, glass))
        return JNI_FALSE;
    jsize count = (*env)->GetArrayLength(env, key);
    if (count < 1 || (size_t)count > SCENE_CACHE_KEYS)
        return JNI_FALSE;
    jint words[SCENE_CACHE_KEYS];
    (*env)->GetIntArrayRegion(env, key, 0, count, words);
    if ((*env)->ExceptionCheck(env))
        return JNI_FALSE;
    AndroidBitmapInfo a, b;
    if (AndroidBitmap_getInfo(env, bg, &a) || AndroidBitmap_getInfo(env, glass, &b) ||
        a.format != ANDROID_BITMAP_FORMAT_RGBA_8888 || b.format != a.format ||
        !a.width || !a.height || (uint64_t)a.width * a.height > SCENE_CACHE_PIXELS ||
        a.width != b.width || b.height > a.height || !b.height || a.stride != a.width * 4u || b.stride != a.stride)
        return JNI_FALSE;
    const char *dir = (*env)->GetStringUTFChars(env, directory, NULL);
    if (!dir)
        return JNI_FALSE;
    struct scene_plane first = {NULL, a.width, a.height, a.stride, (size_t)a.stride * a.height};
    struct scene_plane second = {NULL, b.width, b.height, b.stride, (size_t)b.stride * b.height};
    bool ok = false;
    if (!AndroidBitmap_lockPixels(env, bg, &first.pixels)) {
        if (!AndroidBitmap_lockPixels(env, glass, &second.pixels)) {
            ok = scene_cache(dir, words, (size_t)count, first, second, store);
            AndroidBitmap_unlockPixels(env, glass);
        }
        AndroidBitmap_unlockPixels(env, bg);
    }
    (*env)->ReleaseStringUTFChars(env, directory, dir);
    return ok;
}
