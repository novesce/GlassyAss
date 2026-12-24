// SPDX-License-Identifier: GPL-3.0-only
#include "glass/mobile.h"
#include "home.h"
#include "widgets.h"
#include "launcher_glass.h"
#include <android/bitmap.h>
#include <jni.h>
#include <math.h>
#include <stdlib.h>
#include <time.h>

#define API(f) Java_org_glassyass_launcher_Home_##f
#define STATE ((struct home *)(intptr_t)ptr)
JNIEXPORT void JNICALL API(trimOptics)(JNIEnv *env, jclass cl) {
    scratch_trim();
}
JNIEXPORT jlong JNICALL API(create)(JNIEnv *env, jclass cl) {
    // Fault in the live touch state before the first gesture. This is one
    // kernel page, independent of the installed app count.
    struct area memory = area_new(sizeof(struct home), true);
    if (!memory.base)
        memory = area_new(sizeof(struct home), false);
    return (jlong)(intptr_t)memory.base;
}
JNIEXPORT void JNICALL API(destroy)(JNIEnv *env, jclass cl, jlong ptr) {
    if (ptr) {
        free((void *)STATE->folders);
        struct area memory = {(uint8_t *)STATE, sizeof *STATE, 0};
        area_free(&memory);
    }
}
// Copy the display inputs once per resize. The worker uses the same immutable
// snapshot as the touch map, even if rotation happens during a glass bake.
static bool profile(JNIEnv *env, jintArray layout, float density, struct grid *grid) {
    if (!layout || (*env)->GetArrayLength(env, layout) != 28 || density <= 0)
        return false;
    jint v[14];
    (*env)->GetIntArrayRegion(env, layout, 0, 14, v);
    if (v[0] <= v[4] + v[5] || v[1] <= v[2] + v[3])
        return false;
    struct display display = {.top = v[2],
                              .bottom = v[3],
                              .left = v[4],
                              .right = v[5],
                              .columns = v[6],
                              .pill_width = v[7],
                              .tablet = v[8],
                              .folded_out = v[9],
                              .rtl = v[10],
                              .fixed_labels = v[11] == 1,
                              .hide_labels = v[11] < 0};
    *grid = grid_profile(v[0], v[1], density, display, false, v[12]);
    grid_widgets(grid, v[13]);
    return true;
}
JNIEXPORT void JNICALL API(size)(JNIEnv *env, jclass cl, jlong ptr, jintArray layout, jfloat density,
                                 jint n, jboolean reduced, jbyteArray folderFlags) {
    struct grid g;
    if (!ptr || !profile(env, layout, density, &g))
        return;
    free((void *)STATE->folders);
    bool editing = STATE->editing;
    home_resize(STATE, g, n, reduced);
    STATE->editing = editing;
    jint extra[2];
    (*env)->GetIntArrayRegion(env, layout, 19, 2, extra);
    STATE->effect = extra[0];
    STATE->slop = extra[1];
    (*env)->GetIntArrayRegion(env, layout, 8, 2, extra);
    STATE->tablet = extra[0] && !extra[1];
    if (n > 0 && folderFlags && (*env)->GetArrayLength(env, folderFlags) == n) {
        unsigned char *flags = malloc(n);
        if (flags)
            (*env)->GetByteArrayRegion(env, folderFlags, 0, n, (jbyte *)flags);
        STATE->folders = flags;
    }
    jint insets[2];
    (*env)->GetIntArrayRegion(env, layout, 4, 2, insets);
    struct library_grid shelf = library_grid(g.width - insets[0] - insets[1], g.icon, density);
    STATE->panel_inset = (g.width - insets[0] - insets[1] - shelf.span) / 2;
    jint dimensions[] = {shelf.cols, shelf.side, shelf.gap, shelf.span, shelf.icon, shelf.mini, g.cell_h};
    (*env)->SetIntArrayRegion(env, layout, 21, 7, dimensions);
    jint out[] = {g.label, g.icon, g.dock_count, g.cols, g.cell_w};
    (*env)->SetIntArrayRegion(env, layout, 14, 5, out);
}
JNIEXPORT jint JNICALL API(boundaries)(JNIEnv *env, jclass cl, jlong ptr) {
    return ptr ? home_edges(STATE) : -1;
}
// Capture route once. The child workspace receives CANCEL at capture.
// Reuse one small result array for the entire gesture.
JNIEXPORT jint JNICALL API(panelMotion)(JNIEnv *env, jclass cl, jlong ptr, jint action, jint edges,
                                        jint current, jfloat origin, jint slop, jfloat dx, jfloat dy,
                                        jlong ms, jfloatArray output) {
    if (!ptr || !STATE->pages)
        return 0;
    struct panel_motion *m = &STATE->panel;
    if (action == 0 || action == 3) {
        if (slop > 0)
            STATE->touch_slop = slop;
        int kind = action == 3 ? current : panel_pick(dx, dy, slop, edges & 1, edges & 2, current, origin);
        if (!kind || (action == 0 && !current && home_edges(STATE) < 0))
            return 0;
        float major = kind == PANEL_SEARCH ? dy : kind == PANEL_LIBRARY ? -dx : dx;
        *m = (struct panel_motion){
            .kind = kind,
            .slop = copysignf(slop, major),
            .origin = origin,
            .position = origin,
            .span = panel_span(kind, STATE->g.width, STATE->g.height, STATE->panel_inset, STATE->g.cell_w)};
    }
    if (!m->kind)
        return 0;
    jfloat result[5] = {origin, m->span};
    if (action == 2) {
        struct panel_release r = panel_end(m);
        result[0] = r.projected;
        result[2] = r.open;
        result[3] = r.duration;
        result[4] = r.fast;
    } else if (action != 3)
        result[0] = panel_move(m, dx, dy, ms);
    (*env)->SetFloatArrayRegion(env, output, 0, 5, result);
    return m->kind;
}
JNIEXPORT void JNICALL API(releaseVelocity)(JNIEnv *env, jclass cl, jlong ptr, jint speed) {
    if (ptr)
        STATE->velocity = speed;
}
JNIEXPORT jfloat JNICALL API(pull)(JNIEnv *env, jclass cl, jfloat ratio) { return library_pull(ratio); }
JNIEXPORT jfloat JNICALL API(pullReturn)(JNIEnv *env, jclass cl, jfloat elapsed) {
    return library_return(elapsed);
}
JNIEXPORT jint JNICALL API(folderPixel)(JNIEnv *env, jclass cl, jint raw, jint width, jint pages) {
    return page_pixel(raw, width, pages);
}
JNIEXPORT jintArray JNICALL API(releasePage)(JNIEnv *env, jclass cl, jint start, jint pages, jint width,
                                             jint raw, jfloat delta, jfloat travel, jint v, jfloat density,
                                             jint slop, jboolean tablet) {
    struct release r = page_release(start, pages, width, raw, delta, travel, v, density, slop, tablet);
    jint values[] = {r.target, r.ms};
    jintArray out = (*env)->NewIntArray(env, 2);
    if (out)
        (*env)->SetIntArrayRegion(env, out, 0, 2, values);
    return out;
}
static int64_t tick(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}
JNIEXPORT jint JNICALL API(touch)(JNIEnv *env, jclass cl, jlong ptr, jint type, jfloat x, jfloat y,
                                  jlong ms, jintArray pair) {
    if (!ptr || STATE->pages == 0)
        return NONE;
    int r = input(STATE, type, x, y, ms ? ms * 1000000 : tick());
    if (type == DOWN) {
        // Schedule the short icon hold separately from empty-space editing.
        jint delay = STATE->indicator_down ? -1 : STATE->press >= 0 ? 300 : 0;
        (*env)->SetIntArrayRegion(env, pair, 0, 1, &delay);
    }
    if (r <= CONTEXT) {
        jint data[2] = {STATE->src, STATE->dst};
        (*env)->SetIntArrayRegion(env, pair, 0, 2, data);
    }
    return r;
}
JNIEXPORT jint JNICALL API(scene)(JNIEnv *env, jclass cl, jlong ptr, jobject buf) {
    if (!ptr || STATE->pages == 0 ||
        (*env)->GetDirectBufferCapacity(env, buf) < (jlong)(sizeof(struct command) * MAX_COMMANDS))
        return 0;
    struct command *frames = (*env)->GetDirectBufferAddress(env, buf);
    if (!frames)
        return 0;
    int64_t now = tick();
    int count = render(STATE, frames, now);
    frames[MAX_COMMANDS - 1].flags = wait_ms(STATE, now);
    frames[MAX_COMMANDS - 1].alpha = STATE->haptic;
    STATE->haptic = false;
    return animating(STATE) ? -count : count;
}
JNIEXPORT jboolean JNICALL API(bake)(JNIEnv *env, jclass cl, jobject base, jobject glass, jfloat d,
                                     jintArray layout, jint palette, jintArray options) {
    struct grid g;
    if (!profile(env, layout, d, &g))
        return JNI_FALSE;
    if (!options || (*env)->GetArrayLength(env, options) != 19)
        return JNI_FALSE;
    jint settings[19];
    (*env)->GetIntArrayRegion(env, options, 0, 19, settings);
    AndroidBitmapInfo a, b;
    if (AndroidBitmap_getInfo(env, base, &a) || AndroidBitmap_getInfo(env, glass, &b) ||
        a.format != ANDROID_BITMAP_FORMAT_RGBA_8888 || a.format != b.format || a.width != b.width ||
        a.height != b.height || a.stride != a.width * 4 || a.stride != b.stride)
        return JNI_FALSE;
    uint32_t *src, *out;
    if (AndroidBitmap_lockPixels(env, base, (void **)&src))
        return JNI_FALSE;
    if (AndroidBitmap_lockPixels(env, glass, (void **)&out)) {
        AndroidBitmap_unlockPixels(env, base);
        return JNI_FALSE;
    }
    float sx = a.width / g.width, sy = a.height / g.height;
    g.width = a.width;
    g.height = a.height;
    g.scale *= sx;
    struct rect *boxes[] = {&g.dock, &g.search, &g.clock, &g.month};
    for (int i = 0; i < 4; i++) {
        boxes[i]->x *= sx;
        boxes[i]->y *= sy;
        boxes[i]->w *= sx;
        boxes[i]->h *= sy;
    }
    bool ok = paint_scene(&g, src, out, palette, settings);
    AndroidBitmap_unlockPixels(env, glass);
    AndroidBitmap_unlockPixels(env, base);
    return ok;
}
JNIEXPORT jboolean JNICALL API(blurPanel)(JNIEnv *env, jclass cl, jobject base) {
    AndroidBitmapInfo a;
    uint32_t *pixels;
    if (AndroidBitmap_getInfo(env, base, &a) || a.format != ANDROID_BITMAP_FORMAT_RGBA_8888 ||
        a.stride != a.width * 4 || AndroidBitmap_lockPixels(env, base, (void **)&pixels))
        return JNI_FALSE;
    bool ok = panel_blur(pixels, a.width, a.height);
    AndroidBitmap_unlockPixels(env, base);
    return ok;
}
JNIEXPORT jboolean JNICALL API(lens)(JNIEnv *env, jclass cl, jobject base, jobject out, jint pad,
                                     jfloat radius, jfloat depth, jfloat density, jintArray options) {
    AndroidBitmapInfo a, b;
    if (!options || (*env)->GetArrayLength(env, options) != 19 || AndroidBitmap_getInfo(env, base, &a) ||
        AndroidBitmap_getInfo(env, out, &b) || a.format != ANDROID_BITMAP_FORMAT_RGBA_8888 ||
        b.format != a.format || a.stride != a.width * 4 || b.stride != a.stride || a.width != b.width ||
        a.height != b.height)
        return JNI_FALSE;
    jint settings[19];
    (*env)->GetIntArrayRegion(env, options, 0, 19, settings);
    uint32_t *src, *dst;
    if (AndroidBitmap_lockPixels(env, base, (void **)&src))
        return JNI_FALSE;
    bool ok = false;
    if (!AndroidBitmap_lockPixels(env, out, (void **)&dst)) {
        ok = paint_lens(src, dst, a.width, a.height, pad, radius, depth, density, settings);
        AndroidBitmap_unlockPixels(env, out);
    }
    AndroidBitmap_unlockPixels(env, base);
    return ok;
}
JNIEXPORT jintArray JNICALL API(order)(JNIEnv *env, jclass cl, jintArray codes, jint columns, jint dock) {
    int n = (*env)->GetArrayLength(env, codes);
    jintArray result = (*env)->NewIntArray(env, n);
    if (!result || !n)
        return result;
    jint *src = (*env)->GetIntArrayElements(env, codes, NULL);
    if (!src)
        return NULL;
    jint *out = (*env)->GetIntArrayElements(env, result, NULL);
    if (out) {
        for (int i = 0; i < n; i++)
            if (src[i] >= 1000) {
                int kind = src[i] / 100 - 10;
                src[i] = 100 * workspace_slot(kind, columns, dock) + src[i] % 100;
            }
        workspace_order(src, n, out);
        (*env)->ReleaseIntArrayElements(env, result, out, 0);
    }
    (*env)->ReleaseIntArrayElements(env, codes, src, JNI_ABORT);
    return result;
}
JNIEXPORT jint JNICALL API(googleRank)(JNIEnv *env, jclass cl, jstring name) {
    const char *s = (*env)->GetStringUTFChars(env, name, NULL);
    if (!s)
        return -1;
    int rank = google_rank(s);
    (*env)->ReleaseStringUTFChars(env, name, s);
    return rank;
}

JNIEXPORT jboolean JNICALL API(iconCrop)(JNIEnv *env, jclass cl, jobject bitmap, jintArray out) {
    AndroidBitmapInfo info;
    void *pixels;
    if (!bitmap || !out || (*env)->GetArrayLength(env, out) < 4 ||
        AndroidBitmap_getInfo(env, bitmap, &info) || info.width != info.height ||
        info.format != ANDROID_BITMAP_FORMAT_RGBA_8888 || info.width > 4096 ||
        AndroidBitmap_lockPixels(env, bitmap, &pixels))
        return JNI_FALSE;
    struct icon_fit box = icon_fit(pixels, info.stride, info.width);
    AndroidBitmap_unlockPixels(env, bitmap);
    jint coords[] = {box.left, box.top, box.right, box.bottom};
    (*env)->SetIntArrayRegion(env, out, 0, 4, coords);
    return box.fill;
}

JNIEXPORT jboolean JNICALL API(rim)(JNIEnv *env, jclass cl, jobject output, jfloat radius,
                                    jfloat density, jint argb, jboolean control) {
    AndroidBitmapInfo info;
    if (!output || AndroidBitmap_getInfo(env, output, &info) ||
        info.format != ANDROID_BITMAP_FORMAT_RGBA_8888 || info.stride != info.width * 4)
        return JNI_FALSE;
    uint32_t *pixels;
    if (AndroidBitmap_lockPixels(env, output, (void **)&pixels))
        return JNI_FALSE;
    bool ok = launcher_rim(pixels, info.width, info.height, radius, density, (uint32_t)argb, control);
    AndroidBitmap_unlockPixels(env, output);
    return ok;
}

JNIEXPORT jboolean JNICALL API(iconRim)(JNIEnv *env, jclass cl, jobject output, jfloat density,
                                        jintArray options) {
    AndroidBitmapInfo info;
    if (!options || (*env)->GetArrayLength(env, options) != 19 || !output ||
        AndroidBitmap_getInfo(env, output, &info) || info.width != info.height ||
        info.format != ANDROID_BITMAP_FORMAT_RGBA_8888 || info.stride != info.width * 4)
        return JNI_FALSE;
    jint style[19];
    (*env)->GetIntArrayRegion(env, options, 0, 19, style);
    uint32_t *pixels;
    if (AndroidBitmap_lockPixels(env, output, (void **)&pixels))
        return JNI_FALSE;
    bool ok = paint_icon_rim(pixels, info.width, density, style);
    AndroidBitmap_unlockPixels(env, output);
    return ok;
}

JNIEXPORT jintArray JNICALL Java_org_glassyass_launcher_LibraryGlass_material(
    JNIEnv *env, jclass cl, jintArray settings, jint fill) {
    if (!settings || (*env)->GetArrayLength(env, settings) != 19)
        return NULL;
    jint p[19];
    (*env)->GetIntArrayRegion(env, settings, 0, 19, p);
    struct library_mix m = library_mix(p, (uint32_t)fill);
    jint values[] = {m.blur, (jint)m.tint, m.alpha};
    jintArray result = (*env)->NewIntArray(env, 3);
    if (result)
        (*env)->SetIntArrayRegion(env, result, 0, 3, values);
    return result;
}

JNIEXPORT jfloat JNICALL Java_org_glassyass_launcher_LibraryGlass_mesh(
    JNIEnv *env, jclass cl, jint side, jfloat radius, jfloat density, jintArray settings,
    jint divisions, jfloatArray xy, jfloatArray uv, jshortArray triangles) {
    if (divisions < 2 || divisions > 64 || !settings || !xy || !uv || !triangles ||
        (*env)->GetArrayLength(env, settings) != 19)
        return -1;
    int pairs = 2 * (divisions + 1) * (divisions + 1), indices = 6 * divisions * divisions;
    if ((*env)->GetArrayLength(env, xy) != pairs || (*env)->GetArrayLength(env, uv) != pairs ||
        (*env)->GetArrayLength(env, triangles) != indices)
        return -1;
    jint p[19];
    (*env)->GetIntArrayRegion(env, settings, 0, 19, p);
    float result = -1;
    jfloat *vertices = (*env)->GetFloatArrayElements(env, xy, NULL);
    if (!vertices)
        return -1;
    jfloat *tex = (*env)->GetFloatArrayElements(env, uv, NULL);
    if (tex) {
        jshort *faces = (*env)->GetShortArrayElements(env, triangles, NULL);
        if (faces) {
            result = library_mesh(side, radius, density, p, divisions, vertices, tex, faces);
            (*env)->ReleaseShortArrayElements(env, triangles, faces, 0);
        }
        (*env)->ReleaseFloatArrayElements(env, uv, tex, 0);
    }
    (*env)->ReleaseFloatArrayElements(env, xy, vertices, 0);
    return result;
}

JNIEXPORT jfloatArray JNICALL API(dial)(JNIEnv *env, jclass cls, jboolean icon) {
    float values[DIAL_FLOATS];
    clock_dial(icon, values);
    jfloatArray result = (*env)->NewFloatArray(env, DIAL_FLOATS);
    if (result)
        (*env)->SetFloatArrayRegion(env, result, 0, DIAL_FLOATS, values);
    return result;
}

JNIEXPORT jfloatArray JNICALL API(monthLayout)(JNIEnv *env, jclass cls, jint first, jint days,
                                               jfloat header, jint width, jint height) {
    float values[MONTH_FLOATS] = {0};
    if (!month_layout(first, days, header, width, height, values))
        return NULL;
    jfloatArray result = (*env)->NewFloatArray(env, MONTH_FLOATS);
    if (result)
        (*env)->SetFloatArrayRegion(env, result, 0, MONTH_FLOATS, values);
    return result;
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_EditMotion_pose(JNIEnv *env, jclass cls,
        jint slot, jboolean widget, jlong elapsed, jfloatArray out) {
    float values[3];
    edit_pose(slot, widget, elapsed, values);
    (*env)->SetFloatArrayRegion(env, out, 0, 3, values);
}
