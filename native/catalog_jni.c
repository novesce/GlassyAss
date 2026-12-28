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
    int bytes = catalog_stream(nullptr, 0, strings.values, n, metrics);
    if (bytes < 0) goto done;
    // Let the VM own the backing store, including on abandoned overlays.
    jclass type = (*env)->FindClass(env, "java/nio/ByteBuffer");
    if (!type) goto done;
    jmethodID allocate = (*env)->GetStaticMethodID(env, type, "allocateDirect", "(I)Ljava/nio/ByteBuffer;");
    if (!allocate) goto done;
    jobject batch = (*env)->CallStaticObjectMethod(env, type, allocate, bytes);
    if ((*env)->ExceptionCheck(env) || !batch || (*env)->GetDirectBufferCapacity(env, batch) != bytes)
        goto done;
    void *data = (*env)->GetDirectBufferAddress(env, batch);
    if (data && catalog_stream(data, bytes, strings.values, n, metrics) == bytes) result = batch;
done:
    release(&strings);
    return result;
}

JNIEXPORT jboolean JNICALL API(identify)(JNIEnv *env, jclass, jintArray rows, jobjectArray columns, jstring launcher) {
    if (!rows || !columns || !launcher) return JNI_FALSE;
    int words = (*env)->GetArrayLength(env, rows);
    int length = (*env)->GetArrayLength(env, columns);
    if (length % 3) return JNI_FALSE;
    struct strings strings = {};
    bool ok = collect(env, columns, length, &strings);
    if (ok && words) {
        struct catalog_text pkg = {.length = (*env)->GetStringLength(env, launcher)};
        pkg.data = (*env)->GetStringChars(env, launcher, nullptr);
        jint *data = pkg.data ? (*env)->GetIntArrayElements(env, rows, nullptr) : nullptr;
        ok = data && catalog_components(data, words, strings.values, length / 3, pkg);
        if (data) (*env)->ReleaseIntArrayElements(env, rows, data, ok ? 0 : JNI_ABORT);
        if (pkg.data) (*env)->ReleaseStringChars(env, launcher, pkg.data);
    } else ok = ok && !length;
    release(&strings);
    return ok;
}

JNIEXPORT jintArray JNICALL API(sectionPlan)(JNIEnv *env, jclass, jintArray rows, jintArray ids,
        jobjectArray names, jstring target, jint mode, jboolean hidden, jint suggestions, jstring omitted) {
    if (!rows || !ids || !names) return nullptr;
    int length = (*env)->GetArrayLength(env, rows);
    int n = length / SEC_APP_WORDS, m = (*env)->GetArrayLength(env, names);
    int words = catalog_sheet_size(n, m);
    if (length % SEC_APP_WORDS || words < 0 || (*env)->GetArrayLength(env, ids) != m ||
        (size_t)words > SIZE_MAX / sizeof(jint)) return nullptr;
    jint *work = malloc((size_t)words * sizeof *work);
    if (!work) {
        no_memory(env);
        return nullptr;
    }
    struct strings strings = {};
    jintArray result = nullptr;
    (*env)->GetIntArrayRegion(env, ids, 0, m, work);
    if ((*env)->ExceptionCheck(env) || !collect(env, names, m, &strings)) goto done;
    struct catalog_text name = {};
    if (target) {
        name.length = (*env)->GetStringLength(env, target);
        name.data = (*env)->GetStringChars(env, target, nullptr);
        if (!name.data) goto done;
    }
    struct catalog_cards cards = {.saved = name, .editor = mode == SECTION_LAYOUT};
    if (omitted) {
        cards.omitted.length = (*env)->GetStringLength(env, omitted);
        cards.omitted.data = (*env)->GetStringChars(env, omitted, nullptr);
        if (!cards.omitted.data) {
            if (target) (*env)->ReleaseStringChars(env, target, name.data);
            goto done;
        }
    }
    jint *data = n ? (*env)->GetIntArrayElements(env, rows, nullptr) : nullptr;
    int size = -1;
    if (!n || data) {
        if (cards.editor || (mode == SECTION_SHELF && (target || omitted)))
            size = catalog_card_sheet(work, words, data, n, strings.values, m, hidden, suggestions, cards);
        else
            size = catalog_sheet(work, words, data, n, strings.values, m,
                target ? &name : nullptr, mode, hidden, suggestions);
    }
    if (data) (*env)->ReleaseIntArrayElements(env, rows, data, JNI_ABORT);
    if (omitted) (*env)->ReleaseStringChars(env, omitted, cards.omitted.data);
    if (target) (*env)->ReleaseStringChars(env, target, name.data);
    if (size > 0) {
        result = (*env)->NewIntArray(env, size);
        if (result) (*env)->SetIntArrayRegion(env, result, 0, size, work);
    }
done:
    free(work);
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
