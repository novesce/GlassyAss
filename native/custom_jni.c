// SPDX-License-Identifier: GPL-3.0-only
#include "custom.h"
#include "look.h"
#include <jni.h>

#define PICKER(f) Java_org_glassyass_launcher_ColorPicker_##f

JNIEXPORT jint JNICALL PICKER(parseHex)(JNIEnv *env, jclass, jstring value) {
    if (!value) return 0;
    jsize n = (*env)->GetStringLength(env, value);
    if (n != 6 && n != CUSTOM_HEX) return 0;
    jchar text[CUSTOM_HEX];
    (*env)->GetStringRegion(env, value, 0, n, text);
    return custom_parse(text, n);
}

JNIEXPORT jstring JNICALL PICKER(code)(JNIEnv *env, jclass, jint color) {
    char code[CUSTOM_HEX + 1] = {};
    custom_code(code, color);
    return (*env)->NewStringUTF(env, code);
}

// Fill the accessibility descriptions for a whole palette in one trip.
JNIEXPORT void JNICALL PICKER(descriptions)(JNIEnv *env, jclass, jintArray colors, jobjectArray out) {
    if (!colors || !out) return;
    jsize n = (*env)->GetArrayLength(env, colors);
    if (n != (*env)->GetArrayLength(env, out)) return;
    jint chunk[18];
    for (jsize i = 0; i < n;) {
        int count = n - i > 18 ? 18 : n - i;
        (*env)->GetIntArrayRegion(env, colors, i, count, chunk);
        for (int j = 0; j < count; ++j) {
            jstring label = PICKER(code)(env, NULL, chunk[j]);
            if (!label) return;
            (*env)->SetObjectArrayElement(env, out, i++, label);
            (*env)->DeleteLocalRef(env, label);
            if ((*env)->ExceptionCheck(env)) return;
        }
    }
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_Customize_measureEditor(JNIEnv *env, jclass,
        jintArray out, jint width, jint height, jint insets, jfloat density, jfloat font_scale) {
    if (!out || (*env)->GetArrayLength(env, out) < 3) return;
    struct custom_layout p = custom_layout(width, height, insets, density, font_scale);
    jint data[] = {p.columns, p.pinned, p.height};
    (*env)->SetIntArrayRegion(env, out, 0, 3, data);
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_Customize_planGrid(JNIEnv *env, jclass,
        jintArray out, jint size, jint columns, jint selected, jint sample_base) {
    jint data[CUSTOM_CELLS * CUSTOM_CELL_WORDS];
    if (!out || !custom_grid(data, size, columns, selected, sample_base) ||
        (*env)->GetArrayLength(env, out) < size * CUSTOM_CELL_WORDS) return;
    (*env)->SetIntArrayRegion(env, out, 0, size * CUSTOM_CELL_WORDS, data);
}

// Build once when the page changes. Slider motion stays on the existing
// applyDraft transaction and never needs to transfer these descriptors again.
JNIEXPORT jint JNICALL Java_org_glassyass_launcher_Customize_planControls(JNIEnv *env, jclass,
        jintArray out, jintArray draft, jint area, jint flags, jint overrides, jint page,
        jint slot, jboolean active, jintArray defaults, jobjectArray labels, jint columns, jboolean lite, jobjectArray titles) {
    enum { COLORS = LK_DIAL - LK_INK };
    if (!out || (*env)->GetArrayLength(env, out) < CUSTOM_PAGE_WORDS+1+CUSTOM_BINDINGS ||
        !draft || (*env)->GetArrayLength(env, draft) != LK_COUNT || (unsigned)area >= LK_AREAS ||
        !defaults || (*env)->GetArrayLength(env, defaults) < COLORS ||
        !labels || (*env)->GetArrayLength(env, labels) < LK_DIAL) return 0;
    // Immutable copy crosses once on first opening each tab. All row
    // decisions on subsequent edits travel with the existing control plan.
    if (titles) {
        const char *text[CUSTOM_BINDINGS];
        int total=custom_titles(page,text);
        if ((*env)->GetArrayLength(env,titles)<total) return 0;
        for (int i=0;i<total;++i) {
            jstring name=(*env)->NewStringUTF(env,text[i]);
            if (!name) return 0;
            (*env)->SetObjectArrayElement(env,titles,i,name);
            (*env)->DeleteLocalRef(env,name);
            if ((*env)->ExceptionCheck(env)) return 0;
        }
    }
    LookValues live;
    jint colors[COLORS], bindings[CUSTOM_BINDINGS], data[CUSTOM_PAGE_WORDS+1+CUSTOM_BINDINGS];
    if (page!=LK_MORE)
        (*env)->GetIntArrayRegion(env, draft, 0, page == LK_MOTION ? LK_OFFSET : LK_COUNT, live);
    struct custom_panel p = {};
    struct custom_swatch rows[CUSTOM_SWATCHES];
    int count=0, first=0, words=0;
    if (page!=LK_MOTION && page!=LK_MORE) p=custom_panel(live,area,flags,overrides);
    int n=custom_bind(bindings,page,flags,slot,active,lite,p.mode);
    if (page!=LK_MOTION && page!=LK_MORE) {
        (*env)->GetIntArrayRegion(env,defaults,0,COLORS,colors);
        count=custom_colors(rows,live,colors,page,area,bindings,n);
    }
    if (page!=LK_MORE) {
        words=custom_page(data,live,&p,rows,count,page,columns,flags,slot,active,&first);
        if (!words) return 0;
    }
    data[words]=n;
    __builtin_memcpy(data+words+1,bindings,(size_t)n*sizeof *bindings);
    for (int i = 0; i < count; ++i) {
        struct custom_swatch s = rows[i];
        jstring label = s.automatic ? NULL : PICKER(code)(env, NULL, s.value);
        if (!label && !s.automatic) return 0;
        (*env)->SetObjectArrayElement(env, labels, s.key, label);
        if (label) (*env)->DeleteLocalRef(env, label);
        if ((*env)->ExceptionCheck(env)) return 0;
    }
    (*env)->SetIntArrayRegion(env,out,0,words+1+n,data);
    return first | (words<<16);
}
