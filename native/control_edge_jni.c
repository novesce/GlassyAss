// SPDX-License-Identifier: GPL-3.0-only
#include "control_edge.h"
#include <jni.h>
#include <string.h>
#define API(f) Java_org_glassyass_launcher_ControlPosition_##f

JNIEXPORT jint JNICALL API(bounds)(JNIEnv *env, jclass, jintArray out, jint w, jint h,
        jint side, jint thickness, jint length, jint offset, jint dp, jint alpha, jint overlayDepth) {
    jint box[EDGE_SIZE];
    cc_edge(box, w, h, side, thickness, length, offset, dp);
    if (overlayDepth > 0) cc_limit_overlay(box, side, overlayDepth);
    (*env)->SetIntArrayRegion(env, out, 0, EDGE_SIZE, box);
    return cc_alpha(alpha);
}

JNIEXPORT jint JNICALL API(direction)(JNIEnv *, jclass, jint side, jfloat dx, jfloat dy, jint slop) {
    return cc_direction(side, dx, dy, slop);
}

JNIEXPORT jfloatArray JNICALL API(diagrams)(JNIEnv *env, jclass, jfloat density) {
    struct cc_diagrams plan = cc_diagrams(density);
    jfloat values[32];
    static_assert(sizeof values == sizeof plan);
    memcpy(values,&plan,sizeof plan);
    jfloatArray out = (*env)->NewFloatArray(env,32);
    if (out) (*env)->SetFloatArrayRegion(env,out,0,32,values);
    return out;
}
