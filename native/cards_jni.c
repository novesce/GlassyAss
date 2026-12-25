// SPDX-License-Identifier: GPL-3.0-only
#include "cards.h"
#include "power.h"
#include "launcher_glass.h"
#include <jni.h>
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

JNIEXPORT jint JNICALL API(slideLayers)(JNIEnv *env, jclass cls, jint w, jint h, jint span, jint pitch) {
    (void)env;
    (void)cls;
    pthread_once(&ram_once, read_ram);
    return slide_layers(current_budget(), total_ram, w, h, span, pitch);
}

static struct card_mesh *state(JNIEnv *env, jobject buffer) {
    if (!buffer || (*env)->GetDirectBufferCapacity(env, buffer) != sizeof(struct card_mesh))
        return NULL;
    return (*env)->GetDirectBufferAddress(env, buffer);
}

JNIEXPORT jint JNICALL API(meshBytes)(JNIEnv *env, jclass cls) {
    (void)env;
    (void)cls;
    return sizeof(struct card_mesh);
}

JNIEXPORT jfloat JNICALL API(mesh)(JNIEnv *env, jclass cls, jobject buffer, jint side,
        jfloat radius, jfloat density, jintArray settings) {
    (void)cls;
    struct card_mesh *m = state(env, buffer);
    if (!m || !settings || (*env)->GetArrayLength(env, settings) != 19)
        return -1;
    jint p[19];
    (*env)->GetIntArrayRegion(env, settings, 0, 19, p);
    float mix = library_mesh(side, radius, density, p, CARD_GRID, m->xy, m->uv, m->triangles);
    if (mix >= 0) {
        m->side = side;
        cards_prepare(m);
    }
    return mix;
}

// Only pin one output at a time. The bounded loops below do no allocation,
// blocking, or JNI work. Most frames reuse all three arrays unchanged.
static bool publish(JNIEnv *env, jarray array, const float *tile,
                    const struct card_mesh *m, struct card_draw b) {
    if ((*env)->GetArrayLength(env, array) < (tile ? b.floats : b.indices))
        return false;
    void *dst = (*env)->GetPrimitiveArrayCritical(env, array, NULL);
    if (!dst)
        return false;
    if (tile)
        cards_translate(dst, tile, m, b);
    else
        cards_faces(dst, m, b);
    (*env)->ReleasePrimitiveArrayCritical(env, array, dst, 0);
    return true;
}

JNIEXPORT jlong JNICALL API(batch)(JNIEnv *env, jclass cls, jobject buffer, jobject positions,
        jint start, jint dx, jint dy, jint width, jint height, jfloatArray vertices, jfloatArray coords,
        jshortArray faces) {
    (void)cls;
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
    if ((b.end_dirty && (!publish(env, vertices, m->xy, m, b) ||
                         !publish(env, coords, m->uv, m, b))) ||
        (b.face_start < b.indices && !publish(env, faces, NULL, m, b))) {
        m->valid = 0;
        return 0;
    }
    if (!start && !b.next) {
        origins[size] = b.min_dy;
        origins[size + 1] = b.max_dy;
    }
    return ((jlong)b.next << 32) | ((jlong)b.indices << 16) | b.floats;
}
