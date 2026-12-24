// SPDX-License-Identifier: GPL-3.0-only
#include "search.h"
#include <jni.h>

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_Catalog_rank(
        JNIEnv *env, jclass cls, jobject buffer, jint length, jboolean suggest, jlong now) {
    (void)cls;
    jlong bytes = buffer ? (*env)->GetDirectBufferCapacity(env, buffer) : -1;
    if (bytes < SEARCH_HEADER || bytes > INT32_MAX)
        return SEARCH_INVALID;
    void *data = (*env)->GetDirectBufferAddress(env, buffer);
    return search_direct(data, (size_t)bytes, length, suggest, now);
}
