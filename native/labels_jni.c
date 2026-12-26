// SPDX-License-Identifier: GPL-3.0-only
#include "gnu23.h"
#include "icon_cache.h"
#include "label_cache.h"
#include <jni.h>
#include <stdlib.h>

#define API(name) Java_org_glassyass_launcher_Home_##name
static_assert(sizeof(jchar) == sizeof(uint16_t));

// With a verified hit the same array goes back as labels. On a miss Android
// resolves labels once, then passes the resulting array back for persistence.
JNIEXPORT jlong JNICALL API(readLabels)(JNIEnv *e, jclass, jstring dir, jlong context, jobjectArray keys) {
    jsize count = (*e)->GetArrayLength(e, keys);
    if (!context || !count || count > LABEL_LIMIT) return 0;
    uint64_t sig = (uint64_t)context;
    for (jsize i = 0; i < count; i++) {
        jstring key = (*e)->GetObjectArrayElement(e, keys, i);
        if (!key) return 0;
        jsize len = (*e)->GetStringLength(e, key);
        const jchar *str = (*e)->GetStringChars(e, key, nullptr);
        if (!str) return 0;
        sig = icon_cache_hash(str, (size_t)len * sizeof(jchar), sig);
        (*e)->ReleaseStringChars(e, key, str);
        (*e)->DeleteLocalRef(e, key);
    }
    sig &= INT64_MAX;
    const char *path = (*e)->GetStringUTFChars(e, dir, nullptr);
    if (!path) return 0;
    auto s = labels_read(path, sig, count);
    (*e)->ReleaseStringUTFChars(e, dir, path);
    if (!s) return (jlong)sig;
    unsigned pos = 0;
    for (jsize i = 0; i < count; i++) {
        unsigned n = s->data[pos++];
        jstring label = (*e)->NewString(e, s->data + pos, n);
        if (!label) break;
        (*e)->SetObjectArrayElement(e, keys, i, label);
        (*e)->DeleteLocalRef(e, label);
        if ((*e)->ExceptionCheck(e)) break;
        pos += n;
    }
    free(s);
    return -1;
}

JNIEXPORT void JNICALL API(writeLabels)(JNIEnv *e, jclass, jstring dir, jlong sig, jobjectArray labels) {
    jsize count = (*e)->GetArrayLength(e, labels);
    if (sig <= 0 || !count || count > LABEL_LIMIT) return;
    size_t cap = gnu_min((size_t)LABEL_BYTES, sizeof(struct labels) + 2u * count * (LABEL_UNITS + 1u));
    struct labels *s = malloc(cap);
    if (!s) return;
    *s = (struct labels){.signature = (uint64_t)sig};
    for (jsize i = 0; i < count; i++) {
        jstring label = (*e)->GetObjectArrayElement(e, labels, i);
        if (!label) goto done;
        jsize n = (*e)->GetStringLength(e, label);
        const jchar *str = (*e)->GetStringChars(e, label, nullptr);
        if (!str) goto done;
        bool ok = labels_add(s, str, n);
        (*e)->ReleaseStringChars(e, label, str);
        (*e)->DeleteLocalRef(e, label);
        if (!ok) goto done;
    }
    const char *path = (*e)->GetStringUTFChars(e, dir, nullptr);
    if (path) {
        labels_save(path, s);
        (*e)->ReleaseStringUTFChars(e, dir, path);
    }
done:
    free(s);
}
