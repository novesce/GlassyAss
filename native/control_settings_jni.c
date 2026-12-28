// SPDX-License-Identifier: GPL-3.0-only
#include "control_settings.h"
#include <jni.h>
#include <string.h>

JNIEXPORT jstring JNICALL Java_org_glassyass_launcher_ControlSettings_options(
        JNIEnv *env, jclass, jintArray out, jfloat density, jint width, jboolean dark, jint ink,
        jstring language) {
    jint words[CONTROL_MENU_WORDS];
    jchar text[CONTROL_MENU_CHARS], code[3];
    int length = language ? (*env)->GetStringLength(env, language) : 0;
    if (length == 2 || length == 3) {
        (*env)->GetStringRegion(env, language, 0, length, code);
        if ((*env)->ExceptionCheck(env)) return nullptr;
    }
    control_style_words(words,density,width,dark,ink);
    int n = control_menu(text, words + CONTROL_STYLE_WORDS, code, length);
    if (n < 0) return nullptr;
    (*env)->SetIntArrayRegion(env, out, 0, CONTROL_MENU_WORDS, words);
    return (*env)->ExceptionCheck(env) ? nullptr : (*env)->NewString(env, text, n);
}

JNIEXPORT jstring JNICALL Java_org_glassyass_launcher_ControlSettings_languageRows(JNIEnv *env, jclass) {
    jchar text[CONTROL_LANGUAGE_CHARS];
    int n = control_languages(text);
    return n < 0 ? nullptr : (*env)->NewString(env, text, n);
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_ControlSettings_setupStep(
        JNIEnv *env, jclass, jint event, jboolean enable, jboolean enabled,
        jboolean wanted, jboolean granted, jbooleanArray state) {
    jboolean values[4];
    control_setup_state(values,event,enable,enabled,wanted,granted);
    (*env)->SetBooleanArrayRegion(env,state,0,4,values);
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_ControlSettings_switchFrame(
        JNIEnv *env, jclass, jobject out, jint width, jint height, jfloat density,
        jboolean dark, jboolean rtl, jfloat start, jboolean on, jfloat fraction) {
    struct control_switch f = control_switch_frame(width, height, density, dark, rtl, start, on, fraction);
    if (!out || (*env)->GetDirectBufferCapacity(env,out) != 5 * sizeof(jfloat)) return 0;
    jfloat *values = (*env)->GetDirectBufferAddress(env,out);
    if (!values || (uintptr_t)values % alignof(jfloat)) return 0;
    values[0] = f.progress;
    values[1] = f.left;
    values[2] = f.top;
    values[3] = f.right;
    values[4] = f.bottom;
    return (jint)f.track;
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_ControlSettings_switchFrames(
        JNIEnv *env, jclass, jintArray rows, jint count, jfloat density, jboolean dark) {
    if (!rows || count <= 0 || count > (*env)->GetArrayLength(env,rows)/CONTROL_SLIDE_WORDS) return;
    jint *data = (*env)->GetPrimitiveArrayCritical(env,rows,nullptr);
    if (!data) return;
    control_switch_rows(data,count,density,dark);
    (*env)->ReleasePrimitiveArrayCritical(env,rows,data,0);
}
