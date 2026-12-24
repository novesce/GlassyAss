// SPDX-License-Identifier: GPL-3.0-only
#include <jni.h>
#include "folder.h"

#define API(f) Java_org_glassyass_launcher_FolderPages_##f

// A private direct buffer owns the drag for exactly the lifetime of the view.
// No global reference, native heap allocation or cleanup callback.
static struct folder_drag *state(JNIEnv *env, jobject buffer) {
    if ((*env)->GetDirectBufferCapacity(env, buffer) != (jlong)sizeof(struct folder_drag))
        return NULL;
    return (*env)->GetDirectBufferAddress(env, buffer);
}

JNIEXPORT jint JNICALL API(stateBytes)(JNIEnv *env, jclass cls) {
    (void)env;
    (void)cls;
    return sizeof(struct folder_drag);
}

JNIEXPORT void JNICALL API(configure)(JNIEnv *env, jclass cls, jobject buffer, jintArray out,
        jint count, jboolean wide, jint room, jint available, jint cell_w, jint cell_h,
        jint pad, jint row, jint height, jint margin, jint pitch) {
    (void)cls;
    struct folder_drag *d = state(env, buffer);
    if (!d) return;
    struct folder_grid g = folder_grid(count, wide, room, available, cell_w, cell_h,
                                       pad, row, height, margin, pitch);
    *d = (struct folder_drag){.grid = g};
    jint layout[] = {g.columns, g.rows, g.size, g.pages, g.width, g.height, g.dots};
    (*env)->SetIntArrayRegion(env, out, 0, 7, layout);
}

JNIEXPORT jint JNICALL API(firstDot)(JNIEnv *env, jclass cls, jobject buffer, jint page) {
    (void)cls;
    struct folder_drag *d = state(env, buffer);
    return d ? folder_first_dot(&d->grid, page) : 0;
}

JNIEXPORT void JNICALL API(startNativeDrag)(JNIEnv *env, jclass cls, jobject buffer,
        jint count, jint page, jint origin) {
    (void)cls;
    struct folder_drag *d = state(env, buffer);
    if (d) folder_start(d, count, page, origin);
}

JNIEXPORT jint JNICALL API(step)(JNIEnv *env, jclass cls, jobject buffer, jintArray out,
        jint event, jfloat x, jfloat y, jint dot, jboolean inside, jboolean strip) {
    (void)cls;
    struct folder_drag *d = state(env, buffer);
    if (!d) return 0;
    struct folder_effect r = folder_step(d, event, (struct folder_hit){x,y,dot,inside,strip});
    if (r.actions) {
        jint effect[] = {r.delay, r.pixel, r.rank};
        (*env)->SetIntArrayRegion(env, out, 0, 3, effect);
    }
    return r.actions;
}

JNIEXPORT void JNICALL API(moves)(JNIEnv *env, jclass cls, jobject buffer, jintArray out,
        jint current, jint origin, jint gap, jint target, jboolean animate, jboolean reduced) {
    (void)cls;
    struct folder_drag *d = state(env, buffer);
    if (!d) return;
    jint cells[FOLDER_WORDS];
    int n = folder_moves(&d->grid, current, origin, gap, target, animate, reduced, cells);
    (*env)->SetIntArrayRegion(env, out, 0, n, cells);
}
