// SPDX-License-Identifier: GPL-3.0-only
#include "control_edit.h"
#include "gnu23.h"
#include <jni.h>
#include <string.h>
#define API(f) Java_org_glassyass_launcher_ControlEditor_##f

JNIEXPORT void JNICALL API(geometry)(JNIEnv *env, jclass, jintArray out,
        jint width, jint height, jint side, jboolean tablet, jint header, jint footer, jint margin) {
    struct control_edit_grid g = control_edit_grid(width, height, side, tablet, header, footer, margin);
    static_assert(sizeof(struct control_board) == 27 * sizeof(jint), "editor layout");
    jint result[35] = {g.left, g.top, g.small, g.large, g.gap, g.tiles, g.add, g.height};
    bool board = (*env)->GetArrayLength(env, out) >= 35;
    if (board) {
        struct control_board b = control_board(&g, height);
        memcpy(result+8, &b, sizeof b);
    }
    (*env)->SetIntArrayRegion(env, out, 0, board ? 35 : 8, result);
}

JNIEXPORT jint JNICALL API(change)(JNIEnv *env, jclass, jintArray order,
        jint count, jint action, jint index, jint value) {
    jint data[CONTROL_SLOTS];
    (*env)->GetIntArrayRegion(env, order, 0, CONTROL_SLOTS, data);
    if ((*env)->ExceptionCheck(env)) return -1;
    int n = control_change(data, count, action, index, value);
    if (n >= 0) (*env)->SetIntArrayRegion(env, order, 0, CONTROL_SLOTS, data);
    return n;
}

JNIEXPORT jint JNICALL API(editStep)(JNIEnv *env, jclass, jintArray order, jint count,
        jint action, jint index, jint value, jintArray original) {
    if (!order || !original || (*env)->GetArrayLength(env, order) < CONTROL_SLOTS) return -1;
    int saved = (*env)->GetArrayLength(env, original);
    if (saved > CONTROL_SLOTS) return -1;
    jint data[CONTROL_SLOTS], initial[CONTROL_SLOTS];
    (*env)->GetIntArrayRegion(env, order, 0, CONTROL_SLOTS, data);
    if ((*env)->ExceptionCheck(env)) return -1;
    (*env)->GetIntArrayRegion(env, original, 0, saved, initial);
    if ((*env)->ExceptionCheck(env)) return -1;
    int plan = control_edit_step(data, count, action, index, value, initial, saved);
    if (plan >= 0) (*env)->SetIntArrayRegion(env, order, 0, CONTROL_SLOTS, data);
    return plan;
}

JNIEXPORT jboolean JNICALL API(bindEdit)(JNIEnv *env, jclass type, jintArray order, jint count,
        jint action, jint index, jint value, jintArray original, jintArray out) {
    struct control_bindings b;
    jint words[3 + 4*CONTROL_SLOTS];
    static_assert(sizeof words == sizeof b, "ControlEditor bindings");
    if (!out || (*env)->GetArrayLength(env, out) < (jsize)gnu_countof(words) ||
        count < 0 || count > CONTROL_SLOTS) return false;
    // Initial binding has no mutation and includes every empty slot.
    int result = action == -1 ? count | (((1 << CONTROL_SLOTS)-1) << 4) :
        API(editStep)(env, type, order, count, action, index, value, original);
    if (!control_bindings(&b, result) || (*env)->ExceptionCheck(env)) return false;
    int n = 3 + 2*CONTROL_SLOTS + 2*b.updates;
    memcpy(words, &b, n*sizeof *words);
    (*env)->SetIntArrayRegion(env, out, 0, n, words);
    return true;
}

JNIEXPORT jint JNICALL API(swipePage)(JNIEnv *, jclass, jint page, jfloat down, jfloat up, jint threshold) {
    return control_edit_page(page, down, up, threshold);
}

JNIEXPORT jint JNICALL API(navigate)(JNIEnv *, jclass, jint page, jint request,
        jfloat down, jfloat y, jfloat density, jboolean reduced) {
    return control_navigate(page, request, down, y, density, reduced);
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_ControlCatalog_scan(
        JNIEnv *env, jclass, jobject buffer, jint count, jstring needle, jintArray order, jint used) {
    if (!buffer || !needle || count < 0 || used < 0 || used > CONTROL_SLOTS) return -1;
    jlong bytes = (*env)->GetDirectBufferCapacity(env, buffer);
    if (bytes < 8LL*count || bytes > INT32_MAX || bytes%2) return -1;
    if (!count) return 0;
    jint *data = (*env)->GetDirectBufferAddress(env, buffer);
    if (!data || (uintptr_t)data % alignof(jint)) return -1;
    struct control_catalog catalog = {
        .count = count, .length = (int)(bytes/2) - 4*count,
        .matches = data, .ends = data+count, .text = (const uint16_t *)(data+2*count)
    };
    jint slots[CONTROL_SLOTS];
    if (used) {
        if (!order || (*env)->GetArrayLength(env, order) < used) return -1;
        (*env)->GetIntArrayRegion(env, order, 0, used, slots);
        if ((*env)->ExceptionCheck(env)) return -1;
    }
    int length = (*env)->GetStringLength(env, needle);
    const jchar *query = (*env)->GetStringChars(env, needle, nullptr);
    if (!query) return -1;
    int n = order ? control_filter(catalog, query, length, slots, used)
                  : control_packages(catalog, query, length);
    (*env)->ReleaseStringChars(env, needle, query);
    return n;
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_ControlEditorPreview_plan(
        JNIEnv *env, jclass, jintArray out, jintArray grid, jint page, jint width, jint height, jfloat density) {
    struct control_preview p;
    jint words[4 + 8*PREVIEW_CAPACITY];
    static_assert(sizeof words == sizeof p && sizeof(struct control_preview_item) == 8*sizeof(jint));
    if (!out || (*env)->GetArrayLength(env,out) < (jsize)gnu_countof(words)) return;
    struct control_edit_grid g = {};
    if (!page) {
        if (!grid || (*env)->GetArrayLength(env,grid) < 5) return;
        jint fields[5];
        (*env)->GetIntArrayRegion(env,grid,0,5,fields);
        if ((*env)->ExceptionCheck(env)) return;
        g = (struct control_edit_grid){.left=fields[0], .top=fields[1], .small=fields[2],
                                       .large=fields[3], .gap=fields[4]};
    }
    control_preview(&p,&g,page,width,height,density);
    int n = control_preview_words(words,&p,page);
    (*env)->SetIntArrayRegion(env,out,0,n,words);
}
