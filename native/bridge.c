// SPDX-License-Identifier: GPL-3.0-only
#include "trace_scope.h"
#include "ported.h"
#include "glass/mobile.h"
#include "power.h"
#include "home.h"
#include "contact.h"
#include "pane.h"
#include "wallpaper.h"
#include "surface_plan.h"
#include "scene_cache.h"
#include "launch.h"
#include "widgets.h"
#include "launcher_glass.h"
#include "box.h"
#include <android/bitmap.h>
#include <jni.h>
#include <math.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <sys/sysinfo.h>
#include <sched.h>

#define API(f) Java_org_glassyass_launcher_Home_##f
#define STATE ((struct home *)(intptr_t)ptr)
#define POWER(f) Java_org_glassyass_launcher_PowerBudget_##f
JNIEXPORT jint JNICALL POWER(detect)(JNIEnv *, jclass, jboolean low, jint heap, jint api,
                                    jboolean emulator, jint selected) {
    struct sysinfo ram;
    uint64_t bytes = sysinfo(&ram) == 0 ? (uint64_t)ram.totalram * ram.mem_unit : 0;
    int mode = automatic_mode(low, bytes, sysconf(_SC_NPROCESSORS_CONF), heap, api);
#if defined(__x86_64__) || defined(__i386__)
    emulator = true;
#endif
    return power_profile(mode, heap, low, emulator, selected);
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_Wallpapers_size(JNIEnv *, jclass, jint w, jint h, jint limit) {
    return (jint)wallpaper_size(w, h, limit);
}

JNIEXPORT jint JNICALL POWER(shift)(JNIEnv *env, jclass cls, jint w, jint h, jboolean tiny) {
    return wallpaper_shift(w, h, tiny);
}

// Only on panel setup or a trim request, never in the scroll loop.
JNIEXPORT jint JNICALL POWER(canvasPlan)(JNIEnv *env, jclass cls, jlong heap, jlong available,
                                         jint width, jint height, jint span, jint pitch,
                                         jboolean trimming, jint plan) {
    struct sysinfo ram;
    if (heap <= 0 || available <= 0 || sysinfo(&ram) != 0) return 0;
    uint64_t total = (uint64_t)ram.totalram * ram.mem_unit;
    uint64_t free_ram = (uint64_t)ram.freeram * ram.mem_unit;
    long page = sysconf(_SC_PAGESIZE);
    if (port_energy_mode(plan) == FAST)
        return solid_layers(total, free_ram, heap, available, page, width, height, span, pitch);
    if (trimming)
        return retained_canvas(total, free_ram, heap, available, page, width, height);
    return software_layers(total, heap, available, page, width, height, span, pitch);
}

// The offscreen icon tail has no display deadline. Batch scheduling yields
// wakeup preference to interactive tasks. Never touch UI or RenderThread.
JNIEXPORT jboolean JNICALL POWER(batchWorker)(JNIEnv *env, jclass cls, jboolean enable) {
#ifdef SCHED_BATCH
    int from = enable ? SCHED_OTHER : SCHED_BATCH;
    if (sched_getscheduler(0) == from) {
        const struct sched_param param = {};
        return sched_setscheduler(0, enable ? SCHED_BATCH : SCHED_OTHER, &param) == 0;
    }
#endif
    return JNI_FALSE;
}

JNIEXPORT jint JNICALL POWER(configure)(JNIEnv *, jclass, jint plan, jboolean hot,
                                       jboolean hidden, jint api) {
    struct power_policy policy = power_policy(plan, hot, hidden, api);
    atomic_store_explicit(&render_flags, policy.flags, memory_order_relaxed);
    if (policy.flags & (LOW_MEMORY | OFFSCREEN)) scratch_trim();
    return policy.permits;
}
JNIEXPORT void JNICALL Java_org_glassyass_launcher_Surface_sceneIdle(JNIEnv *env, jclass cl) {
    scratch_idle();
}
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
        struct area memory = {.base = (uint8_t *)STATE, .mapped = sizeof *STATE};
        area_free(&memory);
    }
}
// Copy the display inputs once per resize. The worker uses the same immutable
// snapshot as the touch map, even if rotation happens during a glass bake.
enum { WIDGET_BASE = 30, PROFILE_WORDS = 41 };
static bool profile(JNIEnv *env, jintArray layout, float density, struct grid *grid, jint *v) {
    if (!layout || (*env)->GetArrayLength(env, layout) != PROFILE_WORDS || density <= 0)
        return false;
    (*env)->GetIntArrayRegion(env, layout, 0, PROFILE_WORDS, v);
    if (v[0] <= v[4] + v[5] || v[1] <= v[2] + v[3])
        return false;
    struct display display = {.top = v[2],
                              .bottom = v[3],
                              .left = v[4],
                              .right = v[5],
                              .columns = v[6],
                              .pill_width = v[7],
                              .tablet = v[8] != 0,
                              .large_tablet = v[8] == 2,
                              .folded_out = v[9],
                              .rtl = v[10],
                              .fixed_labels = v[11] == 1,
                              .hide_labels = v[11] < 0};
    *grid = grid_profile(v[0], v[1], density, display, false, v[12]);
    grid_rows(grid, v[28], v[29]);
    grid->prefer_right = v[38] == -1; // Edit hint on input, grid rows on output.
    for (int i = 0; i < 2; ++i) {
        const jint *r = v + WIDGET_BASE + 4 * i;
        grid->requested[i] = (struct widget_cells){r[0], r[1], r[2], r[3]};
    }
    grid_widgets(grid, v[13]);
    return true;
}
// Preview from a separate Home scene, with no writes to the live pager.
// The output is a single compact batch of normalized rectangles.
JNIEXPORT jint JNICALL Java_org_glassyass_launcher_SettingsPreview_grid(
        JNIEnv *env, jclass cls, jintArray layout, jfloat density, jfloatArray tiles) {
    jint v[PROFILE_WORDS];
    struct grid g;
    if (!tiles || !profile(env, layout, density, &g, v)) return 0;
    struct home s = {};
    struct command scene[MAX_COMMANDS];
    float rects[MAX_COMMANDS * 5];
    home_resize(&s, g, g.first + g.dock_count, true);
    int n = render(&s, scene, 0);
    int k = 0;
    for (int i = 0; i < n; ++i) {
        const struct command *c = &scene[i];
        if (c->kind != ICON && c->kind != MONTH && c->kind != CLOCK && c->kind != SEARCH)
            continue;
        rects[k++] = c->x / g.width;
        rects[k++] = c->y / g.height;
        rects[k++] = (c->x + c->w) / g.width;
        rects[k++] = (c->y + c->h) / g.height;
        rects[k++] = (c->kind == SEARCH ? .5f * c->h : .23f * fminf(c->w, c->h)) / g.width;
    }
    if (k > (*env)->GetArrayLength(env, tiles)) return 0;
    (*env)->SetFloatArrayRegion(env, tiles, 0, k, rects);
    return (g.cols << 24) | (g.rows << 16) | k;
}

JNIEXPORT jint JNICALL API(dockPins)(JNIEnv *env, jclass cl, jlong ptr, jint pins) {
    if (!ptr) return 0;
    if (pins >= 0 && pins <= GRID_MAX_ROWS) STATE->dock_limit = pins + 1;
    return STATE->dock_capacity;
}
JNIEXPORT jint JNICALL API(pageAnchor)(JNIEnv *, jclass, jlong ptr) {
    return ptr ? home_anchor(STATE) : 0;
}
JNIEXPORT void JNICALL API(size)(JNIEnv *env, jclass cl, jlong ptr, jintArray layout, jfloat density,
                                 jint n, jboolean reduced, jbyteArray folderFlags, jint suggestions, jintArray tray, jint anchor) {
    jint v[PROFILE_WORDS];
    struct grid g;
    if (!ptr || !profile(env, layout, density, &g, v))
        return;
    free((void *)STATE->folders);
    bool editing = STATE->editing;
    home_resize(STATE, g, n, reduced);
    if (anchor>0) home_restore(STATE,anchor);
    jint strip[TRAY_WORDS];
    grid_tray(&STATE->g, STATE->g.dock_count, suggestions, strip);
    if (tray && (*env)->GetArrayLength(env, tray) == TRAY_WORDS)
        (*env)->SetIntArrayRegion(env, tray, 0, TRAY_WORDS, strip);
    STATE->editing = editing;
    STATE->effect = v[19];
    STATE->slop = v[20];
    // Word 21 contains Android touch slop on input, shelf columns on output.
    int inset = (int)(8.0 * density + .5);
    STATE->contact = (struct contact){
        .left = v[4] + inset, .top = v[2] + inset,
        .right = v[0] - v[5] - inset, .bottom = v[1] - v[3] - inset,
        .slop = v[21], .badge = NONE
    };
    if (n > 0 && folderFlags && (*env)->GetArrayLength(env, folderFlags) == n) {
        unsigned char *flags = malloc(n);
        if (flags)
            (*env)->GetByteArrayRegion(env, folderFlags, 0, n, (jbyte *)flags);
        STATE->folders = flags;
    }
    const int width = g.width - v[4] - v[5];
    struct library_grid shelf = library_grid(width, g.icon, density);
    STATE->panel_inset = (width - shelf.span) / 2;
    // Return the resolved cells for this viewport, followed by the grid
    // height in rows and the unpadded origin (y, x) used by cell().
    struct widget_cells a = g.slots[0], b = g.slots[1];
    jint result[] = {g.label, g.icon, STATE->g.dock_count, g.cols, g.cell_w, v[19], v[20],
                     shelf.cols, shelf.side, shelf.gap, shelf.span, shelf.icon, shelf.mini, g.cell_h,
                     v[28], v[29], a.col, a.row, a.w, a.h, b.col, b.row, b.w, b.h,
                     g.rows, grid_origin_y(&g), g.side};
    static_assert(sizeof result / sizeof *result == PROFILE_WORDS - 14, "Home.size profile");
    (*env)->SetIntArrayRegion(env, layout, 14, PROFILE_WORDS - 14, result);
}
static int64_t tick(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}
JNIEXPORT jint JNICALL API(touch)(JNIEnv *env, jclass cl, jlong ptr, jint type, jfloat x, jfloat y,
                                  jlong ms, jint velocity, jintArray pair) {
    if (!ptr || STATE->pages == 0)
        return NONE;
    if (type == UP) STATE->velocity = velocity;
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
static struct command *commands(JNIEnv *env, jobject buf) {
    if (!buf || (*env)->GetDirectBufferCapacity(env, buf) < (jlong)(sizeof(struct command) * MAX_COMMANDS))
        return nullptr;
    return (*env)->GetDirectBufferAddress(env, buf);
}
JNIEXPORT jint JNICALL Java_org_glassyass_launcher_Surface_accessibilityPlan(
        JNIEnv *env, jclass cl, jlong ptr, jint hosted, jintArray target) {
    if (!ptr || !target) return 0;
    jint snapshot[HOME_NODE_WORDS];
    int words = home_nodes(STATE, hosted, snapshot);
    if (words > (*env)->GetArrayLength(env,target)) return 0;
    if (words) (*env)->SetIntArrayRegion(env,target,0,words,snapshot);
    return words;
}
JNIEXPORT jint JNICALL Java_org_glassyass_launcher_Surface_contact(
        JNIEnv *env, jclass cl, jlong ptr, jint type, jfloat x, jfloat y, jlong ms,
        jint speed, jobject buf, jint count, jintArray pair) {
    TRACE_SCOPE("Home input");
    if (!ptr) return NONE;
    // Moves need neither buffer lookups nor writes back into the Java heap.
    bool test = (type == DOWN && STATE->editing) ||
                (type == UP && STATE->contact.badge != NONE);
    struct contact_result out = contact_event(STATE, type, x, y, ms ? ms * 1000000 : tick(),
        speed, test ? commands(env, buf) : nullptr, count);
    if (type == DOWN || (out.action <= CONTEXT && out.action != DROP_TIMER))
        (*env)->SetIntArrayRegion(env, pair, 0, 2, out.data);
    return out.action;
}
JNIEXPORT jint JNICALL API(launchPlan)(JNIEnv *env, jclass cl, jobject buf, jint count, jint slot,
                                       jint w, jint h, jboolean reduced, jboolean animate, jintArray box) {
    if (!box || (*env)->GetArrayLength(env, box) < 6)
        return LAUNCH_DEFAULT;
    jint origin[2];
    (*env)->GetIntArrayRegion(env, box, 0, 2, origin);
    struct launch_plan p = launch_plan(commands(env, buf), count, slot, w, h, origin[0], origin[1],
                                        reduced, animate);
    jint out[] = {p.left, p.top, p.right, p.bottom, p.x, p.y};
    (*env)->SetIntArrayRegion(env, box, 0, 6, out);
    return p.mode;
}
JNIEXPORT jfloatArray JNICALL Java_org_glassyass_launcher_LaunchZoom_plan(
        JNIEnv *env, jclass cls, jint w, jint h, jfloat density, jint x, jint y, jint width, jint height) {
    float rows[ZOOM_FLOATS];
    if (!launch_zoom(rows, w, h, density, (struct rect){x, y, width, height}))
        return nullptr;
    jfloatArray result = (*env)->NewFloatArray(env, ZOOM_FLOATS);
    if (result) (*env)->SetFloatArrayRegion(env, result, 0, ZOOM_FLOATS, rows);
    return result;
}
JNIEXPORT jint JNICALL API(badgeAt)(JNIEnv *env, jclass cl, jlong ptr, jobject buf, jint count,
                                   jfloat x, jfloat y) {
    return badge_at(STATE, commands(env, buf), count, x, y);
}
JNIEXPORT void JNICALL Java_org_glassyass_launcher_ShortcutMenu_place(
        JNIEnv *env, jclass cls, jintArray bounds, jfloat density) {
    jint a[10];
    if (!bounds || (*env)->GetArrayLength(env, bounds) < 10 || !(density > 0 && density <= 32))
        return;
    (*env)->GetIntArrayRegion(env, bounds, 0, 10, a);
    shortcut_rect(a, density);
    (*env)->SetIntArrayRegion(env, bounds, 0, 6, a);
}
// The touch scene and draw rows describe the same frame. Write both into
// the view's reusable direct buffers in one transition per draw.
JNIEXPORT jint JNICALL Java_org_glassyass_launcher_Surface_frameOffset(JNIEnv *env, jclass, jobject owner) {
    if (!owner || (*env)->GetDirectBufferCapacity(env, owner) <
            (jlong)(sizeof(struct dial_buffer) + alignof(struct dial_buffer) - 1)) return -1;
    void *base = (*env)->GetDirectBufferAddress(env, owner);
    return base ? dial_padding(base) : -1;
}

// Keep the signed motion result until Canvas lowering has consumed it.
// Even before the catalog is ready, lower an empty scene to reset timing,
// haptics and the command chain left by the previous frame.
static int home_scene(jlong ptr, jlong frame_ns, struct dial_buffer *batch,
        jint w, jint h, jint gw, jint gh, jfloat density, jfloat baseline, jfloat unit,
        jfloat search_width, jfloat search_baseline, jint roundness, jint seed, jlong elapsed,
        jboolean retained, jboolean launcher, jint second) {
    if (!ptr || !STATE->pages) return 0;
    struct command *frames = batch->scene;
    struct dial_row *draw = batch->draw;
    int64_t now = frame_ns > 0 ? frame_ns : tick();
    int count = render(STATE, frames, now);
    // Carry locate animation with the scene. It starts once the target
    // page has finished moving, without a second JNI call or Java timer.
    struct command *meta = &frames[MAX_COMMANDS - 1];
    meta->kind = frame_ns > 0 && elapsed < 0 ? home_repeat_us(STATE, now) : 0;
    meta->slot = NONE;
    if (STATE->locating && !STATE->duration) {
        if (!STATE->focus_ns) STATE->focus_ns = now;
        int64_t ms = (now - STATE->focus_ns) / 1000000;
        if (ms >= 800)
            STATE->locating = 0;
        else {
            struct spotlight p = locate_pose((int)ms, STATE->reduced);
            meta->slot = STATE->locating - 1;
            meta->x = p.scale;
            meta->y = p.dim;
        }
    }
    // emit() reserves the last row. Receive one frame's live Android
    // settings there, preserving the row size.
    uint32_t controls;
    memcpy(&controls, &draw[MAX_COMMANDS - 1], sizeof controls);
    controls |= (unsigned)STATE->g.dock_count << DOCK_SHIFT;
    struct wallpaper_pan pan = wallpaper_position(STATE->pages, STATE->page, controls & PAN_SKY, STATE->reduced);
    if (!(pan.extra > 0)) controls &= ~PAN_SKY;
    struct dial_view view = {.width = w, .height = h, .glass_width = gw, .glass_height = gh,
        .density = density, .baseline = baseline, .folder_unit = unit, .search_width = search_width,
        .search_baseline = search_baseline, .roundness = roundness, .seed = seed, .elapsed = elapsed,
        .retained = retained && meta->slot < 0, .launcher = launcher,
        .folders = STATE->folders, .item_count = STATE->count,
        .focus = (int)meta->slot + 1, .controls = (unsigned)controls,
        .page_tags = draw[MAX_COMMANDS - 1].words + CANVAS_PAGES, .second = second};
    if (!dial_frame(&view, frames, count, draw))
        return 0;
    meta->w=pan.left;
    meta->h=pan.extra;
    meta->flags = wait_ms(STATE, now);
    frames[MAX_COMMANDS - 1].alpha = STATE->haptic;
    STATE->haptic = false;
    return (STATE->locating || animating(STATE)) ? -count : count;
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_Surface_framePlan(
        JNIEnv *env, jclass, jlong ptr, jlong frame_ns, jobject buf,
        jint w, jint h, jint gw, jint gh, jfloat density, jfloat baseline, jfloat unit,
        jfloat search_width, jfloat search_baseline, jint roundness, jint seed, jlong elapsed,
        jboolean retained, jboolean launcher, jint shade, jboolean editing, jint second, jint time) {
    TRACE_SCOPE("Home frame");
    if (!buf || (*env)->GetDirectBufferCapacity(env, buf) != sizeof(struct dial_buffer))
        return INT32_MIN;
    void *base = (*env)->GetDirectBufferAddress(env, buf);
    if (!base || dial_padding(base)) return INT32_MIN;
    int result = home_scene(ptr, frame_ns, base, w, h, gw, gh, density, baseline, unit,
                            search_width, search_baseline, roundness, seed, elapsed, retained, launcher, second);
    struct surface_view view = {w, h, shade, density, editing};
    int count = surface_present(base, result, view, second, time);
    if (ptr && STATE->g.duo) {
        // surface_present already packed the invalidation flag into signals.
        // Reuse its scratch word for the first page's normalized displacement.
        struct dial_buffer *batch = base;
        batch->draw[MAX_COMMANDS-1].words[5]=STATE->page;
    }
    return count;
}
JNIEXPORT jint JNICALL API(bake)(JNIEnv *env, jclass cl, jobject base, jobject glass, jfloat d,
                                     jintArray layout, jint palette, jintArray options) {
    TRACE_SCOPE("Home textures");
    AndroidBitmapInfo a, b;
    if (!glass) {
        // Lightweight profiles only need the flattened wallpaper. Avoid a
        // second bitmap, grid construction and copying glass settings.
        if (AndroidBitmap_getInfo(env, base, &a) || a.format != ANDROID_BITMAP_FORMAT_RGBA_8888 ||
            !a.width || !a.height || a.width > 8192 || a.height > 8192 || a.stride != a.width * 4)
            return -1;
        if (palette >= 0) {
            uint32_t *pixels;
            if (AndroidBitmap_lockPixels(env, base, (void **)&pixels)) return -1;
            paint_art(pixels, a.width, a.height, palette);
            AndroidBitmap_unlockPixels(env, base);
        }
        return 0;
    }
    jint v[PROFILE_WORDS], settings[19];
    struct grid g;
    if (!profile(env, layout, d, &g, v) || !options || (*env)->GetArrayLength(env, options) != 19)
        return -1;
    // The immutable optics profile reuses the gesture slop word for the
    // suggested count. It participates in the disk cache key too.
    grid_tray(&g, v[16], v[20], nullptr);
    (*env)->GetIntArrayRegion(env, options, 0, 19, settings);
    if (AndroidBitmap_getInfo(env, base, &a) || AndroidBitmap_getInfo(env, glass, &b) ||
        a.format != ANDROID_BITMAP_FORMAT_RGBA_8888 || a.format != b.format || a.width != b.width ||
        a.height != b.height || a.stride != a.width * 4 || a.stride != b.stride)
        return -1;
    uint32_t *src, *out;
    if (AndroidBitmap_lockPixels(env, base, (void **)&src))
        return -1;
    if (AndroidBitmap_lockPixels(env, glass, (void **)&out)) {
        AndroidBitmap_unlockPixels(env, base);
        return -1;
    }
    unsigned crop_top = dial_glass_top(&g, a.height);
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
    // Both buffers are still locked here. Return the proven prefix in
    // the same call so the worker never has to lock or scan them again.
    struct scene_plane bg = {src, a.width, a.height, a.stride, (size_t)a.stride * a.height};
    struct scene_plane fg = {out, b.width, b.height, b.stride, (size_t)b.stride * b.height};
    jint rows = ok ? (jint)scene_shared_rows(bg, fg, crop_top) : -1;
    AndroidBitmap_unlockPixels(env, glass);
    AndroidBitmap_unlockPixels(env, base);
    return rows;
}
JNIEXPORT jboolean JNICALL Java_org_glassyass_launcher_Surface_lightPhoto(
        JNIEnv *env, jclass cls, jobject bitmap) {
    AndroidBitmapInfo a;
    uint32_t *pixels;
    if (AndroidBitmap_getInfo(env, bitmap, &a) || a.format!=ANDROID_BITMAP_FORMAT_RGBA_8888 ||
        a.width>8192 || a.height>8192 || a.stride!=a.width*4 ||
        AndroidBitmap_lockPixels(env, bitmap, (void **)&pixels)) return JNI_FALSE;
    bool light=wallpaper_light(pixels,a.width,a.height);
    AndroidBitmap_unlockPixels(env,bitmap);
    return light;
}
JNIEXPORT jboolean JNICALL API(blurBitmap)(JNIEnv *env, jclass cl, jobject base, jfloat density) {
    AndroidBitmapInfo a;
    uint32_t *pixels;
    if (AndroidBitmap_getInfo(env, base, &a) || a.format != ANDROID_BITMAP_FORMAT_RGBA_8888 ||
        a.stride != a.width * 4 || AndroidBitmap_lockPixels(env, base, (void **)&pixels))
        return JNI_FALSE;
    bool ok = density == 0 ? panel_blur(pixels, a.width, a.height)
                           : folder_blur(pixels, a.width, a.height, density);
    AndroidBitmap_unlockPixels(env, base);
    return ok;
}
JNIEXPORT jboolean JNICALL API(lens)(JNIEnv *env, jclass cl, jobject base, jobject out, jint pad,
                                     jfloat radius, jfloat depth, jfloat density, jintArray options,
                                     jfloat backdrop_blur) {
    TRACE_SCOPE("Lens");
    AndroidBitmapInfo a, b;
    int words = options ? (*env)->GetArrayLength(env, options) : 0;
    if ((words != PREFS_OPTICS && words != PANE_WORDS) || AndroidBitmap_getInfo(env, base, &a) ||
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
        // The navigation backdrop is a disposable viewport capture. Soften
        // text before refraction using the output as scratch. Never filter
        // the finished highlights or mutate shared wallpaper bitmaps.
        if (backdrop_blur > 0 && settings[2] > 0 && src != dst && a.width && a.height) {
            int r = (int)fminf(48, roundf(backdrop_blur * .57735f));
            if (r > 0) box_rgba(src, dst, a.width, a.height, r);
        }
        ok = paint_lens(src, dst, a.width, a.height, pad, radius, depth, density, settings);
        AndroidBitmap_unlockPixels(env, out);
    }
    AndroidBitmap_unlockPixels(env, base);
    return ok;
}
JNIEXPORT jboolean JNICALL Java_org_glassyass_launcher_Artwork_iconCrop(
        JNIEnv *env, jclass cl, jobject bitmap, jfloatArray out) {
    AndroidBitmapInfo info;
    void *pixels;
    if (!bitmap || !out || (*env)->GetArrayLength(env, out) < ICON_CROP_WORDS ||
        AndroidBitmap_getInfo(env, bitmap, &info) || info.width != info.height ||
        info.format != ANDROID_BITMAP_FORMAT_RGBA_8888 || info.width > 4096 ||
        AndroidBitmap_lockPixels(env, bitmap, &pixels))
        return JNI_FALSE;
    struct icon_fit box = icon_fit(pixels, info.stride, info.width);
    AndroidBitmap_unlockPixels(env, bitmap);
    jfloat crop[ICON_CROP_WORDS];
    if (!surface_icon(box, info.width, crop)) return JNI_FALSE;
    (*env)->SetFloatArrayRegion(env, out, 0, ICON_CROP_WORDS, crop);
    return JNI_TRUE;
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

JNIEXPORT jint JNICALL API(iconRim)(JNIEnv *env, jclass cl, jobject output, jfloat density,
                                        jintArray options) {
    AndroidBitmapInfo info;
    if (!options || (*env)->GetArrayLength(env, options) != 19 || !output ||
        AndroidBitmap_getInfo(env, output, &info) || info.width != info.height ||
        info.format != ANDROID_BITMAP_FORMAT_RGBA_8888 || info.stride != info.width * 4)
        return -1;
    jint style[19];
    (*env)->GetIntArrayRegion(env, options, 0, 19, style);
    uint32_t *pixels;
    if (AndroidBitmap_lockPixels(env, output, (void **)&pixels))
        return -1;
    bool ok = paint_icon_rim(pixels, info.width, density, style);
    int inset = ok ? icon_rim_inset(pixels, info.width) : -1;
    AndroidBitmap_unlockPixels(env, output);
    return inset;
}

JNIEXPORT jintArray JNICALL Java_org_glassyass_launcher_LibraryGlass_material(
    JNIEnv *env, jclass cl, jintArray settings, jboolean night) {
    if (!settings || (*env)->GetArrayLength(env, settings) != 19)
        return nullptr;
    jint p[19];
    (*env)->GetIntArrayRegion(env, settings, 0, 19, p);
    struct library_mix m = library_mix(p, (uint32_t)port_shelf_card_fill(night));
    jint values[] = {m.blur, (jint)m.tint, m.alpha};
    jintArray result = (*env)->NewIntArray(env, 3);
    if (result)
        (*env)->SetIntArrayRegion(env, result, 0, 3, values);
    return result;
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_PhotoWidget_size(JNIEnv *env, jclass cls,
        jint width, jint height, jintArray out) {
    struct photo_size s = widget_photo_size(width, height);
    jint dims[] = {s.width, s.height, s.sample};
    (*env)->SetIntArrayRegion(env, out, 0, 3, dims);
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_WidgetSlots_bindSize(JNIEnv *env, jclass cls,
        jlong ptr, jint slot, jint mask, jintArray out) {
    if (!ptr || slot < 0 || slot > 1) return;
    // A provider can build its image crop during configuration, before
    // createView. Simulate enabling a hidden slot without moving live icons.
    struct grid g = STATE->g;
    if (!g.capacity || !(g.scale > 0)) return;
    mask |= 1 << slot;
    if (g.rows < 3 && !g.requested[slot].w && (!(mask & (1 << (1-slot))) || !g.requested[1-slot].w))
        g.requested[slot] = (struct widget_cells){2 * slot, 0, 2, 2};
    grid_widgets(&g, mask);
    struct rect r = slot ? g.month : g.clock;
    jint dims[] = {roundf(r.w / g.scale), roundf(r.h / g.scale)};
    (*env)->SetIntArrayRegion(env, out, 0, 2, dims);
}

JNIEXPORT jboolean JNICALL Java_org_glassyass_launcher_WidgetSlots_pageDrag(JNIEnv *env, jclass cls,
        jlong ptr, jfloat dx, jfloat dy) {
    return ptr && fabsf(dx) > fabsf(dy) && page_capture(dx, dy, STATE->slop);
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_WidgetEditor_grip(JNIEnv *env, jclass cls,
        jfloat x, jfloat y, jfloat width, jfloat height, jfloat reach) {
    return widget_grip(x, y, width, height, reach);
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_WidgetEditor_drag(JNIEnv *env, jclass cls,
        jlong ptr, jint start, jint handle, jfloat dx, jfloat dy) {
    if (!ptr) return start;
    uint32_t v = start;
    struct widget_cells r = {v & 255, (v >> 8) & 255, (v >> 16) & 255, v >> 24};
    r = widget_drag(&STATE->g, r, handle, dx, dy);
    return r.col | (r.row << 8) | (r.w << 16) | ((uint32_t)r.h << 24);
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_EditMotion_pose(JNIEnv *env, jclass cls,
        jint slot, jboolean widget, jlong elapsed, jfloatArray out) {
    float values[3];
    edit_pose(slot, widget, elapsed, values);
    (*env)->SetFloatArrayRegion(env, out, 0, 3, values);
}

JNIEXPORT jintArray JNICALL Java_org_glassyass_launcher_LibraryShelf_customGrid(
        JNIEnv *env, jclass, jint width, jint icon, jfloat density, jint columns, jint percent) {
    struct library_grid g = library_custom(width, icon, density, columns, percent);
    jint values[] = {g.cols, g.side, g.gap, g.span, g.icon, g.mini, (icon * percent + 50) / 100};
    jintArray out = (*env)->NewIntArray(env, 7);
    if (out) (*env)->SetIntArrayRegion(env, out, 0, 7, values);
    return out;
}
