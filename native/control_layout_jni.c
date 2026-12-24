// SPDX-License-Identifier: GPL-3.0-only
#include "control_layout.h"
#include <jni.h>
#include <stdint.h>
#include <string.h>
#define API(f) Java_org_glassyass_launcher_ControlPanel_##f

JNIEXPORT jint JNICALL API(layout)(JNIEnv *env, jclass cls, jobject out, jint w, jint h, jboolean tablet) {
    (void)cls;
    jlong bytes = (*env)->GetDirectBufferCapacity(env, out);
    if (bytes < (1 + 4*CC_SHORTCUT)*4 || bytes > (1 + 4*(CC_SHORTCUT+12))*4 ||
        (bytes-4)%16 != 0) return 0;
    int slots = (int)(bytes-4)/16;
    struct control_grid g = control_grid(w, h, tablet, slots - CC_SHORTCUT);
    jint *p = (*env)->GetDirectBufferAddress(env, out);
    if (!p) return 0;
    p[0] = g.extent;
    for (int i = 0; i < slots; ++i) {
        struct control_rect r = control_rect(&g, i);
        int j = 1 + 4 * i;
        p[j] = r.x;
        p[j + 1] = r.y;
        p[j + 2] = r.w;
        p[j + 3] = r.h;
    }
    return g.base;
}
JNIEXPORT jint JNICALL API(level)(JNIEnv *env, jclass cls, jint start, jfloat dy, jint height) {
    (void)env; (void)cls;
    return control_level(start, dy, height);
}
JNIEXPORT jint JNICALL API(timeout)(JNIEnv *env, jclass cls, jint seconds) {
    (void)env; (void)cls;
    return control_timeout(seconds);
}
// Both values fit in a single JNI return register. No Java array access,
// buffer lifetime or GC critical section during the gesture.
JNIEXPORT jlong JNICALL API(drag)(JNIEnv *env, jclass cls, jfloat start, jfloat dy, jint w) {
    (void)env; (void)cls;
    struct control_motion m = control_drag(start, dy, w);
    uint32_t page, pull;
    memcpy(&page, &m.page, sizeof page);
    memcpy(&pull, &m.pull, sizeof pull);
    return (jlong)(((uint64_t)page << 32) | pull);
}
JNIEXPORT jint JNICALL API(snap)(JNIEnv *env, jclass cls, jfloat pos, jint start,
        jfloat dy, jint speed, jint w, jfloat density) {
    (void)env; (void)cls;
    struct control_snap s = control_snap(pos, start, dy, speed, w, density);
    return s.ms * 4 + s.page;
}
