// SPDX-License-Identifier: GPL-3.0-only
#include "control_edit.h"
#include <jni.h>
#define API(f) Java_org_glassyass_launcher_ControlEditor_##f

JNIEXPORT void JNICALL API(geometry)(JNIEnv *env, jclass, jintArray out,
        jint width, jint height, jint side, jboolean tablet, jint header, jint footer, jint margin) {
    struct control_edit_grid g = control_edit_grid(width, height, side, tablet, header, footer, margin);
    jint result[] = {g.left, g.top, g.small, g.large, g.gap, g.tiles, g.add, g.height};
    (*env)->SetIntArrayRegion(env, out, 0, 8, result);
}

JNIEXPORT jint JNICALL API(change)(JNIEnv *env, jclass, jintArray order,
        jint count, jint action, jint index, jint value) {
    jint data[CONTROL_SLOTS];
    (*env)->GetIntArrayRegion(env, order, 0, CONTROL_SLOTS, data);
    if ((*env)->ExceptionCheck(env)) return -1;
    int n = control_change(data, count, action, index, value);
    if (n >= 0) (*env)->SetIntArrayRegion(env, order, 0, CONTROL_SLOTS, data);
    return n;
}
