// SPDX-License-Identifier: GPL-3.0-only
#include "widgets.h"
#include "look.h"
#include <jni.h>
#include <stddef.h>
#include <string.h>

#define EDIT(f) Java_org_glassyass_launcher_WidgetEditor_##f
#define SLOTS(f) Java_org_glassyass_launcher_WidgetSlots_##f

enum { PROFILE_WORDS = 41, CELLS = 30, REQUEST_WORDS = 9,
       TOOLBAR_PREFIX = 4 + WIDGET_PRESETS * 3, TOOLBAR_DIMS = TOOLBAR_PREFIX + 5,
       TOOLBAR_WORDS = TOOLBAR_DIMS + 6 };
static_assert(sizeof(struct widget_request) == REQUEST_WORDS * sizeof(jint));
static_assert(sizeof(struct widget_toolbar) == TOOLBAR_WORDS * sizeof(jint));

static bool fits(JNIEnv *env, jarray a, jsize n) {
    return a && (*env)->GetArrayLength(env, a) >= n;
}

static void write_request(JNIEnv *env, jintArray array, int offset, const struct widget_request *r) {
    jint words[REQUEST_WORDS];
    memcpy(words, r, sizeof words);
    (*env)->SetIntArrayRegion(env, array, offset, REQUEST_WORDS, words);
}

JNIEXPORT void JNICALL EDIT(loadCells)(JNIEnv *env, jclass, jintArray profile, jint mask,
                                       jint a, jint b, jint left, jint right) {
    if (!fits(env, profile, PROFILE_WORDS)) return;
    struct widget_request r = widget_requests(mask, a, b, left, right);
    write_request(env, profile, CELLS, &r);
}

static void read_cells(JNIEnv *env, jintArray profile, struct widget_cells cells[2]) {
    jint words[8];
    (*env)->GetIntArrayRegion(env, profile, CELLS, 8, words);
    memcpy(cells, words, sizeof words);
}

JNIEXPORT jint JNICALL EDIT(saveCells)(JNIEnv *env, jclass, jintArray profile, jint mask,
                                       jintArray initial, jintArray saved) {
    if (!fits(env, profile, PROFILE_WORDS) || !fits(env, initial, 2) || !fits(env, saved, 4)) return 0;
    jint before[2];
    (*env)->GetIntArrayRegion(env, initial, 0, 2, before);
    struct widget_cells cells[2];
    read_cells(env, profile, cells);
    uint32_t first[] = {before[0], before[1]}, out[2];
    unsigned changed = widget_save(mask, first, cells, out);
    jint words[4];
    int n = widget_writes(changed, out, words);
    if (n) (*env)->SetIntArrayRegion(env, saved, 0, n, words);
    return n;
}

// The preview itself owns the editor. Pin only across pure C operations.
static_assert(offsetof(struct widget_editor, pointer) == REQUEST_WORDS * sizeof(jint));
static_assert(alignof(struct widget_editor) <= alignof(jint));
enum { EDIT_WORDS = sizeof(struct widget_editor) / sizeof(jint) };

JNIEXPORT jintArray JNICALL EDIT(beginEdit)(JNIEnv *env, jclass, jintArray profile,
                                            jint slot, jintArray initial) {
    if ((unsigned)slot > 1 || !fits(env, profile, PROFILE_WORDS) || !fits(env, initial, 2)) return nullptr;
    struct widget_cells cells[2];
    read_cells(env, profile, cells);
    jintArray state = (*env)->NewIntArray(env, EDIT_WORDS);
    if (!state) return nullptr;
    struct widget_editor *e = (*env)->GetPrimitiveArrayCritical(env, state, nullptr);
    if (!e) return nullptr;
    uint32_t first[2];
    widget_begin(e, cells, slot, first);
    (*env)->ReleasePrimitiveArrayCritical(env, state, e, 0);
    jint words[] = {first[0], first[1]};
    (*env)->SetIntArrayRegion(env, initial, 0, 2, words);
    return state;
}

static struct widget_view view(const jint *p, float density) {
    return (struct widget_view){p[40], p[39], p[18], p[27], p[15], density};
}

JNIEXPORT void JNICALL EDIT(toolbar)(JNIEnv *env, jclass, jintArray state, jintArray profile, jint mask,
                                     jfloat density, jintArray out) {
    if (!fits(env, profile, PROFILE_WORDS) || !fits(env, out, TOOLBAR_PREFIX)) return;
    jint p[PROFILE_WORDS], words[TOOLBAR_WORDS];
    (*env)->GetIntArrayRegion(env, profile, 0, PROFILE_WORDS, p);
    if (state && fits(env, state, EDIT_WORDS)) {
        // Opening a suppressed row forced a compact refit before the toolbar.
        struct widget_cells cells[2];
        memcpy(cells, p + CELLS, sizeof cells);
        struct widget_editor *e = (*env)->GetPrimitiveArrayCritical(env, state, nullptr);
        if (!e) return;
        widget_change(e, cells, WIDGET_CAPTURE, 0, nullptr, 0, 0);
        (*env)->ReleasePrimitiveArrayCritical(env, state, e, 0);
    }
    struct widget_toolbar t = widget_toolbar(view(p, density), p[17], p[38], mask,
                                             p[0], p[1], p[4], p[5], p[3]);
    widget_controls(&t, p[4], p[2], p[5], p[3]);
    memcpy(words, &t, sizeof words);
    int count = fits(env, out, TOOLBAR_WORDS) ? TOOLBAR_WORDS :
                fits(env, out, TOOLBAR_DIMS) ? TOOLBAR_DIMS : TOOLBAR_PREFIX;
    (*env)->SetIntArrayRegion(env, out, 0, count, words);
}

JNIEXPORT jint JNICALL EDIT(input)(JNIEnv *env, jclass, jintArray state, jintArray profile,
        jlong ptr, jint action, jint argument, jint action_index, jfloat x, jfloat y,
        jfloat density, jint dx, jint dy, jfloatArray bounds) {
    if (!fits(env, state, EDIT_WORDS) || !fits(env, profile, PROFILE_WORDS)) return WI_IDLE;
    struct widget_cells cells[2];
    struct widget_view v = {};
    if (bounds || action == WI_DOWN) {
        jint p[PROFILE_WORDS];
        (*env)->GetIntArrayRegion(env, profile, 0, PROFILE_WORDS, p);
        v = view(p, density);
        v.x += dx;
        v.y += dy;
        memcpy(cells, p + CELLS, sizeof cells);
    } else {
        read_cells(env, profile, cells);
    }
    if (bounds && !fits(env, bounds, WIDGET_GRIPS)) return WI_IDLE;
    struct home *home = (struct home *)(intptr_t)ptr;
    struct widget_editor *e = (*env)->GetPrimitiveArrayCritical(env, state, nullptr);
    if (!e) return WI_IDLE;
    if (bounds) {
        int slot = e->selected;
        (*env)->ReleasePrimitiveArrayCritical(env, state, e, JNI_ABORT);
        jfloat values[WIDGET_GRIPS];
        if ((unsigned)slot >= 2) return WI_IDLE;
        widget_grips(v, cells[slot], values);
        (*env)->SetFloatArrayRegion(env, bounds, 0, WIDGET_GRIPS, values);
        return WI_IDLE;
    }
    int result = widget_input(e, cells, home ? &home->g : nullptr, v, action, argument, action_index, x, y);
    (*env)->ReleasePrimitiveArrayCritical(env, state, e, 0);
    return result;
}

JNIEXPORT jint JNICALL SLOTS(replacement)(JNIEnv *env, jclass, jintArray slots, jint index,
        jint current, jint mask, jint visibility) {
    if (!fits(env, slots, 4)) return 0;
    jint *data = (*env)->GetPrimitiveArrayCritical(env, slots, nullptr);
    if (!data) return 0;
    unsigned result = widget_commit(data, index, current, mask, visibility);
    (*env)->ReleasePrimitiveArrayCritical(env, slots, data, 0);
    return result;
}

JNIEXPORT jfloatArray JNICALL Java_org_glassyass_launcher_PhotoWidget_orientation(
        JNIEnv *env, jclass, jint exif) {
    float matrix[9];
    if (!widget_orientation(exif, matrix)) return nullptr;
    jfloatArray out = (*env)->NewFloatArray(env, 9);
    if (out) (*env)->SetFloatArrayRegion(env, out, 0, 9, matrix);
    return out;
}

static jint filter_labels(JNIEnv *env, jstring labels, jintArray ends, jstring query,
        jint n, jbyteArray result, bool narrowing, int offset) {
    if (!labels || !query || !ends || n <= 0) return -1;
    int words = (*env)->GetArrayLength(env, ends);
    if (words < n || (result && !fits(env, result, n))) return -1;
    int units = (*env)->GetStringLength(env, labels), length = (*env)->GetStringLength(env, query);
    int matched = -1;
    const jchar *text = (*env)->GetStringChars(env, labels, nullptr);
    const jchar *q = text ? (*env)->GetStringChars(env, query, nullptr) : nullptr;
    jint *offsets = q ? (*env)->GetIntArrayElements(env, ends, nullptr) : nullptr;
    if (offsets) {
        if (result) {
            jbyte *out = (*env)->GetByteArrayElements(env, result, nullptr);
            if (out) {
                matched = widget_filter(text, units, offsets, n, q, length, (uint8_t *)out);
                (*env)->ReleaseByteArrayElements(env, result, out, 0);
            }
        } else {
            matched = widget_filter_plan(text, units, offsets, words, n, q, length, narrowing, offset);
        }
        (*env)->ReleaseIntArrayElements(env, ends, offsets, result ? JNI_ABORT : 0);
    }
    if (q) (*env)->ReleaseStringChars(env, query, q);
    if (text) (*env)->ReleaseStringChars(env, labels, text);
    return matched;
}

JNIEXPORT jint JNICALL SLOTS(matches)(JNIEnv *env, jclass, jstring labels, jintArray ends,
                                      jstring query, jbyteArray result) {
    if (!ends || !result) return -1;
    return filter_labels(env, labels, ends, query, (*env)->GetArrayLength(env, ends), result, false, 0);
}

JNIEXPORT jint JNICALL SLOTS(filterChanges)(JNIEnv *env, jclass, jstring labels, jintArray index,
        jint count, jstring query, jboolean narrowing, jint offset) {
    return filter_labels(env, labels, index, query, count, nullptr, narrowing, offset);
}

JNIEXPORT jboolean JNICALL EDIT(editable)(JNIEnv *, jclass, jint slot, jint rows, jint mask) {
    return widget_editable(slot, rows, mask);
}

JNIEXPORT jint JNICALL SLOTS(inventory)(JNIEnv *env, jclass, jintArray owned, jint left,
                                       jint right, jint pending, jint attached, jint failed) {
    // A null inventory means the service failed. An empty one is definitive.
    unsigned present = BOTH_WIDGETS;
    if (owned) {
        int n = (*env)->GetArrayLength(env, owned);
        if (!n) present = 0;
        else {
            jint *ids = (*env)->GetIntArrayElements(env, owned, nullptr);
            if (!ids) return 0;
            present = widget_inventory(ids, n, left, right, pending);
            (*env)->ReleaseIntArrayElements(env, owned, ids, 0);
        }
    }
    return widget_restore_plan(left, right, attached, failed, present);
}

JNIEXPORT jint JNICALL SLOTS(menu)(JNIEnv *env, jclass, jint slot, jint mask, jint id,
        jboolean attached, jboolean configure, jint features, jintArray out) {
    if (!fits(env, out, WIDGET_MENU_WORDS)) return 0;
    jint words[WIDGET_MENU_WORDS];
    unsigned actions = widget_menu(slot, mask, id, attached, configure, features);
    int n = widget_menu_plan(slot, actions, words);
    (*env)->SetIntArrayRegion(env, out, 0, n, words);
    return n;
}

JNIEXPORT jboolean JNICALL SLOTS(pickable)(JNIEnv *, jclass, jint category, jint features) {
    return widget_pickable(category, features);
}

JNIEXPORT jint JNICALL SLOTS(providers)(JNIEnv *env, jclass, jintArray pairs) {
    int count = (*env)->GetArrayLength(env, pairs) / 2;
    if (!count) return 0;
    jint *data = (*env)->GetPrimitiveArrayCritical(env, pairs, nullptr);
    if (!data) return 0;
    int used = widget_providers(data, count);
    (*env)->ReleasePrimitiveArrayCritical(env, pairs, data, 0);
    return used;
}

JNIEXPORT jint JNICALL SLOTS(route)(JNIEnv *, jclass, jint code, jboolean ok, jint pending,
                                    jint slot, jint allocated) {
    return widget_result(code, ok, pending, slot, allocated);
}

JNIEXPORT jint JNICALL SLOTS(binding)(JNIEnv *, jclass, jint code, jboolean matches, jint allocated,
                                      jint returned, jboolean configure, jint features, jint sdk) {
    return widget_binding(code, matches, allocated, returned, configure, features, sdk);
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_WidgetTile_plan(JNIEnv *env, jclass,
        jint width, jint height, jfloat density, jint zoom, jint corner, jint kind, jint slot,
        jintArray look, jfloatArray out, jintArray paint) {
    if ((unsigned)slot >= 6 || !fits(env, look, LK_COUNT) || !fits(env, out, TILE_FLOATS) ||
        !fits(env, paint, TILE_WORDS)) return;
    // Today cards use the built-in palette and need no theme snapshot.
    jfloat values[TILE_FLOATS];
    jint words[TILE_WORDS];
    widget_tile(width, height, density, zoom, corner, values);
    if (slot >= 2) widget_tile_paint(kind, LK_ORIGINAL, true, 0, values, words);
    else {
        LookValues v;
        (*env)->GetIntArrayRegion(env, look, 0, LK_COUNT, v);
        int area = LK_LEFT + slot;
        widget_tile_paint(kind, look_surface(v, area)[LK_MODE], look_contrast(v, -1-area, 1),
                          v[LK_WIDGET_INK], values, words);
    }
    (*env)->SetFloatArrayRegion(env, out, 0, TILE_FLOATS, values);
    (*env)->SetIntArrayRegion(env, paint, 0, TILE_WORDS, words);
}

JNIEXPORT jboolean JNICALL Java_org_glassyass_launcher_WidgetTile_fitText(JNIEnv *env, jclass,
        jfloatArray layout) {
    if (!fits(env, layout, TILE_FLOATS)) return JNI_FALSE;
    jfloat values[TILE_FLOATS];
    (*env)->GetFloatArrayRegion(env, layout, 0, TILE_FLOATS, values);
    bool resized = widget_tile_fit(values);
    if (resized)
        (*env)->SetFloatArrayRegion(env, layout, TILE_SIZE + TILE_VALUE, 1, values + TILE_SIZE + TILE_VALUE);
    else
        (*env)->SetFloatArrayRegion(env, layout, TILE_BASELINE, TILE_LINES, values + TILE_BASELINE);
    return resized;
}

JNIEXPORT void JNICALL SLOTS(setup)(JNIEnv *env, jclass, jintArray look, jfloat density,
                                      jint dirty, jintArray plans) {
    if (!fits(env, look, LK_COUNT) || !fits(env, plans, 2 * WS_WORDS)) return;
    LookValues values;
    (*env)->GetIntArrayRegion(env, look, 0, LK_COUNT, values);
    jint *p = (*env)->GetPrimitiveArrayCritical(env, plans, nullptr);
    if (!p) return;
    widget_setup(values, density, dirty, p);
    (*env)->ReleasePrimitiveArrayCritical(env, plans, p, 0);
}

JNIEXPORT jlong JNICALL SLOTS(contentSize)(JNIEnv *, jclass, jint width, jint height,
                                            jint mode, jint inset, jint override) {
    struct widget_size s = widget_bind_content(width, height, mode, inset, override);
    return (jlong)s.width << 32 | (uint32_t)s.height;
}

JNIEXPORT jint JNICALL SLOTS(hostBytes)(JNIEnv *, jclass) {
    static_assert(sizeof(struct widget_size) == 2 * sizeof(jint));
    static_assert(offsetof(struct widget_host, accessibility) == 16);
    static_assert(offsetof(struct widget_host, focus) == 20);
    static_assert(offsetof(struct widget_host, last) == 28);
    static_assert(offsetof(struct widget_host, last[1]) == 104);
    static_assert(sizeof(struct widget_operands) == 15 * sizeof(jfloat));
    return sizeof(struct widget_host);
}

JNIEXPORT jint JNICALL SLOTS(frameChanges)(JNIEnv *env, jclass, jobject buffer, jobject plan,
        jint shown, jint previous, jboolean preview, jboolean editing,
        jint state0, jint at0, jint pose0, jint inset0, jfloat x0, jfloat y0,
        jint state1, jint at1, jint pose1, jint inset1, jfloat x1, jfloat y1) {
    if (!buffer || !plan || (*env)->GetDirectBufferCapacity(env, buffer) != sizeof(struct widget_host))
        return -1;
    jlong length = (*env)->GetDirectBufferCapacity(env, plan);
    if (length < 10 || length > INT32_MAX) return -1;
    struct widget_host *host = (*env)->GetDirectBufferAddress(env, buffer);
    const float *rows = (*env)->GetDirectBufferAddress(env, plan);
    if (!host || !rows) return -1;
    host->state[0] = state0;
    host->state[1] = state1;
    host->preview = preview;
    host->editing = editing;
    struct widget_slot_sample slots[] = {{at0, pose0, inset0, x0, y0}, {at1, pose1, inset1, x1, y1}};
    unsigned changes = widget_frames(host, rows, length, slots, shown, previous);
    return widget_replay(host, changes, shown, previous);
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_PhotoWidget_completion(
        JNIEnv *, jclass, jboolean restore, jboolean live, jboolean current, jboolean decoded) {
    return widget_photo_finish(restore, live, current, decoded);
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_WidgetTile_board(JNIEnv *env, jclass,
        jint kind,jint w,jint h,jfloat d,jint zoom,jint count,jintArray values,jintArray records) {
    if (!fits(env,values,4) || !fits(env,records,BOARD_WORDS)) return 0;
    jint data[4], out[BOARD_WORDS];
    (*env)->GetIntArrayRegion(env,values,0,4,data);
    int n=widget_board(kind,w,h,d,zoom,count,data,out);
    if (n) (*env)->SetIntArrayRegion(env,records,0,n,out);
    return n;
}
