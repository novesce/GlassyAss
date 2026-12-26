// SPDX-License-Identifier: GPL-3.0-only
#include "trace_scope.h"
#include "search.h"
#include <jni.h>

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_Catalog_query(
        JNIEnv *env, jclass, jobject buffer, jstring folded, jboolean suggest, jlong now, jint maximum) {
    TRACE_SCOPE("Search");
    jlong bytes = buffer ? (*env)->GetDirectBufferCapacity(env, buffer) : -1;
    if (!folded || bytes < SEARCH_HEADER || bytes > INT32_MAX)
        return SEARCH_INVALID;
    void *data = (*env)->GetDirectBufferAddress(env, buffer);
    jsize length = (*env)->GetStringLength(env, folded);
    // ART may need a temporary allocation to expand a compact String.
    // Use a bounded stack copy for ordinary queries, including embedded NULs.
    jchar local[64];
    if (length <= 64) {
        if (length) (*env)->GetStringRegion(env, folded, 0, length, local);
        return search_window(data, (size_t)bytes, local, length, suggest, now, maximum);
    }
    const jchar *text = (*env)->GetStringChars(env, folded, nullptr);
    if (!text) return SEARCH_NOMEM;
    int found = search_window(data, (size_t)bytes, text, length, suggest, now, maximum);
    (*env)->ReleaseStringChars(env, folded, text);
    return found;
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_Catalog_rank(
        JNIEnv *env, jclass, jobject buffer, jint length, jboolean suggest, jlong now) {
    TRACE_SCOPE("Search");
    jlong bytes = buffer ? (*env)->GetDirectBufferCapacity(env, buffer) : -1;
    if (bytes < SEARCH_HEADER || bytes > INT32_MAX)
        return SEARCH_INVALID;
    void *data = (*env)->GetDirectBufferAddress(env, buffer);
    return search_direct(data, (size_t)bytes, length, suggest, now);
}
