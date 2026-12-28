// SPDX-License-Identifier: GPL-3.0-only
#include "control_edge.h"
#include <jni.h>
#include <string.h>
#define API(f) Java_org_glassyass_launcher_ControlPosition_##f

JNIEXPORT jint JNICALL API(bounds)(JNIEnv *env, jclass, jintArray out, jint left, jint top, jint w, jint h,
        jint side, jint thickness, jint length, jint offset, jint dp, jint alpha, jint overlayDepth) {
    jint box[EDGE_SIZE];
    int alphas = cc_edge_frame(box,left,top,w,h,side,thickness,length,offset,dp,alpha,overlayDepth);
    (*env)->SetIntArrayRegion(env, out, 0, EDGE_SIZE, box);
    return alphas;
}

JNIEXPORT jintArray JNICALL API(channels)(JNIEnv *env, jclass, jint color) {
    jint values[6];
    cc_color_channels(values,color);
    jintArray out = (*env)->NewIntArray(env,6);
    if (out) (*env)->SetIntArrayRegion(env,out,0,6,values);
    return out;
}

JNIEXPORT jint JNICALL API(direction)(JNIEnv *, jclass, jint side, jfloat dx, jfloat dy, jint slop) {
    return cc_direction(side, dx, dy, slop);
}

JNIEXPORT jintArray JNICALL API(diagrams)(JNIEnv *env, jclass, jfloat density, jboolean dark) {
    jint values[CC_DIAGRAM_WORDS];
    cc_diagram_words(values,density,dark);
    jintArray out = (*env)->NewIntArray(env,CC_DIAGRAM_WORDS);
    if (out) (*env)->SetIntArrayRegion(env,out,0,CC_DIAGRAM_WORDS,values);
    return out;
}
