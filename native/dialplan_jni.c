// SPDX-License-Identifier: GPL-3.0-only
#include "dialplan.h"
#include <jni.h>

#define API(f) Java_org_glassyass_launcher_Surface_##f

JNIEXPORT jint JNICALL API(minutePlan)(JNIEnv *env, jclass, jint hour, jint minute, jfloatArray out) {
    float angles[DIAL_ICON];
    int time = dial_icon_minute(hour, minute, angles);
    (*env)->SetFloatArrayRegion(env, out, 0, DIAL_ICON, angles);
    return time;
}

JNIEXPORT void JNICALL API(datePlan)(JNIEnv *env, jclass, jfloat weekday, jfloat day, jfloat month,
                                     jint offset, jint today, jfloatArray out) {
    float data[DIAL_DATE];
    dial_date(weekday, day, month, offset, today, data);
    (*env)->SetFloatArrayRegion(env, out, 0, DIAL_DATE, data);
}
