// SPDX-License-Identifier: GPL-3.0-only
#include "trace_scope.h"
#include "cards.h"
#include "shelf.h"
#include "ported.h"
#include "power.h"
#include "launcher_glass.h"
#include <jni.h>
#include <android/bitmap.h>
#include <string.h>
#include <stddef.h>
#include <pthread.h>
#include <sys/sysinfo.h>

#define API(f) Java_org_glassyass_launcher_LibraryGlass_##f

static pthread_once_t ram_once = PTHREAD_ONCE_INIT;
static uint64_t total_ram;
static void read_ram(void) {
    struct sysinfo info;
    if (sysinfo(&info) == 0)
        total_ram = (uint64_t)info.totalram * info.mem_unit;
}

// One sample at slide start. Row indices are nonnegative, so the sign bit
// carries the separate home-layer decision even when no shelf rows fit.
JNIEXPORT jlong JNICALL API(slideLayers)(JNIEnv *, jclass, jint w, jint h, jint span, jint pitch,
        jint count, jint scroll, jint padding, jfloat shift, jint covered, jint height, jboolean visible) {
    pthread_once(&ram_once, read_ram);
    int layers = slide_layers(current_budget(), total_ram, w, h, span, pitch);
    if (port_shelf_no_slide_layers(layers)) return 0;
    struct shelf_rows r = shelf_slide(count, pitch, layers, scroll, padding, shift, covered, height, visible);
    return (port_shelf_cache_home(layers) ? INT64_MIN : 0) | ((jlong)r.first << 32) | r.end;
}

static struct card_mesh *state(JNIEnv *env, jobject buffer) {
    if (!buffer || (*env)->GetDirectBufferCapacity(env, buffer) != sizeof(struct card_mesh))
        return nullptr;
    return (*env)->GetDirectBufferAddress(env, buffer);
}

JNIEXPORT jint JNICALL API(meshBytes)(JNIEnv *, jclass) {
    return sizeof(struct card_mesh);
}

JNIEXPORT jlong JNICALL API(mesh)(JNIEnv *env, jclass, jobject buffer, jint side,
        jfloat radius, jfloat density, jintArray settings, jint color, jint strength, jboolean launcher, jboolean legacy) {
    struct card_mesh *m = state(env, buffer);
    if (!m || !settings || (*env)->GetArrayLength(env, settings) != 19)
        return 0;
    jint p[19];
    (*env)->GetIntArrayRegion(env, settings, 0, 19, p);
    float mix = library_mesh(side, radius, density, p, CARD_GRID, m->xy, m->uv, m->triangles);
    if (mix >= 0) {
        m->side = side;
        m->edge.radius = legacy ? 0 : radius;
        cards_prepare(m);
    }
    // Low byte is the opacity. The upper word contains the signed ARGB
    // fallback for every card in this shelf, including unfused wallpaper.
    int opacity = port_cards_opacity(mix, launcher);
    if (port_cards_inactive(opacity)) return 0;
    int a = (int32_t)(((uint32_t)color >> 24) * (uint32_t)strength) / 45;
    uint32_t fill = port_cards_fallback(opacity, color, a < 245 ? a : 245);
    return ((uint64_t)fill << 32) | (port_cards_soft_wallpaper(launcher, p[2] > 0) << 8) | opacity;
}

// Only pin one output at a time. The bounded loops below do no allocation,
// blocking, or JNI work. Most frames reuse all three arrays unchanged.
static bool publish(JNIEnv *env, jarray array, const float *tile,
                    const struct card_mesh *m, struct card_draw b) {
    if ((*env)->GetArrayLength(env, array) < (tile ? b.floats : b.indices))
        return false;
    void *dst = (*env)->GetPrimitiveArrayCritical(env, array, nullptr);
    if (!dst)
        return false;
    if (tile)
        cards_translate(dst, tile, m, b);
    else
        cards_faces(dst, m, b);
    (*env)->ReleasePrimitiveArrayCritical(env, array, dst, 0);
    return true;
}

// Keep the index array pinned only for the selected topology. On a direct
// software scroll there is no reason to publish the full mesh first.
jlong cards_publish(JNIEnv *env, jobject buffer, jobject positions,
        jint start, jint dx, jint dy, jint width, jint height, jfloatArray vertices, jfloatArray coords,
        jshortArray faces, jobject masks, int32_t *used) {
    TRACE_SCOPE("Library glass");
    struct card_mesh *m = state(env, buffer);
    if (!m || !positions || !vertices || (coords && !faces))
        return 0;
    jlong size = (*env)->GetDirectBufferCapacity(env, positions);
    if (size <= 2 || size > INT32_MAX || (size % 2))
        return 0;
    int32_t *origins = (*env)->GetDirectBufferAddress(env, positions);
    if (!origins) return 0;
    size -= 2; // Last pair carries the vertical reuse interval back to Canvas.
    if (!coords) {
        struct card_draw b = cards_rects(m, origins, size / 2, start, dx, dy, width, height);
        if ((*env)->GetArrayLength(env, vertices) < 2 * b.count) return 0;
        // Android 8/9 hardware Canvas can only draw the rounded rectangles.
        float corners[2 * CARD_BATCH];
        for (int i = 0; i < 2 * b.count; ++i)
            corners[i] = m->local[i];
        (*env)->SetFloatArrayRegion(env, vertices, 0, 2 * b.count, corners);
        if (!start && !b.next) {
            origins[size] = b.min_dy;
            origins[size + 1] = b.max_dy;
        }
        return ((jlong)b.next << 32) | (2 * b.count);
    }
    struct card_draw b = cards_visible(m, origins, size / 2, start, dx, dy, width, height);
    if (b.end_dirty && (!publish(env, vertices, m->xy, m, b) ||
                        !publish(env, coords, m->uv, m, b))) {
        m->valid = 0;
        return 0;
    }
    if (masks && used && !start && port_cards_final_batch(b.next) && port_cards_nonempty(b.indices)) {
        jlong bytes = (*env)->GetDirectBufferCapacity(env, masks);
        const struct card_cover *covers = (*env)->GetDirectBufferAddress(env, masks);
        if (covers && bytes == size / 2 * (jlong)sizeof *covers) {
            cards_clip(m, dx, width);
            int capacity = (*env)->GetArrayLength(env, faces);
            int16_t *out = (*env)->GetPrimitiveArrayCritical(env, faces, nullptr);
            if (!out) { m->valid = 0; return 0; }
            *used = cards_select(out, capacity, m, covers, size / 2);
            (*env)->ReleasePrimitiveArrayCritical(env, faces, out, 0);
        }
    }
    if ((!used || port_cards_need_indices(*used)) && b.face_start < b.indices && !publish(env, faces, nullptr, m, b)) {
        m->valid = 0;
        return 0;
    }
    if (!start && !b.next) {
        origins[size] = b.min_dy;
        origins[size + 1] = b.max_dy;
    }
    return ((jlong)b.next << 32) | ((jlong)b.indices << 16) | b.floats;
}

JNIEXPORT jlong JNICALL API(batch)(JNIEnv *env, jclass, jobject buffer, jobject positions,
        jint start, jint dx, jint dy, jint width, jint height, jfloatArray vertices, jfloatArray coords,
        jshortArray faces) {
    return cards_publish(env, buffer, positions, start, dx, dy, width, height, vertices, coords,
                         faces, nullptr, nullptr);
}

// RGBA locks are limited to static, software bitmaps at layout. No pixel
// pointers or Java references survive a call. Each card has four slots.
JNIEXPORT jboolean JNICALL API(coverage)(JNIEnv *env, jclass, jobject buffer,
        jobjectArray icons, jobject boxes, jobject masks) {
    struct card_mesh *m = state(env, buffer);
    if (!m || !icons || !boxes || !masks) return false;
    jsize n = (*env)->GetArrayLength(env, icons);
    if (n < 4 || n > 4096 || n % 4 ||
        (*env)->GetDirectBufferCapacity(env, boxes) != 4 * n ||
        (*env)->GetDirectBufferCapacity(env, masks) != (jlong)(n / 4 * sizeof(struct card_cover)))
        return false;
    const int32_t *rect = (*env)->GetDirectBufferAddress(env, boxes);
    struct card_cover *covers = (*env)->GetDirectBufferAddress(env, masks);
    if (!rect || !covers) return false;
    // Java can supply two views of one allocation. Each card consumes 64
    // bytes of rectangles before we publish its 48-byte mask. Use memcpy
    // for the output so the overlapping int32_t input is never type-punned.
    static_assert(sizeof(struct card_cover) <= 16 * sizeof(int32_t));
    for (int card = 0; card < n / 4; ++card) {
        struct card_cover mask = {};
        for (int i = 4 * card; i < 4 * card + 4; ++i) {
            jobject icon = (*env)->GetObjectArrayElement(env, icons, i);
            if (!icon) {
                if ((*env)->ExceptionCheck(env)) return false;
                continue;
            }
            AndroidBitmapInfo info;
            void *data;
            if (!AndroidBitmap_getInfo(env, icon, &info) && info.format == ANDROID_BITMAP_FORMAT_RGBA_8888 &&
                !(info.stride & 3) && !AndroidBitmap_lockPixels(env, icon, &data)) {
                cards_cover(&mask, m, rect + 4 * i, data,
                            info.width, info.height, info.stride / 4);
                AndroidBitmap_unlockPixels(env, icon);
            }
            (*env)->DeleteLocalRef(env, icon);
            if ((*env)->ExceptionCheck(env)) return false;
        }
        memcpy(covers + card, &mask, sizeof mask);
    }
    // Success means every mask was initialized. Even with no opaque
    // icons, a valid empty mask lets us clip offscreen mesh columns.
    return true;
}

JNIEXPORT jint JNICALL API(exposed)(JNIEnv *env, jclass, jobject buffer, jobject masks, jshortArray faces) {
    struct card_mesh *m = state(env, buffer);
    if (!m || !faces) return -1;
    jlong bytes = masks ? (*env)->GetDirectBufferCapacity(env, masks) : 0;
    if (bytes < 0 || bytes > 1024 * (jlong)sizeof(struct card_cover)) return -1;
    const struct card_cover *covers = masks ? (*env)->GetDirectBufferAddress(env, masks) : nullptr;
    int size = (*env)->GetArrayLength(env, faces);
    int16_t *out = (*env)->GetPrimitiveArrayCritical(env, faces, nullptr);
    if (!out) return -1;
    int n = cards_select(out, size, m, covers, bytes / sizeof *covers);
    (*env)->ReleasePrimitiveArrayCritical(env, faces, out, 0);
    return n;
}
