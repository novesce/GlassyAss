// SPDX-License-Identifier: GPL-3.0-only
#include "control_layout.h"
#include <jni.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#define API(f) Java_org_glassyass_launcher_ControlPanel_##f

static_assert(offsetof(struct control_parts, wide) == 20 * 4 &&
              offsetof(struct control_parts, detail_color) == 36 * 4 &&
              offsetof(struct control_parts, radio) == 42 * 4 &&
              sizeof(struct control_parts) == 84 * 4, "ControlPanel part offsets");

JNIEXPORT void JNICALL API(layout)(JNIEnv *env, jclass, jintArray out, jint w, jint h,
                                    jboolean tablet, jint count, jint target) {
    jint words[CC_LAYOUT_WORDS];
    int n = control_panel_layout(words,w,h,tablet,count,target);
    if (n) (*env)->SetIntArrayRegion(env,out,0,n,words);
}

JNIEXPORT jint JNICALL API(sample)(JNIEnv *env, jclass, jobject buffer, jint active, jint battery,
        jint timeout, jint volume, jint maximum, jboolean playing, jlong position, jlong duration) {
    static_assert(sizeof(struct control_sample) == 40 && offsetof(struct control_sample, elapsed) == 24);
    static_assert(offsetof(struct control_panel, pending) == 48 &&
                  offsetof(struct control_panel, name) == 72 &&
                  offsetof(struct control_panel, bars) == 88 &&
                  offsetof(struct control_panel, radios) == 124 &&
                  offsetof(struct control_panel, button_ink) == 172 &&
                  sizeof(struct control_panel) == 192, "ControlPanel snapshot");
    if (!buffer) return 0;
    jlong bytes = (*env)->GetDirectBufferCapacity(env, buffer);
    if (bytes != sizeof(struct control_sample) && bytes != sizeof(struct control_panel)) return 0;
    void *ptr = (*env)->GetDirectBufferAddress(env, buffer);
    if (!ptr || (uintptr_t)ptr % alignof(struct control_panel)) return 0;
    int dirty = control_refresh(ptr, active, battery, timeout, volume, maximum, playing, position, duration);
    if (bytes == sizeof(struct control_panel)) control_present(ptr, dirty);
    return dirty;
}

JNIEXPORT jint JNICALL API(samplePlayback)(JNIEnv *env, jclass, jobject buffer, jint active, jint battery,
        jint timeout, jint volume, jint maximum, jboolean playing, jlong position, jlong duration,
        jlong updated, jlong now, jfloat speed, jboolean initial, jboolean title, jboolean artist,
        jboolean title_changed, jboolean artist_changed, jboolean visible) {
    if (!buffer || (*env)->GetDirectBufferCapacity(env, buffer) != sizeof(struct control_panel)) return 0;
    struct control_panel *p = (*env)->GetDirectBufferAddress(env, buffer);
    if (!p || (uintptr_t)p % alignof(struct control_panel)) return 0;
    int64_t ms = control_position(position, updated, now, speed, duration);
    int dirty = control_refresh(&p->sample, active, battery, timeout, volume, maximum, playing, ms, duration);
    p->initial = initial;
    control_present(p, dirty);
    return control_media_plan(p, initial, dirty, title, artist, title_changed, artist_changed, visible);
}

static_assert(sizeof(struct control_meter) == 16 && offsetof(struct control_meter, level) == 0,
              "Meter drag state");
JNIEXPORT jint JNICALL API(meterStep)(JNIEnv *env, jclass, jobject buffer, jint event, jfloat y,
        jint progress, jint height, jint slop, jboolean pressed, jboolean sound, jboolean expanded) {
    if (!buffer || (*env)->GetDirectBufferCapacity(env, buffer) != sizeof(struct control_meter))
        return 0;
    void *data = (*env)->GetDirectBufferAddress(env, buffer);
    if (!data || (uintptr_t)data % alignof(struct control_meter)) return 0;
    int effects = control_meter_step(data, event, y, progress, height, slop, pressed, sound, expanded);
    return control_meter_actions(effects);
}
JNIEXPORT jint JNICALL API(level)(JNIEnv *, jclass, jint start, jfloat dy, jint height) {
    return control_level(start, dy, height);
}
JNIEXPORT jint JNICALL API(timeout)(JNIEnv *, jclass, jint seconds) {
    return control_timeout(seconds);
}

// The pager owns a native-order direct buffer. Only the frame prefix is
// consumed by Java, while the rest is opaque gesture and animation state.
static_assert(sizeof(float) == 4 && sizeof(int) == 4, "32-bit view words");
static_assert(offsetof(struct control_pager, visible) == 12 &&
               offsetof(struct control_pager, tracking) == 24 &&
               offsetof(struct control_pager, moved) == 80, "pager frame");
static_assert(sizeof(struct zero_layout) == 58 * 4, "zero page layout");

static struct control_pager *pager(JNIEnv *env, jobject buffer) {
    if (!buffer || (*env)->GetDirectBufferCapacity(env, buffer) != (jlong)sizeof(struct control_pager))
        return nullptr;
    void *ptr = (*env)->GetDirectBufferAddress(env, buffer);
    return (uintptr_t)ptr % alignof(struct control_pager) ? nullptr : ptr;
}

JNIEXPORT jintArray JNICALL API(presets)(JNIEnv *env, jclass) {
    jint words[CC_PRESET_WORDS];
    control_preset_words(words);
    jsize count = sizeof words / sizeof *words;
    jintArray out = (*env)->NewIntArray(env, count);
    if (out) (*env)->SetIntArrayRegion(env, out, 0, count, words);
    return out;
}

JNIEXPORT jint JNICALL API(pagerBytes)(JNIEnv *, jclass) {
    return sizeof(struct control_pager);
}

JNIEXPORT jlong JNICALL API(pagerInit)(JNIEnv *env, jclass, jobject buffer, jint width, jint height,
                                     jint slop, jfloat density) {
    struct control_pager *p = pager(env, buffer);
    if (!p) return 0;
    control_pager_init(p, width, height, slop, density);
    return control_page_actions(p, CC_DISPLAY, true);
}

JNIEXPORT jlong JNICALL API(pagerStep)(JNIEnv *env, jclass, jobject buffer, jint event, jfloat x,
                                     jfloat y, jint value, jboolean reduced) {
    struct control_pager *p = pager(env, buffer);
    if (!p) return 0;
    int effects = control_pager_step(p, event, x, y, value, reduced);
    return control_page_actions(p, effects, false);
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_ZeroPage_measure(
        JNIEnv *env, jclass, jobject buffer, jint width, jint fallback, jint height,
        jint pitch, jint row, jint icon, jint inset, jint smallest_dp, jint width_dp,
        jint columns, jboolean landscape, jfloat density) {
    if (!buffer || (*env)->GetDirectBufferCapacity(env, buffer) != (jlong)sizeof(struct zero_layout))
        return;
    void *out = (*env)->GetDirectBufferAddress(env, buffer);
    if (!out) return;
    struct zero_screen s = {width, fallback, height, pitch, row, icon, inset,
                            smallest_dp, width_dp, columns, landscape, density};
    struct zero_layout layout = zero_layout(s);
    memcpy(out, &layout, sizeof layout);
}

JNIEXPORT jbyteArray JNICALL Java_org_glassyass_launcher_ControlGlyphs_vectors(
        JNIEnv *env, jclass, jfloatArray table) {
    if (!table || (*env)->GetArrayLength(env,table) != CV_TABLE) return nullptr;
    struct control_art art = {};
    int n = control_art(&art);
    if (!n) return nullptr;
    jbyteArray out = (*env)->NewByteArray(env,n);
    if (out) {
        (*env)->SetByteArrayRegion(env,out,0,n,art.code);
        (*env)->SetFloatArrayRegion(env,table,0,CV_TABLE,art.table);
    }
    return out;
}

JNIEXPORT jstring JNICALL Java_org_glassyass_launcher_ControlGlyphs_directory(JNIEnv *env, jclass) {
    jchar entries[CC_DIRECTORY];
    int n=control_directory(entries);
    return n ? (*env)->NewString(env,entries,n) : nullptr;
}

JNIEXPORT jstring JNICALL Java_org_glassyass_launcher_ControlGlyphs_actions(
        JNIEnv *env, jclass, jintArray probes) {
    jchar text[CC_ACTION_CHARS];
    jint fields[CC_PROBES] = {};
    int n = control_actions(text, fields);
    if (!n || !probes) return nullptr;
    (*env)->SetIntArrayRegion(env, probes, 0, CC_PROBES, fields);
    return (*env)->ExceptionCheck(env) ? nullptr : (*env)->NewString(env, text, n);
}
