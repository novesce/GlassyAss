// SPDX-License-Identifier: GPL-3.0-only
#include <jni.h>
#include "look.h"

#define LOOK(method) Java_org_glassyass_launcher_Look_##method
#define UNUSED [[maybe_unused]] jclass cls
static bool valid(JNIEnv *env,jintArray a) {
    return a && (*env)->GetArrayLength(env,a)==LK_COUNT;
}
JNIEXPORT void JNICALL LOOK(change)(JNIEnv *env,UNUSED,jintArray a,jint op,jint area,jint key,jint value) {
    if(!valid(env,a)) return;
    LookValues v;
    if(op!=LK_PRESET) (*env)->GetIntArrayRegion(env,a,0,LK_COUNT,v);
    if(look_edit(v,op,area,key,value)) (*env)->SetIntArrayRegion(env,a,0,LK_COUNT,v);
}
JNIEXPORT jint JNICALL LOOK(contrast)(JNIEnv *env,UNUSED,jintArray a,jint key,jint fallback) {
    if(!valid(env,a)) return fallback;
    LookValues v;
    (*env)->GetIntArrayRegion(env,a,0,key<0?LK_COUNT:LK_OFFSET,v);
    return look_contrast(v,key,fallback);
}
// One crossing to prepare a whole page of thumbnails. No Java calls from the
// model or stored references to the mutable editor draft.
JNIEXPORT void JNICALL LOOK(variants)(JNIEnv *env,UNUSED,jintArray a,jint op,jint area,jobjectArray out) {
    if(!valid(env,a) || !out || (unsigned)area>=LK_AREAS) return;
    int count=op==LK_STYLE_SAMPLE?LK_PRESETS:op==LK_FINISH?LK_CLAY+1:op==LK_TEXTURE_SAMPLE?LK_IMAGE:0;
    if(count!=(*env)->GetArrayLength(env,out)) return;
    LookValues src,row;
    (*env)->GetIntArrayRegion(env,a,0,LK_COUNT,src);
    for(int i=0;i<count;i++) {
        jintArray dest=(*env)->GetObjectArrayElement(env,out,i);
        if(!valid(env,dest)) return;
        __builtin_memcpy(row,src,sizeof row);
        look_edit(row,op,area,0,i);
        (*env)->SetIntArrayRegion(env,dest,0,LK_COUNT,row);
        (*env)->DeleteLocalRef(env,dest);
    }
}
JNIEXPORT jboolean JNICALL LOOK(decode)(JNIEnv *env,UNUSED,jintArray a,jstring input) {
    if(!valid(env,a) || !input) return JNI_FALSE;
    jsize length=(*env)->GetStringLength(env,input);
    if(length>LK_LIMIT || length<3+2*LK_COUNT) return JNI_FALSE;
    jchar chars[LK_LIMIT];
    char ascii[LK_LIMIT];
    (*env)->GetStringRegion(env,input,0,length,chars);
    for(int i=0;i<length;i++) {
        if(chars[i]>127) return JNI_FALSE;
        ascii[i]=(char)chars[i];
    }
    LookValues v;
    if(!look_decode(v,ascii,length)) return JNI_FALSE;
    (*env)->SetIntArrayRegion(env,a,0,LK_COUNT,v);
    return JNI_TRUE;
}
JNIEXPORT jstring JNICALL LOOK(serialize)(JNIEnv *env,UNUSED,jintArray a) {
    if(!valid(env,a)) return NULL;
    LookValues v;
    char code[LK_CAPACITY];
    (*env)->GetIntArrayRegion(env,a,0,LK_COUNT,v);
    look_encode(v,code);
    return (*env)->NewStringUTF(env,code);
}

// The cursor points to the next redo slot. Swap the live draft with one
// snapshot on undo/redo. A new edit truncates redo, no memmove or per-edit GC.
JNIEXPORT jint JNICALL LOOK(history)(JNIEnv *env,UNUSED,jintArray a,jintArray slots,jint state,jint direction) {
    unsigned next=(unsigned)state>>16,redo=state>>8&255,undo=state&255;
    if(!valid(env,a) || !slots || (*env)->GetArrayLength(env,slots)!=LK_STEPS*LK_COUNT ||
       next>=LK_STEPS || undo+redo>LK_STEPS) return state;
    LookValues live,previous;
    (*env)->GetIntArrayRegion(env,a,0,LK_COUNT,live);
    if(direction<0) {
        if(!undo) return state;
        next=next ? next-1 : LK_STEPS-1;
        undo--; redo++;
    } else if(direction>0) {
        if(!redo) return state;
        redo--; undo++;
    } else {
        if(undo<LK_STEPS) undo++;
        redo=0;
    }
    int pos=next*LK_COUNT;
    if(direction) {
        (*env)->GetIntArrayRegion(env,slots,pos,LK_COUNT,previous);
        (*env)->SetIntArrayRegion(env,a,0,LK_COUNT,previous);
    }
    (*env)->SetIntArrayRegion(env,slots,pos,LK_COUNT,live);
    if(direction>=0) next=(next+1)%LK_STEPS;
    return (jint)(next<<16|redo<<8|undo);
}
