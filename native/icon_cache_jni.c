// SPDX-License-Identifier: GPL-3.0-only
#include "icon_cache.h"
#include <android/bitmap.h>
#include <jni.h>

#define API(name) Java_org_glassyass_launcher_IconCache_##name

JNIEXPORT jlong JNICALL API(open)(JNIEnv *env, jclass cls, jstring directory, jint edge, jlong context) {
    (void)cls;
    if (!directory)
        return 0;
    const char *path = (*env)->GetStringUTFChars(env, directory, NULL);
    if (!path)
        return 0;
    struct icon_cache *cache = icon_cache_open(path, edge, (uint64_t)context);
    (*env)->ReleaseStringUTFChars(env, directory, path);
    return (jlong)(intptr_t)cache;
}

JNIEXPORT jboolean JNICALL API(transfer)(JNIEnv *env, jclass cls, jlong handle, jlong activity,
                                         jlong revision, jboolean shortcut, jobject image, jboolean put) {
    (void)cls;
    struct icon_cache *cache = (struct icon_cache *)(intptr_t)handle;
    unsigned edge = icon_cache_edge(cache);
    AndroidBitmapInfo info;
    void *pixels;
    if (!edge || !image || AndroidBitmap_getInfo(env, image, &info) ||
        info.width != edge || info.height != edge || info.format != ANDROID_BITMAP_FORMAT_RGBA_8888 ||
        info.stride < edge * 4 || AndroidBitmap_lockPixels(env, image, &pixels))
        return JNI_FALSE;
    struct icon_key key = icon_cache_key((uint64_t)activity, (uint64_t)revision, shortcut);
    bool ok = put ? icon_cache_put(cache, key, pixels, info.stride)
                  : icon_cache_get(cache, key, pixels, info.stride);
    return AndroidBitmap_unlockPixels(env, image) == 0 && ok;
}

JNIEXPORT void JNICALL API(finish)(JNIEnv *env, jclass cls, jlong handle) {
    (void)env;
    (void)cls;
    icon_cache_close((struct icon_cache *)(intptr_t)handle);
}
