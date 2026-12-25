// SPDX-License-Identifier: GPL-3.0-only
#include "home.h"
#include "control_edge.h"
#include <jni.h>

// The frame is the first nine native-order floats in the view-owned buffer.
struct shared_panel {
    jfloat frame[9];
    int side;
    struct panel_host host;
};
_Static_assert(sizeof(jfloat) == 4, "Android float layout");

#define HOST(f) Java_org_glassyass_launcher_PanelHost_##f
#define SWIPE(f) Java_org_glassyass_launcher_Swipe_##f

// Private direct buffers keep state tied to each view's lifetime.
static void *state(JNIEnv *env, jobject buffer, jlong bytes) {
    if ((*env)->GetDirectBufferCapacity(env, buffer) != bytes)
        return NULL;
    return (*env)->GetDirectBufferAddress(env, buffer);
}

JNIEXPORT jint JNICALL HOST(stateBytes)(JNIEnv *env, jclass cls) {
    (void)env;
    (void)cls;
    return sizeof(struct shared_panel);
}

JNIEXPORT jint JNICALL HOST(panelStep)(JNIEnv *env, jclass cls, jobject buffer, jlong ptr,
        jint event, jint slop, jint target, jboolean veto, jfloat x, jfloat y, jlong ms, jboolean reduced) {
    (void)cls;
    struct shared_panel *shared = state(env, buffer, sizeof *shared);
    if (!shared)
        return PANEL_BLOCK;
    struct panel_host *p = &shared->host;
    struct home *h = (struct home *)(intptr_t)ptr;
    struct panel_surface s = {.edges = -1};
    if ((event == PANEL_DOWN || event == PANEL_SWITCH || event == PANEL_MOVE || event == PANEL_UP ||
         event == PANEL_CANCEL || event == PANEL_DIRECT)
        && h && h->pages) {
        s = (struct panel_surface){.motion = &h->panel, .width = h->g.width, .height = h->g.height,
                                   .inset = h->panel_inset, .cell = h->g.cell_w};
        if (event == PANEL_DOWN || (event == PANEL_MOVE && (!p->captured || !h->panel.kind)))
            s.edges = home_edges(h);
        if (slop > 0 && ((event == PANEL_MOVE && !p->captured) || (event == PANEL_DIRECT && !p->kind)))
            h->touch_slop = slop;
    }
    if (event == PANEL_DOWN) {
        shared->side = !p->kind && !veto && s.edges >= 0 ? target : 0;
    } else if (event == PANEL_MOVE && !p->captured && !p->kind && s.edges >= 0) {
        // Only the held dot strip repeats. The Search pill still permits
        // a pull down, and a pager that has captured keeps its stream.
        if (h->indicator_down && h->indicator.repeat_ns)
            return PANEL_BLOCK;
        if (shared->side) {
            int direction = cc_direction(shared->side, x - p->x0, y - p->y0, slop);
            if (direction)
                shared->side = 0;
            if (direction > 0)
                return PANEL_CONTROL;
            // Panel slop is inclusive. Wait on the edge until it decides,
            // otherwise it can steal a panel already mounted at exact slop.
            veto = direction == 0;
        }
    } else if (event != PANEL_SWITCH)
        shared->side = 0;
    struct panel_input in = {.event = event, .x = x, .y = y, .ms = ms, .slop = slop,
                             .target = target, .veto = veto, .reduced = reduced};
    // RESET draws the outgoing view once at zero before Java removes it.
    int kind = p->kind;
    float span = p->span;
    enum panel_action action = panel_step(p, s, in);
    if (action == PANEL_CAPTURE || action == PANEL_DRAW || action == PANEL_SETTLE) {
        struct panel_frame f = panel_transform(event == PANEL_RESET ? kind : p->kind,
                                               event == PANEL_RESET ? span : p->span, p->progress, reduced);
        jfloat values[] = {p->kind, p->progress, f.panel_x, f.panel_y, f.home_x, f.scale,
                           f.home_alpha, p->animation.open, p->animation.duration};
        for (int i = 0; i < 9; ++i) shared->frame[i] = values[i];
    }
    return action;
}

JNIEXPORT jint JNICALL SWIPE(stateBytes)(JNIEnv *env, jclass cls) {
    (void)env;
    (void)cls;
    return sizeof(struct swipe);
}

JNIEXPORT void JNICALL SWIPE(startSwipe)(JNIEnv *env, jclass cls, jobject buffer,
        jint page, jint scroll, jint slop, jfloat x, jfloat y, jboolean settling) {
    (void)cls;
    struct swipe *s = state(env, buffer, sizeof *s);
    if (s)
        swipe_begin(s, page, scroll, slop, x, y, settling);
}

JNIEXPORT jboolean JNICALL SWIPE(moveSwipe)(JNIEnv *env, jclass cls, jobject buffer, jintArray out,
        jfloat x, jfloat y, jint width, jint count, jboolean right_only) {
    (void)cls;
    struct swipe *s = state(env, buffer, sizeof *s);
    if (!s)
        return false;
    swipe_move(s, x, y, right_only);
    jint values[] = {s->raw, page_pixel(s->raw, width, count)};
    (*env)->SetIntArrayRegion(env, out, 0, 2, values);
    return s->active;
}

JNIEXPORT void JNICALL SWIPE(endSwipe)(JNIEnv *env, jclass cls, jobject buffer, jintArray out,
        jint width, jint count, jfloat x, jint speed, jfloat density, jboolean tablet, jboolean up) {
    (void)cls;
    struct swipe *s = state(env, buffer, sizeof *s);
    if (!s)
        return;
    struct release r = {s->start, 270};
    if (up && s->active) {
        struct swipe_distance d = swipe_distance(s, x);
        r = page_release(s->start, count, width, s->raw, d.dx, d.travel, speed, density, s->slop, tablet);
    }
    jint values[] = {r.target, r.ms};
    (*env)->SetIntArrayRegion(env, out, 0, 2, values);
}

JNIEXPORT void JNICALL SWIPE(switchPointer)(JNIEnv *env, jclass cls, jobject buffer, jfloat x, jfloat y) {
    (void)cls;
    struct swipe *s = state(env, buffer, sizeof *s);
    if (!s) return;
    s->last = s->x0 = x;
    s->y0 = y;
    s->residue = 0;
}
