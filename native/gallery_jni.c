// SPDX-License-Identifier: GPL-3.0-only
#include "gallery.h"
#include <jni.h>
#define MINI(name) Java_org_glassyass_launcher_Mini_##name

JNIEXPORT jint JNICALL MINI(photoMatches)(JNIEnv *env, jclass, jstring names, jintArray bounds,
                                          jint rows, jstring needle) {
    if (!names || !bounds || !needle || rows < 0 || rows > (*env)->GetArrayLength(env,bounds)/2)
        return -1;
    int units = (*env)->GetStringLength(env,names), length = (*env)->GetStringLength(env,needle);
    const jchar *text = (*env)->GetStringChars(env,names,nullptr);
    if (!text) return -1;
    const jchar *query = (*env)->GetStringChars(env,needle,nullptr);
    int count = -1;
    if (query) {
        jint *ends = (*env)->GetIntArrayElements(env,bounds,nullptr);
        if (ends) {
            count = gallery_match(text,units,ends,rows,query,length);
            (*env)->ReleaseIntArrayElements(env,bounds,ends,0);
        }
        (*env)->ReleaseStringChars(env,needle,query);
    }
    (*env)->ReleaseStringChars(env,names,text);
    return count;
}

JNIEXPORT jintArray JNICALL MINI(photoDecode)(JNIEnv *env, jclass, jint w, jint h, jint edge, jboolean legacy) {
    int result[2];
    if (!gallery_decode(w,h,edge,legacy,result)) return nullptr;
    jintArray out = (*env)->NewIntArray(env,2);
    if (out) (*env)->SetIntArrayRegion(env,out,0,2,result);
    return out;
}

JNIEXPORT jint JNICALL MINI(photoEvent)(JNIEnv *env, jclass, jfloatArray state, jint event,
                                         jfloat a, jfloat b, jfloat value, jint width, jint height) {
    if (!state || (*env)->GetArrayLength(env,state) != PHOTO_STATE) return 0;
    float s[PHOTO_STATE];
    (*env)->GetFloatArrayRegion(env,state,0,PHOTO_STATE,s);
    int move = gallery_event(s,event,a,b,value,width,height);
    (*env)->SetFloatArrayRegion(env,state,0,PHOTO_STATE,s);
    return move;
}
