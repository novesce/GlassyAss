// SPDX-License-Identifier: GPL-3.0-only
#include "control_edge.h"
#include <jni.h>
#define API(f) Java_org_glassyass_launcher_ControlPosition_##f

JNIEXPORT jint JNICALL API(bounds)(JNIEnv *env, jclass cls, jintArray out, jint w, jint h,
        jint side, jint thickness, jint length, jint offset, jint dp, jint alpha, jint overlayDepth) {
    (void)cls;
    jint box[EDGE_SIZE];
    cc_edge(box, w, h, side, thickness, length, offset, dp);
    if (overlayDepth > 0) cc_limit_overlay(box, side, overlayDepth);
    (*env)->SetIntArrayRegion(env, out, 0, EDGE_SIZE, box);
    return cc_alpha(alpha);
}

JNIEXPORT jint JNICALL API(direction)(JNIEnv *env, jclass cls, jint side, jfloat dx, jfloat dy, jint slop) {
    (void)env;
    (void)cls;
    return cc_direction(side, dx, dy, slop);
}
