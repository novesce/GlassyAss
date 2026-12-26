// SPDX-License-Identifier: GPL-3.0-only
#include <jni.h>
#include <time.h>
#include "shelf.h"
#include "power.h"

#define API(f) Java_org_glassyass_launcher_LibraryShelf_##f

// One direct buffer per EdgeFrame, owned by the view and confined to the UI thread.
struct edge_state {
    struct shelf_edge edge;
    struct shelf_contact contact;
    int64_t released;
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

JNIEXPORT jint JNICALL API(follow)(JNIEnv *, jclass, jint dx, jint previous, jint dy, jint slop) {
    return shelf_follow(dx, previous, dy, slop);
}

JNIEXPORT jint JNICALL API(takeover)(JNIEnv *, jclass, jint down, jint y, jint slop, jint height) {
    return shelf_takeover(down, y, slop, height);
}

JNIEXPORT jint JNICALL API(edgeBytes)(JNIEnv *, jclass) {
    return sizeof(struct edge_state);
}

JNIEXPORT void JNICALL API(resetPull)(JNIEnv *env, jclass, jobject buffer) {
    struct edge_state *s = state(env, buffer);
    if (s) shelf_reset(&s->edge);
}

JNIEXPORT jint JNICALL API(edgeTouch)(JNIEnv *env, jclass, jobject buffer, jfloatArray out,
        jint action, jint target, jfloat x, jfloat y, jboolean can_scroll, jboolean reduced,
        jint slop, jint pull_distance, jfloat opacity) {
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

JNIEXPORT jint JNICALL API(handoff)(JNIEnv *env, jclass, jobject buffer, jfloatArray out,
        jfloat anchor, jfloat y) {
    struct edge_state *s = state(env, buffer);
    if (!s) return SHELF_PASS;
    struct shelf_effect r = shelf_handoff(&s->edge, anchor, y);
    if (r.actions > 0) (*env)->SetFloatArrayRegion(env, out, 0, 1, &r.shift);
    return r.actions;
}

JNIEXPORT jfloat JNICALL API(rebound)(JNIEnv *env, jclass, jobject buffer, jboolean attached) {
    struct edge_state *s = state(env, buffer);
    if (!s) return 0;
    int64_t now = monotonic_ns();
    if (s->released < 0 || now < s->released) attached = false;
    return shelf_rebound(&s->edge, attached ? now - s->released : 0, attached);
}

JNIEXPORT jlong JNICALL API(canvasBand)(JNIEnv *, jclass, jint count, jint pitch,
                                        jint capacity, jint top, jint height, jint previous) {
    int first = canvas_first(count, pitch, capacity, top, top + height, previous);
    return ((jlong)first << 32) | canvas_margin(pitch, capacity, height);
}

JNIEXPORT void JNICALL API(canvasRows)(JNIEnv *env, jclass, jintArray out, jint count,
        jint pitch, jint limit, jint scroll, jint padding, jint height, jint first, jint end) {
    struct shelf_update u = shelf_update(count, pitch, limit, scroll, padding, height,
                                         (struct shelf_rows){first, end});
    jint range[] = {u.band.rows.first, u.band.rows.end, u.band.min_scroll, u.band.max_scroll,
        u.drop[0].first, u.drop[0].end, u.drop[1].first, u.drop[1].end,
        u.add[0].first, u.add[0].end, u.add[1].first, u.add[1].end};
    (*env)->SetIntArrayRegion(env, out, 0, sizeof range / sizeof *range, range);
}

JNIEXPORT jlong JNICALL API(slideRows)(JNIEnv *, jclass, jint count, jint pitch, jint layers,
        jint scroll, jint padding, jfloat shift, jint covered, jint height, jboolean visible) {
    struct shelf_rows range = shelf_slide(count, pitch, layers, scroll, padding, shift,
                                           covered, height, visible);
    return ((jlong)range.first << 32) | range.end;
}

JNIEXPORT jlong JNICALL API(layerRows)(JNIEnv *, jclass, jint rows, jint pitch,
                                       jint budget, jint top, jint bottom) {
    struct shelf_rows range = shelf_layers(rows, pitch, budget, top, bottom);
    return ((jlong)range.first << 32) | range.end;
}

JNIEXPORT jint JNICALL API(searchFrame)(JNIEnv *env, jclass, jfloatArray out, jboolean listing,
        jfloat progress, jfloat mode, jfloat body, jint initial, jint span, jint cancel,
        jint hint, jint inset, jboolean rtl) {
    struct shelf_search r = shelf_search_frame(listing, progress, mode, body, initial, span,
                                               cancel, hint, inset, rtl);
    jfloat frame[] = {r.mode, r.body, r.hint_x};
    (*env)->SetFloatArrayRegion(env, out, 0, 3, frame);
    return r.width;
}

JNIEXPORT jint JNICALL API(targetAt)(JNIEnv *, jclass, jfloat x, jfloat y, jboolean closing,
        jboolean category, jboolean panel, jboolean listing, jboolean body, jboolean results,
        jboolean rail, jint bar_bottom, jfloat left, jfloat top, jfloat right, jfloat bottom) {
    return shelf_target_at((struct shelf_hit){closing, category, panel, listing, body,
        results, rail, bar_bottom, left, top, right, bottom}, x, y);
}

JNIEXPORT jlong JNICALL API(contactStep)(JNIEnv *env, jclass, jobject buffer, jint event,
        jint x, jint y, jint scroll, jint slop, jint height, jboolean follow) {
    struct edge_state *s = state(env, buffer);
    if (!s) return 0;
    struct shelf_adjustment r = shelf_contact_step(&s->contact, event, x, y, scroll, slop, height, follow);
    return ((jlong)r.actions << 32) | (uint32_t)r.value;
}
