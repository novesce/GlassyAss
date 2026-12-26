// SPDX-License-Identifier: GPL-3.0-only
#include <jni.h>
#include "textures.h"

JNIEXPORT jintArray JNICALL Java_org_glassyass_launcher_Textures_tile(
        JNIEnv *env, jclass, jint pattern, jint side) {
    // Pattern zero is the variable-size brushed metal overlay.
    if ((unsigned)pattern > 13 || (pattern ? side != texture_period(pattern) : side < 3 || side > 96)) return nullptr;
    jintArray out=(*env)->NewIntArray(env,side*side);
    if (!out) return nullptr;
    jint *pixels=(*env)->GetPrimitiveArrayCritical(env,out,nullptr);
    if (!pixels) return nullptr;
    if (pattern) texture_region(pattern,side,pixels);
    else texture_metal(side,pixels);
    (*env)->ReleasePrimitiveArrayCritical(env,out,pixels,0);
    return out;
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_Textures_sampleSize(
        JNIEnv *, jclass, jint width, jint height) {
    return texture_sample_size(width, height);
}
