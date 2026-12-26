// SPDX-License-Identifier: GPL-3.0-only
#include "weather_plan.h"
#include "mini.h"
#include <jni.h>

// Fill the hour and weekday slots of Mini.weatherReport's existing input in
// one batch. Bound each copy before reading provider-controlled text.
JNIEXPORT jboolean JNICALL Java_org_glassyass_launcher_Weather_localTimes(
        JNIEnv *env, jclass, jobjectArray times, jdoubleArray values) {
    enum { COUNT = FORECAST_HOURS + FORECAST_DAYS };
    if (!times || !values || (*env)->GetArrayLength(env,times) != COUNT ||
        (*env)->GetArrayLength(env,values) != WEATHER_INPUTS) return JNI_FALSE;
    int local[COUNT];
    for (int i=0; i<COUNT; ++i) {
        jstring time = (*env)->GetObjectArrayElement(env,times,i);
        if (!time) return JNI_FALSE;
        int length = (*env)->GetStringLength(env,time);
        if (length > WEATHER_TIME_MAX) return JNI_FALSE;
        jchar text[WEATHER_TIME_MAX];
        (*env)->GetStringRegion(env,time,0,length,text);
        (*env)->DeleteLocalRef(env,time);
        if ((*env)->ExceptionCheck(env)) return JNI_FALSE;
        local[i] = weather_local(text,length,i<FORECAST_HOURS);
        if (local[i] < 0) return JNI_FALSE;
    }
    jdouble *out = (*env)->GetDoubleArrayElements(env,values,nullptr);
    if (!out) return JNI_FALSE;
    int k=6;
    for (int i=0; i<COUNT; ++i) {
        k += i<FORECAST_HOURS ? 5 : 4;
        out[k-1] = local[i];
    }
    (*env)->ReleaseDoubleArrayElements(env,values,out,0);
    return JNI_TRUE;
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_Weather_rangeBands(
        JNIEnv *env, jclass, jintArray plan, jint width, jint inset, jfloatArray out) {
    enum { DAILY = FORECAST_DAYS*WEATHER_FIELDS, BOUNDS = 2+FORECAST_DAYS*2 };
    if (!plan || !out || (*env)->GetArrayLength(env,plan) != FORECAST_ROWS*WEATHER_FIELDS ||
        (*env)->GetArrayLength(env,out) != BOUNDS) return;
    jint rows[DAILY];
    float bounds[BOUNDS];
    (*env)->GetIntArrayRegion(env,plan,(1+FORECAST_HOURS)*WEATHER_FIELDS,DAILY,rows);
    weather_bands(rows,width,inset,bounds);
    (*env)->SetFloatArrayRegion(env,out,0,BOUNDS,bounds);
}
