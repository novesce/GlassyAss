// SPDX-License-Identifier: GPL-3.0-only
#include "find.h"
#include "ported.h"
#include "routes.h"
#include <jni.h>

#define API(f) Java_org_glassyass_launcher_HomeSearch_##f

// One UI-thread buffer per overlay. No retained View or native allocation.
struct find_state {
    struct find_grid grid;
    struct find_history history;
    struct find_pull pull;
    struct find_display display;
};

static struct find_state *state(JNIEnv *env, jobject buffer) {
    if ((*env)->GetDirectBufferCapacity(env, buffer) != (jlong)sizeof(struct find_state))
        return nullptr;
    return (*env)->GetDirectBufferAddress(env, buffer);
}

JNIEXPORT jint JNICALL API(stateBytes)(JNIEnv *, jclass) {
    return sizeof(struct find_state);
}

JNIEXPORT jfloat JNICALL API(configure)(JNIEnv *env, jclass, jobject buffer, jintArray out,
        jint columns, jint cell, jint icon, jint width, jint height, jboolean tablet, jfloat density, jboolean glass) {
    struct find_state *s = state(env, buffer);
    if (!s) return 1.f;
    struct find_grid g = find_grid(columns, cell, icon, width, height, tablet, density);
    *s = (struct find_state){.grid = g};
    jint values[] = {g.columns, g.pitch, g.icon, g.top, g.cell_top, g.gap, g.label_width,
                     port_find_field_tint(glass), port_find_hit_ripple(glass)};
    (*env)->SetIntArrayRegion(env, out, 0, 9, values);
    return port_find_lens_alpha(glass);
}

JNIEXPORT void JNICALL API(margins)(JNIEnv *env, jclass, jobject buffer, jintArray out,
        jint width, jint surface_width, jint left, jint right, jint padding, jint inset, jint bottom) {
    struct find_state *s = state(env, buffer);
    if (!s) return;
    struct find_bounds bounds = {width, surface_width, left, right, padding, inset, bottom};
    struct find_margins m = find_margins(&s->grid, bounds);
    jint values[] = {m.list, m.field};
    (*env)->SetIntArrayRegion(env, out, 0, 2, values);
}

JNIEXPORT jint JNICALL API(hitStart)(JNIEnv *env, jclass, jobject buffer,
        jint width, jint padding, jfloat text_width) {
    struct find_state *s = state(env, buffer);
    return s ? find_hit(&s->grid, width, padding, text_width) : -1;
}

JNIEXPORT jint JNICALL API(focusOffset)(JNIEnv *, jclass, jint height, jint top, jint row) {
    return find_focus(height, top, row);
}

JNIEXPORT jint JNICALL API(nextChip)(JNIEnv *env, jclass, jobject buffer, jint width) {
    struct find_state *s = state(env, buffer);
    return s ? find_chip(&s->history, &s->grid, width) : -1;
}

JNIEXPORT jint JNICALL API(chipPlan)(JNIEnv *env, jclass, jobject buffer, jintArray widths, jint n) {
    struct find_state *s = state(env, buffer);
    if (!s || !widths || n < 0 || n > (*env)->GetArrayLength(env, widths)) return 0;
    jint *data = (*env)->GetIntArrayElements(env, widths, nullptr);
    if (!data) return 0;
    int count = find_chips(&s->grid, data, n);
    (*env)->ReleaseIntArrayElements(env, widths, data, 0);
    return count;
}

JNIEXPORT void JNICALL API(suggestionPlan)(JNIEnv *env, jclass, jintArray out, jint available,
        jint columns, jint pitch) {
    struct route_list p = route_suggestions(available, columns);
    jint plan[FIND_SUGGEST_WORDS] = {};
    find_suggestions(plan, p.first, p.total, pitch);
    (*env)->SetIntArrayRegion(env, out, 0, FIND_SUGGEST_WORDS, plan);
}

JNIEXPORT jint JNICALL API(resultPlan)(JNIEnv *env, jclass, jobject buffer, jintArray out,
        jintArray indices, jint available, jboolean expanded, jboolean previous, jboolean reduced,
        jint width, jint padding, jfloat text_width) {
    struct find_state *s = state(env, buffer);
    if (!s || !indices || !out || (*env)->GetArrayLength(env, out) < FIND_BIND_WORDS ||
        (unsigned)available > FIND_RESULTS || (*env)->GetArrayLength(env, indices) < available)
        return -1;
    struct route_list rows = route_results(available);
    jint ids[FIND_RESULTS];
    (*env)->GetIntArrayRegion(env, indices, 0, available, ids);
    if (!previous) s->display.count = 0;
    jint plan[FIND_BIND_WORDS] = {};
    find_bind(plan, &s->display, ids, rows.first, rows.total, expanded, reduced);
    (*env)->SetIntArrayRegion(env, out, 0, FIND_BIND_WORDS, plan);
    return find_hit(&s->grid, width, padding, text_width);
}

JNIEXPORT jint JNICALL API(pull)(JNIEnv *env, jclass, jobject buffer, jint action, jint pointer,
        jfloat x, jfloat y, jint slop, jboolean up, jboolean down, jboolean focused, jboolean has_text) {
    struct find_state *s = state(env, buffer);
    if (!s) return FIND_KEEP;
    return find_touch(&s->pull, (struct find_input){.event = action, .pointer = pointer, .slop = slop,
        .x = x, .y = y, .can_up = up, .can_down = down, .focused = focused, .has_text = has_text});
}

JNIEXPORT void JNICALL API(arrivalFrame)(JNIEnv *env, jclass, jfloatArray out, jfloat fraction) {
    struct find_arrival a = find_arrival(0, fraction);
    jfloat frame[] = {a.alpha, a.translation};
    (*env)->SetFloatArrayRegion(env, out, 0, 2, frame);
}
