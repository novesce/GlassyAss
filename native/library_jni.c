// SPDX-License-Identifier: GPL-3.0-only
#include "library.h"
#include "cards.h"
#include <jni.h>

#define SHELF(f) Java_org_glassyass_launcher_LibraryShelf_##f
#define GLASS(f) Java_org_glassyass_launcher_LibraryGlass_##f

JNIEXPORT void JNICALL SHELF(metrics)(JNIEnv *env, jclass, jintArray out, jfloat density,
        jint width, jint top, jint bottom, jint left, jint right, jint cell_width,
        jint cell_height, jint icon, jint side, jint span, jint mini) {
    jint plan[LIB_METRICS];
    library_metrics((struct library_screen){density, width, top, bottom, left, right,
        cell_width, cell_height, icon, side, span, mini}, plan);
    // Older callers request only the original 19-word prefix.
    int count = (*env)->GetArrayLength(env, out);
    (*env)->SetIntArrayRegion(env, out, 0, count < LIB_METRICS ? count : LIB_METRICS, plan);
}

JNIEXPORT void JNICALL SHELF(groupPlan)(JNIEnv *env, jclass, jintArray groups, jint columns) {
    int count = (*env)->GetArrayLength(env, groups) / LIB_GROUP_WORDS;
    jint *data = (*env)->GetPrimitiveArrayCritical(env, groups, nullptr);
    if (!data) return;
    library_groups(data, count, columns);
    (*env)->ReleasePrimitiveArrayCritical(env, groups, data, 0);
}

JNIEXPORT void JNICALL SHELF(iconPlan)(JNIEnv *env, jclass, jintArray plan, jint first) {
    int words = (*env)->GetArrayLength(env, plan);
    jint *data = (*env)->GetPrimitiveArrayCritical(env, plan, nullptr);
    if (!data) return;
    library_icons(data, words, first);
    (*env)->ReleasePrimitiveArrayCritical(env, plan, data, 0);
}

JNIEXPORT void JNICALL SHELF(categoryLayout)(JNIEnv *env, jclass, jintArray out, jfloat density,
        jint columns, jint root, jint cell_width, jint cell_height, jint icon, jint count) {
    struct library_category c = library_category(density, columns, root, cell_width,
                                                  cell_height, icon, count);
    jint plan[] = {c.columns, c.width, c.height, c.edge, c.y, c.rows};
    (*env)->SetIntArrayRegion(env, out, 0, 6, plan);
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
        jobject positions, jint side, jint height, jobject mesh, jint capacity) {
    struct library_viewport *v = viewport(env, buffer);
    if (!v || !positions || !mesh ||
        (*env)->GetDirectBufferCapacity(env, mesh) != sizeof(struct card_mesh)) return 0;
    jlong words = (*env)->GetDirectBufferCapacity(env, positions);
    if (words < 2 || words > INT32_MAX || words % 2) return 0;
    const int32_t *p = (*env)->GetDirectBufferAddress(env, positions);
    struct card_mesh *m = (*env)->GetDirectBufferAddress(env, mesh);
    if (!p || !m) return 0;
    int count = (words - 2) / 2;
    library_columns(v, p, count, side);
    int needed = library_capacity(p, count, side, height);
    // The dirty-prefix optimization in cards_visible belongs to the old arrays.
    if (needed > capacity) m->valid = 0;
    return needed;
}

// Share the cards_jni.c publisher with spill batches. Calling this C entry
// directly keeps a viewport change and first fill in one VM transition.
JNIEXPORT jlong JNICALL GLASS(batch)(JNIEnv *, jclass, jobject, jobject, jint, jint, jint,
        jint, jint, jfloatArray, jfloatArray, jshortArray);

JNIEXPORT jlong JNICALL GLASS(paintFrame)(JNIEnv *env, jclass cls, jobject buffer,
        jobject mesh, jobject positions, jfloatArray vertices, jfloatArray coords, jshortArray faces,
        jint width, jint height, jint bitmap_w, jint bitmap_h, jint left, jint top,
        jint x, jint y, jint clip_top, jint clip_bottom, jfloat zoom, jfloat subpixel,
        jfloat shift) {
    struct library_viewport *v = viewport(env, buffer);
    if (!v) return 0;
    struct library_sample s = {width, height, bitmap_w, bitmap_h, left, top, x, y,
        clip_top, clip_bottom, zoom, subpixel, shift};
    uint64_t hit = library_frame(v, s, !coords);
    if (hit) return hit;
    jlong result = GLASS(batch)(env, cls, mesh, positions, 0, v->dx, v->dy,
                                v->width, v->height, vertices, coords, faces);
    if (result && !(result >> 32)) {
        // batch validated the direct buffer and wrote its trailing pair.
        jlong words = (*env)->GetDirectBufferCapacity(env, positions);
        const int32_t *p = (*env)->GetDirectBufferAddress(env, positions);
        if (p && words >= 2) library_retain(v, s, result, p[words - 2], p[words - 1]);
    }
    return result;
}
