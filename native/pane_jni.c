// SPDX-License-Identifier: GPL-3.0-only
#include "pane.h"
#include "ported.h"
#include <jni.h>
#include <string.h>

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_GlassPane_planStyle(
        JNIEnv *env, jclass, jintArray out, jint color, jint wallpaper, jfloat radius, jfloat depth,
        jboolean rim, jboolean source, jboolean folder, jboolean nav, jint scrim,
        jboolean cell, jint x, jint y, jint size) {
    if (!out || (*env)->GetArrayLength(env,out) != 5) return false;
    struct pane_style s = pane_style(color,wallpaper,radius,depth,rim,source,folder,nav,scrim,cell,x,y,size);
    jint words[] = {s.flags,(jint)s.fill,gp_bits(s.radius),s.right,s.bottom};
    (*env)->SetIntArrayRegion(env,out,0,5,words);
    return pane_paint(&s);
}

// Copy only the selected optics record. No pointer into the preference
// array escapes. Disabling blur also overrides a prepared folder backdrop.
JNIEXPORT jboolean JNICALL Java_org_glassyass_launcher_GlassOptions_planPane(
        JNIEnv *env, jclass, jintArray state, jboolean blur, jboolean folder, jintArray result,
        jint width, jint height, jfloat density, jint flags, jint fill, jint minimum,
        jint x, jint y, jint full_w, jint full_h, jint image_w, jint image_h, jfloat radius) {
    enum { FLAGS = 6, WORDS = FLAGS + 3 * PREFS_OPTICS };
    if (!state || !result || (*env)->GetArrayLength(env, state) != WORDS ||
        (*env)->GetArrayLength(env, result) != PANE_WORDS) return false;
    int offset = FLAGS + (blur ? port_glass_folder_flag(folder) : 1) * PREFS_OPTICS;
    struct pane_sample sample;
    (*env)->GetIntArrayRegion(env, state, offset, PREFS_OPTICS, sample.optics);
    struct pane_view view = {x, y, full_w, full_h, image_w, image_h, radius};
    if (!pane_prepare(&sample, width, height, density, flags, fill, minimum, view)) return false;
    jint words[PANE_WORDS];
    memcpy(words, &sample, sizeof words);
    (*env)->SetIntArrayRegion(env, result, 0, PANE_WORDS, words);
    return true;
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_GlassOptions_planRim(
        JNIEnv *env, jclass, jintArray out, jint w, jint h, jfloat radius, jfloat density, jboolean moving) {
    if (!out || (*env)->GetArrayLength(env, out) != 4) return;
    struct rim_sample rim = pane_rim(w, h, radius, density, moving);
    jint words[] = {rim.columns, rim.rows, gp_bits(rim.radius), gp_bits(rim.density)};
    (*env)->SetIntArrayRegion(env, out, 0, 4, words);
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_LiteFinish_palette(
        JNIEnv *env, jclass, jfloat density, jintArray sky, jintArray pearl, jintArray stroke) {
    if (!sky || !pearl || !stroke || (*env)->GetArrayLength(env,sky) != AERO_STOPS ||
        (*env)->GetArrayLength(env,pearl) != AERO_STOPS ||
        (*env)->GetArrayLength(env,stroke) != AERO_STROKE) return;
    struct aero_palette p = pane_aero(density);
    (*env)->SetIntArrayRegion(env,sky,0,AERO_STOPS,p.sky);
    (*env)->SetIntArrayRegion(env,pearl,0,AERO_STOPS,p.pearl);
    (*env)->SetIntArrayRegion(env,stroke,0,AERO_STROKE,p.stroke);
}
