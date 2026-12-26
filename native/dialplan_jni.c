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

JNIEXPORT void JNICALL API(layoutPlan)(JNIEnv *env, jclass, jint w, jint h, jfloat d, jint pitch,
                                       jint icon, jint label, jboolean themed, jfloatArray out) {
    struct dial_layout m = dial_layout(w, h, d, pitch, icon, label, themed);
    float data[] = {m.spacing, m.weight, m.baseline, m.caption_width, m.widget_width, m.folder_unit,
                    m.scale, m.width, m.height, m.small_width, m.small_height, m.control_width,
                    m.control_height, m.shelf_width, m.shelf_height, m.backdrop_width, m.backdrop_height};
    (*env)->SetFloatArrayRegion(env, out, 0, sizeof data / sizeof *data, data);
}
