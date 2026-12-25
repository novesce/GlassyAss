// SPDX-License-Identifier: GPL-3.0-only
#include "preview.h"
#include <jni.h>

#define API(f) Java_org_glassyass_launcher_SettingsPreview_##f

JNIEXPORT void JNICALL API(metrics)(JNIEnv *env, jclass cls, jintArray out, jint edge, jint pitch,
        jfloat density, jboolean compact, jint percent, jboolean fixed, jboolean hidden) {
    (void)cls;
    struct cell_metrics m = cell_metrics(edge, pitch, density, compact, percent, fixed, hidden);
    jint sizes[] = {m.icon, m.label};
    (*env)->SetIntArrayRegion(env, out, 0, 2, sizes);
}

JNIEXPORT jint JNICALL API(layoutTiles)(JNIEnv *env, jclass cls, jfloatArray out, jint width,
        jint height, jint columns, jint widgets) {
    (void)cls;
    jfloat tiles[PREVIEW_WORDS * PREVIEW_TILES];
    int n = preview_tiles(tiles, width, height, columns, widgets);
    (*env)->SetFloatArrayRegion(env, out, 0, PREVIEW_WORDS * n, tiles);
    return n * PREVIEW_WORDS;
}

JNIEXPORT void JNICALL API(frame)(JNIEnv *env, jclass cls, jfloatArray out, jint width,
        jint height, jint effect, jfloat progress) {
    (void)cls;
    jfloat values[PREVIEW_FRAME];
    preview_frame(values, width, height, effect, progress);
    (*env)->SetFloatArrayRegion(env, out, 0, PREVIEW_FRAME, values);
}
