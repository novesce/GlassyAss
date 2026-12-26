// SPDX-License-Identifier: GPL-3.0-only
#include "library.h"
#include "cards.h"
#include <stddef.h>
#include "shelf.h"
#include "sections.h"
#include "ported.h"
#include <jni.h>

#define SHELF(f) Java_org_glassyass_launcher_LibraryShelf_##f
#define GLASS(f) Java_org_glassyass_launcher_LibraryGlass_##f

JNIEXPORT void JNICALL SHELF(metrics)(JNIEnv *env, jclass, jintArray out, jfloat density,
        jint width, jint top, jint bottom, jint left, jint right, jint cell_width,
        jint cell_height, jint icon, jint side, jint span, jint mini, jboolean legacy, jboolean night) {
    jint plan[LIB_PROFILE];
    library_profile((struct library_screen){density, width, top, bottom, left, right,
        cell_width, cell_height, icon, side, span, mini}, legacy, night, plan);
    // Older callers request only the original 19-word prefix.
    int count = (*env)->GetArrayLength(env, out);
    (*env)->SetIntArrayRegion(env, out, 0, count < LIB_PROFILE ? count : LIB_PROFILE, plan);
}

JNIEXPORT jintArray JNICALL SHELF(groupPlan)(JNIEnv *env, jclass, jintArray groups,
        jint columns, jintArray layout) {
    int length = (*env)->GetArrayLength(env, groups);
    int count = length / LIB_GROUP_WORDS;
    if (port_shelf_group_words(count) != length) return nullptr;
    if (!count) return (*env)->NewIntArray(env, 0);
    jint profile[LIB_METRICS];
    (*env)->GetIntArrayRegion(env, layout, 0, LIB_METRICS, profile);
    if ((*env)->ExceptionCheck(env)) return nullptr;
    jint *data = (*env)->GetIntArrayElements(env, groups, nullptr);
    if (!data) return nullptr;
    int words = library_groups(data, count, columns);
    jintArray out = port_shelf_bad_cell_capacity(words) ? nullptr : (*env)->NewIntArray(env, words);
    if (out) {
        jint *icons = (*env)->GetPrimitiveArrayCritical(env, out, nullptr);
        if (icons) {
            library_cells(icons, data, count, profile);
            (*env)->ReleasePrimitiveArrayCritical(env, out, icons, 0);
        } else out = nullptr;
    }
    (*env)->ReleaseIntArrayElements(env, groups, data, 0);
    return out;
}

JNIEXPORT jint JNICALL SHELF(railLabels)(JNIEnv *env, jclass, jfloatArray labels,
        jint pitch, jint ascent, jint gutter) {
    int count = (*env)->GetArrayLength(env, labels) - LIB_BASELINES;
    if (count < 0) return 0;
    jfloat *data = (*env)->GetPrimitiveArrayCritical(env, labels, nullptr);
    if (!data) return 0;
    int width = library_rail(data, count, pitch, ascent, gutter);
    (*env)->ReleasePrimitiveArrayCritical(env, labels, data, 0);
    return width;
}

JNIEXPORT void JNICALL SHELF(clearGlyph)(JNIEnv *env, jclass, jfloatArray out,
        jint width, jint height, jint size, jint inset, jboolean rtl) {
    jfloat glyph[LIB_CLEAR_WORDS];
    library_clear(glyph, width, height, size, inset, rtl);
    (*env)->SetFloatArrayRegion(env, out, 0, LIB_CLEAR_WORDS, glyph);
}

JNIEXPORT void JNICALL SHELF(iconPlan)(JNIEnv *env, jclass, jintArray plan, jint first) {
    int words = (*env)->GetArrayLength(env, plan);
    jint *data = (*env)->GetPrimitiveArrayCritical(env, plan, nullptr);
    if (!data) return;
    library_bounds(data, words, first);
    (*env)->ReleasePrimitiveArrayCritical(env, plan, data, 0);
}

JNIEXPORT jintArray JNICALL SHELF(categoryLayout)(JNIEnv *env, jclass, jfloat density,
        jint columns, jint root, jint cell_width, jint cell_height, jint icon, jint count) {
    if (count < 0 || count > INT32_MAX - LIB_CATEGORY_HEADER - 1) return nullptr;
    struct library_category c = library_category(density, columns, root, cell_width,
                                                  cell_height, icon, count);
    jintArray out = (*env)->NewIntArray(env, LIB_CATEGORY_HEADER + c.rows);
    if (!out) return nullptr;
    jint *plan = (*env)->GetPrimitiveArrayCritical(env, out, nullptr);
    if (!plan) return nullptr;
    library_category_plan(plan, c, count);
    (*env)->ReleasePrimitiveArrayCritical(env, out, plan, 0);
    return out;
}

JNIEXPORT void JNICALL SHELF(captionInsets)(JNIEnv *env, jclass, jfloatArray row,
        jint width, jfloat density) {
    int count = (*env)->GetArrayLength(env, row);
    jfloat *widths = (*env)->GetPrimitiveArrayCritical(env, row, nullptr);
    if (!widths) return;
    library_captions(widths, count, width, density);
    (*env)->ReleasePrimitiveArrayCritical(env, row, widths, 0);
}

JNIEXPORT jint JNICALL SHELF(categoryTop)(JNIEnv *, jclass, jint screen, jint inset,
        jint available, jint height) {
    return library_category_top(screen, inset, available, height);
}

JNIEXPORT jint JNICALL SHELF(layerChanges)(JNIEnv *env, jclass, jintArray out, jint count,
        jint pitch, jint limit, jint scroll, jint padding, jint height, jint first, jint end) {
    struct shelf_update u = shelf_update(count, pitch, limit, scroll, padding, height,
                                         (struct shelf_rows){first, end});
    jint plan[LIB_BAND_WORDS];
    int budget = library_layers(plan, &u);
    (*env)->SetIntArrayRegion(env, out, 0, plan[4], plan);
    return budget;
}

JNIEXPORT jint JNICALL SHELF(searchPlan)(JNIEnv *env, jclass, jfloatArray out, jboolean listing,
        jfloat progress, jfloat mode, jfloat body, jint initial, jint span, jint cancel,
        jint hint, jint inset, jboolean rtl) {
    struct shelf_search frame = shelf_search_frame(listing, progress, mode, body, initial,
                                                   span, cancel, hint, inset, rtl);
    jfloat plan[LIB_SEARCH_WORDS];
    library_search(plan, &frame, progress);
    (*env)->SetFloatArrayRegion(env, out, 0, LIB_SEARCH_WORDS, plan);
    return frame.width;
}

JNIEXPORT void JNICALL SHELF(indexPlan)(JNIEnv *env, jclass, jfloatArray out, jint count,
        jint available, jint full, jint pitch, jint inset) {
    struct sections_rail rail = sections_measure(count, available, full, pitch, inset);
    jfloat plan[4];
    library_index(plan, &rail, pitch, count);
    (*env)->SetFloatArrayRegion(env, out, 0, 4, plan);
}

JNIEXPORT jlong JNICALL SHELF(railAction)(JNIEnv *, jclass, jint action, jfloat y,
        jfloat origin, jfloat step, jint count, jint last, jint ascent, jint pitch) {
    int hit = sections_touch(action, y - origin, step, count, last, ascent, pitch);
    return library_rail_action(hit, last);
}

// The edge is the prefix of edge_state. The contact and spring clock
// remain private to shelf_jni.c.
static struct shelf_edge *edge_prefix(JNIEnv *env, jobject buffer) {
    if ((*env)->GetDirectBufferCapacity(env, buffer) < (jlong)sizeof(struct shelf_edge))
        return nullptr;
    return (*env)->GetDirectBufferAddress(env, buffer);
}

JNIEXPORT jint JNICALL SHELF(beginEdge)(JNIEnv *env, jclass, jobject buffer,
        jfloat x, jfloat y, jboolean closing, jboolean category, jboolean panel,
        jboolean listing, jboolean body, jboolean results, jboolean rail,
        jint bar_bottom, jfloat left, jfloat top, jfloat right, jfloat bottom) {
    struct shelf_edge *edge = edge_prefix(env, buffer);
    return edge ? shelf_begin(edge, (struct shelf_hit){closing, category, panel, listing,
        body, results, rail, bar_bottom, left, top, right, bottom}, x, y) : SO_NONE;
}

// Reuse the existing native release path, including its monotonic timestamp.
jint SHELF(edgeTouch)(JNIEnv *, jclass, jobject, jfloatArray, jint, jint, jfloat, jfloat,
                      jboolean, jboolean, jint, jint, jfloat);

JNIEXPORT jint JNICALL SHELF(edgePlan)(JNIEnv *env, jclass cls, jobject buffer, jfloatArray out,
        jint action, jfloat x, jfloat y, jboolean can_scroll, jboolean reduced, jint slop,
        jint distance, jfloat opacity, jboolean tracking, jfloat anchor) {
    if (action != SHELF_MOVE)
        return shelf_decide(SHELF(edgeTouch)(env, cls, buffer, out, action, SHELF_NONE,
            x, y, can_scroll, reduced, slop, distance, opacity));
    struct shelf_edge *edge = edge_prefix(env, buffer);
    if (!edge) return SD_PASS;
    float plan[SHELF_PULL_WORDS];
    int op = shelf_drag(edge, (struct shelf_input){.action = action, .x = x, .y = y,
        .can_scroll = can_scroll, .slop = slop, .pull_distance = distance}, tracking, anchor, plan);
    if (op >= SD_DRAG)
        (*env)->SetFloatArrayRegion(env, out, 0, op & SD_PREVIEW ? SHELF_PULL_WORDS : 1, plan);
    return op;
}

JNIEXPORT jint JNICALL GLASS(frameBytes)(JNIEnv *, jclass) {
    return sizeof(struct library_viewport);
}

static struct library_viewport *viewport(JNIEnv *env, jobject buffer) {
    if (!buffer || (*env)->GetDirectBufferCapacity(env, buffer) != sizeof(struct library_viewport))
        return nullptr;
    return (*env)->GetDirectBufferAddress(env, buffer);
}

JNIEXPORT void JNICALL GLASS(columns)(JNIEnv *env, jclass, jobject buffer,
        jobject positions, jint side) {
    struct library_viewport *v = viewport(env, buffer);
    if (!v || !positions) return;
    jlong words = (*env)->GetDirectBufferCapacity(env, positions);
    if (words < 2 || words > INT32_MAX || words % 2) return;
    const int32_t *p = (*env)->GetDirectBufferAddress(env, positions);
    if (p) library_columns(v, p, (words - 2) / 2, side);
}

JNIEXPORT jint JNICALL GLASS(layoutBatch)(JNIEnv *env, jclass, jobject buffer,
        jobject positions, jint side, jint height, jobject mesh, jint capacity, jboolean legacy) {
    struct library_viewport *v = viewport(env, buffer);
    if (!v || !positions || !mesh ||
        (*env)->GetDirectBufferCapacity(env, mesh) != sizeof(struct card_mesh)) return 0;
    jlong words = (*env)->GetDirectBufferCapacity(env, positions);
    if (words < 2 || words > INT32_MAX || words % 2) return 0;
    const int32_t *p = (*env)->GetDirectBufferAddress(env, positions);
    struct card_mesh *m = (*env)->GetDirectBufferAddress(env, mesh);
    if (!p || !m) return 0;
    int needed = library_storage(v, p, (words - 2) / 2, side, height, legacy, capacity);
    // The dirty-prefix optimization in cards_visible belongs to the old arrays.
    if (needed) m->valid = 0;
    return needed;
}

// Share the cards_jni.c publisher with spill batches. Calling this C entry
// directly keeps a viewport change and first fill in one VM transition.
jlong cards_publish(JNIEnv *, jobject, jobject, jint, jint, jint, jint, jint, jfloatArray,
                    jfloatArray, jshortArray, jobject, int32_t *);

JNIEXPORT jlong JNICALL GLASS(paintFrame)(JNIEnv *env, jclass, jobject buffer,
        jobject mesh, jobject positions, jfloatArray vertices, jfloatArray coords, jshortArray faces,
        jint width, jint height, jint bitmap_w, jint bitmap_h, jint left, jint top,
        jint x, jint y, jint clip_top, jint clip_bottom, jfloat zoom, jfloat subpixel,
        jfloat shift, jobject masks) {
    static_assert(offsetof(struct library_viewport, exposed) == 60);
    struct library_viewport *v = viewport(env, buffer);
    if (!v) return 0;
    v->exposed = -1;
    if (port_cards_empty_clip(clip_bottom, clip_top) || port_cards_invalid_scale(zoom)) {
        v->min_top = 1;
        v->max_top = 0;
        return 0;
    }
    struct library_sample s = {width, height, bitmap_w, bitmap_h, left, top, x, y,
        clip_top, clip_bottom, zoom, subpixel, shift};
    uint64_t hit = library_frame(v, s, !coords);
    if (hit) return hit;
    jlong result = cards_publish(env, mesh, positions, 0, v->dx, v->dy,
                                 v->width, v->height, vertices, coords, faces, masks, &v->exposed);
    if (result && !(result >> 32)) {
        // batch validated the direct buffer and wrote its trailing pair.
        jlong words = (*env)->GetDirectBufferCapacity(env, positions);
        const int32_t *p = (*env)->GetDirectBufferAddress(env, positions);
        if (p && words >= 2) library_retain(v, s, result, p[words - 2], p[words - 1]);
    }
    return result;
}
