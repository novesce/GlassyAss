// SPDX-License-Identifier: GPL-3.0-only
#include <jni.h>
#include "folder.h"
#include "widgets.h"
#include <string.h>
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
                   g.pad, layout.pitch, layout.panel_bottom,
                   layout.widths[0], layout.widths[1], layout.widths[2], layout.widths[3],
                   layout.heights[0], layout.heights[1], layout.heights[2], layout.heights[3],
                   layout.label_inset, layout.label_top, layout.dot_side, layout.panel_radius};
    (*env)->SetIntArrayRegion(env, out, 0, sizeof plan / sizeof *plan, plan);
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

JNIEXPORT jint JNICALL API(pagePlan)(JNIEnv *env, jclass, jobject buffer, jintArray out,
        jint pixel, jint previous, jint start, jint selected, jint members, jint icon, jfloat density) {
    struct folder_drag *d = state(env, buffer);
    if (!d) return 0;
    jint plan[FP_WORDS];
    int n = folder_pages(&d->grid, pixel, previous, start, selected, members, icon, density, plan);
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

JNIEXPORT jint JNICALL API(scrollPixel)(JNIEnv *, jclass, jfloat start, jfloat end, jfloat fraction) {
    return folder_scroll(start, end, fraction);
}

JNIEXPORT jboolean JNICALL API(closeTap)(JNIEnv *, jclass, jfloat x, jfloat y, jboolean editing,
        jint left, jint top, jint right, jint bottom, jint pl, jint pt, jint pr, jint pb) {
    return folder_close_tap(x, y, editing, (struct folder_rect){left, top, right, bottom},
                            (struct folder_rect){pl, pt, pr, pb});
}

JNIEXPORT jint JNICALL API(cellTouch)(JNIEnv *, jclass, jint action, jfloat x, jfloat y,
        jint width, jint height, jint slop, jboolean captured, jboolean editing, jboolean closing,
        jboolean dragging, jboolean renaming, jfloat left, jfloat top, jint icon) {
    return folder_touch((struct folder_cell){width, height, slop, captured, editing, closing,
                        dragging, renaming, left, top, icon}, action, x, y);
}

JNIEXPORT jint JNICALL API(cellAction)(JNIEnv *, jclass, jint request, jboolean closing,
        jboolean dragging, jboolean renaming, jboolean current, jboolean attached, jboolean focused,
        jboolean paging, jboolean editing, jboolean editable) {
    return folder_input(request, (struct folder_input){closing, dragging, renaming, current,
                        attached, focused, paging, editing, editable});
}

static jint write_edit(JNIEnv *env, jintArray geometry, const struct folder_grid *grid, jint icon,
        jfloatArray out, jint first, jint count, jint seed, jlong elapsed) {
    if (count <= 0 || count > 16) return 0;
    jfloat poses[16 * (3 + FB_STRIDE)];
    for (int i = 0; i < count; ++i)
        edit_pose((first + i) ^ seed, false, elapsed, poses + i * 3);
    int words = count * 3;
    if (grid) {
        folder_edit_grid(grid, count, icon, poses + words);
        words += count * FB_STRIDE;
    } else if (geometry) {
        jint sizes[16 * 3];
        (*env)->GetIntArrayRegion(env, geometry, 0, words, sizes);
        if ((*env)->ExceptionCheck(env)) return 0;
        folder_edit_layout(count, sizes, poses + words);
        words += count * FB_STRIDE;
    }
    (*env)->SetFloatArrayRegion(env, out, 0, words, poses);
    return folder_badge_alpha(elapsed);
}

JNIEXPORT jint JNICALL API(editFrame)(JNIEnv *env, jclass, jintArray geometry, jfloatArray out,
        jint first, jint count, jint seed, jlong elapsed) {
    return write_edit(env, geometry, nullptr, 0, out, first, count, seed, elapsed);
}

// Supply the fixed grid only on the first sample after changing pages.
JNIEXPORT jint JNICALL API(pageFrame)(JNIEnv *env, jclass, jobject buffer, jfloatArray out,
        jint first, jint count, jint icon, jint seed, jlong elapsed) {
    struct folder_drag *d = buffer ? state(env, buffer) : nullptr;
    if (buffer && (!d || count > d->grid.size)) return 0;
    return write_edit(env, nullptr, d ? &d->grid : nullptr, icon, out, first, count, seed, elapsed);
}

JNIEXPORT void JNICALL API(snap)(JNIEnv *env, jclass, jobject buffer, jintArray out,
        jint page, jint shown, jint duration) {
    struct folder_drag *d = state(env, buffer);
    if (!d) return;
    struct folder_snap s = folder_snap(&d->grid, page, shown, duration);
    jint result[] = {s.pixel, s.duration};
    (*env)->SetIntArrayRegion(env, out, 0, 2, result);
}

static void write_motion(JNIEnv *env, jintArray geometry, jfloatArray out,
                         struct folder_panel panel, bool open, int words) {
    jint data[FOLDER_MINIS * 6];
    (*env)->GetIntArrayRegion(env, geometry, 0, FOLDER_MINIS * 6, data);
    if ((*env)->ExceptionCheck(env)) return;
    struct folder_tile tiles[FOLDER_MINIS];
    for (int i = 0; i < FOLDER_MINIS; ++i) {
        const jint *p = data + i * 6;
        tiles[i] = (struct folder_tile){p[0], p[1], p[2], p[3], p[4], p[5]};
    }
    struct folder_animation a = folder_animation(panel, tiles);
    jfloat result[FA_WORDS];
    folder_motion(&a, open, result);
    (*env)->SetFloatArrayRegion(env, out, 0, words, result);
}

JNIEXPORT void JNICALL API(transforms)(JNIEnv *env, jclass, jintArray geometry,
        jfloatArray out, jint width, jint height, jint grid_top, jint home_x, jint home_y,
        jint panel_x, jint panel_y, jfloat left, jfloat top, jfloat source_width,
        jfloat source_height, jfloat tx, jfloat ty, jfloat unit) {
    write_motion(env, geometry, out, (struct folder_panel){width, height, grid_top, home_x, home_y,
        panel_x, panel_y, left, top, source_width, source_height, tx, ty, unit}, false, FA_TRANSFORMS);
}

JNIEXPORT void JNICALL API(motionPlan)(JNIEnv *env, jclass, jintArray geometry,
        jfloatArray out, jint width, jint height, jint grid_top, jint home_x, jint home_y,
        jint panel_x, jint panel_y, jfloat left, jfloat top, jfloat source_width,
        jfloat source_height, jfloat tx, jfloat ty, jfloat unit, jboolean open) {
    write_motion(env, geometry, out, (struct folder_panel){width, height, grid_top, home_x, home_y,
        panel_x, panel_y, left, top, source_width, source_height, tx, ty, unit}, open, FA_WORDS);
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
    if (current < 0 || current >= d->grid.pages) return;
    int pages = 1 + (current > 0) + (current + 1 < d->grid.pages);
    (*env)->GetIntArrayRegion(env, out, 0, pages * d->grid.size * 2, sizes);
    if ((*env)->ExceptionCheck(env)) return;
    int n = folder_preview(&d->grid, current, origin, gap, target, animate, reduced, sizes, cells);
    (*env)->SetIntArrayRegion(env, out, 0, n, cells);
}

JNIEXPORT jint JNICALL API(gapPlan)(JNIEnv *env, jclass, jobject buffer, jintArray out,
        jint current, jint origin, jint gap, jint target, jboolean animate, jboolean reduced, jint laid_out) {
    struct folder_drag *d = state(env, buffer);
    if (!d || current < 0 || current >= d->grid.pages) return 0;
    jint plan[FG_WORDS];
    int n = folder_gap(&d->grid, current, origin, gap, target, animate, reduced, laid_out, plan);
    if (n) (*env)->SetIntArrayRegion(env, out, 0, n, plan);
    return n;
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

JNIEXPORT void JNICALL Java_org_glassyass_launcher_EditMotion_menuGlyphs(
        JNIEnv *env, jclass, jfloatArray out) {
    jfloat commands[MG_WORDS];
    menu_glyphs(commands);
    (*env)->SetFloatArrayRegion(env, out, 0, MG_WORDS, commands);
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
    (*env)->SetIntArrayRegion(env, box, SM_LEFT, SM_WORDS - SM_LEFT, plan + SM_LEFT);
}

JNIEXPORT jint JNICALL SHORTCUT(transitionPlan)(JNIEnv *, jclass,
        jfloat shown, jboolean opening, jboolean reduced) {
    return shortcut_transition(shown, opening, reduced);
}

JNIEXPORT jfloat JNICALL SHORTCUT(revealFrame)(JNIEnv *env, jclass, jintArray box,
        jint width, jint height, jint x, jint y, jfloat start, jfloat target, jfloat fraction) {
    struct shortcut_frame frame = shortcut_frame(width, height, x, y, start, target, fraction);
    jint clip[] = {frame.clip.left, frame.clip.top, frame.clip.right, frame.clip.bottom};
    (*env)->SetIntArrayRegion(env, box, 6, 4, clip);
    return frame.alpha;
}
