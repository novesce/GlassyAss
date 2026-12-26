// SPDX-License-Identifier: GPL-3.0-only
#include "scene_cache.h"
#include <android/bitmap.h>
#include <jni.h>
#include <string.h>

static bool read_profile(JNIEnv *env, jintArray profile, jintArray style, jint *words) {
    if (!profile || (*env)->GetArrayLength(env, profile) < SCENE_PROFILE_WORDS ||
        !style || (*env)->GetArrayLength(env, style) != SCENE_OPTICS_WORDS) return false;
    (*env)->GetIntArrayRegion(env, profile, 0, SCENE_PROFILE_WORDS, words);
    if ((*env)->ExceptionCheck(env)) return false;
    (*env)->GetIntArrayRegion(env, style, 0, SCENE_OPTICS_WORDS, words + SCENE_PROFILE_WORDS);
    return !(*env)->ExceptionCheck(env);
}

JNIEXPORT jintArray JNICALL Java_org_glassyass_launcher_Surface_sceneHint(
    JNIEnv *env, jclass, jstring directory, jintArray profile, jintArray style,
    jint palette, jint density, jboolean local, jlong apk, jint fingerprint) {
    jint probe[SCENE_PROBE_WORDS];
    if (!directory || !style || (*env)->GetArrayLength(env, style) != SCENE_OPTICS_WORDS ||
        (profile && !read_profile(env, profile, style, probe))) return nullptr;
    const char *dir = (*env)->GetStringUTFChars(env, directory, nullptr);
    if (!dir) return nullptr;
    struct scene_identity id = {palette, density, fingerprint, local, (uint64_t)apk};
    bool ok = scene_probe(dir, probe, id, !profile);
    (*env)->ReleaseStringUTFChars(env, directory, dir);
    if (!ok) return nullptr;
    if (!profile) {
        (*env)->SetIntArrayRegion(env, style, 0, SCENE_OPTICS_WORDS, probe + SCENE_PROFILE_WORDS);
        if ((*env)->ExceptionCheck(env)) return nullptr;
    }
    jintArray out = (*env)->NewIntArray(env, SCENE_PROBE_WORDS);
    if (out) (*env)->SetIntArrayRegion(env, out, 0, SCENE_PROBE_WORDS, probe);
    return out;
}

JNIEXPORT jboolean JNICALL Java_org_glassyass_launcher_Surface_sceneMatches(
    JNIEnv *env, jclass, jintArray hint, jintArray profile, jintArray style,
    jint palette, jint density, jboolean local, jint fingerprint) {
    jint key[SCENE_KEY_WORDS], expected[SCENE_ID];
    if (!hint || (*env)->GetArrayLength(env, hint) != SCENE_PROBE_WORDS ||
        !read_profile(env, profile, style, expected)) return false;
    (*env)->GetIntArrayRegion(env, hint, 0, SCENE_KEY_WORDS, key);
    if ((*env)->ExceptionCheck(env) || memcmp(key, expected, sizeof expected)) return false;
    // The speculative probe already checked the APK timestamp on the I/O worker.
    uint64_t apk = (uint32_t)key[SCENE_ID + 4] | ((uint64_t)(uint32_t)key[SCENE_ID + 5] << 32);
    return scene_identity_matches(key, (struct scene_identity){palette, density, fingerprint, local, apk});
}

JNIEXPORT jboolean JNICALL Java_org_glassyass_launcher_Home_sceneCache(
    JNIEnv *env, jclass, jstring directory, jintArray key, jobject bg, jobject glass, jboolean store) {
    if (!directory || !key || !bg || !glass || (*env)->IsSameObject(env, bg, glass) ||
        (*env)->GetArrayLength(env, key) != SCENE_PROBE_WORDS) return JNI_FALSE;
    jint words[SCENE_KEY_WORDS];
    (*env)->GetIntArrayRegion(env, key, 0, SCENE_KEY_WORDS, words);
    if ((*env)->ExceptionCheck(env)) return JNI_FALSE;
    AndroidBitmapInfo a, b;
    if (AndroidBitmap_getInfo(env, bg, &a) || AndroidBitmap_getInfo(env, glass, &b) ||
        a.format != ANDROID_BITMAP_FORMAT_RGBA_8888 || b.format != a.format ||
        !a.width || !a.height || (uint64_t)a.width * a.height > SCENE_CACHE_PIXELS ||
        a.width != b.width || b.height > a.height || !b.height || a.stride != a.width * 4u || b.stride != a.stride)
        return JNI_FALSE;
    const char *dir = (*env)->GetStringUTFChars(env, directory, nullptr);
    if (!dir)
        return JNI_FALSE;
    struct scene_plane first = {nullptr, a.width, a.height, a.stride, (size_t)a.stride * a.height};
    struct scene_plane second = {nullptr, b.width, b.height, b.stride, (size_t)b.stride * b.height};
    bool ok = false;
    if (!AndroidBitmap_lockPixels(env, bg, &first.pixels)) {
        if (!AndroidBitmap_lockPixels(env, glass, &second.pixels)) {
            ok = scene_cache(dir, words, SCENE_KEY_WORDS, first, second, store);
            AndroidBitmap_unlockPixels(env, glass);
        }
        AndroidBitmap_unlockPixels(env, bg);
    }
    (*env)->ReleaseStringUTFChars(env, directory, dir);
    return ok;
}
