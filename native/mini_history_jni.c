// SPDX-License-Identifier: GPL-3.0-only
#include "mini_history.h"
#include <jni.h>
#include <string.h>
#include <stddef.h>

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

static bool bind_face(JNIEnv *env, const struct calculator *s, jobjectArray face, const uint8_t flags[BIND_FIELDS]) {
    if (!face || (*env)->GetArrayLength(env,face)!=2) return false;
    if (!flags[BIND_EXPRESSION] && !flags[BIND_VALUE]) return true;
    jchar visible[HISTORY_FRAME];
    int split=mini_display(s,visible);
    if (split<0) return false;
    for (int i=0;i<2;++i) {
        if (!flags[i]) continue;
        jstring label=(*env)->NewString(env,visible+(i?split+1:0),i?(int)strlen(s->display):split);
        if (!label) return false;
        (*env)->SetObjectArrayElement(env,face,i,label);
        if ((*env)->ExceptionCheck(env)) return false;
    }
    return true;
}

// Optional trailing flags use the order of the keypad's operator column.
// Bind them with the readout so rotation and operator replacement agree.
enum { KEYPAD_FLAGS=BIND_FIELDS+4 };
static bool flag_count(jsize count) { return count==BIND_FIELDS || count==KEYPAD_FLAGS; }

static void publish_flags(JNIEnv *env, jbooleanArray out, jsize count, const struct calculator *s,
                          jboolean flags[KEYPAD_FLAGS]) {
    if (count==KEYPAD_FLAGS) {
        static constexpr char operators[]="/*-+";
        for (int i=0;i<4;++i) flags[BIND_FIELDS+i]=!s->entering && s->operation==operators[i];
    }
    if (out) (*env)->SetBooleanArrayRegion(env,out,0,count,flags);
}

// Use the same text validation and clear-key selection as a zero-key bind.
// A valid Bundle snapshot stays in place, otherwise allocate a fresh state.
JNIEXPORT jbyteArray JNICALL Java_org_glassyass_launcher_Calculator_restore(
        JNIEnv *env,jclass,jbyteArray saved,jobjectArray face,jbooleanArray changed) {
    jsize count=changed?(*env)->GetArrayLength(env,changed):0;
    if (!flag_count(count)) return nullptr;
    struct calculator s;
    jboolean flags[KEYPAD_FLAGS];
    if (!read_bytes(env,saved,&s,sizeof s) || !mini_bind(mini_changes(nullptr,&s),flags)) {
        if ((*env)->ExceptionCheck(env)) return nullptr;
        calculator_reset(&s);
        mini_bind(mini_changes(nullptr,&s),flags);
        saved=bytes(env,&s,sizeof s);
    }
    if (!saved || !bind_face(env,&s,face,flags)) return nullptr;
    publish_flags(env,changed,count,&s,flags);
    return saved;
}

// Update both TextViews from one key transition. Keep the Bundle frame separate
// so a visible Unicode minus never leaks into saved state or clipboard output.
static jstring readout(JNIEnv *env, const struct calculator *s, jobjectArray face) {
    char frame[HISTORY_FRAME];
    if (!mini_frame(s,frame)) return nullptr;
    static const uint8_t both[BIND_FIELDS]={[BIND_EXPRESSION]=1,[BIND_VALUE]=1};
    if (face && !bind_face(env,s,face,both)) return nullptr;
    return (*env)->NewStringUTF(env,frame);
}

// Only the ring header and one entry change on equals. Keep the snapshot
// format (including native alignment) identical to historyBuffer/historyRows.
static bool save_key(JNIEnv *env, jbyteArray state, jbyteArray history, jchar key,
                     const struct calculator *s) {
    if (key=='=') {
        struct mini_history h;
        if (!history || (*env)->GetArrayLength(env,history)!=sizeof h) return false;
        size_t header=offsetof(struct mini_history,entries);
        (*env)->GetByteArrayRegion(env,history,0,header,(jbyte *)&h);
        if (mini_record(&h,s)) {
            const struct calculator *slot=mini_entry(&h,h.count-1);
            (*env)->SetByteArrayRegion(env,history,0,header,(const jbyte *)&h);
            size_t offset=header+(slot-h.entries)*sizeof *slot;
            (*env)->SetByteArrayRegion(env,history,offset,sizeof *slot,(const jbyte *)slot);
        }
    }
    (*env)->SetByteArrayRegion(env,state,0,sizeof *s,(const jbyte *)s);
    return true;
}

JNIEXPORT jstring JNICALL MINI(calculate)(JNIEnv *env, jclass, jbyteArray state,
                                           jbyteArray history, jchar key, jobjectArray face) {
    struct calculator s;
    if (!read_bytes(env,state,&s,sizeof s) ||
        (key && !calculator_press(&s,mini_clear_key(&s,key)))) return nullptr;
    jstring out=readout(env,&s,face);
    if (!out || !key) return out;
    return save_key(env,state,history,key,&s) ? out : nullptr;
}

// The UI keeps the same face array between taps. A zero key binds both
// labels and the clear button from a restored state.
JNIEXPORT jint JNICALL MINI(bindKey)(JNIEnv *env, jclass, jbyteArray state,
        jbyteArray history, jchar key, jobjectArray face, jbooleanArray out) {
    jsize count=out?(*env)->GetArrayLength(env,out):0;
    if (out && !flag_count(count)) return -1;
    struct calculator s;
    if (!read_bytes(env,state,&s,sizeof s)) return -1;
    struct calculator before=s;
    if (key && !calculator_press(&s,mini_clear_key(&s,key))) return -1;
    int changes=mini_changes(key?&before:nullptr,&s);
    jboolean flags[KEYPAD_FLAGS];
    if (!mini_bind(changes,flags) || !bind_face(env,&s,face,flags) ||
        (key && !save_key(env,state,history,key,&s))) return -1;
    publish_flags(env,out,count,&s,flags);
    return changes;
}

// Opening the dialog only needs the visible lines. Materialize snapshots for
// instance state, or copy one selected snapshot on recall. Null state means copy.
JNIEXPORT jstring JNICALL MINI(recall)(JNIEnv *env, jclass, jbyteArray history, jint index,
                                        jbyteArray state, jobjectArray face) {
    if (!history || (*env)->GetArrayLength(env,history)!=sizeof(struct mini_history)) return nullptr;
    struct mini_history h;
    size_t header=offsetof(struct mini_history,entries);
    (*env)->GetByteArrayRegion(env,history,0,header,(jbyte *)&h);
    const struct calculator *s=mini_entry(&h,index);
    if (!s) return nullptr;
    size_t offset=header+(s-h.entries)*sizeof *s;
    (*env)->GetByteArrayRegion(env,history,offset,sizeof *s,(jbyte *)&h+offset);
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
