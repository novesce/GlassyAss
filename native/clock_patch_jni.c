// SPDX-License-Identifier: GPL-3.0-only
#include "clock_patch.h"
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
