// SPDX-License-Identifier: GPL-3.0-only
#include <jni.h>
#include "material.h"

JNIEXPORT void JNICALL Java_org_glassyass_launcher_Coating_compile(
        JNIEnv *env,[[maybe_unused]] jclass cls,jintArray settings,jint area,jfloat density,
        jintArray colors,jfloatArray dims) {
    if(!settings || !colors || !dims || (unsigned)area>=LK_AREAS ||
       (*env)->GetArrayLength(env,settings)!=LK_COUNT ||
       (*env)->GetArrayLength(env,colors)!=MAT_COUNT ||
       (*env)->GetArrayLength(env,dims)!=MAT_FLOATS) return;
    // Read just the two possible records, never the complete theme per tile.
    int32_t p[LK_STRIDE];
    (*env)->GetIntArrayRegion(env,settings,LK_OFFSET+area*LK_STRIDE,LK_STRIDE,p);
    if(p[LK_MODE]<0) (*env)->GetIntArrayRegion(env,settings,LK_OFFSET,LK_STRIDE,p);
    Material plan;
    if(!material_compile(p,density,&plan)) return;
    (*env)->SetIntArrayRegion(env,colors,0,MAT_COUNT,plan.color);
    (*env)->SetFloatArrayRegion(env,dims,0,MAT_FLOATS,plan.dim);
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_Surface_planColors(
        JNIEnv *env,[[maybe_unused]] jclass cls,jintArray result,jboolean night,
        jboolean light,jint fill) {
    if (!result || (*env)->GetArrayLength(env,result)!=HOME_COLORS) return;
    jint colors[HOME_COLORS];
    home_colors(colors,night,light,fill<0?0:(unsigned)fill);
    (*env)->SetIntArrayRegion(env,result,0,HOME_COLORS,colors);
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_Surface_planInk(
        JNIEnv *env, jclass, jintArray result, jintArray base, jintArray look,
        jboolean night, jboolean light, jboolean lens, jboolean launcher, jboolean reduced,
        jint mode, jint palette, jint fill, jint accent, jfloat density) {
    if (!result || (*env)->GetArrayLength(env, result) != INK_COUNT ||
        !base || (*env)->GetArrayLength(env, base) != HOME_COLORS ||
        !look || (*env)->GetArrayLength(env, look) != LK_COUNT) return;
    jint colors[HOME_COLORS], out[INK_COUNT];
    LookValues v;
    (*env)->GetIntArrayRegion(env, base, 0, HOME_COLORS, colors);
    (*env)->GetIntArrayRegion(env, look, 0, LK_COUNT, v);
    home_ink(out, colors, v, (struct home_theme){
        .night=night, .light=light, .lens=lens, .launcher=launcher, .reduced=reduced,
        .render_mode=mode, .palette=palette, .fill=fill, .accent=accent, .density=density
    });
    (*env)->SetIntArrayRegion(env, result, 0, INK_COUNT, out);
}
