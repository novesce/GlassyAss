// SPDX-License-Identifier: GPL-3.0-only
#include "home.h"
#include "control_edge.h"

// The frame is the first ten native-order floats in the view-owned buffer.
struct shared_panel {
    jfloat frame[10];
    int side;
    struct panel_host host;
};
_Static_assert(sizeof(jfloat) == 4, "Android float layout");
#include <jni.h>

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
    if (event == PANEL_DOWN)
        shared->side = !p->kind && !veto ? target : 0;
    else if (event == PANEL_MOVE && shared->side) {
        int direction = cc_direction(shared->side, x - p->x0, y - p->y0, slop);
        if (direction != 0) shared->side = 0;
        if (direction > 0)
            return 6; // Control Center owns this stream, before Search or pager capture.
    } else if (event != PANEL_MOVE)
        shared->side = 0;
    struct home *h = (struct home *)(intptr_t)ptr;
    struct panel_surface s = {.edges = -1};
    if ((event == PANEL_DOWN || event == PANEL_MOVE || event == PANEL_UP || event == PANEL_DIRECT)
        && h && h->pages) {
        s = (struct panel_surface){.motion = &h->panel, .width = h->g.width, .height = h->g.height,
                                   .inset = h->panel_inset, .cell = h->g.cell_w};
        if (event == PANEL_DOWN || (event == PANEL_MOVE && (!p->captured || !h->panel.kind)))
            s.edges = home_edges(h);
        if (slop > 0 && ((event == PANEL_MOVE && !p->captured) || (event == PANEL_DIRECT && !p->kind)))
            h->touch_slop = slop;
    }
    struct panel_input in = {.event = event, .x = x, .y = y, .ms = ms, .slop = slop,
                             .target = target, .veto = veto};
    // RESET draws the outgoing view once at zero before Java removes it.
    int kind = p->kind;
    float span = p->span;
    enum panel_action action = panel_step(p, s, in);
    if (action == PANEL_CAPTURE || action == PANEL_DRAW || action == PANEL_SETTLE) {
        struct panel_frame f = panel_transform(event == PANEL_RESET ? kind : p->kind,
                                               event == PANEL_RESET ? span : p->span, p->visible, reduced);
        jfloat values[] = {p->kind, p->progress, p->visible, f.panel_x, f.panel_y, f.home_x, f.scale,
                           f.home_alpha, p->animation.open, p->animation.duration};
        for (int i = 0; i < 10; ++i) shared->frame[i] = values[i];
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
