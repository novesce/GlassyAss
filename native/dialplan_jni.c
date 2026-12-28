// SPDX-License-Identifier: GPL-3.0-only
#include "dialplan.h"
#include <jni.h>

#define API(f) Java_org_glassyass_launcher_Surface_##f

JNIEXPORT jint JNICALL API(minutePlan)(JNIEnv *env, jclass, jint hour, jint minute,
                                       jboolean date_changed, jfloatArray out) {
    if (!out || (*env)->GetArrayLength(env, out) < DIAL_ICON ||
        (unsigned)hour >= 12 || (unsigned)minute >= 60) return 0;
    float centers[DIAL_ORIGINS], values[DIAL_SWEEP + DIAL_ORIGINS];
    if (date_changed)
        (*env)->GetFloatArrayRegion(env, out, DIAL_ICON - DIAL_ORIGINS, DIAL_ORIGINS, centers);
    int time = dial_live(hour, minute, date_changed ? centers : nullptr, values);
    (*env)->SetFloatArrayRegion(env, out, 0, date_changed ? DIAL_SWEEP + DIAL_ORIGINS : DIAL_SWEEP, values);
    return time;
}

JNIEXPORT void JNICALL API(datePlan)(JNIEnv *env, jclass, jfloat weekday, jfloat day, jfloat month,
                                     jint offset, jint today, jfloatArray out) {
    float data[DIAL_DATE];
    dial_date(weekday, day, month, offset, today, data);
    (*env)->SetFloatArrayRegion(env, out, 0, DIAL_DATE, data);
}
