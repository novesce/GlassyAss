// SPDX-License-Identifier: GPL-3.0-only
#include "home.h"
#include "control_edge.h"
#include "routes.h"
#include "ported.h"
#include <stddef.h>
#include <jni.h>

struct shared_panel {
    struct route_display display;
    int32_t updates;
    bool delivered;
    int side;
    struct panel_host host;
};
static_assert(offsetof(struct route_display, duration) == 24);
static_assert(offsetof(struct route_display, closing) == 28);
static_assert(sizeof(struct route_backdrop) == 8);
static_assert(offsetof(struct route_display, layer) == 32);
static_assert(offsetof(struct route_display, tint) == 48);
static_assert(offsetof(struct shared_panel, updates) == 52);

#define HOST(f) Java_org_glassyass_launcher_PanelHost_##f
#define SWIPE(f) Java_org_glassyass_launcher_Swipe_##f

// Private direct buffers keep state tied to each view's lifetime.
static void *state(JNIEnv *env, jobject buffer, jlong bytes) {
    if ((*env)->GetDirectBufferCapacity(env, buffer) != bytes)
        return nullptr;
    return (*env)->GetDirectBufferAddress(env, buffer);
}

JNIEXPORT jint JNICALL HOST(stateBytes)(JNIEnv *, jclass) {
    return sizeof(struct shared_panel);
}

static int dispatch(struct shared_panel *shared, struct panel_surface s, struct panel_input in) {
    struct panel_host *p = &shared->host;
    enum panel_event event = in.event;
    // RESET draws the outgoing view once at zero before Java removes it.
    int kind = p->kind;
    float span = p->span;
    enum panel_action action = panel_step(p, s, in);
    if (port_panel_draw(action)) {
        int displayed = event == PANEL_RESET ? kind : p->kind;
        struct panel_frame f = panel_transform(displayed, event == PANEL_RESET ? span : p->span,
                                               p->progress, in.reduced);
        struct route_display next = route_display(p, displayed, f);
        // A settle can change the retained frame without displaying it.
        // Never compare the next frame against an undelivered value.
        bool incremental = shared->delivered && event != PANEL_RESET && action != PANEL_CAPTURE;
        shared->updates = route_updates(incremental ? &shared->display : nullptr, &next);
        shared->display = next;
        shared->delivered = action != PANEL_SETTLE && event != PANEL_RESET;
    }
    return event == PANEL_MOVE ? route_move_action(action) : (int)action;
}

// Animation ticks, rest and reset never consult Home, touch slop, widget
// coordinates or shortcut preferences. Keep them off the gesture bridge.
JNIEXPORT jint JNICALL HOST(panelFrame)(JNIEnv *env, jclass, jobject buffer,
        jint event, jfloat fraction, jboolean reduced) {
    struct shared_panel *shared = state(env, buffer, sizeof *shared);
    if (!shared || event < PANEL_FRAME || event > PANEL_RESET) return PANEL_PASS;
    shared->side = 0;
    return dispatch(shared, (struct panel_surface){.edges = -1},
                    (struct panel_input){.event = event, .x = fraction, .reduced = reduced});
}

JNIEXPORT jint JNICALL HOST(panelStep)(JNIEnv *env, jclass, jobject buffer, jlong ptr,
        jint event, jint slop, jint target, jboolean veto, jfloat x, jfloat y, jlong ms, jboolean reduced,
        jboolean editing, jint up, jint down, jfloat dx, jfloat dy) {
    struct shared_panel *shared = state(env, buffer, sizeof *shared);
    if (!shared)
        return PANEL_BLOCK;
    if (port_panel_move(event)) {
        // MOVE has no navigation target. A nonzero value means that dx
        // and dy are relative to an actual hosted widget's DOWN event.
        if (target && panel_widget_drag(dx, dy, slop)) return PANEL_WIDGET;
        target = route_shortcuts(editing, up, down);
    }
    struct panel_host *p = &shared->host;
    struct home *h = (struct home *)(intptr_t)ptr;
    struct panel_surface s = {.edges = -1};
    if ((port_panel_new_touch(event) || event == PANEL_MOVE || event == PANEL_UP ||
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
                return route_move_action(PANEL_CONTROL);
            // Panel slop is inclusive. Wait on the edge until it decides,
            // otherwise it can steal a panel already mounted at exact slop.
            veto = direction == 0;
        }
    } else if (event != PANEL_SWITCH)
        shared->side = 0;
    struct panel_input in = {.event = event, .x = x, .y = y, .ms = ms, .slop = slop,
                             .target = target, .veto = veto, .reduced = reduced};
    return dispatch(shared, s, in);
}

JNIEXPORT jint JNICALL SWIPE(stateBytes)(JNIEnv *, jclass) {
    return sizeof(struct swipe);
}

JNIEXPORT void JNICALL SWIPE(startSwipe)(JNIEnv *env, jclass, jobject buffer,
        jint page, jint scroll, jint slop, jfloat x, jfloat y, jboolean settling) {
    struct swipe *s = state(env, buffer, sizeof *s);
    if (s)
        swipe_begin(s, page, scroll, slop, x, y, settling);
}

JNIEXPORT jboolean JNICALL SWIPE(moveSwipe)(JNIEnv *env, jclass, jobject buffer, jintArray out,
        jfloat x, jfloat y, jint width, jint count, jboolean right_only) {
    struct swipe *s = state(env, buffer, sizeof *s);
    if (!s)
        return false;
    swipe_move(s, x, y, right_only);
    jint values[] = {s->raw, page_pixel(s->raw, width, count)};
    (*env)->SetIntArrayRegion(env, out, 0, 2, values);
    return s->active;
}

JNIEXPORT void JNICALL SWIPE(endSwipe)(JNIEnv *env, jclass, jobject buffer, jintArray out,
        jint width, jint count, jfloat x, jint speed, jfloat density, jboolean tablet, jboolean up) {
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

JNIEXPORT void JNICALL SWIPE(switchPointer)(JNIEnv *env, jclass, jobject buffer, jfloat x, jfloat y) {
    struct swipe *s = state(env, buffer, sizeof *s);
    if (!s) return;
    s->last = s->x0 = x;
    s->y0 = y;
    s->residue = 0;
}
