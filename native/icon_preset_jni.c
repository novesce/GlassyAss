// SPDX-License-Identifier: GPL-3.0-only
#include "icon_preset.h"
#include <android/bitmap.h>
#include <jni.h>
#include <string.h>

JNIEXPORT jboolean JNICALL Java_org_glassyass_launcher_IconPreset_render(JNIEnv *env, jclass,
                                                                         jobject tile,
                                                                         jintArray model) {
    AndroidBitmapInfo info;
    if (!tile || !model || (*env)->GetArrayLength(env, model) != PRESET_WORDS ||
        AndroidBitmap_getInfo(env, tile, &info) || info.format != ANDROID_BITMAP_FORMAT_RGBA_8888)
        return JNI_FALSE;

    jint words[PRESET_WORDS];
    (*env)->GetIntArrayRegion(env, model, 0, PRESET_WORDS, words);
    if ((*env)->ExceptionCheck(env))
        return JNI_FALSE;
    struct icon_preset preset;
    static_assert(sizeof words == sizeof preset);
    memcpy(&preset, words, sizeof preset);
    void *pixels;
    if (AndroidBitmap_lockPixels(env, tile, &pixels))
        return JNI_FALSE;
    bool ok = icon_preset_apply(&preset, pixels, info.width, info.height, info.stride);
    return !AndroidBitmap_unlockPixels(env, tile) && ok;
}
