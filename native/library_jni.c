// SPDX-License-Identifier: GPL-3.0-only
#include "library.h"
#include "cards.h"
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

JNIEXPORT jint JNICALL SHELF(groupPlan)(JNIEnv *env, jclass, jintArray groups, jint columns) {
    int length = (*env)->GetArrayLength(env, groups);
    if (length % LIB_GROUP_WORDS) return -1;
    if (!length) return 0;
    jint *data = (*env)->GetPrimitiveArrayCritical(env, groups, nullptr);
    if (!data) return -1;
    int words = library_groups(data, length / LIB_GROUP_WORDS, columns);
    (*env)->ReleasePrimitiveArrayCritical(env, groups, data, 0);
    return words;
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
