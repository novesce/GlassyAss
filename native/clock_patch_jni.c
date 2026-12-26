// SPDX-License-Identifier: GPL-3.0-only
#include "clock_patch.h"
#include "month_patch.h"
#include <android/bitmap.h>
#include <jni.h>

#define API(f) Java_org_glassyass_launcher_Artwork_##f

JNIEXPORT jbyteArray JNICALL API(packHands)(JNIEnv *env, jclass, jobject hour, jobject minute, jobject second) {
    jobject images[] = {hour, minute, second};
    AndroidBitmapInfo info[HAND_COUNT];
    unsigned stride[HAND_COUNT], locked = 0;
    const uint8_t *pixels[HAND_COUNT];
    jbyteArray result = nullptr;
    for (unsigned i = 0; i < HAND_COUNT; ++i) {
        void *row;
        if (!images[i] || AndroidBitmap_getInfo(env, images[i], &info[i]) ||
            info[i].format != ANDROID_BITMAP_FORMAT_RGBA_8888 ||
            info[i].width != info[0].width || info[i].height != info[0].height ||
            AndroidBitmap_lockPixels(env, images[i], &row)) goto done;
        pixels[i] = row;
        stride[i] = info[i].stride;
        ++locked;
    }
    const unsigned w = info[0].width, h = info[0].height;
    const struct hand_patch p = hand_union(pixels, stride, w, h);
    const size_t size = hand_bytes(p, w, h);
    if (size) {
        result = (*env)->NewByteArray(env, (jsize)(sizeof p + HAND_COUNT * size));
        if (!result) goto done;
        uint8_t *out = (*env)->GetPrimitiveArrayCritical(env, result, nullptr);
        if (!out) { result = nullptr; goto done; }
        memcpy(out, &p, sizeof p);
        for (unsigned i = 0; i < HAND_COUNT; ++i)
            for (unsigned y = 0; y < p.height; ++y)
                memcpy(out + sizeof p + size * i + y * p.width * 4,
                       pixels[i] + (size_t)(y + p.top) * stride[i] + p.left * 4, p.width * 4);
        (*env)->ReleasePrimitiveArrayCritical(env, result, out, 0);
    }
done:
    while (locked) AndroidBitmap_unlockPixels(env, images[--locked]);
    return result;
}

// The UI thread calls this only for immediate software drawing. The first
// image already contains zero outside the union, so no full clear is needed.
JNIEXPORT jboolean JNICALL API(restoreHand)(JNIEnv *env, jclass, jobject image, jbyteArray data, jint index) {
    AndroidBitmapInfo info;
    void *pixels;
    if (!image || !data || AndroidBitmap_getInfo(env, image, &info) ||
        info.format != ANDROID_BITMAP_FORMAT_RGBA_8888 ||
        AndroidBitmap_lockPixels(env, image, &pixels)) return JNI_FALSE;
    const jsize length = (*env)->GetArrayLength(env, data);
    uint8_t *packed = (*env)->GetPrimitiveArrayCritical(env, data, nullptr);
    bool ok = hand_restore(pixels, info.stride, info.width, info.height, packed, length, (unsigned)index);
    if (packed) (*env)->ReleasePrimitiveArrayCritical(env, data, packed, JNI_ABORT);
    return !AndroidBitmap_unlockPixels(env, image) && ok;
}

static void *month_lock(JNIEnv *env, jobject image, unsigned *stride) {
    AndroidBitmapInfo info;
    void *pixels;
    if (!image || AndroidBitmap_getInfo(env, image, &info) ||
        info.format != ANDROID_BITMAP_FORMAT_RGBA_8888 || info.width < MONTH_SIDE ||
        info.height < MONTH_SIDE || info.stride % 4 ||
        AndroidBitmap_lockPixels(env, image, &pixels)) return nullptr;
    *stride = info.stride / 4;
    return pixels;
}

JNIEXPORT jbyteArray JNICALL API(packMonth)(JNIEnv *env, jclass, jobject image) {
    unsigned stride;
    void *pixels = month_lock(env, image, &stride);
    if (!pixels) return nullptr;
    const size_t bytes = month_pack(pixels, stride, nullptr, MONTH_LIMIT);
    jbyteArray out = bytes ? (*env)->NewByteArray(env, (jsize)bytes) : nullptr;
    if (out) {
        uint8_t *packed = (*env)->GetPrimitiveArrayCritical(env, out, nullptr);
        if (packed) {
            size_t used = month_pack(pixels, stride, packed, bytes);
            (*env)->ReleasePrimitiveArrayCritical(env, out, packed, 0);
            if (used != bytes) out = nullptr;
        } else out = nullptr;
    }
    AndroidBitmap_unlockPixels(env, image);
    return out;
}

JNIEXPORT jboolean JNICALL API(monthLayer)(JNIEnv *env, jclass, jobject image,
                                           jbyteArray data, jboolean clear) {
    if (!data) return false;
    unsigned stride;
    void *pixels = month_lock(env, image, &stride);
    if (!pixels) return false;
    jsize size = (*env)->GetArrayLength(env, data);
    uint8_t *packed = (*env)->GetPrimitiveArrayCritical(env, data, nullptr);
    bool ok = month_blit(pixels, stride, packed, size, clear);
    if (packed) (*env)->ReleasePrimitiveArrayCritical(env, data, packed, JNI_ABORT);
    return !AndroidBitmap_unlockPixels(env, image) && ok;
}
