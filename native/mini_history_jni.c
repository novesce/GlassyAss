// SPDX-License-Identifier: GPL-3.0-only
#include "mini_history.h"
#include <jni.h>
#include <string.h>

#define MINI(name) Java_org_glassyass_launcher_Mini_##name

static bool read_bytes(JNIEnv *env, jbyteArray array, void *out, jsize size) {
    if (!array || (*env)->GetArrayLength(env,array)!=size) return false;
    (*env)->GetByteArrayRegion(env,array,0,size,out);
    return !(*env)->ExceptionCheck(env);
}

static jbyteArray bytes(JNIEnv *env, const void *data, jsize size) {
    jbyteArray out=(*env)->NewByteArray(env,size);
    if (out) (*env)->SetByteArrayRegion(env,out,0,size,data);
    return out;
}

JNIEXPORT jbyteArray JNICALL MINI(historyBuffer)(JNIEnv *env, jclass, jobjectArray saved) {
    struct mini_history h={};
    int n=saved?(*env)->GetArrayLength(env,saved):0;
    for (int i=n>HISTORY_LIMIT?n-HISTORY_LIMIT:0; i<n; ++i) {
        jbyteArray item=(*env)->GetObjectArrayElement(env,saved,i);
        if ((*env)->ExceptionCheck(env)) return nullptr;
        struct calculator s;
        if (read_bytes(env,item,&s,sizeof s)) mini_record(&h,&s);
        (*env)->DeleteLocalRef(env,item);
        if ((*env)->ExceptionCheck(env)) return nullptr;
    }
    return bytes(env,&h,sizeof h);
}

// Update both TextViews from one key transition. Keep the Bundle frame separate
// so a visible Unicode minus never leaks into saved state or clipboard output.
static jstring readout(JNIEnv *env, const struct calculator *s, jobjectArray face) {
    char frame[HISTORY_FRAME];
    if (!mini_frame(s,frame)) return nullptr;
    if (face) {
        if ((*env)->GetArrayLength(env,face)!=2) return nullptr;
        jchar visible[HISTORY_FRAME];
        int split=mini_display(s,visible);
        if (split<0) return nullptr;
        jstring expr=(*env)->NewString(env,visible,split);
        if (!expr) return nullptr;
        jstring value=(*env)->NewString(env,visible+split+1,strlen(s->display));
        if (!value) return nullptr;
        (*env)->SetObjectArrayElement(env,face,0,expr);
        if ((*env)->ExceptionCheck(env)) return nullptr;
        (*env)->SetObjectArrayElement(env,face,1,value);
        if ((*env)->ExceptionCheck(env)) return nullptr;
    }
    return (*env)->NewStringUTF(env,frame);
}

JNIEXPORT jstring JNICALL MINI(calculate)(JNIEnv *env, jclass, jbyteArray state,
                                           jbyteArray history, jchar key, jobjectArray face) {
    struct calculator s;
    if (!read_bytes(env,state,&s,sizeof s) ||
        (key && !calculator_press(&s,mini_clear_key(&s,key)))) return nullptr;
    jstring out=readout(env,&s,face);
    if (!out || !key) return out;
    if (key=='=') {
        struct mini_history h;
        if (!read_bytes(env,history,&h,sizeof h)) return nullptr;
        if (mini_record(&h,&s)) (*env)->SetByteArrayRegion(env,history,0,sizeof h,(const jbyte *)&h);
    }
    (*env)->SetByteArrayRegion(env,state,0,sizeof s,(const jbyte *)&s);
    return out;
}

// Opening the dialog only needs the visible lines. Materialize snapshots for
// instance state, or copy one selected snapshot on recall. Null state means copy.
JNIEXPORT jstring JNICALL MINI(recall)(JNIEnv *env, jclass, jbyteArray history, jint index,
                                        jbyteArray state, jobjectArray face) {
    struct mini_history h;
    if (!read_bytes(env,history,&h,sizeof h)) return nullptr;
    const struct calculator *s=mini_entry(&h,index);
    if (!s) return nullptr;
    if (!state) {
        jchar visible[HISTORY_FRAME];
        return mini_display(s,visible)<0 ? nullptr : (*env)->NewStringUTF(env,s->display);
    }
    if ((*env)->GetArrayLength(env,state)!=sizeof *s) return nullptr;
    jstring frame=readout(env,s,face);
    if (frame) (*env)->SetByteArrayRegion(env,state,0,sizeof *s,(const jbyte *)s);
    return frame;
}

JNIEXPORT jobjectArray JNICALL MINI(historyRows)(JNIEnv *env, jclass, jbyteArray history, jobjectArray states) {
    struct mini_history h;
    if (!read_bytes(env,history,&h,sizeof h) || h.count>HISTORY_LIMIT ||
        (states && (*env)->GetArrayLength(env,states)<(int)h.count)) return nullptr;
    jclass string=(*env)->FindClass(env,"java/lang/String");
    if (!string) return nullptr;
    jobjectArray rows=(*env)->NewObjectArray(env,h.count,string,nullptr);
    if (!rows) return nullptr;
    for (unsigned i=0;i<h.count;++i) {
        const struct calculator *s=mini_entry(&h,i);
        jstring text;
        if (states) {
            char frame[HISTORY_FRAME];
            if (!s || !mini_frame(s,frame)) return nullptr;
            text=(*env)->NewStringUTF(env,frame);
        } else {
            jchar visible[HISTORY_FRAME];
            int split=mini_display(s,visible);
            if (split<0) return nullptr;
            text=(*env)->NewString(env,visible,split+1+strlen(s->display));
        }
        if (!text) return nullptr;
        (*env)->SetObjectArrayElement(env,rows,i,text);
        (*env)->DeleteLocalRef(env,text);
        if ((*env)->ExceptionCheck(env)) return nullptr;
        if (!states) continue;
        jbyteArray item=bytes(env,s,sizeof *s);
        if (!item) return nullptr;
        (*env)->SetObjectArrayElement(env,states,i,item);
        (*env)->DeleteLocalRef(env,item);
        if ((*env)->ExceptionCheck(env)) return nullptr;
    }
    return rows;
}
