// SPDX-License-Identifier: GPL-3.0-only
#include "trace_scope.h"
#include "ported.h"
#include "memoryplan.h"
#include "icon_cache_art.h"
#include "power.h"
#include <android/bitmap.h>
#include <jni.h>

#define API(name) Java_org_glassyass_launcher_IconCache_##name

JNIEXPORT jlong JNICALL API(open)(JNIEnv *env, jclass, jstring directory, jint edge, jlong context,
                                  jlong heap) {
    if (!directory)
        return 0;
    const char *path = (*env)->GetStringUTFChars(env, directory, nullptr);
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

// The scan and its close both run on the same icons executor thread.
// Hold only a reference to Home's finished image. Pixel access is confined
// to copying a strip, never the intervening decodes, file I/O or fsync.
static bool copy_image(void *context, void *source, unsigned edge, void *rgba, size_t stride) {
    JNIEnv *env = context;
    AndroidBitmapInfo info;
    void *pixels;
    if (!lock_icon(env, source, edge, &info, &pixels))
        return false;
    size_t row = edge * 4u;
    if (stride == row && info.stride == row)
        memcpy(rgba, pixels, row * edge);
    else
        for (unsigned y = 0; y < edge; ++y)
            memcpy((uint8_t *)rgba + y * stride, (uint8_t *)pixels + y * info.stride, row);
    return !AndroidBitmap_unlockPixels(env, source);
}

static void release_image(void *context, void *image) {
    JNIEnv *env = context;
    (*env)->DeleteGlobalRef(env, image);
}

JNIEXPORT jboolean JNICALL API(transfer)(JNIEnv *env, jclass, jlong handle, jlong activity,
                                         jlong revision, jboolean shortcut, jobject image, jboolean put) {
    struct icon_cache *cache = (struct icon_cache *)(intptr_t)handle;
    unsigned edge = icon_cache_edge(cache);
    struct icon_key key = icon_cache_key((uint64_t)activity, (uint64_t)revision, shortcut);
    AndroidBitmapInfo info;
    if (put) {
        if (!edge || !image || AndroidBitmap_getInfo(env, image, &info) || info.width != edge ||
            info.height != edge || info.format != ANDROID_BITMAP_FORMAT_RGBA_8888)
            return JNI_FALSE;
        jobject ref = (*env)->NewGlobalRef(env, image);
        if (!ref)
            return JNI_FALSE;
        struct icon_provider provider = {env, copy_image, release_image};
        if (icon_cache_defer(cache, key, ref, provider))
            return JNI_TRUE;
        release_image(env, ref);
        return JNI_FALSE;
    }
    void *pixels;
    if (!lock_icon(env, image, edge, &info, &pixels))
        return JNI_FALSE;
    bool ok = icon_cache_get(cache, key, pixels, info.stride);
    return AndroidBitmap_unlockPixels(env, image) == 0 && ok;
}

// One bit per activity. Successful reads occupy a dense prefix of images in
// ascending bit order. A miss leaves its destination available for the next
// key, so the cold path can submit a full batch with just one destination.
enum { READ_BATCH = MEMORYPLAN_BATCH };
static_assert((int)READ_BATCH == (int)ICON_BATCH);

// Share the exact UTF-16 key builder with standalone writes. Keep hashing
// and directory selection in one worker transition.
JNIEXPORT jint JNICALL API(applicationKeys)(JNIEnv *, jclass, jobjectArray, jintArray, jlongArray,
                                           jint, jlongArray);

JNIEXPORT void JNICALL API(storeApplication)(JNIEnv *env, jclass type, jlong handle, jobjectArray names,
        jintArray fields, jlongArray stamps, jlongArray keys, jint i, jobject image) {
    if (i < 0 || !port_icon_standalone_slot(i) || !API(applicationKeys)(env, type, names, fields, stamps, port_icon_standalone_mask(i), keys))
        return;
    jlong pairs[2 * READ_BATCH];
    (*env)->GetLongArrayRegion(env, keys, 0, 2 * READ_BATCH, pairs);
    if (!(*env)->ExceptionCheck(env))
        API(transfer)(env, type, handle, pairs[port_icon_application_identity(i)], pairs[port_icon_application_revision(i)], JNI_FALSE, image, JNI_TRUE);
}

JNIEXPORT jint JNICALL API(candidates)(JNIEnv *env, jclass type, jlong handle, jlongArray keys,
        jobjectArray names, jlongArray stamps,
        jint requested, jlongArray previous, jint offset, jint count, jlongArray current, jintArray fields) {
    struct icon_cache *cache = (struct icon_cache *)(intptr_t)handle;
    if (!cache || !keys || !current || !fields || !port_icon_queue_nonempty(count) || (unsigned)count > READ_BATCH ||
        (unsigned)requested >= (1u << count) || offset < 0 ||
        offset > (*env)->GetArrayLength(env, current) / 2 - count ||
        (*env)->GetArrayLength(env, fields) < ICON_SELECTION ||
        (*env)->GetArrayLength(env, keys) < 2 * count)
        return 0;
    if (port_icon_hash_requested(requested)) {
        requested = API(applicationKeys)(env, type, names, fields, stamps, requested, keys);
        if ((*env)->ExceptionCheck(env)) return 0;
    }
    jlong pairs[2 * READ_BATCH], old[2 * READ_BATCH];
    (*env)->GetLongArrayRegion(env, keys, 0, port_icon_pair_length(count), pairs);
    if ((*env)->ExceptionCheck(env)) return 0;
    (*env)->SetLongArrayRegion(env, current, port_icon_pair_offset(offset), port_icon_pair_length(count), pairs);
    if ((*env)->ExceptionCheck(env)) return 0;
    int rows = previous ? (*env)->GetArrayLength(env, previous) / 2 : 0;
    int n = offset >= 0 && offset < rows ? rows - offset : 0;
    if (n > count) n = count;
    if (n) {
        (*env)->GetLongArrayRegion(env, previous, 2 * offset, 2 * n, old);
        if ((*env)->ExceptionCheck(env)) return 0;
    }
    unsigned reuse = memory_reuse(pairs, old, n, requested);
    unsigned plan = 0;
    for (unsigned bits = requested; bits; bits &= bits - 1) {
        int i = __builtin_ctz(bits);
        bool same = reuse & (1u << i);
        struct icon_key key = icon_cache_key(pairs[2 * i], pairs[2 * i + 1], false);
        if (icon_cache_match(cache, key, same)) {
            plan |= 1u << i;
            if (same) plan |= 1u << (i + READ_BATCH);
        }
    }
    jint selection[ICON_SELECTION];
    int pending = icon_cache_select(selection, count, offset, requested, plan);
    (*env)->SetIntArrayRegion(env, fields, 0, count, selection);
    (*env)->SetIntArrayRegion(env, fields, ICON_BATCH, 1 + 2 * selection[ICON_BATCH], selection + ICON_BATCH);
    return pending;
}

JNIEXPORT jint JNICALL API(readBatch)(JNIEnv *env, jclass, jlong handle, jlongArray keys,
        jint requested, jobjectArray images, jint capacity, jintArray fields) {
    TRACE_SCOPE("Icon batch");
    struct icon_cache *cache = (struct icon_cache *)(intptr_t)handle;
    unsigned edge = icon_cache_edge(cache);
    if (!fields || (*env)->GetArrayLength(env, fields) < 2 * ICON_BATCH + 1) return 0;
    if (!edge || !keys || !images || requested <= 0 || requested >= (1 << READ_BATCH) ||
        capacity <= 0 || capacity > READ_BATCH ||
        (*env)->GetArrayLength(env, keys) < 2 * READ_BATCH ||
        (*env)->GetArrayLength(env, images) < capacity)
        return 0;
    jlong pairs[2 * READ_BATCH];
    (*env)->GetLongArrayRegion(env, keys, 0, 2 * READ_BATCH, pairs);
    if ((*env)->ExceptionCheck(env)) return 0;

    int pending = requested, hits = 0;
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
            int i = __builtin_ctz((unsigned)requested);
            int bit = port_icon_request_mask(i);
            requested &= requested - 1;
            struct icon_key key = icon_cache_key((uint64_t)pairs[2 * i],
                                                 (uint64_t)pairs[2 * i + 1], false);
            if (icon_cache_get(cache, key, pixels, info.stride)) found = bit;
        }
        int error = AndroidBitmap_unlockPixels(env, image);
        (*env)->DeleteLocalRef(env, image);
        if (error) break;
        hits |= found;
    }
    jint rows[ICON_BATCH + 1];
    int next = icon_cache_hits(rows, pending, hits, capacity);
    (*env)->SetIntArrayRegion(env, fields, ICON_BATCH, rows[0] + 1, rows);
    return next;
}

JNIEXPORT void JNICALL API(finish)(JNIEnv *, jclass, jlong handle, jboolean commit) {
    struct icon_cache *cache = (struct icon_cache *)(intptr_t)handle;
    if (commit) icon_cache_close(cache);
    else icon_cache_discard(cache);
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_Artwork_shapePlan(
        JNIEnv *env, jclass, jfloatArray out, jfloat size, jint edge) {
    jfloat shape[ICON_SHAPE];
    int density = icon_shape(shape, size, edge);
    (*env)->SetFloatArrayRegion(env, out, 0, ICON_SHAPE, shape);
    return density;
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_Artwork_sourceBounds(
        JNIEnv *env, jclass, jintArray out, jint edge, jint width, jint height) {
    jint bounds[4];
    icon_bounds(bounds, edge, width, height);
    (*env)->SetIntArrayRegion(env, out, 0, 4, bounds);
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_IconEditor_frame(
        JNIEnv *env, jclass, jfloatArray out, jint width, jint height,
        jboolean fit, jint zoom, jfloat dx, jfloat dy) {
    jfloat rect[4];
    icon_frame(rect, width, height, fit, zoom, dx, dy);
    (*env)->SetFloatArrayRegion(env, out, 0, 4, rect);
}

// Reject a failed vector rasterization without allocating a second pixel array.
JNIEXPORT jboolean JNICALL Java_org_glassyass_launcher_IconEditor_hasPixels(
        JNIEnv *env, jclass, jobject bitmap) {
    AndroidBitmapInfo info;
    uint32_t *pixels;
    if (AndroidBitmap_getInfo(env, bitmap, &info) ||
        info.format != ANDROID_BITMAP_FORMAT_RGBA_8888 || info.stride != info.width * 4 ||
        AndroidBitmap_lockPixels(env, bitmap, (void **)&pixels)) return JNI_FALSE;
    size_t n = (size_t)info.width * info.height;
    size_t i = 0;
    while (i < n && !(pixels[i] >> 24)) ++i;
    AndroidBitmap_unlockPixels(env, bitmap);
    return i != n;
}
