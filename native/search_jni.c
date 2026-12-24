// SPDX-License-Identifier: GPL-3.0-only
#include "search.h"
#include <jni.h>
#include <stdlib.h>

static void fail(JNIEnv *env, const char *type, const char *message) {
    if ((*env)->ExceptionCheck(env))
        return;
    jclass error = (*env)->FindClass(env, type);
    if (error)
        (*env)->ThrowNew(env, error, message);
}

// One call per query. Ordinary array access allows allocation and sorting
// without keeping the VM in a JNI critical section.
JNIEXPORT jintArray JNICALL Java_org_glassyass_launcher_Catalog_rank(
    JNIEnv *env, jclass cls, jint count, jstring labels, jintArray ends, jstring query,
    jlongArray opened, jintArray uses, jlong now) {
    (void)cls;
    jsize length = query ? (*env)->GetStringLength(env, query) : 0;
    if (count < 0 || !query || (length && (!labels || !ends || (*env)->GetArrayLength(env, ends) != count)) ||
        ((opened == NULL) != (uses == NULL)) ||
        (opened && ((*env)->GetArrayLength(env, opened) != count || (*env)->GetArrayLength(env, uses) != count))) {
        fail(env, "java/lang/IllegalArgumentException", "Invalid search batch");
        return NULL;
    }
    if (!count)
        return (*env)->NewIntArray(env, 0);

    jintArray result = NULL;
    jint *order = calloc((size_t)count, sizeof *order);
    jint *offsets = NULL, *counts = NULL;
    jlong *times = NULL;
    const jchar *text = NULL, *needle = NULL;
    jsize size = length ? (*env)->GetStringLength(env, labels) : 0;
    if (!order)
        goto done;
    if (length) {
        if (size && !(text = (*env)->GetStringChars(env, labels, NULL)))
            goto done;
        if (!(needle = (*env)->GetStringChars(env, query, NULL)))
            goto done;
        if (!(offsets = (*env)->GetIntArrayElements(env, ends, NULL)))
            goto done;
    }
    if (opened) {
        if (!(times = (*env)->GetLongArrayElements(env, opened, NULL)))
            goto done;
        if (!(counts = (*env)->GetIntArrayElements(env, uses, NULL)))
            goto done;
    }

    struct search_batch batch = {count, text, size, offsets, times, counts};
    int32_t found = search_rank(batch, needle, length, now, order);
    if (found == SEARCH_INVALID)
        fail(env, "java/lang/IllegalArgumentException", "Invalid search offsets");
    else if (found >= 0) {
        result = (*env)->NewIntArray(env, found);
        if (result && found)
            (*env)->SetIntArrayRegion(env, result, 0, found, order);
    }

done:
    if (counts)
        (*env)->ReleaseIntArrayElements(env, uses, counts, JNI_ABORT);
    if (times)
        (*env)->ReleaseLongArrayElements(env, opened, times, JNI_ABORT);
    if (offsets)
        (*env)->ReleaseIntArrayElements(env, ends, offsets, JNI_ABORT);
    if (needle)
        (*env)->ReleaseStringChars(env, query, needle);
    if (text)
        (*env)->ReleaseStringChars(env, labels, text);
    free(order);
    if (!result)
        fail(env, "java/lang/OutOfMemoryError", "Search batch");
    return result;
}
