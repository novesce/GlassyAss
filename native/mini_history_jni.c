// SPDX-License-Identifier: GPL-3.0-only
#include "mini_history.h"
#include <jni.h>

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

JNIEXPORT jstring JNICALL MINI(calculate)(JNIEnv *env, jclass, jbyteArray state, jbyteArray history, jchar key) {
    struct calculator s;
    char frame[HISTORY_FRAME];
    if (!read_bytes(env,state,&s,sizeof s) || !calculator_press(&s,mini_clear_key(&s,key)) ||
        !mini_frame(&s,frame)) return nullptr;
    jstring out=(*env)->NewStringUTF(env,frame);
    if (!out) return nullptr;
    if (key=='=') {
        struct mini_history h;
        if (!read_bytes(env,history,&h,sizeof h)) return nullptr;
        if (mini_record(&h,&s)) (*env)->SetByteArrayRegion(env,history,0,sizeof h,(const jbyte *)&h);
    }
    (*env)->SetByteArrayRegion(env,state,0,sizeof s,(const jbyte *)&s);
    return out;
}

// Materialize Java strings and snapshots only when saving or opening history.
JNIEXPORT jobjectArray JNICALL MINI(historyRows)(JNIEnv *env, jclass, jbyteArray history, jobjectArray states) {
    struct mini_history h;
    if (!read_bytes(env,history,&h,sizeof h) || h.count>HISTORY_LIMIT ||
        !states || (*env)->GetArrayLength(env,states)<(int)h.count) return nullptr;
    jclass string=(*env)->FindClass(env,"java/lang/String");
    if (!string) return nullptr;
    jobjectArray rows=(*env)->NewObjectArray(env,h.count,string,nullptr);
    if (!rows) return nullptr;
    for (unsigned i=0;i<h.count;++i) {
        const struct calculator *s=mini_entry(&h,i);
        char frame[HISTORY_FRAME];
        if (!s || !mini_frame(s,frame)) return nullptr;
        jstring text=(*env)->NewStringUTF(env,frame);
        if (!text) return nullptr;
        (*env)->SetObjectArrayElement(env,rows,i,text);
        (*env)->DeleteLocalRef(env,text);
        if ((*env)->ExceptionCheck(env)) return nullptr;
        jbyteArray item=bytes(env,s,sizeof *s);
        if (!item) return nullptr;
        (*env)->SetObjectArrayElement(env,states,i,item);
        (*env)->DeleteLocalRef(env,item);
        if ((*env)->ExceptionCheck(env)) return nullptr;
    }
    return rows;
}
