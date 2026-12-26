// SPDX-License-Identifier: GPL-3.0-only
#include "ported.h"
#include <jni.h>
#include <string.h>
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
static int variants(JNIEnv *env,jintArray a,jint op,jint area,jobjectArray out) {
    if(!valid(env,a) || !out || (unsigned)area>=LK_AREAS) return -1;
    int count=op==LK_STYLE_SAMPLE?LK_PRESETS:op==LK_FINISH?LK_CLAY+1:op==LK_TEXTURE_SAMPLE?LK_IMAGE:0;
    if(count!=(*env)->GetArrayLength(env,out)) return -1;
    int selected=-1;
    LookValues src,row;
    (*env)->GetIntArrayRegion(env,a,0,LK_COUNT,src);
    for(int i=0;port_look_more_variants(i,count);i++) {
        jintArray dest=(*env)->GetObjectArrayElement(env,out,i);
        if(!valid(env,dest)) return -1;
        __builtin_memcpy(row,src,sizeof row);
        look_edit(row,op,area,0,i);
        if(op==LK_STYLE_SAMPLE && !memcmp(row,src,sizeof row)) selected=i;
        (*env)->SetIntArrayRegion(env,dest,0,LK_COUNT,row);
        (*env)->DeleteLocalRef(env,dest);
    }
    return selected;
}
JNIEXPORT void JNICALL LOOK(variants)(JNIEnv *env,UNUSED,jintArray a,jint op,jint area,jobjectArray out) {
    variants(env,a,op,area,out);
}
static bool decode(JNIEnv *env,jstring input,int32_t *v) {
    if(!input) return false;
    jsize length=(*env)->GetStringLength(env,input);
    if(length>LK_LIMIT || length<3+2*LK_COUNT) return JNI_FALSE;
    jchar chars[LK_LIMIT];
    char ascii[LK_LIMIT];
    (*env)->GetStringRegion(env,input,0,length,chars);
    for(int i=0;i<length;i++) {
        if(chars[i]>127) return JNI_FALSE;
        ascii[i]=(char)chars[i];
    }
    return look_decode(v,ascii,length);
}
JNIEXPORT jboolean JNICALL LOOK(decode)(JNIEnv *env,UNUSED,jintArray a,jstring input) {
    LookValues v;
    if(!valid(env,a) || !decode(env,input,v)) return JNI_FALSE;
    (*env)->SetIntArrayRegion(env,a,0,LK_COUNT,v);
    return JNI_TRUE;
}

// The Looks page needs seven samples and up to eight saved drafts. Keep
// holes in place so Replace and Delete always use the original preference ID.
JNIEXPORT jint JNICALL LOOK(gallery)(JNIEnv *env,UNUSED,jintArray a,jobjectArray styles,
        jobjectArray codes,jobjectArray saved) {
    int selected=variants(env,a,LK_STYLE_SAMPLE,LK_ALL,styles);
    if((*env)->ExceptionCheck(env) || !codes || !saved ||
       (*env)->GetArrayLength(env,codes)!=8 || (*env)->GetArrayLength(env,saved)!=8) return selected;
    LookValues v;
    for(int i=0;i<8;i++) {
        jstring code=(*env)->GetObjectArrayElement(env,codes,i);
        if((*env)->ExceptionCheck(env)) break;
        if(!code) continue;
        bool ok=decode(env,code,v);
        (*env)->DeleteLocalRef(env,code);
        if(!ok) continue;
        jintArray row=(*env)->NewIntArray(env,LK_COUNT);
        if(!row) break;
        (*env)->SetIntArrayRegion(env,row,0,LK_COUNT,v);
        (*env)->SetObjectArrayElement(env,saved,i,row);
        (*env)->DeleteLocalRef(env,row);
        if((*env)->ExceptionCheck(env)) break;
    }
    return selected;
}
JNIEXPORT jstring JNICALL LOOK(serialize)(JNIEnv *env,UNUSED,jintArray a) {
    if(!valid(env,a)) return NULL;
    LookValues v;
    char code[LK_CAPACITY];
    (*env)->GetIntArrayRegion(env,a,0,LK_COUNT,v);
    look_encode(v,code);
    return (*env)->NewStringUTF(env,code);
}

// Swap just one snapshot, including at ring wrap. No pinning or copying the
// full 40-entry history for an edit, and no native allocation tied to a View.
static bool valid_slots(JNIEnv *env,jintArray slots) {
    return slots && (*env)->GetArrayLength(env,slots)==LK_STEPS*LK_COUNT;
}
static int swap_slot(JNIEnv *env,jintArray slots,int cursor,int direction,int32_t *live) {
    struct look_step step=look_history(cursor,direction);
    if(step.index<0) return cursor;
    int pos=step.index*LK_COUNT;
    LookValues previous;
    if(pos+LK_COUNT>(*env)->GetArrayLength(env,slots)) return cursor;
    if(direction) (*env)->GetIntArrayRegion(env,slots,pos,LK_COUNT,previous);
    (*env)->SetIntArrayRegion(env,slots,pos,LK_COUNT,live);
    if(direction) __builtin_memcpy(live,previous,sizeof previous);
    return step.cursor;
}
JNIEXPORT jint JNICALL LOOK(history)(JNIEnv *env,UNUSED,jintArray a,jintArray slots,jint state,jint direction) {
    if(!valid(env,a) || !valid_slots(env,slots)) return state;
    LookValues live;
    (*env)->GetIntArrayRegion(env,a,0,LK_COUNT,live);
    int cursor=swap_slot(env,slots,state,direction,live);
    if(direction && cursor!=state) (*env)->SetIntArrayRegion(env,a,0,LK_COUNT,live);
    return cursor;
}

// A single crossing includes the edit, history mark, preview routing, dirty
// state and control visibility. Java keeps the draft available to the renderer.
JNIEXPORT void JNICALL Java_org_glassyass_launcher_Customize_applyDraft(JNIEnv *env,UNUSED,
        jintArray draft,jintArray base,jintArray slots,jintArray session,jint page,jint area,jint slot,
        jint op,jint key,jint value,jboolean continuing,jboolean remember,jintArray replacement) {
    enum { WORDS=6+LK_RECENT };
    static_assert(sizeof(struct look_editor)==WORDS*sizeof(jint));
    if(!valid(env,draft) || !valid(env,base) || !session || (*env)->GetArrayLength(env,session)!=WORDS ||
       (unsigned)area>=LK_AREAS || (unsigned)slot>1 || (port_custom_changes_draft(op) && !slots)) return;
    jint data[WORDS];
    struct look_editor editor;
    (*env)->GetIntArrayRegion(env,session,0,WORDS,data);
    __builtin_memcpy(&editor,data,sizeof editor);
    struct look_action action={page,area,slot,op,key,value,remember};
    LookValues live,before,source;
    (*env)->GetIntArrayRegion(env,draft,0,LK_COUNT,live);
    (*env)->GetIntArrayRegion(env,base,0,LK_COUNT,before);
    if(op==LK_UNDO || op==LK_REDO) {
        editor.cursor=swap_slot(env,slots,editor.cursor,port_look_history_direction(op==LK_REDO),live);
    } else if(port_custom_changes_draft(op)) {
        if(op==LK_REPLACE) {
            if(!valid(env,replacement)) return;
            (*env)->GetIntArrayRegion(env,replacement,0,LK_COUNT,source);
        }
        LookValues old;
        if(!continuing) __builtin_memcpy(old,live,sizeof old);
        if(!look_apply(&editor,live,action,op==LK_REPLACE ? source : NULL)) return;
        if(!continuing) editor.cursor=swap_slot(env,slots,editor.cursor,0,old);
    }
    look_plan(&editor,live,before,action);
    if(port_custom_changes_draft(op)) (*env)->SetIntArrayRegion(env,draft,0,LK_COUNT,live);
    __builtin_memcpy(data,&editor,sizeof editor);
    (*env)->SetIntArrayRegion(env,session,0,WORDS,data);
}
