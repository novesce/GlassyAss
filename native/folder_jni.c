// SPDX-License-Identifier: GPL-3.0-only
#include <jni.h>
#include "folder.h"
#include "ported.h"
#include "widgets.h"
#include <string.h>
#include "desk.h"
#include "home.h"

#define API(f) Java_org_glassyass_launcher_FolderPages_##f

// A private direct buffer owns the strip for exactly the lifetime of the view.
// No global reference, native heap allocation or cleanup callback.
static struct folder_strip *state(JNIEnv *env, jobject buffer) {
    if ((*env)->GetDirectBufferCapacity(env, buffer) != (jlong)sizeof(struct folder_strip))
        return nullptr;
    return (*env)->GetDirectBufferAddress(env, buffer);
}

JNIEXPORT jint JNICALL API(stateBytes)(JNIEnv *, jclass) {
    return sizeof(struct folder_strip);
}

JNIEXPORT jintArray JNICALL API(openLayout)(JNIEnv *env, jclass, jobject buffer,
        jint count, jfloat density, jint width, jint height, jint left, jint top, jint right,
        jint bottom, jint cell_w, jint cell_h, jint smallest_dp, jint width_dp,
        jboolean landscape, jboolean hinge, jboolean dark, jint initial) {
    struct folder_strip *s = state(env, buffer);
    if (!s) return nullptr;
    struct folder_layout layout = folder_layout(count, (struct folder_screen){
        density, width, height, left, top, right, bottom, cell_w, cell_h,
        smallest_dp, width_dp, landscape, hinge});
    *s = folder_strip_init(layout.grid);
    jint plan[FF_WORDS];
    folder_open_plan(&layout, density, dark, initial, plan);
    int words = folder_flat_grid(&layout, plan);
    jintArray out = (*env)->NewIntArray(env, words);
    if (out) (*env)->SetIntArrayRegion(env, out, 0, words, plan);
    return out;
}

JNIEXPORT void JNICALL API(position)(JNIEnv *env, jclass, jintArray out,
        jint root, jint top, jint height, jint title, jint panel, jint exit) {
    struct folder_position p = folder_position(root, top, height, title, panel, exit);
    jint offsets[] = {p.title, p.panel, p.exit};
    (*env)->SetIntArrayRegion(env, out, 0, 3, offsets);
}

JNIEXPORT jint JNICALL API(pagePlan)(JNIEnv *env, jclass, jobject buffer, jintArray out,
        jint pixel, jboolean reset, jint members, jint icon, jfloat density) {
    struct folder_strip *s = state(env, buffer);
    if (!s) return 0;
    jint plan[FP_WORDS];
    int n = folder_mount(s, pixel, reset, members, icon, density, plan);
    (*env)->SetIntArrayRegion(env, out, 0, n, plan);
    return n;
}

JNIEXPORT jlong JNICALL API(panelFrame)(JNIEnv *, jclass, jfloat small, jfloat large,
        jfloat initial, jboolean open, jfloat fraction) {
    struct folder_frame f = folder_frame(small, large, initial, open, fraction);
    uint32_t bits;
    memcpy(&bits, &f.radius, sizeof(bits));
    return ((jlong)f.alpha << 32) | bits;
}

JNIEXPORT jint JNICALL API(scrollPixel)(JNIEnv *env, jclass, jobject buffer, jfloat fraction) {
    struct folder_strip *s = state(env, buffer);
    return s ? folder_scroll(s->scroll_start, s->scroll_end, fraction) : 0;
}

JNIEXPORT jboolean JNICALL API(closeTap)(JNIEnv *, jclass, jfloat x, jfloat y, jboolean editing,
        jint left, jint top, jint right, jint bottom, jint pl, jint pt, jint pr, jint pb) {
    return folder_close_tap(x, y, editing, (struct folder_rect){left, top, right, bottom},
                            (struct folder_rect){pl, pt, pr, pb});
}

JNIEXPORT jint JNICALL API(cellTouch)(JNIEnv *, jclass, jint action, jfloat x, jfloat y,
        jint width, jint height, jint slop, jboolean captured, jboolean editing, jboolean closing,
        jboolean dragging, jboolean renaming, jfloat left, jfloat top, jint icon) {
    return folder_touch_plan((struct folder_cell){width, height, slop, captured, editing, closing,
                        dragging, renaming, left, top, icon}, action, x, y);
}

JNIEXPORT jint JNICALL API(cellAction)(JNIEnv *, jclass, jint request, jboolean closing,
        jboolean dragging, jboolean renaming, jboolean current, jboolean attached, jboolean focused,
        jboolean paging, jboolean editing, jboolean editable) {
    return folder_input(request, (struct folder_input){closing, dragging, renaming, current,
                        attached, focused, paging, editing, editable});
}

// Supply the fixed grid only on the first sample after changing pages.
JNIEXPORT void JNICALL API(pageFrame)(JNIEnv *env, jclass, jobject buffer, jfloatArray out,
        jint first, jint count, jint icon, jint seed, jlong elapsed) {
    struct folder_strip *s = buffer ? state(env, buffer) : nullptr;
    if (count <= 0 || count > FA_CELLS || (buffer && (!s || count > s->drag.grid.size))) return;
    jfloat poses[FD_WORDS];
    if (s) memset(poses, 0, FD_BADGE * sizeof(float));
    int words = folder_draw_plan(s ? &s->drag.grid : nullptr, count, icon, elapsed, poses);
    for (int i = 0; i < count; ++i)
        edit_pose((first + i) ^ seed, false, elapsed, poses + FD_POSES + i * 3);
    (*env)->SetFloatArrayRegion(env, out, 0, words, poses);
}

JNIEXPORT jlong JNICALL API(seek)(JNIEnv *env, jclass, jobject buffer, jint event, jint target,
        jint duration, jint shown, jboolean reduced) {
    struct folder_strip *s = state(env, buffer);
    if (!s) return 0;
    struct folder_snap snap = folder_seek(s, event, target, duration, shown, reduced);
    return (jlong)(((uint64_t)(uint32_t)snap.duration << 32) | (uint32_t)snap.pixel);
}

JNIEXPORT void JNICALL API(motionPlan)(JNIEnv *env, jclass, jobject buffer, jintArray geometry,
        jfloatArray out, jint width, jint height, jint grid_top, jint home_x, jint home_y,
        jint panel_x, jint panel_y, jfloat left, jfloat top, jfloat source_width,
        jfloat source_height, jfloat tx, jfloat ty, jfloat unit, jboolean open, jint count, jint side) {
    struct folder_strip *s = state(env, buffer);
    if (!s || count < 0 || count > FOLDER_MINIS || count > s->drag.grid.size) return;
    struct folder_panel panel = {width, height, grid_top, home_x, home_y,
        panel_x, panel_y, left, top, source_width, source_height, tx, ty, unit};
    jint offsets[2 * FOLDER_MINIS];
    (*env)->GetIntArrayRegion(env, geometry, 0, 2 * count, offsets);
    if ((*env)->ExceptionCheck(env)) return;
    jfloat play[FF_TRANSFORMS];
    int n = folder_flat_motion(&s->drag.grid, panel, offsets, count, side, open, play);
    (*env)->SetFloatArrayRegion(env, out, 0, n, play);
}

JNIEXPORT jint JNICALL API(step)(JNIEnv *env, jclass, jobject buffer, jintArray out,
        jint event, jboolean drop, jboolean reduced, jfloat x, jfloat y, jint box_left, jint box_top, jint panel_left,
        jint panel_top, jint panel_height, jint title_top, jint grid_top, jint dots_top,
        jint dots_bottom, jint dot_left, jint pitch, jint exit_left,
        jint exit_top, jint exit_right, jint exit_bottom) {
    struct folder_strip *s = state(env, buffer);
    if (!s) return 0;
    struct folder_bounds bounds = {box_left, box_top, panel_left, panel_top, panel_height,
        title_top, grid_top, dots_top, dots_bottom, dot_left, pitch, s->first_dot,
        exit_left, exit_top, exit_right, exit_bottom};
    if (event == FOLDER_MOVE) event = port_folder_drag_event(drop);
    struct folder_drag *d = &s->drag;
    struct folder_effect r = folder_step(d, event, folder_sample(d, event, x, y, &bounds));
    if (r.actions) {
        jint effect[] = {r.delay, r.pixel, r.rank};
        (*env)->SetIntArrayRegion(env, out, 0, 3, effect);
    }
    return folder_drag_ops(r, drop, reduced);
}

JNIEXPORT jint JNICALL API(gapPlan)(JNIEnv *env, jclass, jobject buffer, jintArray out,
        jint event, jint rank, jint members, jboolean reduced, jint laid_out) {
    struct folder_strip *s = state(env, buffer);
    if (!s) return 0;
    jint plan[FG_WORDS];
    int n = folder_gap_updates(s, event, rank, members, reduced, laid_out, plan);
    if (n) (*env)->SetIntArrayRegion(env, out, 0, n, plan);
    return n;
}

JNIEXPORT void JNICALL API(windowStep)(JNIEnv *env, jclass, jintArray out, jint state_bits, jint event,
        jboolean current, jboolean attached, jboolean finishing, jboolean editing, jboolean dragging,
        jboolean measured, jboolean source, jboolean reduced, jboolean transparent, jboolean settling) {
    jint plan[FW_UI_WORDS];
    folder_window_plan(state_bits, event, (struct folder_window){
        current, attached, finishing, editing, dragging, measured, source, reduced, transparent, settling}, plan);
    (*env)->SetIntArrayRegion(env, out, 0, FW_UI_WORDS, plan);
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

JNIEXPORT void JNICALL Java_org_glassyass_launcher_EditBar_barPlan(JNIEnv *env, jclass,
        jintArray out, jfloat density, jint width, jint height, jint left, jint right,
        jint fallback_w, jint fallback_h, jint smallest_dp, jint width_dp,
        jboolean landscape, jboolean hinge, jboolean dark, jboolean launcher) {
    jint plan[EB_WORDS];
    edit_bar_plan((struct folder_screen){
        .density = density, .width = width, .height = height, .left = left, .right = right,
        .smallest_dp = smallest_dp, .width_dp = width_dp, .landscape = landscape, .hinge = hinge
    }, fallback_w, fallback_h, dark, launcher, plan);
    (*env)->SetIntArrayRegion(env, out, 0, EB_WORDS, plan);
}

#define SHORTCUT(f) Java_org_glassyass_launcher_ShortcutMenu_##f
JNIEXPORT void JNICALL SHORTCUT(menuPlan)(JNIEnv *env, jclass, jintArray box, jfloat density,
        jint width, jint height, jint left, jint top, jint right, jint bottom,
        jboolean dark, jboolean modern, jboolean folder) {
    jint plan[SM_WORDS] = {};
    shortcut_menu_plan((struct folder_screen){
        .density = density, .width = width, .height = height, .left = left,
        .top = top, .right = right, .bottom = bottom
    }, dark, modern, folder, plan);
    int words = shortcut_pack_rows(plan);
    (*env)->SetIntArrayRegion(env, box, SM_LEFT, words - SM_LEFT, plan + SM_LEFT);
}

JNIEXPORT jint JNICALL SHORTCUT(transitionPlan)(JNIEnv *env, jclass, jintArray box,
        jfloat shown, jfloat target, jboolean reduced) {
    jint bounds[4];
    (*env)->GetIntArrayRegion(env, box, 2, 4, bounds);
    if ((*env)->ExceptionCheck(env)) return SM_DETACH;
    int duration = shortcut_transition(shown, port_shortcut_opening(target), reduced);
    if (!port_shortcut_detach(duration)) {
        float start = port_shortcut_instant(duration) ? 1 : shown;
        struct shortcut_frame f = shortcut_frame(bounds[0], bounds[1], bounds[2], bounds[3], start, target, 0);
        jint clip[] = {f.clip.left, f.clip.top, f.clip.right, f.clip.bottom};
        (*env)->SetIntArrayRegion(env, box, 6, 4, clip);
    }
    return duration;
}

JNIEXPORT jfloat JNICALL SHORTCUT(revealFrame)(JNIEnv *env, jclass, jintArray box,
        jint width, jint height, jint x, jint y, jfloat start, jfloat target, jfloat fraction) {
    struct shortcut_frame frame = shortcut_frame(width, height, x, y, start, target, fraction);
    jint clip[] = {frame.clip.left, frame.clip.top, frame.clip.right, frame.clip.bottom};
    (*env)->SetIntArrayRegion(env, box, 6, 4, clip);
    return frame.alpha;
}
