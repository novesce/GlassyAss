// SPDX-License-Identifier: GPL-3.0-only
#include "launch_shell.h"
#include <jni.h>

#define API(f) Java_org_glassyass_launcher_Home_##f

JNIEXPORT jint JNICALL API(itemMenu)(JNIEnv *env, jclass, jint owner, jint dock,
        jboolean top_level, jboolean in_folder, jboolean folder, jboolean hidden,
        jboolean themed, jboolean mini, jboolean external, jintArray rows, jobjectArray labels) {
    if (!rows || (*env)->GetArrayLength(env, rows) < LAUNCH_MENU_WORDS) return 0;
    if (labels) {
        if ((*env)->GetArrayLength(env, labels) < LAUNCH_LABELS) return 0;
        for (unsigned i = 0; i < LAUNCH_LABELS; ++i) {
            const char *caption = launch_caption(i);
            if (!caption) continue; // Android supplies live shortcut names.
            jstring name = (*env)->NewStringUTF(env, caption);
            if (!name) return 0;
            (*env)->SetObjectArrayElement(env, labels, i, name);
            (*env)->DeleteLocalRef(env, name);
            if ((*env)->ExceptionCheck(env)) return 0;
        }
    }
    jint data[LAUNCH_MENU_WORDS];
    int n = launch_menu((struct launch_item){owner, dock, top_level, in_folder, folder,
        hidden, themed, mini, external}, data);
    if (n) (*env)->SetIntArrayRegion(env, rows, 0, n, data);
    return n | (launch_translations() << 8);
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
