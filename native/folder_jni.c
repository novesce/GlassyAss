// SPDX-License-Identifier: GPL-3.0-only
#include <jni.h>
#include "folder.h"
#include "desk.h"
#include "home.h"

#define API(f) Java_org_glassyass_launcher_FolderPages_##f

// A private direct buffer owns the drag for exactly the lifetime of the view.
// No global reference, native heap allocation or cleanup callback.
static struct folder_drag *state(JNIEnv *env, jobject buffer) {
    if ((*env)->GetDirectBufferCapacity(env, buffer) != (jlong)sizeof(struct folder_drag))
        return nullptr;
    return (*env)->GetDirectBufferAddress(env, buffer);
}

JNIEXPORT jint JNICALL API(stateBytes)(JNIEnv *, jclass) {
    return sizeof(struct folder_drag);
}

JNIEXPORT void JNICALL API(configure)(JNIEnv *env, jclass, jobject buffer, jintArray out,
        jint count, jboolean wide, jint room, jint available, jint cell_w, jint cell_h,
        jint pad, jint row, jint height, jint margin, jint pitch) {
    struct folder_drag *d = state(env, buffer);
    if (!d) return;
    struct folder_grid g = folder_grid(count, wide, room, available, cell_w, cell_h,
                                       pad, row, height, margin, pitch);
    *d = (struct folder_drag){.grid = g};
    jint layout[] = {g.columns, g.rows, g.size, g.pages, g.width, g.height, g.dots};
    (*env)->SetIntArrayRegion(env, out, 0, 7, layout);
}

JNIEXPORT void JNICALL API(openLayout)(JNIEnv *env, jclass, jobject buffer, jintArray out,
        jint count, jfloat density, jint width, jint height, jint left, jint top, jint right,
        jint bottom, jint cell_w, jint cell_h, jint smallest_dp, jint width_dp,
        jboolean landscape, jboolean hinge) {
    struct folder_drag *d = state(env, buffer);
    if (!d) return;
    struct folder_layout layout = folder_layout(count, (struct folder_screen){
        density, width, height, left, top, right, bottom, cell_w, cell_h,
        smallest_dp, width_dp, landscape, hinge});
    struct folder_grid g = layout.grid;
    *d = (struct folder_drag){.grid = g};
    jint plan[] = {g.columns, g.rows, g.size, g.pages, g.width, g.height, g.dots,
                   g.pad, layout.pitch, layout.panel_bottom};
    (*env)->SetIntArrayRegion(env, out, 0, 10, plan);
}

JNIEXPORT jint JNICALL API(iconSide)(JNIEnv *env, jclass, jobject buffer,
        jint icon, jint gutter, jint label) {
    struct folder_drag *d = state(env, buffer);
    return d ? folder_icon_side(&d->grid, icon, gutter, label) : 1;
}

JNIEXPORT void JNICALL API(position)(JNIEnv *env, jclass, jintArray out,
        jint root, jint top, jint height, jint title, jint panel, jint exit) {
    struct folder_position p = folder_position(root, top, height, title, panel, exit);
    jint offsets[] = {p.title, p.panel, p.exit};
    (*env)->SetIntArrayRegion(env, out, 0, 3, offsets);
}

JNIEXPORT void JNICALL API(viewAt)(JNIEnv *env, jclass, jobject buffer,
        jintArray out, jint pixel) {
    struct folder_drag *d = state(env, buffer);
    if (!d) return;
    struct folder_view v = folder_view(&d->grid, pixel);
    jint view[] = {v.page, v.first, v.limit, v.first_dot, v.selected};
    (*env)->SetIntArrayRegion(env, out, 0, 5, view);
}

JNIEXPORT void JNICALL API(snap)(JNIEnv *env, jclass, jobject buffer, jintArray out,
        jint page, jint shown, jint duration) {
    struct folder_drag *d = state(env, buffer);
    if (!d) return;
    struct folder_snap s = folder_snap(&d->grid, page, shown, duration);
    jint result[] = {s.pixel, s.duration};
    (*env)->SetIntArrayRegion(env, out, 0, 2, result);
}

JNIEXPORT void JNICALL API(transforms)(JNIEnv *env, jclass, jintArray geometry,
        jfloatArray out, jint width, jint height, jint grid_top, jint home_x, jint home_y,
        jint panel_x, jint panel_y, jfloat left, jfloat top, jfloat source_width,
        jfloat source_height, jfloat tx, jfloat ty, jfloat unit) {
    struct folder_panel panel = {width, height, grid_top, home_x, home_y, panel_x, panel_y,
                                 left, top, source_width, source_height, tx, ty, unit};
    jint data[FOLDER_MINIS * 6];
    (*env)->GetIntArrayRegion(env, geometry, 0, FOLDER_MINIS * 6, data);
    if ((*env)->ExceptionCheck(env)) return;
    struct folder_tile tiles[FOLDER_MINIS];
    for (int i = 0; i < FOLDER_MINIS; ++i) {
        const jint *p = data + i * 6;
        tiles[i] = (struct folder_tile){p[0], p[1], p[2], p[3], p[4], p[5]};
    }
    struct folder_animation a = folder_animation(panel, tiles);
    jfloat result[5 + 4 * FOLDER_MINIS] = {a.panel.x, a.panel.y, a.panel.sx, a.panel.sy, a.radius};
    for (int i = 0; i < FOLDER_MINIS; ++i) {
        jfloat *p = result + 5 + i * 4;
        p[0] = a.tiles[i].x;
        p[1] = a.tiles[i].y;
        p[2] = a.tiles[i].sx;
        p[3] = a.tiles[i].sy;
    }
    (*env)->SetFloatArrayRegion(env, out, 0, 5 + 4 * FOLDER_MINIS, result);
}

JNIEXPORT jfloat JNICALL API(radius)(JNIEnv *, jclass, jfloat small, jfloat large,
        jfloat initial, jboolean open, jfloat fraction) {
    return folder_radius(small, large, initial, open, fraction);
}

JNIEXPORT void JNICALL API(startNativeDrag)(JNIEnv *env, jclass, jobject buffer,
        jint count, jint page, jint origin) {
    struct folder_drag *d = state(env, buffer);
    if (d) folder_start(d, count, page, origin);
}

JNIEXPORT jint JNICALL API(step)(JNIEnv *env, jclass, jobject buffer, jintArray out,
        jint event, jfloat x, jfloat y, jint box_left, jint box_top, jint panel_left,
        jint panel_top, jint panel_height, jint title_top, jint grid_top, jint dots_top,
        jint dots_bottom, jint dot_left, jint pitch, jint first_dot, jint exit_left,
        jint exit_top, jint exit_right, jint exit_bottom) {
    struct folder_drag *d = state(env, buffer);
    if (!d) return 0;
    struct folder_bounds bounds = {box_left, box_top, panel_left, panel_top, panel_height,
        title_top, grid_top, dots_top, dots_bottom, dot_left, pitch, first_dot,
        exit_left, exit_top, exit_right, exit_bottom};
    struct folder_effect r = folder_step(d, event, folder_sample(d, event, x, y, &bounds));
    if (r.actions) {
        jint effect[] = {r.delay, r.pixel, r.rank};
        (*env)->SetIntArrayRegion(env, out, 0, 3, effect);
    }
    return r.actions;
}

JNIEXPORT void JNICALL API(moves)(JNIEnv *env, jclass, jobject buffer, jintArray out,
        jint current, jint origin, jint gap, jint target, jboolean animate, jboolean reduced) {
    struct folder_drag *d = state(env, buffer);
    if (!d) return;
    jint sizes[FOLDER_WORDS / 2], cells[FOLDER_WORDS];
    (*env)->GetIntArrayRegion(env, out, 0, FOLDER_WORDS / 2, sizes);
    if ((*env)->ExceptionCheck(env)) return;
    int n = folder_preview(&d->grid, current, origin, gap, target, animate, reduced, sizes, cells);
    (*env)->SetIntArrayRegion(env, out, 0, n, cells);
}

JNIEXPORT jint JNICALL API(windowStep)(JNIEnv *, jclass, jint state_bits, jint event,
        jboolean current, jboolean attached, jboolean finishing, jboolean editing, jboolean dragging,
        jboolean measured, jboolean source, jboolean reduced, jboolean transparent, jboolean settling) {
    return folder_window_step(state_bits, event, (struct folder_window){
        current, attached, finishing, editing, dragging, measured, source, reduced, transparent, settling});
}

JNIEXPORT jlong JNICALL API(memberEdit)(JNIEnv *, jclass, jint slot, jint slots, jint pins,
        jint members, jint from, jint target, jboolean stale, jint page_size, jint width) {
    struct folder_edit e = folder_member_edit(slot, slots, pins, members, from, target,
                                              stale, page_size, width);
    return ((jlong)e.kind << 32) | (uint32_t)e.position;
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_HomeOrder_workspaceDrop(JNIEnv *env, jclass,
        jint action, jint count, jint dock, jint capacity, jint saved, jboolean arrange,
        jint from, jint to, jint from_members, jint to_members, jintArray result) {
    if (!result || (*env)->GetArrayLength(env, result) < DESK_WORDS + 1 ||
        (action == PIN && dock >= capacity)) return DESK_IGNORE;
    jint edit[DESK_WORDS + 1] = {};
    int kind = desk_drop(action, count, dock, arrange, from, to, from_members, to_members, edit);
    if (kind) {
        edit[DESK_WORDS] = folder_saved_pins(action, dock, saved, from, to);
        (*env)->SetIntArrayRegion(env, result, 0, DESK_WORDS + 1, edit);
    }
    return kind;
}
