// SPDX-License-Identifier: GPL-3.0-only
#include "gallery.h"
#include <jni.h>
#include <string.h>
#define MINI(name) Java_org_glassyass_launcher_Mini_##name

JNIEXPORT jint JNICALL MINI(photoMatches)(JNIEnv *env, jclass, jcharArray names, jint units,
                                          jintArray bounds, jint rows, jstring needle, jint base) {
    if (!names || !bounds || !needle || rows<0 || rows>(*env)->GetArrayLength(env,bounds)/2 ||
        units<0 || units>(*env)->GetArrayLength(env,names)) return -1;
    int length=(*env)->GetStringLength(env,needle);
    const jchar *query=(*env)->GetStringChars(env,needle,nullptr);
    if (!query) return -1;
    jchar *text=(*env)->GetCharArrayElements(env,names,nullptr);
    int count=-1;
    if (text) {
        jint *ends=(*env)->GetIntArrayElements(env,bounds,nullptr);
        if (ends) {
            count=gallery_match(text,units,ends,rows,query,length,base);
            (*env)->ReleaseIntArrayElements(env,bounds,ends,0);
        }
        (*env)->ReleaseCharArrayElements(env,names,text,JNI_ABORT);
    }
    (*env)->ReleaseStringChars(env,needle,query);
    return count;
}

JNIEXPORT jboolean JNICALL MINI(decodeInto)(JNIEnv *env,jclass,jint w,jint h,jint edge,
                                            jboolean legacy,jintArray out) {
    int result[2];
    if (!out || (*env)->GetArrayLength(env,out)!=2 || !gallery_decode(w,h,edge,legacy,result))
        return JNI_FALSE;
    (*env)->SetIntArrayRegion(env,out,0,2,result);
    return JNI_TRUE;
}

JNIEXPORT jint JNICALL MINI(photoGesture)(JNIEnv *env, jclass, jfloatArray state, jint event,
        jfloat a, jfloat b, jfloat value, jint width, jint height, jint index) {
    if (!state || (*env)->GetArrayLength(env,state) != PHOTO_STATE) return index<0 ? 0 : PHOTO_STILL;
    float s[PHOTO_STATE];
    (*env)->GetFloatArrayRegion(env,state,0,PHOTO_STATE,s);
    int move = gallery_gesture(s,event,a,b,value,width,height,index);
    (*env)->SetFloatArrayRegion(env,state,0,PHOTO_STATE,s);
    return move;
}

#define GALLERY(name) Java_org_glassyass_launcher_Gallery_##name

JNIEXPORT jint JNICALL GALLERY(releasePhoto)(JNIEnv *env,jclass,jfloatArray state,
        jfloat x,jfloat y,jfloat threshold,jint w,jint h,jint index,jint count,jint axis,
        jboolean dragging,jboolean widget) {
    if (!state || (*env)->GetArrayLength(env,state)!=PHOTO_STATE) return PHOTO_STILL;
    float s[PHOTO_STATE];
    (*env)->GetFloatArrayRegion(env,state,0,PHOTO_STATE,s);
    int action=gallery_release(s,x,y,threshold,w,h,index,count,axis,dragging,widget);
    (*env)->SetFloatArrayRegion(env,state,0,PHOTO_STATE,s);
    return action;
}

JNIEXPORT jint JNICALL GALLERY(photoFrame)(JNIEnv *env, jclass, jfloatArray data,
        jint mode, jfloat progress, jint width, jint height) {
    int n=data ? (*env)->GetArrayLength(env,data) : 0;
    if (n!=GM_LENGTH && n!=GM_FRAME) return 0;
    float p[GM_FRAME];
    (*env)->GetFloatArrayRegion(env,data,0,n,p);
    int axis=n==GM_LENGTH ? gallery_motion(p,mode,progress,width,height)
                          : gallery_render(p,mode,progress,width,height);
    int end=n==GM_LENGTH ? GM_LENGTH : GM_FIT;
    (*env)->SetFloatArrayRegion(env,data,GM_X,end-GM_X,p+GM_X);
    return axis;
}

JNIEXPORT void JNICALL GALLERY(fitNeighbor)(JNIEnv *env,jclass,jfloatArray data,
        jint bw,jint bh,jint width,jint height) {
    if (!data || (*env)->GetArrayLength(env,data)!=GM_FRAME) return;
    float p[GM_FRAME];
    (*env)->GetFloatArrayRegion(env,data,GM_NEIGHBOR,1,p+GM_NEIGHBOR);
    gallery_neighbor(p,bw,bh,width,height);
    (*env)->SetFloatArrayRegion(env,data,GM_SIDE,GM_FRAME-GM_SIDE,p+GM_SIDE);
}

JNIEXPORT void JNICALL GALLERY(layoutPlan)(JNIEnv *env, jclass, jfloat density, jint sdk, jintArray out) {
    if (!out) return;
    int n=(*env)->GetArrayLength(env,out);
    if (n!=GALLERY_LAYOUT && n!=GALLERY_SCREEN && n!=GALLERY_GUI) return;
    jint plan[GALLERY_GUI];
    gallery_gui(density,sdk,plan);
    (*env)->SetIntArrayRegion(env,out,0,n,plan);
}

JNIEXPORT jintArray JNICALL GALLERY(rootFields)(JNIEnv *env,jclass,jstring block,jintArray bounds) {
    if (!block || !bounds) return nullptr;
    int n=(*env)->GetArrayLength(env,bounds), units=(*env)->GetStringLength(env,block);
    if (n%2 || n>2*GALLERY_BLOCK) return nullptr;
    jint ends[2*GALLERY_BLOCK], pairs[4*GALLERY_BLOCK];
    (*env)->GetIntArrayRegion(env,bounds,0,n,ends);
    const jchar *text=(*env)->GetStringChars(env,block,nullptr);
    if (!text) return nullptr;
    int count=gallery_root_fields(text,units,ends,n/2,pairs);
    (*env)->ReleaseStringChars(env,block,text);
    if (count<0) return nullptr;
    jintArray out=(*env)->NewIntArray(env,2*count);
    if (out) (*env)->SetIntArrayRegion(env,out,0,2*count,pairs);
    return out;
}

static int search_block(JNIEnv *env,jstring block,jintArray bounds,jstring needle,
                        int base,bool folded,int n,int *ends,jstring patch,jintArray offsets) {
    (*env)->GetIntArrayRegion(env,bounds,0,n,ends);
    int units=(*env)->GetStringLength(env,block), length=(*env)->GetStringLength(env,needle);
    struct gallery_roots roots={};
    if (patch) {
        if (!offsets) return -1;
        int size=(*env)->GetArrayLength(env,offsets);
        if (size%2 || size>2*n) return -1;
        roots.count=size/2;
        roots.units=(*env)->GetStringLength(env,patch);
    }
    const jchar *query=(*env)->GetStringChars(env,needle,nullptr);
    if (!query) return -1;
    const jchar *text=(*env)->GetStringChars(env,block,nullptr);
    int count=-1;
    if (text) {
        if (patch) roots.text=(*env)->GetStringChars(env,patch,nullptr);
        if (roots.text) roots.pairs=(*env)->GetIntArrayElements(env,offsets,nullptr);
        if (!patch || roots.pairs)
            count=gallery_search_roots(text,units,ends,n/2,query,length,base,folded,ends,patch?&roots:nullptr);
        if (roots.pairs) (*env)->ReleaseIntArrayElements(env,offsets,(jint *)roots.pairs,JNI_ABORT);
        if (roots.text) (*env)->ReleaseStringChars(env,patch,roots.text);
        (*env)->ReleaseStringChars(env,block,text);
    }
    (*env)->ReleaseStringChars(env,needle,query);
    return count;
}

// Grow only when the new matches overflow the current Java result.
JNIEXPORT jintArray JNICALL GALLERY(scanFields)(JNIEnv *env,jclass,jstring block,jintArray bounds,
        jstring needle,jint total,jboolean folded,jintArray matches,jintArray progress,
        jstring patch,jintArray offsets) {
    if (!block || !bounds || !needle || !matches || !progress ||
        (*env)->GetArrayLength(env,progress)!=SEARCH_FIELDS) return nullptr;
    int n=(*env)->GetArrayLength(env,bounds), capacity=(*env)->GetArrayLength(env,matches);
    if (n%2 || n>2*GALLERY_BLOCK) return nullptr;
    jint cursor[SEARCH_FIELDS], ends[2*GALLERY_BLOCK];
    (*env)->GetIntArrayRegion(env,progress,0,SEARCH_FIELDS,cursor);
    int used=cursor[SEARCH_USED];
    int count=search_block(env,block,bounds,needle,cursor[SEARCH_BASE],folded,n,ends,patch,offsets);
    int size=gallery_append(total,n/2,count,capacity,cursor);
    if (size<0) return nullptr;
    if (size>capacity) {
        jintArray larger=(*env)->NewIntArray(env,size);
        if (!larger) return nullptr;
        if (used) {
            // Pin only for the bulk copy, never while allocating the result.
            jint *old=(*env)->GetPrimitiveArrayCritical(env,matches,nullptr);
            if (!old) return nullptr;
            jint *dest=(*env)->GetPrimitiveArrayCritical(env,larger,nullptr);
            if (dest) {
                memcpy(dest,old,(size_t)used*sizeof *old);
                (*env)->ReleasePrimitiveArrayCritical(env,larger,dest,0);
            }
            (*env)->ReleasePrimitiveArrayCritical(env,matches,old,JNI_ABORT);
            if (!dest) return nullptr;
        }
        matches=larger;
    }
    if (count>0) (*env)->SetIntArrayRegion(env,matches,used,count,ends);
    (*env)->SetIntArrayRegion(env,progress,0,SEARCH_FIELDS,cursor);
    return matches;
}

JNIEXPORT jint JNICALL GALLERY(searchFields)(JNIEnv *env,jclass,jstring block,jintArray bounds,
        jstring needle,jint base,jboolean folded,jintArray matches,jstring patch,jintArray offsets) {
    if (!block || !bounds || !needle || !matches) return -1;
    int n=(*env)->GetArrayLength(env,bounds);
    if (n%2 || n>2*GALLERY_BLOCK || (*env)->GetArrayLength(env,matches)<n/2) return -1;
    jint ends[2*GALLERY_BLOCK];
    int count=search_block(env,block,bounds,needle,base,folded,n,ends,patch,offsets);
    if (count>0) (*env)->SetIntArrayRegion(env,matches,0,count,ends);
    return count;
}

JNIEXPORT jint JNICALL GALLERY(pageFor)(JNIEnv *env,jclass,jint current,jint request,
        jboolean loaded,jboolean empty,jint first,jint groups,jintArray out) {
    if (!out || (*env)->GetArrayLength(env,out)!=BROWSE_FIELDS) return GALLERY_IGNORE;
    int fields[BROWSE_FIELDS];
    int page=gallery_browse(current,request,loaded,empty,first,groups,fields);
    if (page>=0) (*env)->SetIntArrayRegion(env,out,0,BROWSE_FIELDS,fields);
    return page;
}

JNIEXPORT jint JNICALL GALLERY(findPhoto)(JNIEnv *env, jclass, jlongArray ids, jintArray subset,
                                          jint count, jlong id) {
    if (!ids || count <= 0 || (subset && count > (*env)->GetArrayLength(env,subset))) return -1;
    int rows = (*env)->GetArrayLength(env,ids);
    // Only on restoration. Scan in place without duplicating the library.
    jlong *all = (*env)->GetPrimitiveArrayCritical(env,ids,nullptr);
    if (!all) return -1;
    jint *indices = subset ? (*env)->GetPrimitiveArrayCritical(env,subset,nullptr) : nullptr;
    int position = subset && !indices ? -1 : gallery_reopen(all,rows,indices,count,id);
    if (indices) (*env)->ReleasePrimitiveArrayCritical(env,subset,indices,JNI_ABORT);
    (*env)->ReleasePrimitiveArrayCritical(env,ids,all,JNI_ABORT);
    return position;
}

JNIEXPORT jstring JNICALL GALLERY(selectPhoto)(JNIEnv *env, jclass, jint total, jint width,
        jint current, jint target, jboolean widget, jintArray strip, jfloatArray style,
        jfloatArray viewport) {
    struct gallery_view view;
    int fields=strip ? (*env)->GetArrayLength(env,strip) : 0;
    if (!style || !viewport || (fields!=STRIP_PLAN && fields!=STRIP_VIEW) ||
        (*env)->GetArrayLength(env,style)!=2*STRIP_MAX ||
        (*env)->GetArrayLength(env,viewport)!=PHOTO_STATE ||
        !gallery_view(total,width,current,target,widget,&view)) return nullptr;
    jstring title=(*env)->NewStringUTF(env,view.title);
    if (!title) return nullptr;
    int n=view.plan[STRIP_COUNT];
    int length=fields==STRIP_PLAN ? STRIP_POSITIONS+n : view.plan[STRIP_END];
    (*env)->SetIntArrayRegion(env,strip,0,length,view.plan);
    if (n) {
        (*env)->SetFloatArrayRegion(env,style,0,n,view.alpha);
        (*env)->SetFloatArrayRegion(env,style,STRIP_MAX,n,view.scale);
    }
    // Reset only the transform. Keep the in-progress touch and draw slots.
    float reset[PHOTO_STATE]={};
    gallery_event(reset,PHOTO_RESET,0,0,0,0,0);
    (*env)->SetFloatArrayRegion(env,viewport,0,PHOTO_DOWN_X,reset);
    return title;
}

JNIEXPORT jobjectArray JNICALL GALLERY(panel)(JNIEnv *env,jclass,jint stage,jint count,jint groups,
        jboolean opted,jboolean granted,jboolean partial,jboolean retry,jintArray values) {
    if ((unsigned)stage>GA_MANAGE || !values || (*env)->GetArrayLength(env,values)!=GA_FIELDS) return nullptr;
    struct gallery_panel p;
    gallery_panel(stage,count,groups,opted,granted,partial,retry,&p);
    jclass string=(*env)->FindClass(env,"java/lang/String");
    if (!string) return nullptr;
    jobjectArray labels=(*env)->NewObjectArray(env,GA_FIELDS,string,nullptr);
    if (!labels) return nullptr;
    for (int i=0;i<GA_FIELDS;++i) if (p.labels[i]) {
        jstring label=(*env)->NewStringUTF(env,p.labels[i]);
        if (!label) return nullptr;
        (*env)->SetObjectArrayElement(env,labels,i,label);
        (*env)->DeleteLocalRef(env,label);
        if ((*env)->ExceptionCheck(env)) return nullptr;
    }
    (*env)->SetIntArrayRegion(env,values,0,GA_FIELDS,p.values);
    return labels;
}

JNIEXPORT jint JNICALL GALLERY(beginPhoto)(JNIEnv *env,jclass,jfloatArray data,jint mode,jint direction) {
    if (!data || (*env)->GetArrayLength(env,data)!=GM_FRAME) return 0;
    float p[GM_FRAME];
    (*env)->GetFloatArrayRegion(env,data,GM_X,3,p+GM_X);
    int duration=gallery_begin(p,mode,direction);
    if (duration) (*env)->SetFloatArrayRegion(env,data,GM_DX,4,p+GM_DX);
    return duration;
}

JNIEXPORT jint JNICALL GALLERY(dragPhoto)(JNIEnv *env,jclass,jfloatArray data,jfloat dx,jfloat dy,
        jint w,jint h,jint index,jint count,jint axis) {
    if (!data || (*env)->GetArrayLength(env,data)!=GM_FRAME) return GM_NO_SIDE;
    float p[GM_FRAME];
    (*env)->GetFloatArrayRegion(env,data,0,GM_FRAME,p);
    int target=gallery_drag(p,dx,dy,w,h,index,count,axis);
    (*env)->SetFloatArrayRegion(env,data,GM_DX,GM_FIT-GM_DX,p+GM_DX);
    return target;
}
