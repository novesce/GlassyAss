// SPDX-License-Identifier: GPL-3.0-only
#include "control_edit.h"
#include "ported.h"
#include "gnu23.h"
#include <jni.h>
#include <string.h>
#define API(f) Java_org_glassyass_launcher_ControlEditor_##f

static jint preview(JNIEnv *env, jintArray out, const struct control_edit_grid *g,
                    int page, int width, int height, float density) {
    struct control_preview p;
    jint words[PREVIEW_WORDS];
    control_preview(&p,g,page,width,height,density);
    int n = control_preview_pack(words,&p,page);
    (*env)->SetIntArrayRegion(env,out,0,n,words);
    return n;
}

JNIEXPORT jint JNICALL API(geometry)(JNIEnv *env, jclass, jintArray out, jintArray commands,
        jint width, jint height, jboolean tablet, jint header, jint footer, jint margin) {
    struct control_edit_grid g = control_edit_grid(width,height,port_control_board_short_side(width,height),tablet,header,footer,margin);
    struct control_board b = control_board(&g,height);
    jint result[35] = {g.left, g.top, g.small, g.large, g.gap, g.tiles, g.add, g.height,
                       b.padding, b.remove, b.height};
    for (int i=0; port_control_board_has_slot(i); ++i) {
        result[port_control_board_left_word(i)] = b.slots[i].x;
        result[port_control_board_top_word(i)] = b.slots[i].y;
    }
    (*env)->SetIntArrayRegion(env,out,0,35,result);
    if ((*env)->ExceptionCheck(env)) return 0;
    return preview(env,commands,&g,0,0,0,0);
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

// Copy each label straight into its final UTF-16 span. No concatenation,
// terminators, or modified UTF-8 conversion (labels may contain NUL).
JNIEXPORT jboolean JNICALL Java_org_glassyass_launcher_ControlCatalog_pack(
        JNIEnv *env, jclass, jobject buffer, jobjectArray labels) {
    if (!buffer || !labels) return false;
    int count = (*env)->GetArrayLength(env, labels);
    struct control_catalog_layout layout;
    if (!control_catalog_layout(&layout,count,(*env)->GetDirectBufferCapacity(env,buffer))) return false;
    if (!count) return !layout.length;
    unsigned char *data = (*env)->GetDirectBufferAddress(env,buffer);
    if (!data || (uintptr_t)data % alignof(jint)) return false;
    jint *ends = (jint *)(data+layout.ends);
    jchar *text = (jchar *)(data+layout.text);
    int at = 0;
    for (int i=0; port_controls_catalog_more(i,count); ++i) {
        jstring label = (*env)->GetObjectArrayElement(env,labels,i);
        if (!label) return false;
        int n = (*env)->GetStringLength(env,label);
        if (n > layout.length-at) return false;
        if (n) (*env)->GetStringRegion(env,label,0,n,text+at);
        (*env)->DeleteLocalRef(env,label);
        if ((*env)->ExceptionCheck(env)) return false;
        ends[i] = at += n;
    }
    return at == layout.length;
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_ControlCatalog_scan(
        JNIEnv *env, jclass, jobject buffer, jint count, jstring needle, jintArray order, jint used) {
    if (!buffer || !needle || used < 0 || used > CONTROL_SLOTS) return -1;
    struct control_catalog_layout layout;
    if (!control_catalog_layout(&layout,count,(*env)->GetDirectBufferCapacity(env,buffer))) return -1;
    if (!count) return 0;
    unsigned char *data = (*env)->GetDirectBufferAddress(env, buffer);
    if (!data || (uintptr_t)data % alignof(jint)) return -1;
    struct control_catalog catalog = {
        .count = count, .length = layout.length, .matches = (jint *)data,
        .ends = (jint *)(data+layout.ends), .text = (jchar *)(data+layout.text)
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

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_ControlEditorPreview_plan(
        JNIEnv *env, jclass, jintArray out, jintArray grid, jint page, jint width, jint height, jfloat density) {
    struct control_edit_grid g = {};
    if (!page) {
        if (!grid || (*env)->GetArrayLength(env,grid) < 5) return 0;
        jint fields[5];
        (*env)->GetIntArrayRegion(env,grid,0,5,fields);
        if ((*env)->ExceptionCheck(env)) return 0;
        g = (struct control_edit_grid){.left=fields[0], .top=fields[1], .small=fields[2],
                                       .large=fields[3], .gap=fields[4]};
    }
    return preview(env,out,&g,page,width,height,density);
}
