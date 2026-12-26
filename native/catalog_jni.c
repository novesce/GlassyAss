// SPDX-License-Identifier: GPL-3.0-only
#include "catalog.h"
#include "sections.h"
#include <jni.h>
#include <stdlib.h>

#define API(f) Java_org_glassyass_launcher_Catalog_##f

static bool no_memory(JNIEnv *env) {
    jclass oom = (*env)->FindClass(env, "java/lang/OutOfMemoryError");
    if (oom) (*env)->ThrowNew(env, oom, "Catalog allocation");
    return false;
}

// Read each Java string once, without holding a critical section across JNI
// calls or accumulating local references. Assign pointers only after growth.
struct strings {
    struct catalog_text *values;
    jchar *storage;
};

static void release(struct strings *s) {
    free(s->values);
    free(s->storage);
}

static bool collect(JNIEnv *env, jobjectArray array, int count, struct strings *s) {
    if (!count) return true;
    s->values = calloc(count, sizeof *s->values);
    if (!s->values) return no_memory(env);
    size_t used = 0, capacity = 0;
    for (int i = 0; i < count; ++i) {
        jstring str = (*env)->GetObjectArrayElement(env, array, i);
        if (!str) return false;
        int n = (*env)->GetStringLength(env, str);
        if ((size_t)n > INT32_MAX - used) return no_memory(env);
        if (used + n > capacity) {
            size_t next = capacity ? 2 * capacity : (size_t)count * 16;
            if (next < used + n || next > INT32_MAX) next = used + n;
            jchar *data = realloc(s->storage, next * sizeof *data);
            if (!data) return no_memory(env);
            s->storage = data;
            capacity = next;
        }
        if (n) (*env)->GetStringRegion(env, str, 0, n, s->storage + used);
        (*env)->DeleteLocalRef(env, str);
        if ((*env)->ExceptionCheck(env)) return false;
        s->values[i].length = n;
        used += n;
    }
    used = 0;
    for (int i = 0; i < count; ++i) {
        if (s->values[i].length) s->values[i].data = s->storage + used;
        used += s->values[i].length;
    }
    return true;
}

JNIEXPORT jobject JNICALL API(searchBatch)(JNIEnv *env, jclass, jobjectArray filters,
        jint n, jboolean metrics) {
    if (n < 0 || (filters && (*env)->GetArrayLength(env, filters) != n)) return nullptr;
    struct strings strings = {};
    jobject result = nullptr;
    if (filters && !collect(env, filters, n, &strings)) goto done;
    int bytes = catalog_search_size(strings.values, n, metrics);
    if (bytes < 0) goto done;
    // Let the VM own the backing store, including on abandoned overlays.
    jclass type = (*env)->FindClass(env, "java/nio/ByteBuffer");
    if (!type) goto done;
    jmethodID allocate = (*env)->GetStaticMethodID(env, type, "allocateDirect", "(I)Ljava/nio/ByteBuffer;");
    if (!allocate) goto done;
    jobject batch = (*env)->CallStaticObjectMethod(env, type, allocate, bytes);
    if ((*env)->ExceptionCheck(env) || !batch || (*env)->GetDirectBufferCapacity(env, batch) != bytes)
        goto done;
    if (catalog_search_pack((*env)->GetDirectBufferAddress(env, batch), bytes, strings.values, n, metrics))
        result = batch;
done:
    release(&strings);
    return result;
}

JNIEXPORT jboolean JNICALL API(identify)(JNIEnv *env, jclass, jintArray rows, jobjectArray columns) {
    if (!rows || !columns) return JNI_FALSE;
    int words = (*env)->GetArrayLength(env, rows);
    int length = (*env)->GetArrayLength(env, columns);
    if (length % 4) return JNI_FALSE;
    struct strings strings = {};
    bool ok = collect(env, columns, length, &strings);
    if (ok && words) {
        jint *data = (*env)->GetIntArrayElements(env, rows, nullptr);
        ok = data && catalog_inventory(data, words, strings.values, length / 4)
            && sections_prepare(data, words);
        if (data) (*env)->ReleaseIntArrayElements(env, rows, data, ok ? 0 : JNI_ABORT);
    } else ok = ok && !length;
    release(&strings);
    return ok;
}

JNIEXPORT jintArray JNICALL API(sectionPlan)(JNIEnv *env, jclass, jintArray rows, jint apps,
        jobjectArray names, jstring target, jint mode, jboolean hidden, jint suggestions) {
    if (!rows || !names || apps < 0) return nullptr;
    int words = (*env)->GetArrayLength(env, rows);
    int m = (*env)->GetArrayLength(env, names);
    if (!words || m < 3) return nullptr;
    struct strings strings = {};
    jintArray result = nullptr;
    if (!collect(env, names, m, &strings)) goto done;
    struct catalog_text name = {};
    if (target) {
        name.length = (*env)->GetStringLength(env, target);
        name.data = (*env)->GetStringChars(env, target, nullptr);
        if (!name.data) goto done;
    }
    jint *data = (*env)->GetIntArrayElements(env, rows, nullptr);
    if (data) {
        int plan = catalog_sections(data, words, apps, strings.values, m, target ? &name : nullptr,
                                mode, hidden, suggestions);
        int size = catalog_compact(data, plan);
        if (size > 0) {
            result = (*env)->NewIntArray(env, size);
            if (result) (*env)->SetIntArrayRegion(env, result, 0, size, data);
        }
        (*env)->ReleaseIntArrayElements(env, rows, data, JNI_ABORT);
    }
    if (target) (*env)->ReleaseStringChars(env, target, name.data);
done:
    release(&strings);
    return result;
}

JNIEXPORT jintArray JNICALL Java_org_glassyass_launcher_HomeOrder_decode(
        JNIEnv *env, jclass, jstring json, jobjectArray keys, jobjectArray titles) {
    if (!json || !keys || !titles || (*env)->GetArrayLength(env, titles) != 1) return nullptr;
    int n = (*env)->GetArrayLength(env, keys);
    int length = (*env)->GetStringLength(env, json);
    if (!length) return nullptr;
    struct strings strings = {};
    struct catalog_order order = {};
    jintArray result = nullptr;
    jchar *text = malloc((size_t)length * sizeof *text);
    if (!text) {
        no_memory(env);
        goto done;
    }
    if (!collect(env, keys, n, &strings)) goto done;
    (*env)->GetStringRegion(env, json, 0, length, text);
    if ((*env)->ExceptionCheck(env)) goto done;
    int status = catalog_decode(&order, text, length, strings.values, n);
    if (status == CATALOG_NOMEM) no_memory(env);
    if (status) goto done;
    if (order.titles) {
        jclass type = (*env)->FindClass(env, "java/lang/String");
        if (!type) goto done;
        jobjectArray names = (*env)->NewObjectArray(env, order.slots, type, nullptr);
        if (!names) goto done;
        for (int i = 0; i < order.titles; ++i) {
            struct catalog_text title = order.names[i];
            if (!title.data) continue;
            jstring str = (*env)->NewString(env, title.data, title.length);
            if (!str) goto done;
            (*env)->SetObjectArrayElement(env, names, i, str);
            (*env)->DeleteLocalRef(env, str);
            if ((*env)->ExceptionCheck(env)) goto done;
        }
        (*env)->SetObjectArrayElement(env, titles, 0, names);
        if ((*env)->ExceptionCheck(env)) goto done;
    }
    result = (*env)->NewIntArray(env, order.words);
    if (result && order.words)
        (*env)->SetIntArrayRegion(env, result, 0, order.words, order.saved);
done:
    catalog_free(&order);
    release(&strings);
    free(text);
    return result;
}
