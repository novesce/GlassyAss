// SPDX-License-Identifier: GPL-3.0-only
#include "roles.h"
#include "home.h"
#include "launch_shell.h"
#include <jni.h>
#include <stdlib.h>
#include <string.h>

#define API(f) Java_org_glassyass_launcher_Home_##f

static_assert(sizeof(struct role_placement) == sizeof(jlong), "placement size");

static void fail(JNIEnv *env, const char *type) {
    if ((*env)->ExceptionCheck(env)) return;
    jclass cls = (*env)->FindClass(env, type);
    if (cls) (*env)->ThrowNew(env, cls, "Launcher role batch");
}

static bool set_name(JNIEnv *env, jobjectArray out, int i, const char *name) {
    jstring text = (*env)->NewStringUTF(env, name);
    if (!text) return false;
    (*env)->SetObjectArrayElement(env, out, i, text);
    (*env)->DeleteLocalRef(env, text);
    return !(*env)->ExceptionCheck(env);
}

JNIEXPORT jobjectArray JNICALL API(roleNames)(JNIEnv *env, jclass, jboolean shortcuts) {
    jclass string = (*env)->FindClass(env, "java/lang/String");
    if (!string) return nullptr;
    int n = shortcuts ? 3 * role_shortcut_count : role_style_count;
    jobjectArray result = (*env)->NewObjectArray(env, n, string, nullptr);
    if (!result) return nullptr;
    if (shortcuts) {
        for (int i = 0; i < role_shortcut_count; ++i) {
            struct role_columns c = role_columns(i);
            const struct role_shortcut *s = &role_shortcuts[i];
            if (!set_name(env, result, c.id, s->id) || !set_name(env, result, c.label, s->label) ||
                !set_name(env, result, c.icon, role_style_name(s->icon))) return nullptr;
        }
    } else {
        for (int i = 0; i < n; ++i)
            if (!set_name(env, result, i, role_style_name(i))) return nullptr;
    }
    return result;
}

// Names are borrowed for this row only. Long fully-qualified class names
// cannot match a shortcut ID, so avoid transcoding them at all.
static bool read_activity(JNIEnv *env, jobjectArray names, int row, const char *const *handlers,
                          struct role_info *out) {
    jstring name = (*env)->GetObjectArrayElement(env, names, row * 2);
    if (!name) return !(*env)->ExceptionCheck(env);
    jstring activity = (*env)->GetObjectArrayElement(env, names, row * 2 + 1);
    if ((*env)->ExceptionCheck(env)) return false;
    char id[3 * 32 + 1] = {};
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
    } else {
        const char *pkg = (*env)->GetStringUTFChars(env, name, nullptr);
        if (!pkg) return false;
        *out = role_classify(pkg, id, handlers);
        (*env)->ReleaseStringUTFChars(env, name, pkg);
    }
    (*env)->DeleteLocalRef(env, name);
    return true;
}

JNIEXPORT jint JNICALL API(classify)(JNIEnv *env, jclass, jobjectArray names,
        jobjectArray handlers, jboolean themed, jintArray fields, jlongArray placements) {
    int count = (*env)->GetArrayLength(env, placements);
    if (count > INT32_MAX / ROLE_FIELDS || (*env)->GetArrayLength(env, fields) != ROLE_FIELDS * count ||
        (*env)->GetArrayLength(env, names) != 2 * count ||
        (handlers && (*env)->GetArrayLength(env, handlers) != ROLE_HANDLERS)) {
        fail(env, "java/lang/IllegalArgumentException");
        return 0;
    }
    int mask = 0;
    jstring ref[ROLE_HANDLERS] = {};
    const char *pkg[ROLE_HANDLERS] = {};
    struct role_info *rows = calloc((size_t)count, sizeof *rows);
    jint *data = nullptr;
    jlong *keys = nullptr;
    if (count && !rows) {
        fail(env, "java/lang/OutOfMemoryError");
        return 0;
    }
    if (handlers) {
        for (int i = 0; i < ROLE_HANDLERS; ++i) {
            ref[i] = (*env)->GetObjectArrayElement(env, handlers, i);
            if (!ref[i] || !(pkg[i] = (*env)->GetStringUTFChars(env, ref[i], nullptr))) {
                fail(env, "java/lang/IllegalArgumentException");
                goto done;
            }
        }
    }
    for (int i = 0; i < count; ++i)
        if (!read_activity(env, names, i, handlers ? pkg : nullptr, &rows[i])) goto done;
    mask = roles_choose(rows, count, themed);
    if (!count || !(data = (*env)->GetIntArrayElements(env, fields, nullptr))) goto done;
    if (!(keys = (*env)->GetLongArrayElements(env, placements, nullptr))) goto done;
    role_fields(rows, count, handlers ? role_shortcut_count : 0, mask, data);
    for (int i = 0; i < count; ++i)
        memcpy(keys + i, &rows[i].placement, sizeof *keys);
done:
    if (keys) (*env)->ReleaseLongArrayElements(env, placements, keys, 0);
    if (data) (*env)->ReleaseIntArrayElements(env, fields, data, 0);
    for (int i = 0; i < ROLE_HANDLERS; ++i)
        if (pkg[i]) (*env)->ReleaseStringUTFChars(env, ref[i], pkg[i]);
    free(rows);
    return mask;
}

JNIEXPORT jintArray JNICALL API(roleLayout)(JNIEnv *env, jclass, jlongArray placements,
        jbooleanArray games, jint columns, jint dock) {
    int n = (*env)->GetArrayLength(env, placements);
    if (n > INT32_MAX - 4 || (*env)->GetArrayLength(env, games) != n) {
        fail(env, "java/lang/IllegalArgumentException");
        return nullptr;
    }
    jintArray result = nullptr;
    struct role_placement *apps = calloc((size_t)n, sizeof *apps);
    jint *plan = calloc((size_t)n + 4, sizeof *plan);
    if ((n && !apps) || !plan) goto done;
    if (n) {
        jlong *keys = (*env)->GetLongArrayElements(env, placements, nullptr);
        if (!keys) goto done;
        memcpy(apps, keys, (size_t)n * sizeof *apps);
        (*env)->ReleaseLongArrayElements(env, placements, keys, JNI_ABORT);
    }
    jboolean *flags = n ? (*env)->GetBooleanArrayElements(env, games, nullptr) : nullptr;
    if (n && !flags) goto done;
    int size = roles_layout(apps, flags, n, columns, dock, plan);
    if (flags) (*env)->ReleaseBooleanArrayElements(env, games, flags, JNI_ABORT);
    if (size >= 0) {
        role_folders(plan, size);
        result = (*env)->NewIntArray(env, size);
        if (result) (*env)->SetIntArrayRegion(env, result, 0, size, plan);
    }
done:
    free(plan);
    free(apps);
    if (!result) fail(env, "java/lang/OutOfMemoryError");
    return result;
}

JNIEXPORT jintArray JNICALL API(controlsPlan)(JNIEnv *env, jclass, jfloat density) {
    jint data[HOME_CONTROLS];
    home_controls(density, data);
    jintArray out = (*env)->NewIntArray(env, HOME_CONTROLS);
    if (out) (*env)->SetIntArrayRegion(env, out, 0, HOME_CONTROLS, data);
    return out;
}

JNIEXPORT void JNICALL API(optionRows)(JNIEnv *env, jclass, jintArray appearance,
                                      jint palette, jintArray out) {
    jint data[LA_COUNT], rows[HOME_OPTIONS];
    (*env)->GetIntArrayRegion(env, appearance, 0, LA_COUNT, data);
    if ((*env)->ExceptionCheck(env)) return;
    home_options(data, palette, rows);
    (*env)->SetIntArrayRegion(env, out, 0, HOME_OPTIONS, rows);
}

JNIEXPORT void JNICALL API(savePlan)(JNIEnv *env, jclass, jint count, jint pins,
        jboolean preserve, jint position, jint members, jintArray out) {
    jint data[HOME_SAVE_WORDS];
    home_save(count, pins, preserve, position, members, data);
    (*env)->SetIntArrayRegion(env, out, 0, HOME_SAVE_WORDS, data);
}
