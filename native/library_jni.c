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

JNIEXPORT jboolean JNICALL GLASS(viewportFrame)(JNIEnv *env, jclass, jobject buffer,
        jint width, jint height, jint bitmap_w, jint bitmap_h, jint left, jint top,
        jint x, jint y, jint clip_top, jint clip_bottom, jfloat zoom, jfloat subpixel,
        jfloat shift, jint min_dy, jint max_dy, jboolean flat, jlong retained) {
    struct library_viewport *v = viewport(env, buffer);
    return v && library_frame(v, (struct library_sample){width, height, bitmap_w, bitmap_h,
        left, top, x, y, clip_top, clip_bottom, zoom, subpixel, shift},
        min_dy, max_dy, flat, retained);
}
