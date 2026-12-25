// SPDX-License-Identifier: GPL-3.0-only
#include "control_layout.h"
#include <jni.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#define API(f) Java_org_glassyass_launcher_ControlPanel_##f

JNIEXPORT jint JNICALL API(layout)(JNIEnv *env, jclass, jobject out, jint w, jint h, jboolean tablet) {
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
JNIEXPORT jint JNICALL API(level)(JNIEnv *, jclass, jint start, jfloat dy, jint height) {
    return control_level(start, dy, height);
}
JNIEXPORT jint JNICALL API(timeout)(JNIEnv *, jclass, jint seconds) {
    return control_timeout(seconds);
}

// The pager owns a native-order direct buffer. Only the frame prefix is
// consumed by Java, while the rest is opaque gesture and animation state.
static_assert(sizeof(float) == 4 && sizeof(int) == 4, "32-bit view words");
static_assert(offsetof(struct control_pager, visible) == 12 &&
               offsetof(struct control_pager, tracking) == 24, "pager frame");
static_assert(sizeof(struct zero_layout) == 58 * 4, "zero page layout");

static struct control_pager *pager(JNIEnv *env, jobject buffer) {
    if (!buffer || (*env)->GetDirectBufferCapacity(env, buffer) != (jlong)sizeof(struct control_pager))
        return nullptr;
    void *ptr = (*env)->GetDirectBufferAddress(env, buffer);
    return (uintptr_t)ptr % alignof(struct control_pager) ? nullptr : ptr;
}

JNIEXPORT jint JNICALL API(pagerBytes)(JNIEnv *, jclass) {
    return sizeof(struct control_pager);
}

JNIEXPORT void JNICALL API(pagerInit)(JNIEnv *env, jclass, jobject buffer, jint width, jint height,
                                     jint slop, jfloat density) {
    struct control_pager *p = pager(env, buffer);
    if (p) control_pager_init(p, width, height, slop, density);
}

JNIEXPORT jint JNICALL API(pagerStep)(JNIEnv *env, jclass, jobject buffer, jint event, jfloat x,
                                     jfloat y, jint value, jboolean reduced) {
    struct control_pager *p = pager(env, buffer);
    return p ? control_pager_step(p, event, x, y, value, reduced) : 0;
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_ZeroPage_measure(
        JNIEnv *env, jclass, jobject buffer, jint width, jint fallback, jint height,
        jint pitch, jint row, jint icon, jint inset, jint smallest_dp, jint width_dp,
        jint columns, jboolean landscape, jfloat density) {
    if (!buffer || (*env)->GetDirectBufferCapacity(env, buffer) != (jlong)sizeof(struct zero_layout))
        return;
    void *out = (*env)->GetDirectBufferAddress(env, buffer);
    if (!out) return;
    struct zero_screen s = {width, fallback, height, pitch, row, icon, inset,
                            smallest_dp, width_dp, columns, landscape, density};
    struct zero_layout layout = zero_layout(s);
    memcpy(out, &layout, sizeof layout);
}
