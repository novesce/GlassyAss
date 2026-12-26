// SPDX-License-Identifier: GPL-3.0-only
#include <jni.h>

#if !defined(__GNUC__) || defined(__clang__) || defined(__STRICT_ANSI__) || \
    !defined(__STDC_VERSION__) || __STDC_VERSION__ < 202311L
#error "Expected GCC in GNU23 mode (-std=gnu23)"
#endif

// Bits 0..7 columns, 8..15 icon pixels, 16..23 LRU capacity.
// Density is Q8. Each size tier rounds a square ARGB icon up to a
// power-of-two byte cost so even ARMv5 needs no runtime division.
[[gnu::const]]
static jint layout(jint width, jint height, jint density, jint heap) {
    unsigned columns = width < 288 ? 3 : width < 460 ? 4 : width < 540 ? 5 :
                       width < 640 ? 6 : width < 720 ? 7 : 8;
    unsigned dp = height < 360 || width < 288 ? 36 : 52;
    unsigned scale = ({ auto _d = density; _d < 64 ? 64u : _d > 2048 ? 2048u : (unsigned)_d; });
    unsigned max_px = heap < 24 ? 48 : 80;
    unsigned px = ({ auto _p = (scale * dp + 128) >> 8; _p < 20 ? 20u : _p > max_px ? max_px : _p; });
    unsigned kb = heap < 16 ? 128 : heap < 32 ? 256 : heap < 64 ? 512 : 1024;
    unsigned count = kb >> (px <= 32 ? 2 : px <= 45 ? 3 : px <= 64 ? 4 : 5);
    if (count > 96) count = 96;
    return (jint)(columns | (px << 8) | (count << 16));
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_legacy_Workspace_plan(
        JNIEnv *, jclass, jint width, jint height, jint density, jint heap) {
    return layout(width, height, density, heap);
}

#include <stdint.h>
#include <stddef.h>
#include "catalog.h"
#include "geometry.h"
#include "../../shim/legacy_platform.h"

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_legacy_Workspace_platform(
        JNIEnv *env, jclass cls, jint sdk) {
    (void)env;
    (void)cls;
    return legacy_platform(sdk);
}

JNIEXPORT jboolean JNICALL Java_org_glassyass_launcher_legacy_Workspace_geometry(
        JNIEnv *env, jclass cls, jintArray metrics) {
    (void)cls;
    if (!metrics || (*env)->GetArrayLength(env, metrics) < LEGACY_METRICS) return JNI_FALSE;
    jint values[LEGACY_METRICS];
    (*env)->GetIntArrayRegion(env, metrics, 0, LEGACY_METRICS, values);
    if ((*env)->ExceptionCheck(env) || !legacy_geometry(values)) return JNI_FALSE;
    (*env)->SetIntArrayRegion(env, metrics, 0, LEGACY_GEOMETRY, values);
    return JNI_TRUE;
}

static bool batch(JNIEnv *env, jobject buffer, LegacyCatalog *c, bool sorted) {
    if (!buffer) return false;
    jlong size = (*env)->GetDirectBufferCapacity(env, buffer);
    if (size < 0 || size > 0x7fffffff) return false;
    return legacy_catalog(c, (*env)->GetDirectBufferAddress(env, buffer), (unsigned)size, sorted);
}

JNIEXPORT jboolean JNICALL Java_org_glassyass_launcher_legacy_Workspace_arrange(
        JNIEnv *env, jclass cls, jobject buffer) {
    (void)cls;
    LegacyCatalog c;
    if (!batch(env, buffer, &c, false)) return JNI_FALSE;
    legacy_sort(&c);
    return JNI_TRUE;
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_legacy_Workspace_select(
        JNIEnv *env, jclass cls, jobject buffer, jstring text, jboolean dock) {
    (void)cls;
    LegacyCatalog c;
    if (!batch(env, buffer, &c, true) || (!text && !dock)) return -1;
    unsigned length = text ? (unsigned)(*env)->GetStringLength(env, text) : 0;
    const jchar *p = text ? (*env)->GetStringChars(env, text, NULL) : NULL;
    if (text && !p) return -1;
    LegacyText input = {p, length};
    int count = dock ? legacy_dock(&c, input) : (int)legacy_filter(&c, input);
    if (text) (*env)->ReleaseStringChars(env, text, p);
    return count;
}
