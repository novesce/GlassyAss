// SPDX-License-Identifier: GPL-3.0-only
#include "find.h"
#include <jni.h>

#define API(f) Java_org_glassyass_launcher_HomeSearch_##f

// One UI-thread buffer per overlay. No retained View or native allocation.
struct find_state {
    struct find_grid grid;
    struct find_history history;
    struct find_pull pull;
};

static struct find_state *state(JNIEnv *env, jobject buffer) {
    if ((*env)->GetDirectBufferCapacity(env, buffer) != (jlong)sizeof(struct find_state))
        return NULL;
    return (*env)->GetDirectBufferAddress(env, buffer);
}

JNIEXPORT jint JNICALL API(stateBytes)(JNIEnv *env, jclass cls) {
    (void)env;
    (void)cls;
    return sizeof(struct find_state);
}

JNIEXPORT void JNICALL API(configure)(JNIEnv *env, jclass cls, jobject buffer, jintArray out,
        jint columns, jint cell, jint icon, jint width, jint height, jboolean tablet, jfloat density) {
    (void)cls;
    struct find_state *s = state(env, buffer);
    if (!s) return;
    struct find_grid g = find_grid(columns, cell, icon, width, height, tablet, density);
    *s = (struct find_state){.grid = g};
    jint values[] = {g.columns, g.pitch, g.icon, g.top, g.cell_top, g.gap, g.label_width};
    (*env)->SetIntArrayRegion(env, out, 0, 7, values);
}

JNIEXPORT void JNICALL API(margins)(JNIEnv *env, jclass cls, jobject buffer, jintArray out,
        jint width, jint surface_width, jint left, jint right, jint padding, jint inset, jint bottom) {
    (void)cls;
    struct find_state *s = state(env, buffer);
    if (!s) return;
    struct find_bounds bounds = {width, surface_width, left, right, padding, inset, bottom};
    struct find_margins m = find_margins(&s->grid, bounds);
    jint values[] = {m.list, m.field};
    (*env)->SetIntArrayRegion(env, out, 0, 2, values);
}

JNIEXPORT jint JNICALL API(hitStart)(JNIEnv *env, jclass cls, jobject buffer,
        jint width, jint padding, jfloat text_width) {
    (void)cls;
    struct find_state *s = state(env, buffer);
    return s ? find_hit(&s->grid, width, padding, text_width) : -1;
}

JNIEXPORT jint JNICALL API(focusOffset)(JNIEnv *env, jclass cls, jint height, jint top, jint row) {
    (void)env;
    (void)cls;
    return find_focus(height, top, row);
}

JNIEXPORT jint JNICALL API(nextChip)(JNIEnv *env, jclass cls, jobject buffer, jint width) {
    (void)cls;
    struct find_state *s = state(env, buffer);
    return s ? find_chip(&s->history, &s->grid, width) : -1;
}

JNIEXPORT jint JNICALL API(pull)(JNIEnv *env, jclass cls, jobject buffer, jint action, jint pointer,
        jfloat x, jfloat y, jint slop, jboolean up, jboolean down, jboolean focused, jboolean has_text) {
    (void)cls;
    struct find_state *s = state(env, buffer);
    if (!s) return FIND_KEEP;
    return find_touch(&s->pull, (struct find_input){.event = action, .pointer = pointer, .slop = slop,
        .x = x, .y = y, .can_up = up, .can_down = down, .focused = focused, .has_text = has_text});
}

JNIEXPORT jint JNICALL API(arrivalFrame)(JNIEnv *env, jclass cls, jfloatArray out,
        jint position, jfloat fraction) {
    (void)cls;
    struct find_arrival a = find_arrival(position, fraction);
    jfloat frame[] = {a.alpha, a.translation};
    (*env)->SetFloatArrayRegion(env, out, 0, 2, frame);
    return a.delay_ms;
}
