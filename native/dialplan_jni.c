// SPDX-License-Identifier: GPL-3.0-only
#include "dialplan.h"
#include "look.h"
#include <jni.h>

#define API(f) Java_org_glassyass_launcher_Surface_##f

JNIEXPORT jint JNICALL API(canvasStyle)(JNIEnv *env, jclass, jintArray look, jboolean themed,
                                        jboolean labels, jboolean lite) {
    jint values[LK_COUNT];
    if (!look || (*env)->GetArrayLength(env, look) < LK_COUNT) return 0;
    (*env)->GetIntArrayRegion(env, look, 0, LK_COUNT, values);
    return dial_style(values, themed, labels, lite);
}

JNIEXPORT void JNICALL API(minutePlan)(JNIEnv *env, jclass, jint hour, jint minute, jfloatArray out) {
    float angles[DIAL_MINUTE];
    dial_minute(hour, minute, angles);
    (*env)->SetFloatArrayRegion(env, out, 0, DIAL_MINUTE, angles);
}

JNIEXPORT void JNICALL API(datePlan)(JNIEnv *env, jclass, jfloat weekday, jfloat day, jfloat month,
                                     jint offset, jint today, jfloatArray out) {
    float data[DIAL_DATE];
    dial_date(weekday, day, month, offset, today, data);
    (*env)->SetFloatArrayRegion(env, out, 0, DIAL_DATE, data);
}
