// SPDX-License-Identifier: GPL-3.0-only
#include "routes.h"
#include "gnu23.h"
#include <jni.h>

#define HOST(f) Java_org_glassyass_launcher_PanelHost_##f
#define EDIT(f) Java_org_glassyass_launcher_EditMotion_##f
#define SWIPE(f) Java_org_glassyass_launcher_Swipe_##f
#define FIND(f) Java_org_glassyass_launcher_HomeSearch_##f
#define ZOOM(f) Java_org_glassyass_launcher_LaunchZoom_##f

// Reuse panels_jni.c's direct-buffer validation and live workspace lookup.
// This is a C call, with no VM callback or second gesture state.
JNIEXPORT jint JNICALL HOST(panelStep)(JNIEnv *, jclass, jobject, jlong, jint, jint, jint,
                                        jboolean, jfloat, jfloat, jlong, jboolean);

JNIEXPORT jint JNICALL HOST(routeStep)(JNIEnv *env, jclass cls, jobject buffer, jlong ptr,
        jint event, jint slop, jint target, jfloat x, jfloat y, jlong ms, jboolean reduced,
        jboolean editing, jint up, jint down) {
    if (event == PANEL_MOVE) target = route_shortcuts(editing, up, down);
    int action = HOST(panelStep)(env, cls, buffer, ptr, event, slop, target, false, x, y, ms, reduced);
    if (action == PANEL_DRAW || action == PANEL_CAPTURE || action == PANEL_SETTLE) {
        // The first nine floats are the public PanelHost frame.
        const jfloat *frame = (*env)->GetDirectBufferAddress(env, buffer);
        action |= route_frame(frame[1]);
    }
    return action;
}

JNIEXPORT jint JNICALL HOST(bottomInset)(JNIEnv *, jclass, jint kind, jint nav, jint ime) {
    return route_padding(kind, nav, ime);
}

JNIEXPORT jint JNICALL HOST(backAction)(JNIEnv *, jclass, jboolean editing, jint kind, jboolean text) {
    return route_back(editing, kind, text);
}

JNIEXPORT void JNICALL EDIT(controlPlan)(JNIEnv *env, jclass, jboolean opening, jintArray out) {
    struct route_edit p = route_edit(opening);
    jint data[] = {p.scale, p.duration, p.idle, p.event};
    (*env)->SetIntArrayRegion(env, out, 0, gnu_countof(data), data);
}

JNIEXPORT void JNICALL EDIT(tilePose)(JNIEnv *env, jclass, jint slot, jint seed, jboolean widget,
        jlong ms, jfloat x, jfloat y, jfloat w, jfloat h, jfloatArray out) {
    jfloat pose[5];
    route_pose(slot, seed, widget, ms, (struct rect){x, y, w, h}, pose);
    (*env)->SetFloatArrayRegion(env, out, 0, gnu_countof(pose), pose);
}

JNIEXPORT void JNICALL SWIPE(endSwipe)(JNIEnv *, jclass, jobject, jintArray, jint, jint, jfloat,
                                        jint, jfloat, jboolean, jboolean);

JNIEXPORT void JNICALL SWIPE(fling)(JNIEnv *env, jclass cls, jobject state, jintArray result,
        jint width, jint count, jfloat x, jfloat velocity, jfloat density, jboolean tablet) {
    SWIPE(endSwipe)(env, cls, state, result, width, count, x, route_speed(velocity), density, tablet, true);
}

JNIEXPORT void JNICALL FIND(metrics)(JNIEnv *env, jclass, jintArray out, jfloatArray detail,
        jint icon, jfloat d, jint width) {
    jint data[RM_COUNT];
    jfloat extra[2];
    route_metrics(icon, d, width, data, extra);
    (*env)->SetFloatArrayRegion(env, detail, 0, 2, extra);
    (*env)->SetIntArrayRegion(env, out, 0, RM_COUNT, data);
}

JNIEXPORT void JNICALL FIND(glyph)(JNIEnv *env, jclass, jfloatArray out, jint w, jint h, jfloat d) {
    struct route_glyph p = route_glyph(w, h, d);
    jfloat data[] = {p.dots_x, p.top, p.middle, p.bottom, p.dot_radius,
                     p.cx, p.cy, p.radius, p.stroke, p.left, p.y0, p.right, p.y1};
    (*env)->SetFloatArrayRegion(env, out, 0, gnu_countof(data), data);
}

JNIEXPORT void JNICALL FIND(imeMargins)(JNIEnv *env, jclass, jobject state, jintArray out,
        jint width, jint surface_width, jint left, jint right, jint padding, jint inset, jint bottom) {
    // find_jni.c places the immutable grid first in each search state.
    if ((*env)->GetDirectBufferCapacity(env, state) < (jlong)sizeof(struct find_grid)) return;
    const struct find_grid *g = (*env)->GetDirectBufferAddress(env, state);
    if (!g) return;
    struct find_bounds b = {width, surface_width, left, right, padding, inset, bottom};
    struct route_spacing m = route_spacing(g, b);
    jint data[] = {m.list, m.field, m.shift};
    (*env)->SetIntArrayRegion(env, out, 0, gnu_countof(data), data);
}

JNIEXPORT jint JNICALL FIND(revealOffset)(JNIEnv *, jclass, jint height, jfloat shift, jint top,
        jint row_top, jint row_height, jfloat d) {
    return route_focus(height, shift, top, row_top, row_height, d);
}

JNIEXPORT jboolean JNICALL FIND(blankTap)(JNIEnv *, jclass, jfloat y, jint scroll, jint top, jint bottom) {
    return route_blank(y, scroll, top, bottom);
}

JNIEXPORT jboolean JNICALL FIND(allowSubmit)(JNIEnv *, jclass, jlong now, jlong previous) {
    return route_submit(now, previous);
}

JNIEXPORT void JNICALL FIND(suggestionRows)(JNIEnv *env, jclass, jintArray out, jint available, jint columns) {
    struct route_list p = route_suggestions(available, columns);
    jint data[] = {p.first, p.total};
    (*env)->SetIntArrayRegion(env, out, 0, gnu_countof(data), data);
}

// Fold the row plan into the existing hit measurement on each query.
JNIEXPORT jint JNICALL FIND(hitStart)(JNIEnv *, jclass, jobject, jint, jint, jfloat);
JNIEXPORT jint JNICALL FIND(resultRows)(JNIEnv *env, jclass cls, jobject state, jintArray out,
        jint available, jint width, jint padding, jfloat text_width) {
    struct route_list p = route_results(available);
    jint data[] = {p.first, p.total};
    (*env)->SetIntArrayRegion(env, out, 0, gnu_countof(data), data);
    return FIND(hitStart)(env, cls, state, width, padding, text_width);
}

JNIEXPORT jfloatArray JNICALL ZOOM(timeline)(JNIEnv *env, jclass, jint w, jint h, jfloat d, jboolean night,
        jint screen_x, jint screen_y, jint x, jint y, jint tw, jint th) {
    jfloat data[ROUTE_ZOOM_FLOATS];
    if (!route_zoom(data, w, h, d, night, screen_x, screen_y, x, y, tw, th)) return nullptr;
    jfloatArray out = (*env)->NewFloatArray(env, ROUTE_ZOOM_FLOATS);
    if (out) (*env)->SetFloatArrayRegion(env, out, 0, ROUTE_ZOOM_FLOATS, data);
    return out;
}
