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

struct inventory {
    JNIEnv *env;
    jobjectArray names;
    const char *launcher;
    int *scratch, count;
};

static enum role_match compare_component(void *context, int row, int previous) {
    struct inventory *scan = context;
    JNIEnv *env = scan->env;
    for (int part = 0; part < 2; ++part) {
        jstring a = (*env)->GetObjectArrayElement(env, scan->names, 2 * row + part);
        if (!a) return MATCH_FAILED;
        jstring b = (*env)->GetObjectArrayElement(env, scan->names, 2 * previous + part);
        if (!b) return MATCH_FAILED;
        bool same = (*env)->IsSameObject(env, a, b);
        jsize n = (*env)->GetStringLength(env, a);
        if (!same && n == (*env)->GetStringLength(env, b)) {
            const jchar *left = (*env)->GetStringChars(env, a, nullptr);
            if (!left) return MATCH_FAILED;
            const jchar *right = (*env)->GetStringChars(env, b, nullptr);
            same = right && !memcmp(left, right, (size_t)n * sizeof *left);
            (*env)->ReleaseStringChars(env, a, left);
            if (!right) return MATCH_FAILED;
            (*env)->ReleaseStringChars(env, b, right);
        }
        (*env)->DeleteLocalRef(env, a);
        (*env)->DeleteLocalRef(env, b);
        if (!same) return part ? ACTIVITY_ALIAS : DIFFERENT_PACKAGE;
    }
    return SAME_COMPONENT;
}

static bool hash_alias(void *context, int row, unsigned *hash) {
    struct inventory *scan = context;
    JNIEnv *env = scan->env;
    jstring name = (*env)->GetObjectArrayElement(env, scan->names, 2 * row + 1);
    if (!name) return false;
    int n = (*env)->GetStringLength(env, name);
    const jchar *chars = (*env)->GetStringChars(env, name, nullptr);
    if (!chars) return false;
    unsigned h = *hash;
    for (int i = 0; i < n; i++) h = h * 31u + chars[i];
    *hash = h;
    (*env)->ReleaseStringChars(env, name, chars);
    (*env)->DeleteLocalRef(env, name);
    return true;
}

// Names are borrowed for this row only. Long fully-qualified class names
// cannot match a shortcut ID, so avoid transcoding them at all.
static bool read_activity(JNIEnv *env, jobjectArray names, int row, const char *const *handlers,
                          struct role_info *out, struct inventory *scan, jlong *tag) {
    *tag = 0;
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
    char local[3 * 255 + 1];
    const char *pkg = local;
    if (len <= 255) {
        memset(local, 0, 3 * len + 1);
        (*env)->GetStringUTFRegion(env, name, 0, len, local);
        if ((*env)->ExceptionCheck(env)) return false;
    } else if (!(pkg = (*env)->GetStringUTFChars(env, name, nullptr))) return false;
    *out = role_classify(pkg, id, handlers);
    bool index = row < scan->count && strcmp(pkg, scan->launcher);
    if (index)
        *tag = role_inventory(scan->scratch, scan->count, row, pkg, compare_component, hash_alias, scan);
    if (pkg != local) (*env)->ReleaseStringUTFChars(env, name, pkg);
    if (index && !*tag) {
        fail(env, "java/lang/IllegalArgumentException");
        return false;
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
    int visible = handlers ? count - role_shortcut_count : 0;
    if (visible < 0 || visible > (int)(UINT32_MAX >> ROLE_PACKAGE_SHIFT)) {
        fail(env, "java/lang/IllegalArgumentException");
        return 0;
    }
    struct inventory scan = {.env = env, .names = names, .count = visible};
    jstring launcher = nullptr;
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
    if (!count || !(data = (*env)->GetIntArrayElements(env, fields, nullptr))) goto done;
    if (!(keys = (*env)->GetLongArrayElements(env, placements, nullptr))) goto done;
    if (visible) {
        launcher = (*env)->GetObjectArrayElement(env, names, visible * 2);
        if (!launcher || !(scan.launcher = (*env)->GetStringUTFChars(env, launcher, nullptr))) {
            fail(env, "java/lang/IllegalArgumentException");
            goto done;
        }
        scan.scratch = data;
        memset(data, 0, 2 * (size_t)visible * sizeof *data);
    }
    for (int i = 0; i < count; ++i)
        if (!read_activity(env, names, i, handlers ? pkg : nullptr, &rows[i], &scan, keys+i)) goto done;
    mask = roles_choose(rows, count, themed);
    role_fields(rows, count, handlers ? role_shortcut_count : 0, mask, data);
    for (int i = 0; i < count; ++i) {
        data[ROLE_FIELDS * i + 1] |= (jint)keys[i];
        memcpy(keys + i, &rows[i].placement, sizeof *keys);
    }
done:
    if (scan.launcher) (*env)->ReleaseStringUTFChars(env, launcher, scan.launcher);
    if (keys) (*env)->ReleaseLongArrayElements(env, placements, keys, 0);
    if (data) (*env)->ReleaseIntArrayElements(env, fields, data, 0);
    for (int i = 0; i < ROLE_HANDLERS; ++i)
        if (pkg[i]) (*env)->ReleaseStringUTFChars(env, ref[i], pkg[i]);
    free(rows);
    return mask;
}

JNIEXPORT jintArray JNICALL API(roleLayout)(JNIEnv *env, jclass, jlongArray placements,
        jint columns, jint dock) {
    static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__);
    static_assert(__builtin_offsetof(struct role_placement, priority) == 4);
    int n = (*env)->GetArrayLength(env, placements);
    if (n > INT32_MAX - 4) {
        fail(env, "java/lang/IllegalArgumentException");
        return nullptr;
    }
    jintArray result = nullptr;
    jint *plan = calloc((size_t)n + 4, sizeof *plan);
    if (!plan) goto done;
    jlong *keys = n ? (*env)->GetLongArrayElements(env, placements, nullptr) : nullptr;
    if (n && !keys) goto done;
    int size = role_stream((const struct role_placement *)keys, n, columns, dock, plan);
    if (keys) (*env)->ReleaseLongArrayElements(env, placements, keys, JNI_ABORT);
    if (size >= 0) {
        result = (*env)->NewIntArray(env, size);
        if (result) (*env)->SetIntArrayRegion(env, result, 0, size, plan);
    }
done:
    free(plan);
    if (!result) fail(env, "java/lang/OutOfMemoryError");
    return result;
}

JNIEXPORT jintArray JNICALL API(controlsPlan)(JNIEnv *env, jclass, jfloat density, jobjectArray keys) {
    int n = (*env)->GetArrayLength(env, keys);
    if (n > INT32_MAX - HOME_CONTROLS) return nullptr;
    jintArray out = (*env)->NewIntArray(env, HOME_CONTROLS + n);
    if (!out) return nullptr;
    jint *data = (*env)->GetIntArrayElements(env, out, nullptr);
    if (!data) return nullptr;
    home_controls(density, data);
    for (int i = 0; i < n; ++i) {
        jstring name = (*env)->GetObjectArrayElement(env, keys, i);
        if (!name) break;
        const char *key = (*env)->GetStringUTFChars(env, name, nullptr);
        if (!key) break;
        data[HOME_CONTROLS + i] = home_switch(key, false) | (home_switch(key, true) << 16);
        (*env)->ReleaseStringUTFChars(env, name, key);
        (*env)->DeleteLocalRef(env, name);
    }
    (*env)->ReleaseIntArrayElements(env, out, data, 0);
    return out;
}

JNIEXPORT void JNICALL API(optionRows)(JNIEnv *env, jclass, jint percent, jint columns,
                                      jint palette, jintArray out) {
    if (!out || (*env)->GetArrayLength(env, out) < HOME_OPTIONS) return;
    jint data[LA_COUNT], rows[HOME_OPTIONS];
    launch_appearance(percent, columns, data);
    home_options(data, palette, rows);
    (*env)->SetIntArrayRegion(env, out, 0, HOME_OPTIONS, rows);
}

JNIEXPORT void JNICALL API(savePlan)(JNIEnv *env, jclass, jint count, jint pins,
        jboolean preserve, jint position, jint members, jintArray out) {
    jint data[HOME_SAVE_WORDS];
    home_save(count, pins, preserve, position, members, data);
    (*env)->SetIntArrayRegion(env, out, 0, HOME_SAVE_WORDS, data);
}
