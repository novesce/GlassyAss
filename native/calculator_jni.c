// SPDX-License-Identifier: GPL-3.0-only
#include "calculator.h"
#include <jni.h>

#include <stdio.h>

JNIEXPORT jobjectArray JNICALL Java_org_glassyass_launcher_Calculator_keyControls(
        JNIEnv *env,jclass,jintArray out,jfloat density,jintArray style) {
    if (!out || !style || (*env)->GetArrayLength(env,out)!=KEYPAD_BINDINGS ||
        (*env)->GetArrayLength(env,style)!=CALC_STYLE) return nullptr;
    jint appearance[CALC_STYLE];
    calculator_style(density,appearance);
    (*env)->SetIntArrayRegion(env,style,0,CALC_STYLE,appearance);
    static_assert(MINI_KEYS*CALC_FIELDS<=KEYPAD_BINDINGS);
    int keys[MINI_KEYS][KEY_FIELDS], plan[MINI_KEYS][CALC_FIELDS];
    const char *labels[MINI_KEYS];
    keypad_keys(keys,labels);
    calculator_controls(keys,plan);
    (*env)->SetIntArrayRegion(env,out,0,MINI_KEYS*CALC_FIELDS,&plan[0][0]);
    jclass string=(*env)->FindClass(env,"java/lang/String");
    if (!string) return nullptr;
    jobjectArray result=(*env)->NewObjectArray(env,MINI_KEYS,string,nullptr);
    if (!result) return nullptr;
    for (int i=0;i<MINI_KEYS;++i) {
        jstring label=(*env)->NewStringUTF(env,labels[i]);
        if (!label) return nullptr;
        (*env)->SetObjectArrayElement(env,result,i,label);
        (*env)->DeleteLocalRef(env,label);
        if ((*env)->ExceptionCheck(env)) return nullptr;
    }
    return result;
}


// Each calculator owns its state. Copy it to aligned storage for the duration of a
// tap, without exposing native pointers or requiring a dismissal callback.
JNIEXPORT jbyteArray JNICALL Java_org_glassyass_launcher_Calculator_newState(JNIEnv *env, jclass) {
    struct calculator state;
    calculator_reset(&state);
    jbyteArray bytes = (*env)->NewByteArray(env, sizeof state);
    if (bytes)
        (*env)->SetByteArrayRegion(env, bytes, 0, sizeof state, (const jbyte *)&state);
    return bytes;
}

JNIEXPORT jstring JNICALL Java_org_glassyass_launcher_Calculator_press(JNIEnv *env, jclass,
                                                                      jbyteArray bytes, jchar key) {
    struct calculator state;
    if (!bytes || (*env)->GetArrayLength(env, bytes) != (jsize)sizeof state)
        return nullptr;
    (*env)->GetByteArrayRegion(env, bytes, 0, sizeof state, (jbyte *)&state);
    if ((*env)->ExceptionCheck(env) || !calculator_press(&state, key))
        return nullptr;
    char lines[84];
    snprintf(lines, sizeof lines, "%c%s\n%s", state.entering ? 'c' : 'C', state.expression, state.display);
    jstring display = (*env)->NewStringUTF(env, lines);
    if (display)
        (*env)->SetByteArrayRegion(env, bytes, 0, sizeof state, (const jbyte *)&state);
    return display;
}
