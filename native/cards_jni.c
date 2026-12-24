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
        jfloat radius, jfloat density, jintArray settings, jshortArray triangles) {
    (void)cls;
    struct card_mesh *m = state(env, buffer);
    if (!m || !settings || !triangles || (*env)->GetArrayLength(env, settings) != 19 ||
        (*env)->GetArrayLength(env, triangles) != CARD_BATCH * CARD_INDICES)
        return -1;
    jint p[19];
    (*env)->GetIntArrayRegion(env, settings, 0, 19, p);
    jshort *faces = (*env)->GetShortArrayElements(env, triangles, NULL);
    if (!faces)
        return -1;
    float mix = library_mesh(side, radius, density, p, CARD_GRID, m->xy, m->uv, faces);
    if (mix >= 0) {
        cards_faces(faces);
        m->side = side;
        m->valid = 0;
    }
    (*env)->ReleaseShortArrayElements(env, triangles, faces, mix < 0 ? JNI_ABORT : 0);
    return mix;
}

// Canvas.drawVertices requires Java arrays. Only borrow one array at a
// time on a change of visible cards. The critical section contains at
// most 5,408 independent additions with no allocation or other JNI calls.
static bool publish(JNIEnv *env, jfloatArray array, const float *tile,
                    const struct card_mesh *m, struct card_draw b) {
    if ((*env)->GetArrayLength(env, array) < b.end_dirty * CARD_FLOATS)
        return false;
    jfloat *dst = (*env)->GetPrimitiveArrayCritical(env, array, NULL);
    if (!dst)
        return false;
    int first = b.first_dirty;
    cards_translate(dst + first * CARD_FLOATS, tile, m->local + 2 * first, b.end_dirty - first);
    (*env)->ReleasePrimitiveArrayCritical(env, array, dst, 0);
    return true;
}

JNIEXPORT jlong JNICALL API(batch)(JNIEnv *env, jclass cls, jobject buffer, jobject positions,
        jint start, jint dx, jint dy, jint width, jint height, jfloatArray vertices, jfloatArray coords) {
    (void)cls;
    struct card_mesh *m = state(env, buffer);
    if (!m || !positions || !vertices)
        return 0;
    jlong size = (*env)->GetDirectBufferCapacity(env, positions);
    if (size <= 0 || size > INT32_MAX || (size % 2))
        return 0;
    const int32_t *origins = (*env)->GetDirectBufferAddress(env, positions);
    struct card_draw b = cards_visible(m, origins, size / 2, start, dx, dy, width, height);
    if (!coords) {
        // Android 8/9 hardware Canvas can only draw the rounded rectangles.
        float corners[2 * CARD_BATCH];
        for (int i = 0; i < 2 * b.count; ++i)
            corners[i] = m->local[i];
        (*env)->SetFloatArrayRegion(env, vertices, 0, 2 * b.count, corners);
        m->valid = 0;
    } else if (b.end_dirty && (!publish(env, vertices, m->xy, m, b) ||
                               !publish(env, coords, m->uv, m, b))) {
        m->valid = 0;
        return 0;
    }
    return ((jlong)b.next << 32) | b.count;
}
