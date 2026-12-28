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
JNIEXPORT void JNICALL LOOK(mixInto)(JNIEnv *env,UNUSED,jintArray a,jintArray source,jint mask) {
    if(!valid(env,a) || !valid(env,source)) return;
    LookValues v,src;
    (*env)->GetIntArrayRegion(env,a,0,LK_COUNT,v);
    (*env)->GetIntArrayRegion(env,source,0,LK_COUNT,src);
    look_mix(v,src,mask);
    (*env)->SetIntArrayRegion(env,a,0,LK_COUNT,v);
}
JNIEXPORT void JNICALL LOOK(copyFinish)(JNIEnv *env,UNUSED,jintArray a,jint from,jint mask) {
    if (!valid(env,a) || (unsigned)from>=LK_AREAS) return;
    LookValues v;
    (*env)->GetIntArrayRegion(env,a,LK_OFFSET,LK_COUNT-LK_OFFSET,v+LK_OFFSET);
    for (int to=LK_AREAS-1;to>=0;--to)
        if (mask & (1<<to)) look_copy_surface(v,from,to);
    (*env)->SetIntArrayRegion(env,a,LK_OFFSET,LK_COUNT-LK_OFFSET,v+LK_OFFSET);
}
JNIEXPORT void JNICALL LOOK(recipe)(JNIEnv *env,UNUSED,jintArray a,jint area,jint index) {
    if (!valid(env,a)) return;
    LookValues v;
    (*env)->GetIntArrayRegion(env,a,LK_OFFSET,LK_COUNT-LK_OFFSET,v+LK_OFFSET);
    if (look_recipe(v,area,index)) {
        int start=port_look_record_start(area);
        (*env)->SetIntArrayRegion(env,a,start,LK_STRIDE,v+start);
    }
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
    char ascii[LK_LIMIT];
    const jchar *chars=(*env)->GetStringCritical(env,input,NULL);
    if(!chars) return false;
    int i=0;
    for(;i<length && chars[i]<=127;i++) ascii[i]=(char)chars[i];
    (*env)->ReleaseStringCritical(env,input,chars);
    return i==length && look_decode(v,ascii,length);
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

// Allocate only on first use or when a larger record no longer fits.
// A 128-word ring fits all forty single-field edits, including the tags.
static jintArray record(JNIEnv *env, jintArray slots, int cursor, struct look_span span, const jint *old) {
    int words = slots ? (*env)->GetArrayLength(env,slots) : 0;
    if (words) {
        jint *log = (*env)->GetPrimitiveArrayCritical(env,slots,NULL);
        if (!log) return NULL;
        bool stored = look_log_mark(log,words,cursor,span,old);
        (*env)->ReleasePrimitiveArrayCritical(env,slots,log,0);
        if (stored) return slots;
    }
    if (words >= LK_LOG_MAX) return NULL;
    int capacity = words ? words * 2 : 128;
    while (capacity < words + span.count + 4) capacity *= 2;
    if (capacity > LK_LOG_MAX) capacity = LK_LOG_MAX;
    jintArray grown = (*env)->NewIntArray(env,capacity);
    if (!grown) return NULL;
    jint *log = (*env)->GetPrimitiveArrayCritical(env,grown,NULL);
    if (!log) return NULL;
    if (words) {
        jint *prev = (*env)->GetPrimitiveArrayCritical(env,slots,NULL);
        if (!prev) {
            (*env)->ReleasePrimitiveArrayCritical(env,grown,log,JNI_ABORT);
            return NULL;
        }
        look_log_grow(log,prev,words);
        (*env)->ReleasePrimitiveArrayCritical(env,slots,prev,JNI_ABORT);
    }
    bool stored = look_log_mark(log,capacity,cursor,span,old);
    (*env)->ReleasePrimitiveArrayCritical(env,grown,log,0);
    return stored ? grown : NULL;
}

// A single crossing includes the edit, undo storage, preview routing,
// dirty state and control visibility. A drag never touches the ring again.
JNIEXPORT jintArray JNICALL Java_org_glassyass_launcher_Customize_applyDraft(JNIEnv *env,UNUSED,
        jintArray draft,jintArray base,jintArray slots,jintArray session,jint page,jint area,jint slot,
        jint op,jint key,jint value,jboolean continuing,jboolean remember,jintArray replacement) {
    enum { WORDS=6+LK_RECENT };
    static_assert(sizeof(struct look_editor)==WORDS*sizeof(jint));
    if(!valid(env,draft) || !valid(env,base) || !session || (*env)->GetArrayLength(env,session)!=WORDS ||
       (unsigned)area>=LK_AREAS || (unsigned)slot>1) return slots;
    jint data[WORDS];
    struct look_editor editor;
    (*env)->GetIntArrayRegion(env,session,0,WORDS,data);
    __builtin_memcpy(&editor,data,sizeof editor);
    struct look_action action={page,area,slot,op,key,value,remember};
    LookValues live,scratch;
    (*env)->GetIntArrayRegion(env,draft,0,LK_COUNT,live);
    struct look_span write={};
    if(op==LK_UNDO || op==LK_REDO) {
        struct look_step step=look_history(editor.cursor,port_look_history_direction(op==LK_REDO));
        if(step.index>=0 && slots) {
            int words=(*env)->GetArrayLength(env,slots);
            jint *log=(*env)->GetPrimitiveArrayCritical(env,slots,NULL);
            if(!log) return slots;
            bool ok=look_log_swap(log,words,op==LK_REDO,live);
            (*env)->ReleasePrimitiveArrayCritical(env,slots,log,0);
            if(!ok) return slots;
            editor.cursor=step.cursor;
            write=(struct look_span){0,LK_COUNT};
        }
    } else if(port_custom_changes_draft(op)) {
        if(op==LK_REPLACE) {
            if(!valid(env,replacement)) return slots;
            (*env)->GetIntArrayRegion(env,replacement,0,LK_COUNT,scratch);
        }
        // A drag still publishes its changed field on every callback. Resolve
        // the span before editing, while a linked record is still linked.
        write=look_span(live,action,false);
        if(!look_apply(&editor,live,action,op==LK_REPLACE ? scratch : NULL)) return slots;
        if(!continuing && write.count) {
            (*env)->GetIntArrayRegion(env,draft,write.first,write.count,scratch);
            jintArray next=record(env,slots,editor.cursor,write,scratch);
            if(!next) return slots;
            slots=next;
            editor.cursor=look_history(editor.cursor,0).cursor;
        }
    }
    (*env)->GetIntArrayRegion(env,base,0,LK_COUNT,scratch);
    look_plan(&editor,live,scratch,action);
    if(write.count) (*env)->SetIntArrayRegion(env,draft,write.first,write.count,live+write.first);
    __builtin_memcpy(data,&editor,sizeof editor);
    (*env)->SetIntArrayRegion(env,session,0,WORDS,data);
    return slots;
}
