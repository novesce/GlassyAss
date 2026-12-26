// SPDX-License-Identifier: GPL-3.0-only
#include "widgets.h"
#include "folder.h"
#include <jni.h>

// Keep the folder artwork dependency out of the standalone widget host.
JNIEXPORT jfloatArray JNICALL Java_org_glassyass_launcher_EditMotion_glyphPlan(JNIEnv *env, jclass) {
    float source[MG_WORDS], plan[WIDGET_GLYPH_WORDS];
    menu_glyphs(source);
    int n = widget_glyph_plan(source, plan);
    jfloatArray result = (*env)->NewFloatArray(env, n);
    if (result) (*env)->SetFloatArrayRegion(env, result, 0, n, plan);
    return result;
}
