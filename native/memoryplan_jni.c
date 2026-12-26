// SPDX-License-Identifier: GPL-3.0-only
#include "memoryplan.h"
#include "power.h"
#include <jni.h>
#include <stdlib.h>

#define API(f) Java_org_glassyass_launcher_IconCache_##f

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_Home_iconEdge(
        JNIEnv *, jclass, jlong heap, jfloat density, jint count, jboolean fast, jboolean tiny) {
    return memory_icon_edge(heap, density, count, fast, tiny);
}

// Keep ordinary names on the stack. GetStringRegion preserves embedded NULs,
// surrogate pairs and unpaired code units without a modified UTF-8 round trip.
struct field {
    struct memory_text text;
    jchar local[256];
    jchar *extra;
};

static bool read_field(JNIEnv *env, jstring string, struct field *field) {
    if (!string) {
        field->text = (struct memory_text){nullptr, -1};
        return !(*env)->ExceptionCheck(env);
    }
    jsize length = (*env)->GetStringLength(env, string);
    jchar *data = field->local;
    if ((size_t)length > sizeof field->local / sizeof *data) {
        // jsize is signed 32-bit, so even its maximum fits in size_t / 2.
        field->extra = data = malloc((size_t)length * sizeof *data);
        if (!data)
            return false;
    }
    if (length)
        (*env)->GetStringRegion(env, string, 0, length, data);
    field->text = (struct memory_text){data, length};
    return !(*env)->ExceptionCheck(env);
}

static bool element(JNIEnv *env, jobjectArray names, int index, struct field *field) {
    jstring string = (*env)->GetObjectArrayElement(env, names, index);
    bool ok = read_field(env, string, field);
    if (string)
        (*env)->DeleteLocalRef(env, string);
    return ok;
}

// The shortcut table is in (ID, label, style) order. Labels are deliberately
// excluded from the pixel key. Return the context and window in the last pair.
JNIEXPORT jboolean JNICALL API(configure)(JNIEnv *env, jclass, jstring context,
        jobjectArray shortcuts, jint version, jint edge, jlong heap, jlongArray result) {
    unsigned limit = memory_window((unsigned)edge, heap > 0 ? (uint64_t)heap : 0);
    if (!limit || !context || !shortcuts || !result)
        return JNI_FALSE;
    if (!current_budget().prefetch) limit = 1;
    int n = (*env)->GetArrayLength(env, shortcuts);
    if (n % 3 || (*env)->GetArrayLength(env, result) != 2 * (n / 3 + 1))
        return JNI_FALSE;
    struct field id = {}, style = {};
    bool ok = false;
    for (int i = 0; i < n; i += 3) {
        if (!element(env, shortcuts, i, &id) || !element(env, shortcuts, i + 2, &style))
            goto done;
        struct icon_key key = memory_shortcut(id.text, style.text, version);
        jlong pair[] = {(jlong)key.activity, (jlong)key.revision};
        (*env)->SetLongArrayRegion(env, result, 2 * (i / 3), 2, pair);
        if ((*env)->ExceptionCheck(env))
            goto done;
        free(id.extra);
        free(style.extra);
        id.extra = style.extra = nullptr;
    }
    if (!read_field(env, context, &id))
        goto done;
    jlong tail[] = {(jlong)memory_hash(0, id.text), limit};
    (*env)->SetLongArrayRegion(env, result, 2 * (n / 3), 2, tail);
    ok = !(*env)->ExceptionCheck(env);
done:
    free(id.extra);
    free(style.extra);
    return ok;
}

JNIEXPORT jint JNICALL API(applicationKeys)(JNIEnv *env, jclass, jobjectArray names,
        jintArray fields, jlongArray stamps, jint requested, jlongArray keys) {
    enum { N = MEMORYPLAN_BATCH, F = 5 };
    if (requested <= 0 || requested >= (1 << N) || !names || !fields || !stamps || !keys ||
        (*env)->GetArrayLength(env, names) < 3 * N || (*env)->GetArrayLength(env, fields) < F * N ||
        (*env)->GetArrayLength(env, stamps) < N || (*env)->GetArrayLength(env, keys) < 2 * N)
        return 0;
    jint meta[F * N];
    jlong updates[N], pairs[2 * N] = {};
    (*env)->GetIntArrayRegion(env, fields, 0, F * N, meta);
    if ((*env)->ExceptionCheck(env)) return 0;
    (*env)->GetLongArrayRegion(env, stamps, 0, N, updates);
    if ((*env)->ExceptionCheck(env)) return 0;
    struct field package = {}, name = {}, style = {};
    for (int bits = requested; bits; bits &= bits - 1) {
        int i = __builtin_ctz((unsigned)bits);
        const jint *p = meta + F * i;
        if (element(env, names, 3 * i, &package) && element(env, names, 3 * i + 1, &name) &&
            element(env, names, 3 * i + 2, &style)) {
            struct memory_icons icons = {p[0], p[1], p[2], p[3]};
            struct icon_key key = memory_application(package.text, name.text, style.text,
                                                      p[4] != 0, updates[i], icons);
            pairs[2 * i] = (jlong)key.activity;
            pairs[2 * i + 1] = (jlong)key.revision;
        } else {
            requested &= ~(1 << i);
        }
        free(package.extra);
        free(name.extra);
        free(style.extra);
        package.extra = name.extra = style.extra = nullptr;
        if ((*env)->ExceptionCheck(env)) return 0;
    }
    (*env)->SetLongArrayRegion(env, keys, 0, 2 * N, pairs);
    return (*env)->ExceptionCheck(env) ? 0 : requested;
}
