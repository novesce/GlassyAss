// SPDX-License-Identifier: GPL-3.0-only
#include "dialplan.h"
#include <jni.h>

#define API(f) Java_org_glassyass_launcher_Surface_##f

JNIEXPORT void JNICALL API(minutePlan)(JNIEnv *env, jclass cls, jint hour, jint minute, jfloatArray out) {
    (void)cls;
    float angles[DIAL_MINUTE];
    dial_minute(hour, minute, angles);
    (*env)->SetFloatArrayRegion(env, out, 0, DIAL_MINUTE, angles);
}

JNIEXPORT void JNICALL API(datePlan)(JNIEnv *env, jclass cls, jfloat weekday, jfloat day, jfloat month,
                                     jint offset, jint today, jfloatArray out) {
    (void)cls;
    float data[DIAL_DATE];
    dial_date(weekday, day, month, offset, today, data);
    (*env)->SetFloatArrayRegion(env, out, 0, DIAL_DATE, data);
}

JNIEXPORT void JNICALL API(layoutPlan)(JNIEnv *env, jclass cls, jint w, jint h, jfloat d, jint pitch,
                                       jint icon, jint label, jboolean themed, jfloatArray out) {
    (void)cls;
    struct dial_layout m = dial_layout(w, h, d, pitch, icon, label, themed);
    float data[] = {m.spacing, m.weight, m.baseline, m.caption_width, m.widget_width, m.folder_unit,
                    m.scale, m.width, m.height, m.small_width, m.small_height, m.control_width,
                    m.control_height, m.shelf_width, m.shelf_height};
    (*env)->SetFloatArrayRegion(env, out, 0, sizeof data / sizeof *data, data);
}

JNIEXPORT jboolean JNICALL API(framePlan)(JNIEnv *env, jclass cls, jobject scene, jint count, jobject rows,
        jint w, jint h, jint gw, jint gh, jfloat density, jfloat baseline, jfloat unit,
        jfloat search_width, jfloat search_baseline, jint roundness, jint seed, jlong elapsed,
        jboolean retained, jboolean launcher) {
    (void)cls;
    if (!scene || !rows || (*env)->GetDirectBufferCapacity(env, scene) !=
            (jlong)(MAX_COMMANDS * sizeof(struct command)) ||
        (*env)->GetDirectBufferCapacity(env, rows) != (jlong)(MAX_COMMANDS * sizeof(struct dial_row)))
        return JNI_FALSE;
    struct dial_view view = {.width = w, .height = h, .glass_width = gw, .glass_height = gh,
        .density = density, .baseline = baseline, .folder_unit = unit, .search_width = search_width,
        .search_baseline = search_baseline, .roundness = roundness, .seed = seed, .elapsed = elapsed,
        .retained = retained, .launcher = launcher};
    return dial_frame(&view, (*env)->GetDirectBufferAddress(env, scene), count,
                      (*env)->GetDirectBufferAddress(env, rows));
}
