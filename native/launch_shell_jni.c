// SPDX-License-Identifier: GPL-3.0-only
#include "launch_shell.h"
#include <jni.h>

#define API(f) Java_org_glassyass_launcher_Home_##f

static jintArray words(JNIEnv *env, const jint *data, int count) {
    jintArray out = (*env)->NewIntArray(env, count);
    if (out && count) (*env)->SetIntArrayRegion(env, out, 0, count, data);
    return out;
}

JNIEXPORT jintArray JNICALL API(itemMenu)(JNIEnv *env, jclass, jint owner, jint dock,
        jboolean top_level, jboolean in_folder, jboolean folder, jboolean hidden,
        jboolean themed, jboolean mini, jboolean external) {
    jint data[LAUNCH_MENU_WORDS];
    int n = launch_menu((struct launch_item){owner, dock, top_level, in_folder, folder,
        hidden, themed, mini, external}, data);
    return words(env, data, n);
}

JNIEXPORT jfloat JNICALL API(sheetPlan)(JNIEnv *env, jclass, jintArray out, jfloat density,
        jint width, jint left, jint right, jint top, jint bottom, jboolean tall, jboolean floating) {
    jint data[LS_COUNT];
    float dim = launch_sheet(density, width, left, right, top, bottom, tall, floating, data);
    (*env)->SetIntArrayRegion(env, out, 0, LS_COUNT, data);
    return dim;
}

JNIEXPORT void JNICALL API(sheetInsets)(JNIEnv *env, jclass, jintArray out, jint gap,
        jint top, jint bottom, jint bar_top, jint bar_bottom, jint ime) {
    struct launch_padding p = launch_padding(gap, top, bottom, bar_top, bar_bottom, ime);
    jint data[] = {p.top, p.bottom};
    (*env)->SetIntArrayRegion(env, out, LS_TOP, 2, data);
}

JNIEXPORT jintArray JNICALL API(appearancePlan)(JNIEnv *env, jclass, jint percent, jint columns) {
    jint data[LA_COUNT];
    launch_appearance(percent, columns, data);
    return words(env, data, LA_COUNT);
}
