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

static jintArray group_plan(JNIEnv *env, jintArray groups, jint columns, const jint *profile) {
    int length = (*env)->GetArrayLength(env, groups);
    int count = length / LIB_PAIR;
    if (length % LIB_PAIR) return nullptr;
    if (!count) return (*env)->NewIntArray(env, 0);
    jint *data = (*env)->GetIntArrayElements(env, groups, nullptr);
    if (!data) return nullptr;
    int words = library_overview(data, count, columns, nullptr, nullptr);
    jintArray out = port_shelf_bad_cell_capacity(words) ? nullptr : (*env)->NewIntArray(env, words);
    if (out) {
        jint *icons = (*env)->GetPrimitiveArrayCritical(env, out, nullptr);
        if (icons) {
            library_overview(data, count, columns, icons, profile);
            (*env)->ReleasePrimitiveArrayCritical(env, out, icons, 0);
        } else out = nullptr;
    }
    (*env)->ReleaseIntArrayElements(env, groups, data, 0);
    return out;
}

JNIEXPORT jintArray JNICALL SHELF(metrics)(JNIEnv *env, jclass, jintArray out,
        jintArray groups, jint columns, jfloat density, jint width, jint top, jint bottom,
        jint left, jint right, jint cell_width, jint cell_height, jint icon, jint side,
        jint span, jint mini, jboolean legacy, jboolean night, jfloat caption, jfloat body, jfloat field) {
    jint plan[LIB_PROFILE];
    library_profile((struct library_screen){density, width, top, bottom, left, right,
        cell_width, cell_height, icon, side, span, mini}, legacy, night, plan);
    library_text_metrics(plan, density, caption, body, field);
    int count = (*env)->GetArrayLength(env, out);
    jintArray result = out;
    if (groups) {
        result = group_plan(env, groups, columns, plan);
        if (!result) return nullptr;
        library_header(plan, density);
    }
    (*env)->SetIntArrayRegion(env, out, 0, count < LIB_PROFILE ? count : LIB_PROFILE, plan);
    return result;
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
    int words = library_category_bindings(nullptr, c, count, density);
    if (words <= 0) return nullptr;
    jintArray out = (*env)->NewIntArray(env, words);
    if (!out) return nullptr;
    jint *plan = (*env)->GetPrimitiveArrayCritical(env, out, nullptr);
    if (!plan) return nullptr;
    library_category_bindings(plan, c, count, density);
    (*env)->ReleasePrimitiveArrayCritical(env, out, plan, 0);
    return out;
}

JNIEXPORT jint JNICALL SHELF(categoryTop)(JNIEnv *, jclass, jint screen, jint inset,
        jint available, jint height) {
    return library_category_top(screen, inset, available, height);
}

// One crossing on a budget or viewport change, including the initial
// layer runs. A long jump can reuse the table without pinning or copying it.
JNIEXPORT jintArray JNICALL SHELF(layerChanges)(JNIEnv *env, jclass, jintArray out, jintArray cached,
        jint count, jint pitch, jint limit, jint scroll, jint padding, jint height, jint first, jint budget) {
    int end;
    if (__builtin_add_overflow(first, budget, &end)) end = count;
    struct shelf_update u = shelf_update(count, pitch, limit, scroll, padding, height,
                                         (struct shelf_rows){first, end});
    jint plan[LIB_BAND_WORDS];
    int capacity = library_layers(plan, &u);
    (*env)->SetIntArrayRegion(env, out, LIB_BAND, plan[4], plan);
    if ((*env)->ExceptionCheck(env)) return nullptr;
    int words = shelf_transitions(nullptr, 0, count, pitch, capacity, padding, height);
    if (!words) return out;
    if (cached && (*env)->GetArrayLength(env, cached) == words) return cached;
    jintArray table = (*env)->NewIntArray(env, words);
    if (!table) return nullptr;
    jint *data = (*env)->GetPrimitiveArrayCritical(env, table, nullptr);
    if (!data) return nullptr;
    shelf_transitions(data, words, count, pitch, capacity, padding, height);
    (*env)->ReleasePrimitiveArrayCritical(env, table, data, 0);
    return table;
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

JNIEXPORT void JNICALL SHELF(indexPlan)(JNIEnv *env, jclass, jfloatArray out, jfloatArray labels,
        jint available, jint full, jint pitch, jint inset, jfloat baseline) {
    int count = (*env)->GetArrayLength(env,labels) - LIB_BASELINES;
    if (count < 0 || (*env)->GetArrayLength(env,out) < 4) return;
    struct sections_rail rail = sections_measure(count, available, full, pitch, inset);
    jfloat plan[4];
    library_index(plan, &rail, pitch, count);
    (*env)->SetFloatArrayRegion(env,out,0,4,plan);
    jfloat *data = (*env)->GetPrimitiveArrayCritical(env,labels,nullptr);
    if (!data) return;
    float center = rail.step * .5f + baseline * plan[2];
    for (int i=0;i<count;++i) data[LIB_BASELINES+i] = i*rail.step + center;
    (*env)->ReleasePrimitiveArrayCritical(env,labels,data,0);
}

JNIEXPORT jlong JNICALL SHELF(railAction)(JNIEnv *, jclass, jint action, jfloat y,
        jfloat origin, jfloat step, jint count, jint last, jint pitch) {
    // The entire row, including its inter-letter whitespace, is live.
    int hit = sections_touch(action, y - origin, step, count, last, pitch, pitch);
    return library_rail_action(hit, last);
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
    int count = (words - 2) / 2;
    int needed = legacy ? library_storage(v, p, count, side, height, true, capacity)
                        : library_mesh_storage(v, p, count, m, height, capacity);
    // The dirty-prefix optimization in cards_visible belongs to the old arrays.
    if (needed) m->valid = 0;
    return needed;
}

// Share the cards_jni.c publisher with spill batches. Calling this C entry
// directly keeps a viewport change and first fill in one VM transition.
jlong cards_publish(JNIEnv *, jobject, jobject, jint, jint, jint, jint, jint, jfloatArray,
                    jfloatArray, jshortArray, jobject, int32_t *);

JNIEXPORT jint JNICALL GLASS(exposed)(JNIEnv *, jclass, jobject, jobject, jshortArray);

JNIEXPORT jlong JNICALL GLASS(paintFrame)(JNIEnv *env, jclass type, jobject buffer,
        jobject mesh, jobject positions, jfloatArray vertices, jfloatArray coords, jshortArray faces,
        jint width, jint height, jint bitmap_w, jint bitmap_h, jint left, jint top,
        jint x, jint y, jint clip_top, jint clip_bottom, jfloat zoom, jfloat subpixel,
        jfloat shift, jobject masks, jint previous) {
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
    int old_dx = v->dx, old_width = v->width;
    uint64_t hit = library_frame(v, s, !coords);
    if (hit) {
        if (!coords) return hit;
        // The viewport key tracks whole cards. A retained partial card can
        // cross a mesh seam without changing any vertex or UV. Recheck on
        // entry to masked rendering too, after an unmasked slide.
        if (masks && (previous < 0 || old_dx != v->dx || old_width != v->width)) {
            struct card_mesh *m = nullptr;
            if (mesh && (*env)->GetDirectBufferCapacity(env, mesh) == sizeof *m)
                m = (*env)->GetDirectBufferAddress(env, mesh);
            if (!m) {
                v->retained = 0;
                return 0;
            }
            if (cards_clip(m, v->dx, v->width)) previous = LIB_DIRTY;
        }
        int choice = library_selection(previous, (hit >> 16) & 0xffff, masks != nullptr);
        if (choice == LIB_SELECT || choice == LIB_RESTORE) {
            int used = GLASS(exposed)(env, type, mesh, masks, faces);
            if (used < 0) {
                v->retained = 0;
                return 0;
            }
            choice = masks ? used : LIB_FULL;
        }
        v->exposed = choice;
        return hit;
    }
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
