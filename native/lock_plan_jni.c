// SPDX-License-Identifier: GPL-3.0-only
#include "lock_plan.h"
#include <jni.h>

// Read package names only on the initial picker. No package lookups or
// string pointers survive this call. Modified UTF-8 is exact for ASCII IDs.
static bool priorities(JNIEnv *env, jobjectArray names, jbyte *state, int count) {
    for (int i = 0; i < count; ++i) {
        if (state[i] & LOCK_REQUIRED) continue;
        jstring name = (*env)->GetObjectArrayElement(env, names, i);
        if (!name) return false;
        int length = (*env)->GetStringLength(env, name);
        if (length <= 33) {
            char id[3 * 33 + 1] = {};
            (*env)->GetStringUTFRegion(env, name, 0, length, id);
            if ((*env)->ExceptionCheck(env)) return false;
            state[i] |= lock_priority(id);
        }
        (*env)->DeleteLocalRef(env, name);
    }
    return true;
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_LockPanel_screenPlan(
        JNIEnv *env, jclass, jbyteArray sections, jintArray indices, jobjectArray packages,
        jboolean locked, jintArray layout, jint line, jintArray screen, jintArray selection, jint page, jboolean category,
        jint first, jboolean preserve, jboolean rtl, jboolean reduced) {
    int count = (*env)->GetArrayLength(env, sections);
    if ((*env)->GetArrayLength(env, indices) != count ||
        (packages && (*env)->GetArrayLength(env, packages) != count) ||
        (*env)->GetArrayLength(env, layout) < LOCK_LAYOUT_SIZE ||
        (*env)->GetArrayLength(env, screen) < LS_WORDS ||
        (unsigned)page > LP_SETTINGS || (page == LP_PICK) != (packages != nullptr)) return 0;
    struct lock_group group = {};
    bool grouped = page == LP_PICK || page == LP_HOME || page == LP_SELECT;
    if (grouped && count) {
        jbyte *state = (*env)->GetByteArrayElements(env, sections, nullptr);
        if (!state) return 0;
        if (packages && !priorities(env, packages, state, count)) {
            (*env)->ReleaseByteArrayElements(env, sections, state, JNI_ABORT);
            return 0;
        }
        jint *order = (*env)->GetPrimitiveArrayCritical(env, indices, nullptr);
        if (order) {
            group = lock_group_rows(state, order, count, packages != nullptr, locked);
            (*env)->ReleasePrimitiveArrayCritical(env, indices, order, 0);
        }
        (*env)->ReleaseByteArrayElements(env, sections, state, 0);
        if (!order) return 0;
    }
    if (grouped) {
        jint values[LOCK_LAYOUT_SIZE];
        lock_summary(values, group.protected_count, locked, line);
        (*env)->SetIntArrayRegion(env, layout, LOCK_SUMMARY, LOCK_SCALE - LOCK_SUMMARY, values + LOCK_SUMMARY);
        if ((*env)->ExceptionCheck(env)) return 0;
        jint counts[] = {group.protected_count, group.selected};
        (*env)->SetIntArrayRegion(env, layout, LOCK_TOTAL, 2, counts);
        if ((*env)->ExceptionCheck(env)) return 0;
    }
    jint blocks[LS_WORDS];
    int n = lock_screen_plan(blocks, (struct lock_screen){
        page, group.shown, first, locked, category, preserve, rtl, reduced});
    (*env)->SetIntArrayRegion(env, screen, 0, n, blocks);
    if (blocks[LS_DRAFT] && !(*env)->ExceptionCheck(env)) {
        jint footer[LD_WORDS];
        lock_decision(footer, page, group.selected, -1, locked, false, category);
        (*env)->SetIntArrayRegion(env, selection, 0, LD_WORDS, footer);
    }
    return group.shown;
}

// Combine target collection and presentation in the same call. Pin only
// during the linear scan. A mismatched draft must never open a prompt.
JNIEXPORT jintArray JNICALL Java_org_glassyass_launcher_LockPanel_commandPlan(
        JNIEnv *env, jclass, jintArray plan, jintArray indices, jbyteArray sections,
        jint shown, jint n, jboolean locked, jint page, jboolean all, jboolean category) {
    if (n <= 0 || n > shown || shown > (*env)->GetArrayLength(env, indices) ||
        shown > (*env)->GetArrayLength(env, sections)) return nullptr;
    jintArray result = (*env)->NewIntArray(env, n);
    if (!result) return nullptr;
    bool ok = false;
    jint *out = (*env)->GetPrimitiveArrayCritical(env, result, nullptr);
    if (!out) return nullptr;
    jint *order = (*env)->GetPrimitiveArrayCritical(env, indices, nullptr);
    if (order) {
        jbyte *state = (*env)->GetPrimitiveArrayCritical(env, sections, nullptr);
        if (state) {
            ok = lock_targets(out, n, order, state, shown, all);
            (*env)->ReleasePrimitiveArrayCritical(env, sections, state, JNI_ABORT);
        }
        (*env)->ReleasePrimitiveArrayCritical(env, indices, order, JNI_ABORT);
    }
    (*env)->ReleasePrimitiveArrayCritical(env, result, out, 0);
    if (!ok) return nullptr;
    jint values[LD_WORDS];
    lock_decision(values, page, n, -1, locked, all, category);
    (*env)->SetIntArrayRegion(env, plan, 0, LD_WORDS, values);
    return result;
}
