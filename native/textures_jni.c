// SPDX-License-Identifier: GPL-3.0-only
#include <jni.h>
#include "textures.h"

JNIEXPORT jintArray JNICALL Java_org_glassyass_launcher_Textures_tile(
        JNIEnv *env, jclass, jint pattern, jint side) {
    struct texture_size size=texture_size(pattern,side);
    if (!size.width) return nullptr;
    jintArray out=(*env)->NewIntArray(env,size.width*size.height);
    if (!out) return nullptr;
    jint *pixels=(*env)->GetPrimitiveArrayCritical(env,out,nullptr);
    if (!pixels) return nullptr;
    if (pattern > 0) texture_rect(pattern,size.width,size.height,pixels);
    else texture_metal_rows(size.width,size.height,pixels);
    (*env)->ReleasePrimitiveArrayCritical(env,out,pixels,0);
    return out;
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_Textures_sampleSize(
        JNIEnv *, jclass, jint width, jint height) {
    return texture_sample_size(width, height);
}
