// SPDX-License-Identifier: GPL-3.0-only
#include "memoryplan.h"
#include "power.h"
#include <android/bitmap.h>
#include <jni.h>

#define API(name) Java_org_glassyass_launcher_IconCache_##name

JNIEXPORT jlong JNICALL API(open)(JNIEnv *env, jclass cls, jstring directory, jint edge, jlong context,
                                  jlong heap) {
    (void)cls;
    if (!directory)
        return 0;
    const char *path = (*env)->GetStringUTFChars(env, directory, NULL);
    if (!path)
        return 0;
    size_t limit = memory_staging(heap > 0 ? (uint64_t)heap : 0, !current_budget().prefetch);
    struct icon_cache *cache = icon_cache_open_bounded(path, edge, (uint64_t)context, limit);
    (*env)->ReleaseStringUTFChars(env, directory, path);
    return (jlong)(intptr_t)cache;
}

static bool lock_icon(JNIEnv *env, jobject image, unsigned edge, AndroidBitmapInfo *info,
                      void **pixels) {
    return edge && image && !AndroidBitmap_getInfo(env, image, info) &&
           info->width == edge && info->height == edge &&
           info->format == ANDROID_BITMAP_FORMAT_RGBA_8888 && info->stride >= edge * 4 &&
           !AndroidBitmap_lockPixels(env, image, pixels);
}

JNIEXPORT jboolean JNICALL API(transfer)(JNIEnv *env, jclass cls, jlong handle, jlong activity,
                                         jlong revision, jboolean shortcut, jobject image, jboolean put) {
    (void)cls;
    struct icon_cache *cache = (struct icon_cache *)(intptr_t)handle;
    unsigned edge = icon_cache_edge(cache);
    AndroidBitmapInfo info;
    void *pixels;
    if (!lock_icon(env, image, edge, &info, &pixels))
        return JNI_FALSE;
    struct icon_key key = icon_cache_key((uint64_t)activity, (uint64_t)revision, shortcut);
    bool ok = put ? icon_cache_put(cache, key, pixels, info.stride)
                  : icon_cache_get(cache, key, pixels, info.stride);
    return AndroidBitmap_unlockPixels(env, image) == 0 && ok;
}

// One bit per activity. Successful reads occupy a dense prefix of images in
// ascending bit order. A miss leaves its destination available for the next
// key, so the cold path can submit a full batch with just one destination.
enum { READ_BATCH = MEMORYPLAN_BATCH };
JNIEXPORT jint JNICALL API(readBatch)(JNIEnv *env, jclass cls, jlong handle, jlongArray keys,
        jint requested, jobjectArray images, jint capacity) {
    (void)cls;
    struct icon_cache *cache = (struct icon_cache *)(intptr_t)handle;
    unsigned edge = icon_cache_edge(cache);
    if (!edge || !keys || !images || requested <= 0 || requested >= (1 << READ_BATCH) ||
        capacity <= 0 || capacity > READ_BATCH ||
        (*env)->GetArrayLength(env, keys) < 2 * READ_BATCH ||
        (*env)->GetArrayLength(env, images) < capacity)
        return 0;
    jlong pairs[2 * READ_BATCH];
    (*env)->GetLongArrayRegion(env, keys, 0, 2 * READ_BATCH, pairs);
    if ((*env)->ExceptionCheck(env)) return 0;

    int hits = 0, next = 0;
    for (int dst = 0; dst < capacity && requested; ++dst) {
        jobject image = (*env)->GetObjectArrayElement(env, images, dst);
        if (!image) break;
        AndroidBitmapInfo info;
        void *pixels;
        if (!lock_icon(env, image, edge, &info, &pixels)) {
            (*env)->DeleteLocalRef(env, image);
            break;
        }
        int found = 0;
        // No JNI array access or second lock while this bitmap is pinned.
        while (requested && !found) {
            int i = next++;
            int bit = 1 << i;
            if (!(requested & bit)) continue;
            requested &= ~bit;
            struct icon_key key = icon_cache_key((uint64_t)pairs[2 * i],
                                                 (uint64_t)pairs[2 * i + 1], false);
            if (icon_cache_get(cache, key, pixels, info.stride)) found = bit;
        }
        int error = AndroidBitmap_unlockPixels(env, image);
        (*env)->DeleteLocalRef(env, image);
        if (error) break;
        hits |= found;
    }
    return hits;
}

JNIEXPORT void JNICALL API(finish)(JNIEnv *env, jclass cls, jlong handle, jboolean commit) {
    (void)env;
    (void)cls;
    struct icon_cache *cache = (struct icon_cache *)(intptr_t)handle;
    if (commit) icon_cache_close(cache);
    else icon_cache_discard(cache);
}
