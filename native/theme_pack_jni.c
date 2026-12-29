// SPDX-License-Identifier: GPL-3.0-only
#include "theme_pack.h"
#include <jni.h>
#include <stdio.h>

static bool put(JNIEnv *env, jobjectArray array, jsize index, const char *value) {
    jstring text = (*env)->NewStringUTF(env, value);
    if (!text) return false;
    (*env)->SetObjectArrayElement(env, array, index, text);
    (*env)->DeleteLocalRef(env, text);
    return !(*env)->ExceptionCheck(env);
}

// One crossing when the optional picker first opens. Each pack has six
// header strings followed by count (key, basename) pairs in display order.
JNIEXPORT jobjectArray JNICALL
Java_org_glassyass_launcher_ThemePacks_index(JNIEnv *env, jclass) {
    jsize words = 0;
    for (size_t i = 0; i < theme_pack_count; i++)
        words += 6 + 2 * (jsize)theme_packs[i].count;
    jclass type = (*env)->FindClass(env, "java/lang/String");
    if (!type) return nullptr;
    jobjectArray result = (*env)->NewObjectArray(env, words, type, nullptr);
    if (!result) return nullptr;
    jsize n = 0;
    for (size_t i = 0; i < theme_pack_count; i++) {
        const struct theme_pack *p = &theme_packs[i];
        const struct theme_pin *pin = theme_pack_pin(i);
        if (!pin) return nullptr;
        char bytes[16], count[24];
        snprintf(bytes, sizeof bytes, "%u", pin->bytes);
        snprintf(count, sizeof count, "%zu", p->count);
        const char *fields[] = {p->id, p->title, p->kind, pin->sha256, bytes, count};
        for (size_t j = 0; j < gnu_countof(fields); j++)
            if (!put(env, result, n++, fields[j])) return nullptr;
        for (size_t j = 0; j < p->count; j++) {
            const struct theme_asset *a = &p->assets[j];
            if (!put(env, result, n++, a->key) ||
                !put(env, result, n++, theme_filename(a))) return nullptr;
        }
    }
    return result;
}
