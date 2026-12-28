// SPDX-License-Identifier: GPL-3.0-only
#include "mini.h"
#include "ported.h"
#include <jni.h>
#include <stdlib.h>

#define MINI(name) Java_org_glassyass_launcher_Mini_##name

JNIEXPORT jintArray JNICALL MINI(controlStyle)(JNIEnv *env,jclass,jfloat density) {
    jint plan[MINI_STYLE];
    mini_style(density,plan);
    jintArray out=(*env)->NewIntArray(env,MINI_STYLE);
    if (out) (*env)->SetIntArrayRegion(env,out,0,MINI_STYLE,plan);
    return out;
}

static bool put_string(JNIEnv *env, jobjectArray out, int at, const char *text) {
    jstring label=(*env)->NewStringUTF(env,text);
    if (!label) return false;
    (*env)->SetObjectArrayElement(env,out,at,label);
    (*env)->DeleteLocalRef(env,label);
    return !(*env)->ExceptionCheck(env);
}

JNIEXPORT jobjectArray JNICALL MINI(keyStyles)(JNIEnv *env, jclass, jintArray out) {
    if (!out) return nullptr;
    int length=(*env)->GetArrayLength(env,out);
    if (length!=MINI_KEYS*KEY_FIELDS && length!=KEYPAD_BINDINGS) return nullptr;
    int keys[MINI_KEYS][KEY_FIELDS];
    const char *labels[MINI_KEYS];
    keypad_keys(keys,labels);
    (*env)->SetIntArrayRegion(env,out,0,MINI_KEYS*KEY_FIELDS,&keys[0][0]);
    jclass string=(*env)->FindClass(env,"java/lang/String");
    if (!string) return nullptr;
    jobjectArray result=(*env)->NewObjectArray(env,MINI_KEYS,string,nullptr);
    if (!result) return nullptr;
    for (int i=0;i<MINI_KEYS;++i)
        if (!put_string(env,result,i,labels[i])) return nullptr;
    return result;
}

static void measure_keypad(JNIEnv *env, int width, int height, float density,
                           jintArray out, jfloatArray sizes) {
    if (!out) return;
    int length=(*env)->GetArrayLength(env,out);
    if (length!=MINI_BOXES*4 && length!=KEYPAD_BINDINGS) return;
    // A transient zero-size measure must not reuse the previous viewport.
    int boxes[MINI_BOXES][4]={};
    keypad_layout(width,height,density,boxes);
    if (length==KEYPAD_BINDINGS) {
        int bindings[KEYPAD_BINDINGS];
        keypad_bind(boxes,bindings);
        (*env)->SetIntArrayRegion(env,out,0,length,bindings);
    } else (*env)->SetIntArrayRegion(env,out,0,length,&boxes[0][0]);
    if (sizes) {
        float text[MINI_KEYS];
        keypad_sizes(boxes[0][2],text);
        (*env)->SetFloatArrayRegion(env,sizes,0,MINI_KEYS,text);
    }
}

JNIEXPORT void JNICALL MINI(keypad)(JNIEnv *env, jclass, jint width, jint height, jfloat density,
                                    jintArray out) {
    measure_keypad(env,width,height,density,out,nullptr);
}

JNIEXPORT void JNICALL MINI(keypadPlan)(JNIEnv *env, jclass, jint width, jint height, jfloat density,
                                        jintArray out, jfloatArray sizes) {
    if (sizes && (*env)->GetArrayLength(env,sizes)==MINI_KEYS)
        measure_keypad(env,width,height,density,out,sizes);
}
JNIEXPORT jint JNICALL MINI(columns)(JNIEnv *, jclass, jint w, jfloat d, jint zoom) {
    return gallery_columns(w,d,zoom);
}
JNIEXPORT jintArray JNICALL MINI(albums)(JNIEnv *env, jclass, jintArray ids, jboolean subset, jint target) {
    if (!ids) return nullptr;
    int n=(*env)->GetArrayLength(env,ids);
    if (!n || n > 1<<24) return (*env)->NewIntArray(env,0);
    jboolean copied=JNI_FALSE;
    int *album=(*env)->GetIntArrayElements(env,ids,&copied);
    if (!album) return nullptr;
    int count=0;
    if (subset) {
        // Compact a private VM copy in place. With pinned IDs, count first
        // and fill only the exact-size Java result. Never mutate library IDs.
        count=gallery_subset(album,n,target,copied ? album : nullptr,n);
        jintArray out=(*env)->NewIntArray(env,count);
        if (out && count) {
            if (copied) (*env)->SetIntArrayRegion(env,out,0,count,album);
            else {
                jint *rows=(*env)->GetPrimitiveArrayCritical(env,out,nullptr);
                if (rows) {
                    int found=gallery_subset(album,n,target,rows,count);
                    (*env)->ReleasePrimitiveArrayCritical(env,out,rows,0);
                    if (found!=count) out=nullptr;
                } else out=nullptr;
            }
        }
        (*env)->ReleaseIntArrayElements(env,ids,album,JNI_ABORT);
        return out;
    }
    int *temp=gallery_groups(album,n,&count);
    (*env)->ReleaseIntArrayElements(env,ids,album,JNI_ABORT);
    if (!temp) return nullptr;
    jintArray out=(*env)->NewIntArray(env,2*count);
    if (out && count) (*env)->SetIntArrayRegion(env,out,0,2*count,temp);
    free(temp);
    return out;
}
JNIEXPORT jstring JNICALL MINI(forecast)(JNIEnv *env,jclass,jfloatArray source,jboolean f,jintArray result) {
    enum { COUNT = FORECAST_ROWS * WEATHER_FIELDS };
    float input[COUNT];
    int out[COUNT];
    if (!source || !result || (*env)->GetArrayLength(env,source) != COUNT ||
        (*env)->GetArrayLength(env,result) != COUNT) return nullptr;
    (*env)->GetFloatArrayRegion(env,source,0,COUNT,input);
    if (!weather_plan(input,out,f)) return nullptr;
    (*env)->SetIntArrayRegion(env,result,0,COUNT,out);
    return (*env)->NewStringUTF(env,weather_name((int)input[2], input[3]!=0));
}
#ifdef __ANDROID__
#include <android/bitmap.h>
static void paint_weather(JNIEnv *env, jobject bitmap, int symbol, bool sky) {
    AndroidBitmapInfo b;
    void *p;
    if (!bitmap || AndroidBitmap_getInfo(env,bitmap,&b) || b.format!=ANDROID_BITMAP_FORMAT_RGBA_8888 ||
        b.width>2048 || b.height>2048 || (!sky && b.width!=b.height) ||
        AndroidBitmap_lockPixels(env,bitmap,&p)) return;
    if (sky) weather_sky(p,b.width,b.height,b.stride/4,symbol);
    else weather_icon(p,b.width,b.stride/4,symbol);
    AndroidBitmap_unlockPixels(env,bitmap);
}

JNIEXPORT void JNICALL MINI(paintWeather)(JNIEnv *env,jclass,jobject bitmap,jint symbol,jboolean sky) {
    paint_weather(env,bitmap,symbol,sky);
}

JNIEXPORT void JNICALL MINI(paintWeatherBatch)(JNIEnv *env,jclass,jobjectArray images,jint mask,jboolean sky) {
    if (!images || (*env)->GetArrayLength(env,images)!=UNKNOWN+1) return;
    for (int symbol=SUN;symbol<=UNKNOWN;symbol++) {
        if (port_weather_skip_bitmap(mask,symbol)) continue;
        jobject bitmap=(*env)->GetObjectArrayElement(env,images,symbol);
        if (!bitmap) return;
        paint_weather(env,bitmap,symbol,sky);
        (*env)->DeleteLocalRef(env,bitmap);
        if ((*env)->ExceptionCheck(env)) return;
    }
}

JNIEXPORT jboolean JNICALL MINI(settingIcon)(JNIEnv *env,jclass,jobject bitmap,jstring name) {
    AndroidBitmapInfo b;
    if (!bitmap || !name || AndroidBitmap_getInfo(env,bitmap,&b) || b.format!=ANDROID_BITMAP_FORMAT_RGBA_8888
        || b.width>2048 || b.width!=b.height) return JNI_FALSE;
    const char *key=(*env)->GetStringUTFChars(env,name,nullptr);
    if (!key) return JNI_FALSE;
    void *pixels;
    bool ok=false;
    if (!AndroidBitmap_lockPixels(env,bitmap,&pixels)) {
        ok=setting_icon(pixels,b.width,b.stride/4,key);
        AndroidBitmap_unlockPixels(env,bitmap);
    }
    (*env)->ReleaseStringUTFChars(env,name,key);
    return ok;
}

#endif

bool weather_local_times(JNIEnv *env,jobjectArray times,int offset,double *out);

static jobjectArray report(JNIEnv *env, jdoubleArray source, jboolean f, jlong fetched, jlong now,
                           jintArray result, jobjectArray labels, jobjectArray times) {
    enum { COUNT=FORECAST_ROWS*WEATHER_FIELDS };
    if (!source || !result || (*env)->GetArrayLength(env,source)!=WEATHER_INPUTS ||
        (*env)->GetArrayLength(env,result)!=COUNT+WEATHER_ART) return nullptr;
    double values[WEATHER_INPUTS];
    struct weather_report r;
    (*env)->GetDoubleArrayRegion(env,source,0,WEATHER_INPUTS,values);
    if (times) {
        if ((*env)->GetArrayLength(env,times)!=FORECAST_HOURS+FORECAST_DAYS ||
            !weather_local_times(env,times,0,values)) return nullptr;
        // Retain the validated hours and weekdays for subsequent unit changes.
        (*env)->SetDoubleArrayRegion(env,source,0,WEATHER_INPUTS,values);
    }
    bool patch=labels!=nullptr;
    jint fresh=-1;
    if (patch) {
        if ((*env)->GetArrayLength(env,labels)!=WEATHER_LABELS) return nullptr;
        (*env)->GetIntArrayRegion(env,result,3,1,&fresh);
        if (fresh!=0 && fresh!=1) return nullptr;
    }
    if (!weather_update(values,f,fetched,now,fresh,&r)) return nullptr;
    if (!patch) {
        jclass string=(*env)->FindClass(env,"java/lang/String");
        if (!string) return nullptr;
        labels=(*env)->NewObjectArray(env,WEATHER_LABELS,string,nullptr);
        if (!labels || !put_string(env,labels,0,r.condition)) return nullptr;
        for (int i=0;port_valid_forecast_hour(i);++i)
            if (!put_string(env,labels,4+i,r.hours[i])) return nullptr;
        for (int i=0;port_valid_forecast_day(i);++i)
            if (!put_string(env,labels,4+FORECAST_HOURS+i,r.days[i])) return nullptr;
    }
    if (!put_string(env,labels,1,r.compact) || !put_string(env,labels,2,r.range) ||
        !put_string(env,labels,3,r.details)) return nullptr;
    for (int i=WEATHER_TEMP;i<(patch?WEATHER_RAIN:WEATHER_LABELS);++i) {
        const char *text=r.readings[i-WEATHER_TEMP];
        if (*text && !put_string(env,labels,i,text)) return nullptr;
    }
    (*env)->SetIntArrayRegion(env,result,0,COUNT,r.rows);
    (*env)->SetIntArrayRegion(env,result,COUNT,WEATHER_ART,r.art);
    return labels;
}

JNIEXPORT jobjectArray JNICALL MINI(readForecast)(JNIEnv *env, jclass, jdoubleArray source, jboolean f,
        jlong fetched, jlong now, jintArray result, jobjectArray times) {
    return report(env,source,f,fetched,now,result,nullptr,times);
}

JNIEXPORT jboolean JNICALL MINI(weatherUnits)(JNIEnv *env, jclass, jdoubleArray source, jboolean f,
        jlong fetched, jlong now, jintArray result, jobjectArray labels) {
    return labels && report(env,source,f,fetched,now,result,labels,nullptr);
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_Weather_cityEdits(
        JNIEnv *env,jclass,jlongArray saved,jlong selected,jint remove_at) {
    if (!saved) return -2;
    int n=(*env)->GetArrayLength(env,saved);
    if (n>WEATHER_CITIES) return -2;
    jlong ids[WEATHER_CITIES];
    if (n) (*env)->GetLongArrayRegion(env,saved,0,n,ids);
    int evict=weather_city_edits(ids,n,selected,remove_at);
    if (n && evict!=-2) (*env)->SetLongArrayRegion(env,saved,0,n,ids);
    return evict;
}

JNIEXPORT jintArray JNICALL MINI(cityOrder)(JNIEnv *env, jclass, jlongArray saved, jlong selected, jint remove_at) {
    if (!saved) return nullptr;
    int count = (*env)->GetArrayLength(env,saved);
    if (count>WEATHER_CITIES) return nullptr;
    jlong ids[WEATHER_CITIES];
    int out[1+WEATHER_CITIES];
    if (count) (*env)->GetLongArrayRegion(env,saved,0,count,ids);
    int n = weather_cities(ids,count,selected,remove_at,out+1,out);
    if (n<0) return nullptr;
    jintArray order = (*env)->NewIntArray(env,1+n);
    if (order) (*env)->SetIntArrayRegion(env,order,0,1+n,out);
    return order;
}

JNIEXPORT jint JNICALL MINI(taskTransition)(JNIEnv *env, jclass, jboolean ready, jint owner, jboolean same_home,
        jint revision, jint prior_revision, jboolean opened, jint parked, jint controls, jbooleanArray out) {
    int plan=mini_task(ready,owner,same_home,revision,prior_revision,opened,parked,controls);
    if (!out) return plan;
    if ((*env)->GetArrayLength(env,out)!=TASK_FLAGS) return MINI_WAIT;
    jboolean flags[TASK_FLAGS];
    int action=mini_transition(plan,flags);
    (*env)->SetBooleanArrayRegion(env,out,0,TASK_FLAGS,flags);
    return action;
}
