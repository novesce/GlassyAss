// SPDX-License-Identifier: GPL-3.0-only
#include <jni.h>
#include <time.h>
#include "shelf.h"
#include "ported.h"

#define API(f) Java_org_glassyass_launcher_LibraryShelf_##f

JNIEXPORT jint JNICALL API(rowWindows)(JNIEnv *env, jclass, jintArray out, jint count,
        jint pitch, jint capacity, jint padding, jint height) {
    jsize words = (*env)->GetArrayLength(env, out);
    jint *data = (*env)->GetPrimitiveArrayCritical(env, out, nullptr);
    if (!data) return 0;
    int n = shelf_windows(data, words, count, pitch, capacity, padding, height);
    (*env)->ReleasePrimitiveArrayCritical(env, out, data, 0);
    return n;
}

// One direct buffer per EdgeFrame, owned by the view and confined to the UI thread.
struct edge_state {
    struct shelf_edge edge;
    struct shelf_contact contact;
    int64_t released;
    struct shelf_sample sample;
};

static struct edge_state *state(JNIEnv *env, jobject buffer) {
    if ((*env)->GetDirectBufferCapacity(env, buffer) != (jlong)sizeof(struct edge_state))
        return nullptr;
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

JNIEXPORT jint JNICALL API(clockDelay)(JNIEnv *, jclass, jlong down_ms) {
    return shelf_clock_delay(down_ms, monotonic_ms());
}

JNIEXPORT jboolean JNICALL API(clockOverlap)(JNIEnv *, jclass, jlong tick_ms, jlong down_ms) {
    return shelf_clock_overlap(tick_ms, down_ms, monotonic_ms());
}

JNIEXPORT jint JNICALL API(edgeBytes)(JNIEnv *, jclass) {
    return sizeof(struct edge_state);
}

JNIEXPORT void JNICALL API(resetPull)(JNIEnv *env, jclass, jobject buffer) {
    struct edge_state *s = state(env, buffer);
    if (s) shelf_reset(&s->edge);
}

JNIEXPORT jint JNICALL API(beginEdge)(JNIEnv *env, jclass, jobject buffer,
        jfloat x, jfloat y, jboolean closing, jboolean category, jboolean panel,
        jboolean listing, jboolean body, jboolean results, jboolean rail,
        jint bar_bottom, jfloat left, jfloat top, jfloat right, jfloat height, jfloat origin) {
    struct edge_state *s = state(env, buffer);
    return s ? shelf_begin_region(&s->edge, (struct shelf_hit){closing, category, panel,
        listing, body, results, rail, bar_bottom, left, top, right, height}, x, y, origin) : SO_NONE;
}

JNIEXPORT jlong JNICALL API(edgePlan)(JNIEnv *env, jclass, jobject buffer, jfloatArray out,
        jint action, jfloat x, jfloat y, jboolean can_scroll, jboolean reduced, jint slop,
        jint distance, jfloat opacity, jboolean tracking, jfloat anchor, jint scroll) {
    struct edge_state *s = state(env, buffer);
    if (!s) return 0;
    float effect[SHELF_PULL_WORDS];
    jlong result = shelf_dispatch(&s->edge, &s->contact, (struct shelf_input){
        action, SHELF_NONE, x, y, can_scroll, reduced, slop, distance, opacity},
        tracking, anchor, scroll, effect);
    int plan = result >> 40;
    if (plan >= SD_DRAG) {
        int op = port_listing_edge_operation(plan);
        if (port_listing_start_rebound(op)) {
            s->released = monotonic_ns();
            s->sample = (struct shelf_sample){};
        }
        if (port_listing_update_preview(plan) || op < SD_SPRING)
            (*env)->SetFloatArrayRegion(env, out, 0, port_listing_update_preview(plan) ? SHELF_PULL_WORDS : 1, effect);
    }
    return result;
}

JNIEXPORT jfloat JNICALL API(rebound)(JNIEnv *env, jclass, jobject buffer, jboolean attached, jboolean direct) {
    struct edge_state *s = state(env, buffer);
    if (!s) return 0;
    int64_t now = monotonic_ns();
    if (s->released < 0 || now < s->released) attached = false;
    return shelf_present(&s->edge, &s->sample, attached ? now - s->released : 0, attached, direct);
}

JNIEXPORT jlong JNICALL API(contactStep)(JNIEnv *env, jclass, jobject buffer, jint event,
        jint x, jint y, jint scroll, jint slop, jint height, jboolean follow) {
    struct edge_state *s = state(env, buffer);
    if (!s) return 0;
    struct shelf_adjustment r = shelf_contact_step(&s->contact, event, x, y, scroll, slop, height, follow);
    return ((jlong)r.actions << 32) | (uint32_t)r.value;
}
