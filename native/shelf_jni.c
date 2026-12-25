// SPDX-License-Identifier: GPL-3.0-only
#include <jni.h>
#include <time.h>
#include "shelf.h"
#include "power.h"

#define API(f) Java_org_glassyass_launcher_LibraryShelf_##f

// One direct buffer per EdgeFrame, owned by the view and confined to the UI thread.
struct edge_state {
    struct shelf_edge edge;
    int64_t released;
};

static struct edge_state *state(JNIEnv *env, jobject buffer) {
    if ((*env)->GetDirectBufferCapacity(env, buffer) != (jlong)sizeof(struct edge_state))
        return NULL;
    return (*env)->GetDirectBufferAddress(env, buffer);
}

static int64_t monotonic_ns(void) {
    struct timespec time;
    if (clock_gettime(CLOCK_MONOTONIC, &time) != 0) return -1;
    return (int64_t)time.tv_sec * 1000000000 + time.tv_nsec;
}

// MotionEvent uptime and the Linux monotonic clock exclude suspend.
// Only sampled for a live clock coinciding with a new touch.
static int64_t monotonic_ms(void) {
    struct timespec time;
    if (clock_gettime(CLOCK_MONOTONIC, &time) != 0) return -1;
    return shelf_uptime_ms(time.tv_sec, (uint32_t)time.tv_nsec);
}

JNIEXPORT jint JNICALL API(clockDelay)(JNIEnv *env, jclass cls, jlong down_ms) {
    (void)env;
    (void)cls;
    return shelf_clock_delay(down_ms, monotonic_ms());
}

JNIEXPORT jboolean JNICALL API(clockOverlap)(JNIEnv *env, jclass cls, jlong tick_ms, jlong down_ms) {
    (void)env;
    (void)cls;
    return shelf_clock_overlap(tick_ms, down_ms, monotonic_ms());
}

JNIEXPORT jint JNICALL API(follow)(JNIEnv *env, jclass cls, jint dx, jint previous, jint dy, jint slop) {
    (void)env;
    (void)cls;
    return shelf_follow(dx, previous, dy, slop);
}

JNIEXPORT jint JNICALL API(takeover)(JNIEnv *env, jclass cls, jint down, jint y, jint slop, jint height) {
    (void)env;
    (void)cls;
    return shelf_takeover(down, y, slop, height);
}

JNIEXPORT jint JNICALL API(edgeBytes)(JNIEnv *env, jclass cls) {
    (void)env;
    (void)cls;
    return sizeof(struct edge_state);
}

JNIEXPORT void JNICALL API(resetPull)(JNIEnv *env, jclass cls, jobject buffer) {
    (void)cls;
    struct edge_state *s = state(env, buffer);
    if (s) shelf_reset(&s->edge);
}

JNIEXPORT jint JNICALL API(edgeTouch)(JNIEnv *env, jclass cls, jobject buffer, jfloatArray out,
        jint action, jint target, jfloat x, jfloat y, jboolean can_scroll, jboolean reduced,
        jint slop, jint pull_distance, jfloat opacity) {
    (void)cls;
    struct edge_state *s = state(env, buffer);
    if (!s) return SHELF_PASS;
    struct shelf_effect r = shelf_touch(&s->edge, (struct shelf_input){
        action, target, x, y, can_scroll, reduced, slop, pull_distance, opacity});
    if (r.actions > 0) {
        if (r.actions & SHELF_SPRING) s->released = monotonic_ns();
        if (r.actions & (SHELF_TRANSLATE | SHELF_PREVIEW)) {
            jfloat effect[] = {r.shift, r.preview};
            (*env)->SetFloatArrayRegion(env, out, 0, 2, effect);
        }
    }
    return r.actions;
}

JNIEXPORT jfloat JNICALL API(rebound)(JNIEnv *env, jclass cls, jobject buffer, jboolean attached) {
    (void)cls;
    struct edge_state *s = state(env, buffer);
    if (!s) return 0;
    int64_t now = monotonic_ns();
    if (s->released < 0 || now < s->released) attached = false;
    return shelf_rebound(&s->edge, attached ? now - s->released : 0, attached);
}

JNIEXPORT jlong JNICALL API(canvasBand)(JNIEnv *env, jclass cls, jint count, jint pitch,
                                        jint capacity, jint top, jint height, jint previous) {
    int first = canvas_first(count, pitch, capacity, top, top + height, previous);
    return ((jlong)first << 32) | canvas_margin(pitch, capacity, height);
}

JNIEXPORT jlong JNICALL API(layerRows)(JNIEnv *env, jclass cls, jint rows, jint pitch,
                                       jint budget, jint top, jint bottom) {
    (void)env;
    (void)cls;
    struct shelf_rows range = shelf_layers(rows, pitch, budget, top, bottom);
    return ((jlong)range.first << 32) | range.end;
}

JNIEXPORT jint JNICALL API(searchFrame)(JNIEnv *env, jclass cls, jfloatArray out, jboolean listing,
        jfloat progress, jfloat mode, jfloat body, jint initial, jint span, jint cancel,
        jint hint, jint inset, jboolean rtl) {
    (void)cls;
    struct shelf_search r = shelf_search_frame(listing, progress, mode, body, initial, span,
                                               cancel, hint, inset, rtl);
    jfloat frame[] = {r.mode, r.body, r.hint_x};
    (*env)->SetFloatArrayRegion(env, out, 0, 3, frame);
    return r.width;
}
