// SPDX-License-Identifier: GPL-3.0-only
#include "weather_plan.h"
#include "mini.h"
#include <jni.h>

enum { COUNT = FORECAST_HOURS + FORECAST_DAYS };

// Fill only after all provider strings for this city have passed validation.
static bool local_times(JNIEnv *env, jobjectArray times, int start, double *out) {
    int local[COUNT];
    for (int i=0; i<COUNT; ++i) {
        jstring time = (*env)->GetObjectArrayElement(env,times,start+i);
        if (!time) return JNI_FALSE;
        int length = (*env)->GetStringLength(env,time);
        if (length > WEATHER_TIME_MAX) {
            (*env)->DeleteLocalRef(env,time);
            return false;
        }
        jchar text[WEATHER_TIME_MAX];
        (*env)->GetStringRegion(env,time,0,length,text);
        (*env)->DeleteLocalRef(env,time);
        if ((*env)->ExceptionCheck(env)) return JNI_FALSE;
        local[i] = weather_local(text,length,i<FORECAST_HOURS);
        if (local[i] < 0) return JNI_FALSE;
    }
    int k=6;
    for (int i=0; i<COUNT; ++i) {
        k += i<FORECAST_HOURS ? 5 : 4;
        out[k-1] = local[i];
    }
    return true;
}

JNIEXPORT jboolean JNICALL Java_org_glassyass_launcher_Weather_localTimes(
        JNIEnv *env, jclass, jobjectArray times, jdoubleArray values) {
    if (!times || !values || (*env)->GetArrayLength(env,times)!=COUNT ||
        (*env)->GetArrayLength(env,values)!=WEATHER_INPUTS) return JNI_FALSE;
    double out[WEATHER_INPUTS];
    (*env)->GetDoubleArrayRegion(env,values,0,WEATHER_INPUTS,out);
    if (!local_times(env,times,0,out)) return JNI_FALSE;
    (*env)->SetDoubleArrayRegion(env,values,0,WEATHER_INPUTS,out);
    return JNI_TRUE;
}

// One call for the entire list. A corrupt cached forecast affects only its own
// row. A missing first time marks a JSON read that failed before reaching C.
JNIEXPORT jobjectArray JNICALL Java_org_glassyass_launcher_Weather_citySummaries(
        JNIEnv *env, jclass, jobjectArray times, jdoubleArray values, jboolean unit, jintArray skies) {
    if (!times || !values || !skies) return nullptr;
    int n=(*env)->GetArrayLength(env,skies);
    if (n>WEATHER_CITIES || (*env)->GetArrayLength(env,times)!=n*COUNT ||
        (*env)->GetArrayLength(env,values)!=n*WEATHER_INPUTS) return nullptr;
    jclass string=(*env)->FindClass(env,"java/lang/String");
    if (!string) return nullptr;
    jobjectArray labels=(*env)->NewObjectArray(env,3*n,string,nullptr);
    if (!labels) return nullptr;
    int kinds[WEATHER_CITIES];
    for (int i=0;i<n;++i) {
        double data[WEATHER_INPUTS];
        struct weather_summary card;
        kinds[i]=-1;
        (*env)->GetDoubleArrayRegion(env,values,i*WEATHER_INPUTS,WEATHER_INPUTS,data);
        if (!local_times(env,times,i*COUNT,data)) {
            if ((*env)->ExceptionCheck(env)) return nullptr;
            continue;
        }
        if (!weather_summary(data,unit,&card)) continue;
        kinds[i]=card.sky;
        const char *texts[]={card.condition,card.degrees,card.compact};
        for (int k=0;k<3;++k) {
            jstring text=(*env)->NewStringUTF(env,texts[k]);
            if (!text) return nullptr;
            (*env)->SetObjectArrayElement(env,labels,3*i+k,text);
            (*env)->DeleteLocalRef(env,text);
            if ((*env)->ExceptionCheck(env)) return nullptr;
        }
    }
    (*env)->SetIntArrayRegion(env,skies,0,n,kinds);
    return labels;
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_Weather_rowSizes(
        JNIEnv *env, jclass, jfloat density, jintArray out) {
    int sizes[WEATHER_SIZES];
    if (out && (*env)->GetArrayLength(env,out)==WEATHER_SIZES && weather_sizes(density,sizes))
        (*env)->SetIntArrayRegion(env,out,0,WEATHER_SIZES,sizes);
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
