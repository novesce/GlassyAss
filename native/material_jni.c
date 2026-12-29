// SPDX-License-Identifier: GPL-3.0-only
#include <jni.h>
#include "material.h"
#include "ported.h"

JNIEXPORT void JNICALL Java_org_glassyass_launcher_Coating_iconMatrix(
        JNIEnv *env, jclass, jfloatArray out, jint mode, jint tint) {
    if (!out || (*env)->GetArrayLength(env,out) != 20) return;
    float matrix[20];
    material_filter(matrix,mode,tint);
    (*env)->SetFloatArrayRegion(env,out,0,20,matrix);
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_Coating_compile(
        JNIEnv *env,[[maybe_unused]] jclass cls,jintArray settings,jint area,jfloat density,
        jintArray colors,jfloatArray dims) {
    if(!settings || !colors || !dims || (unsigned)area>=LK_AREAS ||
       (*env)->GetArrayLength(env,settings)!=LK_COUNT ||
       (*env)->GetArrayLength(env,colors)!=MAT_COUNT ||
       (*env)->GetArrayLength(env,dims)<MAT_FLOATS) return;
    // Read just the two possible records, never the complete theme per tile.
    int32_t p[LK_STRIDE];
    (*env)->GetIntArrayRegion(env,settings,LK_OFFSET+area*LK_STRIDE,LK_STRIDE,p);
    if(p[LK_MODE]<0) (*env)->GetIntArrayRegion(env,settings,LK_OFFSET,LK_STRIDE,p);
    Material plan;
    if(!material_compile(p,density,&plan)) return;
    material_canvas(plan.color);
    (*env)->SetIntArrayRegion(env,colors,0,MAT_COUNT,plan.color);
    (*env)->SetFloatArrayRegion(env,dims,0,MAT_FLOATS,plan.dim);
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_Coating_layoutGradient(
        JNIEnv *env, jclass, jfloatArray dim, jint mode, jfloat w, jfloat h,
        jfloat x, jfloat y, jfloat step) {
    int n = mode == LK_CLAY && step != 0 ? MAT_GEOMETRY : MAT_BEVEL_WIDTH;
    if (!dim || (*env)->GetArrayLength(env, dim) < MAT_FLOATS + n) return;
    jfloat geometry[MAT_GEOMETRY] = {};
    material_geometry(geometry, mode, w, h, x, y, step);
    (*env)->SetFloatArrayRegion(env, dim, MAT_FLOATS, n, geometry);
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_Coating_compileSamples(
        JNIEnv *env, jclass, jintArray input, jint area, jboolean textures, jobjectArray styles,
        jobjectArray saved, jfloat density, jint sky, jobjectArray colors, jobjectArray dims) {
    int n = input ? MAT_FINISHES + port_coating_texture_count(textures) : MAT_GALLERY;
    if (!colors || !dims || (unsigned)area >= LK_AREAS ||
        (*env)->GetArrayLength(env,colors) < n || (*env)->GetArrayLength(env,dims) < n) return;
    // All three sizes are bounded by the fixed gallery and finish tables.
    jint src[input ? LK_COUNT : MAT_GALLERY * MAT_PREFIX];
    if (input) {
        if ((*env)->GetArrayLength(env,input) != LK_COUNT) return;
        (*env)->GetIntArrayRegion(env,input,0,LK_COUNT,src);
    } else {
        if (!styles || !saved || (*env)->GetArrayLength(env,styles) != LK_PRESETS ||
            (*env)->GetArrayLength(env,saved) != MAT_GALLERY - LK_PRESETS) return;
        for (int i=0; i<n; ++i) {
            bool preset = port_coating_is_preset(i,LK_PRESETS);
            jintArray row = (*env)->GetObjectArrayElement(env,preset ? styles : saved,
                                                          preset ? i : port_coating_saved_index(i,LK_PRESETS));
            jint *dst = src + port_coating_gallery_offset(i,MAT_PREFIX);
            if (!row) { dst[LK_SIZE]=0; continue; }
            if ((*env)->GetArrayLength(env,row) < MAT_PREFIX) return;
            (*env)->GetIntArrayRegion(env,row,0,MAT_PREFIX,dst);
            (*env)->DeleteLocalRef(env,row);
        }
    }
    jint plans[port_coating_page_words(n)];
    jfloat geometry[port_coating_page_floats(n)];
    material_samples(src,area,n,density,sky,plans,geometry);
    // Texture variants share immutable dimensions. A gradient owns its
    // resize scratch, so those rows must stay independent.
    jfloatArray shared = nullptr;
    for (int i=0; i<n; ++i) {
        if (!input && !src[port_coating_gallery_offset(i,MAT_PREFIX)+LK_SIZE]) continue;
        jint *plan = plans + port_coating_plan_offset(i);
        jintArray row = (*env)->NewIntArray(env,MAT_SAMPLE_WORDS);
        if (!row) return;
        int size = material_dimensions(plan);
        jfloatArray dim = shared;
        if (!dim) {
            dim = (*env)->NewFloatArray(env,size);
            if (!dim) return;
            (*env)->SetFloatArrayRegion(env,dim,0,MAT_FLOATS,geometry + port_coating_dim_offset(i));
            if (n == MAT_SAMPLES && i == MAT_FINISHES && size == MAT_FLOATS) shared = dim;
        }
        material_canvas(plan);
        (*env)->SetIntArrayRegion(env,row,0,MAT_SAMPLE_WORDS,plan);
        (*env)->SetObjectArrayElement(env,colors,i,row);
        (*env)->SetObjectArrayElement(env,dims,i,dim);
        (*env)->DeleteLocalRef(env,row);
        if (!shared) (*env)->DeleteLocalRef(env,dim);
    }
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_Surface_planColors(
        JNIEnv *env,[[maybe_unused]] jclass cls,jintArray result,jboolean night,
        jboolean light,jint fill,jboolean system_lens) {
    if (!result || (*env)->GetArrayLength(env,result)!=HOME_COLORS) return;
    jint colors[HOME_COLORS];
    home_colors(colors,night,light,fill<0?0:(unsigned)fill,system_lens);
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
