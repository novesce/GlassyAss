// SPDX-License-Identifier: GPL-3.0-only
#include "weather_plan.h"
#include "ported.h"
#include <jni.h>

enum { COUNT = FORECAST_HOURS + FORECAST_DAYS };

static int local_time(JNIEnv *env, jobjectArray times, int at, bool hourly) {
    jstring time=(*env)->GetObjectArrayElement(env,times,at);
    if (!time) return -1;
    int length=(*env)->GetStringLength(env,time);
    jchar text[WEATHER_TIME_MAX];
    if (length<=WEATHER_TIME_MAX) (*env)->GetStringRegion(env,time,0,length,text);
    (*env)->DeleteLocalRef(env,time);
    if (length>WEATHER_TIME_MAX || (*env)->ExceptionCheck(env)) return -1;
    return weather_local(text,length,hourly);
}

// Populate the private city snapshot directly. Publish only on success.
bool weather_local_times(JNIEnv *env, jobjectArray times, int offset, double *out) {
    int k=6;
    for (int i=0; port_weather_read_hour(i); ++i) {
        k+=5;
        out[k-1]=local_time(env,times,port_weather_hour_time(offset,i),true);
        if (out[k-1]<0) return false;
    }
    for (int i=0; port_weather_read_day(i); ++i) {
        k+=4;
        out[k-1]=local_time(env,times,port_weather_day_time(offset,i),false);
        if (out[k-1]<0) return false;
    }
    return true;
}

// One call for the entire list. A corrupt cached forecast affects only its own
// row. A missing first time marks a JSON read that failed before reaching C.
JNIEXPORT jobjectArray JNICALL Java_org_glassyass_launcher_Weather_citySummaries(
        JNIEnv *env, jclass, jobjectArray times, jdoubleArray values, jboolean unit, jintArray skies) {
    if (!times || !values || !skies) return nullptr;
    int length=(*env)->GetArrayLength(env,times), n=length/COUNT;
    int slots=(*env)->GetArrayLength(env,skies);
    // The optional trailing slot is the paint mask for the whole list.
    static_assert(COUNT==34 && WEATHER_INPUTS==166);
    if (n>WEATHER_CITIES || length!=port_weather_times(n) || (slots!=n && slots!=port_offset_1(n)) ||
        (*env)->GetArrayLength(env,values)!=port_weather_inputs(n)) return nullptr;
    jclass string=(*env)->FindClass(env,"java/lang/String");
    if (!string) return nullptr;
    jobjectArray labels=(*env)->NewObjectArray(env,3*n,string,nullptr);
    if (!labels) return nullptr;
    int kinds[WEATHER_CITIES+1];
    kinds[n]=0;
    for (int i=0;port_weather_more_cards(i,n);++i) {
        double data[WEATHER_INPUTS];
        struct weather_summary card;
        kinds[i]=-1;
        (*env)->GetDoubleArrayRegion(env,values,port_weather_input_offset(i),WEATHER_INPUTS,data);
        if (!weather_local_times(env,times,port_weather_time_offset(i),data)) {
            if ((*env)->ExceptionCheck(env)) return nullptr;
            continue;
        }
        if (!weather_summary(data,unit,&card)) continue;
        kinds[i]=card.sky;
        if (port_weather_kind_valid(card.sky)) kinds[n]|=port_weather_kind_bit(card.sky);
        int indices[]={port_weather_card_condition(i),port_weather_card_degrees(i),port_weather_card_range(i)};
        const char *texts[]={card.condition,card.degrees,card.compact};
        for (int k=0;k<3;++k) {
            jstring text=(*env)->NewStringUTF(env,texts[k]);
            if (!text) return nullptr;
            (*env)->SetObjectArrayElement(env,labels,indices[k],text);
            (*env)->DeleteLocalRef(env,text);
            if ((*env)->ExceptionCheck(env)) return nullptr;
        }
    }
    (*env)->SetIntArrayRegion(env,skies,0,slots,kinds);
    return labels;
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_Weather_rowSizes(
        JNIEnv *env, jclass, jfloat density, jintArray out) {
    if (!out) return;
    int n=(*env)->GetArrayLength(env,out);
    int sizes[WEATHER_SCREEN];
    if ((n==WEATHER_SIZES && weather_sizes(density,sizes)) ||
        (n==WEATHER_LAYOUT && weather_layout(density,sizes)) ||
        (n==WEATHER_SCREEN && weather_screen(density,sizes)))
        (*env)->SetIntArrayRegion(env,out,0,n,sizes);
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_Weather_rangeBands(
        JNIEnv *env, jclass, jintArray plan, jint width, jint height, jint inset, jfloatArray out) {
    enum { DAILY = FORECAST_DAYS*WEATHER_FIELDS, BOUNDS = BAND_SEGMENTS+FORECAST_DAYS*2 };
    if (!plan || !out || (*env)->GetArrayLength(env,plan) != FORECAST_ROWS*WEATHER_FIELDS+WEATHER_ART ||
        (*env)->GetArrayLength(env,out) != BOUNDS) return;
    jint rows[DAILY];
    float bounds[BOUNDS];
    (*env)->GetIntArrayRegion(env,plan,(1+FORECAST_HOURS)*WEATHER_FIELDS,DAILY,rows);
    weather_bands(rows,width,height,inset,bounds);
    (*env)->SetFloatArrayRegion(env,out,0,BOUNDS,bounds);
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_Weather_motionFrame(
        JNIEnv *env,jclass,jfloat arrival,jint scroll,jint height,jfloat density,jboolean pin,
        jfloatArray values) {
    if (!(density>0 && density<=64) || !values || (*env)->GetArrayLength(env,values)!=WM_FIELDS) return;
    float out[WM_FIELDS];
    weather_motion(arrival,scroll,height,density,pin,out);
    (*env)->SetFloatArrayRegion(env,values,0,WM_FIELDS,out);
}

JNIEXPORT jobjectArray JNICALL Java_org_glassyass_launcher_Weather_currentTile(
        JNIEnv *env, jclass, jstring city, jfloat celsius, jint code, jboolean day, jboolean unit,
        jlong fetched, jlong now) {
    char degrees[8];
    const char *condition=weather_current(celsius,code,day,unit,fetched,now,degrees);
    if (!condition || !city) return nullptr;
    jclass string=(*env)->GetObjectClass(env,city);
    if (!string) return nullptr;
    jobjectArray tile=(*env)->NewObjectArray(env,3,string,city);
    if (!tile) return nullptr;
    jstring number=(*env)->NewStringUTF(env,degrees);
    if (!number) return nullptr;
    jstring caption=(*env)->NewStringUTF(env,condition);
    if (!caption) return nullptr;
    (*env)->SetObjectArrayElement(env,tile,1,number);
    if (!(*env)->ExceptionCheck(env)) (*env)->SetObjectArrayElement(env,tile,2,caption);
    return tile;
}

JNIEXPORT jintArray JNICALL Java_org_glassyass_launcher_Weather_viewPlan(
        JNIEnv *env,jclass,jfloat density) {
    jint plan[W_CAPACITY];
    int count=weather_views(density,plan);
    if (!count) return nullptr;
    jintArray result=(*env)->NewIntArray(env,count);
    if (result) (*env)->SetIntArrayRegion(env,result,0,count,plan);
    return result;
}
