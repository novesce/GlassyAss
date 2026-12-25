// SPDX-License-Identifier: GPL-3.0-only
#include <jni.h>
#include "textures.h"

JNIEXPORT jintArray JNICALL Java_org_glassyass_launcher_Textures_tile(JNIEnv *env, jclass cls, jint pattern) {
    if (pattern<1 || pattern>13) return NULL;
    jintArray out=(*env)->NewIntArray(env,64*64);
    if (!out) return NULL;
    jint *pixels=(*env)->GetIntArrayElements(env,out,NULL);
    if (!pixels) return NULL;
    texture_tile(pattern,pixels);
    (*env)->ReleaseIntArrayElements(env,out,pixels,0);
    return out;
}
