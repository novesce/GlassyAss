// SPDX-License-Identifier: GPL-3.0-only
#include "routes.h"
#include "mini.h"
#include "folder.h"
#include "gnu23.h"
#include <jni.h>

#define HOST(f) Java_org_glassyass_launcher_PanelHost_##f
#define EDIT(f) Java_org_glassyass_launcher_EditMotion_##f
#define SWIPE(f) Java_org_glassyass_launcher_Swipe_##f
#define FIND(f) Java_org_glassyass_launcher_HomeSearch_##f
#define ZOOM(f) Java_org_glassyass_launcher_LaunchZoom_##f

JNIEXPORT jint JNICALL HOST(panelLayout)(JNIEnv *env, jclass, jintArray out, jint kind,
        jint nav, jint ime, jboolean direct, jint fast_color) {
    // IME updates need only the inset. Bind the presentation table on mount.
    if (!out) return route_padding(kind, nav, ime);
    jint layout[RP_WORDS];
    route_panel_layout(layout, kind, nav, ime, direct, fast_color);
    (*env)->SetIntArrayRegion(env, out, 0, RP_WORDS, layout);
    return layout[RP_BOTTOM];
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_MiniTask_taskRoute(
        JNIEnv *, jclass, jint tool, jboolean resume, jboolean ready, jint owner, jboolean same_home,
        jint revision, jint prior, jboolean opened, jint parked, jint controls) {
    int plan = mini_task(ready, owner, same_home, revision, prior, opened, parked, controls);
    return route_dialog(plan, tool, resume);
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

JNIEXPORT void JNICALL SWIPE(finishPage)(JNIEnv *env, jclass, jobject buffer, jintArray result,
        jint width, jint pages, jint current, jint shown, jboolean cancel, jboolean tracked,
        jfloat x, jfloat velocity, jfloat density, jboolean tablet) {
    if ((*env)->GetDirectBufferCapacity(env, buffer) != (jlong)sizeof(struct swipe)) return;
    const struct swipe *s = (*env)->GetDirectBufferAddress(env, buffer);
    if (!s) return;
    struct folder_snap snap = folder_release(s, width, pages, current, shown, cancel, tracked,
                                             x, route_speed(velocity), density, tablet);
    jint values[] = {snap.pixel, snap.duration};
    (*env)->SetIntArrayRegion(env, result, 0, 2, values);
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

JNIEXPORT jfloatArray JNICALL ZOOM(startFrame)(JNIEnv *env, jclass, jint w, jint h, jfloat d, jboolean night, jboolean mini,
        jint screen_x, jint screen_y, jint x, jint y, jint tw, jint th) {
    jfloat data[RZ_WORDS];
    if (!route_zoom_start(data, w, h, d, night, screen_x, screen_y, x, y, tw, th)) return nullptr;
    data[RZ_CURVE + Z_MINI] = mini;
    jfloatArray out = (*env)->NewFloatArray(env, RZ_WORDS);
    if (out) (*env)->SetFloatArrayRegion(env, out, 0, RZ_WORDS, data);
    return out;
}

JNIEXPORT jint JNICALL ZOOM(sampleFrame)(JNIEnv *env, jclass, jfloatArray frame, jint pos, jfloat t) {
    jfloat curve[Z_PARAMS], row[ROUTE_STRIDE + 1];
    (*env)->GetFloatArrayRegion(env, frame, RZ_CURVE, Z_PARAMS, curve);
    if ((*env)->ExceptionCheck(env)) return -1;
    int next = route_zoom_tick(curve, pos, t, row);
    if (next >= 0) {
        row[ROUTE_STRIDE] = launch_icon_alpha((next - ROUTE_HEADER) / ROUTE_STRIDE, curve[Z_MINI]);
        (*env)->SetFloatArrayRegion(env, frame, ROUTE_HEADER, ROUTE_STRIDE + 1, row);
    }
    return next;
}
