// SPDX-License-Identifier: GPL-3.0-only
#include "roles.h"
#include <jni.h>
#include <stdlib.h>
#include <string.h>

#define API(f) Java_org_glassyass_launcher_Home_##f

_Static_assert(sizeof(struct role_placement) == sizeof(jlong), "placement size");
enum { FIELDS = 4 };

static void fail(JNIEnv *env, const char *type) {
    if ((*env)->ExceptionCheck(env)) return;
    jclass cls = (*env)->FindClass(env, type);
    if (cls) (*env)->ThrowNew(env, cls, "Launcher role batch");
}

JNIEXPORT jobjectArray JNICALL API(roleNames)(JNIEnv *env, jclass cls, jboolean shortcuts) {
    (void)cls;
    jclass string = (*env)->FindClass(env, "java/lang/String");
    if (!string) return NULL;
    int n = shortcuts ? 3 * role_shortcut_count : role_style_count;
    jobjectArray result = (*env)->NewObjectArray(env, n, string, NULL);
    if (!result) return NULL;
    for (int i = 0; i < n; ++i) {
        const char *name;
        if (shortcuts) {
            const struct role_shortcut *s = &role_shortcuts[i / 3];
            name = i % 3 == 0 ? s->id : i % 3 == 1 ? s->label : role_style_name(s->icon);
        } else {
            name = role_style_name(i);
        }
        jstring text = (*env)->NewStringUTF(env, name);
        if (!text) return NULL;
        (*env)->SetObjectArrayElement(env, result, i, text);
        (*env)->DeleteLocalRef(env, text);
        if ((*env)->ExceptionCheck(env)) return NULL;
    }
    return result;
}

// Names are borrowed for this row only. Long fully-qualified class names
// cannot match a shortcut ID, so avoid transcoding them at all.
static bool read_activity(JNIEnv *env, jobjectArray names, int row, const char *const *handlers,
                          struct role_info *out, jobjectArray icons) {
    jstring name = (*env)->GetObjectArrayElement(env, names, row * 2);
    if (!name) return !(*env)->ExceptionCheck(env);
    jstring activity = (*env)->GetObjectArrayElement(env, names, row * 2 + 1);
    if ((*env)->ExceptionCheck(env)) return false;
    char id[3 * 32 + 1] = {0};
    jsize len = activity ? (*env)->GetStringLength(env, activity) : 0;
    if (len && len <= 32)
        (*env)->GetStringUTFRegion(env, activity, 0, len, id);
    if (activity) (*env)->DeleteLocalRef(env, activity);
    if ((*env)->ExceptionCheck(env)) return false;
    // GetStringUTFRegion need not terminate its output. Keep ordinary
    // package names on the stack and allow up to three bytes per UTF-16 unit.
    len = (*env)->GetStringLength(env, name);
    if (len <= 255) {
        char pkg[3 * 255 + 1];
        memset(pkg, 0, 3 * len + 1);
        (*env)->GetStringUTFRegion(env, name, 0, len, pkg);
        if ((*env)->ExceptionCheck(env)) return false;
        *out = role_classify(pkg, id, handlers);
        if (icons) {
            const char *key = whitesur_icon(pkg, id, out->placement.style);
            if (key) {
                jstring style = (*env)->NewStringUTF(env, key);
                if (!style) return false;
                (*env)->SetObjectArrayElement(env, icons, row, style);
                (*env)->DeleteLocalRef(env, style);
                if ((*env)->ExceptionCheck(env)) return false;
            }
        }
    } else {
        const char *pkg = (*env)->GetStringUTFChars(env, name, NULL);
        if (!pkg) return false;
        *out = role_classify(pkg, id, handlers);
        (*env)->ReleaseStringUTFChars(env, name, pkg);
    }
    (*env)->DeleteLocalRef(env, name);
    return true;
}

JNIEXPORT jint JNICALL API(classify)(JNIEnv *env, jclass cls, jobjectArray names,
        jobjectArray handlers, jboolean themed, jintArray fields, jlongArray placements, jobjectArray icons) {
    (void)cls;
    int count = (*env)->GetArrayLength(env, placements);
    if (count > INT32_MAX / FIELDS || (*env)->GetArrayLength(env, fields) != FIELDS * count ||
        (*env)->GetArrayLength(env, names) != 2 * count ||
        (icons && (*env)->GetArrayLength(env, icons) != count) ||
        (handlers && (*env)->GetArrayLength(env, handlers) != ROLE_HANDLERS)) {
        fail(env, "java/lang/IllegalArgumentException");
        return 0;
    }
    int mask = 0;
    jstring ref[ROLE_HANDLERS] = {0};
    const char *pkg[ROLE_HANDLERS] = {0};
    struct role_info *rows = calloc((size_t)count, sizeof *rows);
    jint *data = NULL;
    jlong *keys = NULL;
    if (count && !rows) {
        fail(env, "java/lang/OutOfMemoryError");
        return 0;
    }
    if (handlers) {
        for (int i = 0; i < ROLE_HANDLERS; ++i) {
            ref[i] = (*env)->GetObjectArrayElement(env, handlers, i);
            if (!ref[i] || !(pkg[i] = (*env)->GetStringUTFChars(env, ref[i], NULL))) {
                fail(env, "java/lang/IllegalArgumentException");
                goto done;
            }
        }
    }
    for (int i = 0; i < count; ++i)
        if (!read_activity(env, names, i, handlers ? pkg : NULL, &rows[i], icons)) goto done;
    mask = roles_choose(rows, count, themed);
    if (!count || !(data = (*env)->GetIntArrayElements(env, fields, NULL))) goto done;
    if (!(keys = (*env)->GetLongArrayElements(env, placements, NULL))) goto done;
    for (int i = 0; i < count; ++i) {
        const struct role_info *r = rows + i;
        jint *p = data + i * FIELDS;
        p[0] = r->placement.style;
        p[1] = role_preload(r);
        p[2] = r->period;
        p[3] = r->theme;
        memcpy(keys + i, &r->placement, sizeof *keys);
    }
done:
    if (keys) (*env)->ReleaseLongArrayElements(env, placements, keys, 0);
    if (data) (*env)->ReleaseIntArrayElements(env, fields, data, 0);
    for (int i = 0; i < ROLE_HANDLERS; ++i)
        if (pkg[i]) (*env)->ReleaseStringUTFChars(env, ref[i], pkg[i]);
    free(rows);
    return mask;
}

JNIEXPORT jintArray JNICALL API(roleLayout)(JNIEnv *env, jclass cls, jlongArray placements,
        jbooleanArray games, jint columns, jint dock) {
    (void)cls;
    int n = (*env)->GetArrayLength(env, placements);
    if (n > INT32_MAX - 4 || (*env)->GetArrayLength(env, games) != n) {
        fail(env, "java/lang/IllegalArgumentException");
        return NULL;
    }
    jintArray result = NULL;
    struct role_placement *apps = calloc((size_t)n, sizeof *apps);
    jint *plan = calloc((size_t)n + 4, sizeof *plan);
    if ((n && !apps) || !plan) goto done;
    if (n) {
        jlong *keys = (*env)->GetLongArrayElements(env, placements, NULL);
        if (!keys) goto done;
        memcpy(apps, keys, (size_t)n * sizeof *apps);
        (*env)->ReleaseLongArrayElements(env, placements, keys, JNI_ABORT);
    }
    jboolean *flags = n ? (*env)->GetBooleanArrayElements(env, games, NULL) : NULL;
    if (n && !flags) goto done;
    int size = roles_layout(apps, flags, n, columns, dock, plan);
    if (flags) (*env)->ReleaseBooleanArrayElements(env, games, flags, JNI_ABORT);
    if (size >= 0) {
        result = (*env)->NewIntArray(env, size);
        if (result) (*env)->SetIntArrayRegion(env, result, 0, size, plan);
    }
done:
    free(plan);
    free(apps);
    if (!result) fail(env, "java/lang/OutOfMemoryError");
    return result;
}
