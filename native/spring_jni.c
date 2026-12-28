// SPDX-License-Identifier: GPL-3.0-only
#include "scroll_motion.h"
#include <jni.h>

#define MOTION(name) Java_org_glassyass_launcher_SpringMotion_##name

// One record per active view. Neither the view nor its clock crosses JNI.
JNIEXPORT jboolean JNICALL MOTION(step)(JNIEnv *env, jclass, jdoubleArray state, jint preset,
                                         jlong now, jlong last) {
    if (!state || (*env)->GetArrayLength(env,state)!=3) return false;
    double v[3];
    (*env)->GetDoubleArrayRegion(env,state,0,3,v);
    ios_spring s={v[0],v[1],v[2]};
    ios_spring_params p=preset==1 ? SPRING_SHEET : preset==2 ? SPRING_BOUNCY : SPRING_CRISP;
    bool moving=ios_spring_step(&s,p,ios_spring_delta_ns(now,last));
    (*env)->SetDoubleArrayRegion(env,state,0,2,(double[]){s.position,s.velocity});
    return moving;
}

JNIEXPORT jboolean JNICALL MOTION(scroll)(JNIEnv *env, jclass, jdoubleArray state, jint action,
        jint input, jint extent, jint limit, jboolean elastic, jlong now, jlong last) {
    if (!state || (*env)->GetArrayLength(env,state)!=4 || extent<=0 || limit<0) return false;
    double v[4];
    (*env)->GetDoubleArrayRegion(env,state,0,4,v);
    scroll_motion m={{v[0],v[1],v[2]},(int)v[3]};
    bool moving=scroll_update(&m,action,input,ios_spring_delta_ns(now,last),extent,limit,elastic);
    (*env)->SetDoubleArrayRegion(env,state,0,4,(double[]){
        m.axis.position,m.axis.velocity,m.axis.target,m.phase});
    return moving;
}

// One immutable table for Android timelines that already have a timebase
// (folder tiles, tabs and dialogs). No JNI call per tile per frame.
JNIEXPORT void JNICALL MOTION(curve)(JNIEnv *env,jclass,jfloatArray samples) {
    if (!samples || (*env)->GetArrayLength(env,samples)!=129) return;
    float values[129];
    for (int i=0;i<=128;i++) values[i]=ios_spring_progress(i/128.);
    (*env)->SetFloatArrayRegion(env,samples,0,129,values);
}
