// SPDX-License-Identifier: GPL-3.0-only
#include <jni.h>
#include "textures.h"

JNIEXPORT jintArray JNICALL Java_org_glassyass_launcher_Textures_tile(JNIEnv *env, jclass cls, jint pattern) {
    if (pattern<1 || pattern>13) return nullptr;
    jintArray out=(*env)->NewIntArray(env,64*64);
    if (!out) return nullptr;
    jint *pixels=(*env)->GetIntArrayElements(env,out,nullptr);
    if (!pixels) return nullptr;
    texture_tile(pattern,pixels);
    (*env)->ReleaseIntArrayElements(env,out,pixels,0);
    return out;
}
