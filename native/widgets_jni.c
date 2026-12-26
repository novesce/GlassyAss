// SPDX-License-Identifier: GPL-3.0-only
#include "widgets.h"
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

// The dialog owns the state. No global references or native heap lifetime.
JNIEXPORT jint JNICALL EDIT(editorBytes)(JNIEnv *, jclass) {
    return sizeof(struct widget_editor);
}

static struct widget_editor *editor(JNIEnv *env, jobject buffer) {
    if (!buffer || (*env)->GetDirectBufferCapacity(env, buffer) != (jlong)sizeof(struct widget_editor))
        return nullptr;
    void *p = (*env)->GetDirectBufferAddress(env, buffer);
    return (uintptr_t)p % alignof(struct widget_editor) ? nullptr : p;
}

JNIEXPORT jboolean JNICALL EDIT(beginEdit)(JNIEnv *env, jclass, jobject buffer, jintArray profile,
                                           jint slot, jintArray initial, jintArray preview) {
    struct widget_editor *e = editor(env, buffer);
    if (!e || (unsigned)slot > 1 || !fits(env, profile, PROFILE_WORDS) ||
        !fits(env, initial, 2) || !fits(env, preview, REQUEST_WORDS)) return false;
    struct widget_cells cells[2];
    read_cells(env, profile, cells);
    uint32_t first[2];
    bool compact = widget_begin(e, cells, slot, first);
    jint words[] = {first[0], first[1]};
    (*env)->SetIntArrayRegion(env, initial, 0, 2, words);
    write_request(env, preview, 0, &e->preview);
    return compact;
}

JNIEXPORT jboolean JNICALL EDIT(change)(JNIEnv *env, jclass, jobject buffer, jintArray profile,
        jintArray preview, jlong ptr, jint action, jint preset, jfloat dx, jfloat dy) {
    struct widget_editor *e = editor(env, buffer);
    if (!e || !fits(env, profile, PROFILE_WORDS) || !fits(env, preview, REQUEST_WORDS)) return false;
    struct widget_cells cells[2];
    read_cells(env, profile, cells);
    struct home *home = (struct home *)(intptr_t)ptr;
    if (!widget_change(e, cells, action, preset, home ? &home->g : nullptr, dx, dy)) return false;
    write_request(env, preview, 0, &e->preview);
    return true;
}

static struct widget_view view(const jint *p, float density) {
    return (struct widget_view){p[40], p[39], p[18], p[27], p[15], density};
}

JNIEXPORT void JNICALL EDIT(toolbar)(JNIEnv *env, jclass, jintArray profile, jint mask,
                                     jfloat density, jintArray out) {
    if (!fits(env, profile, PROFILE_WORDS) || !fits(env, out, TOOLBAR_PREFIX)) return;
    jint p[PROFILE_WORDS], words[TOOLBAR_WORDS];
    (*env)->GetIntArrayRegion(env, profile, 0, PROFILE_WORDS, p);
    struct widget_toolbar t = widget_toolbar(view(p, density), p[17], p[38], mask,
                                             p[0], p[1], p[4], p[5], p[3]);
    widget_controls(&t, p[4], p[2], p[5], p[3]);
    memcpy(words, &t, sizeof words);
    int count = fits(env, out, TOOLBAR_WORDS) ? TOOLBAR_WORDS :
                fits(env, out, TOOLBAR_DIMS) ? TOOLBAR_DIMS : TOOLBAR_PREFIX;
    (*env)->SetIntArrayRegion(env, out, 0, count, words);
}

JNIEXPORT jint JNICALL EDIT(geometry)(JNIEnv *env, jclass, jobject buffer, jintArray profile,
        jfloat density, jint dx, jint dy, jfloatArray bounds, jfloat x, jfloat y) {
    struct widget_editor *e = editor(env, buffer);
    if (!e || !fits(env, profile, PROFILE_WORDS)) return -1;
    jint p[PROFILE_WORDS];
    (*env)->GetIntArrayRegion(env, profile, 0, PROFILE_WORDS, p);
    struct widget_view v = view(p, density);
    v.x += dx;
    v.y += dy;
    struct widget_cells cells[2];
    memcpy(cells, p + CELLS, sizeof cells);
    if (!bounds) return widget_select(e, cells, v, x, y);
    int n = (*env)->GetArrayLength(env, bounds);
    if (n < 4) return -1;
    jfloat values[WIDGET_OUTLINE];
    widget_outline(v, cells[e->selected], values);
    (*env)->SetFloatArrayRegion(env, bounds, 0, n >= WIDGET_OUTLINE ? WIDGET_OUTLINE : 4, values);
    return e->selected;
}

JNIEXPORT jint JNICALL SLOTS(replacement)(JNIEnv *, jclass, jint slot, jint previous,
        jint current, jint other, jint mask, jint next) {
    return widget_replace(slot, previous, current, other, mask, next);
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
                                       jint right, jint pending) {
    if (!owned) return BOTH_WIDGETS;
    int n = (*env)->GetArrayLength(env, owned);
    if (!n) return 0;
    jint *ids = (*env)->GetIntArrayElements(env, owned, nullptr);
    if (!ids) return BOTH_WIDGETS;
    unsigned present = widget_inventory(ids, n, left, right, pending);
    (*env)->ReleaseIntArrayElements(env, owned, ids, 0);
    return present;
}

JNIEXPORT jint JNICALL SLOTS(restoreAction)(JNIEnv *, jclass, jint slot, jint id,
                                           jboolean attached, jboolean failed, jint present) {
    return widget_restore(slot, id, attached, failed, present);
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

JNIEXPORT jfloat JNICALL SLOTS(appearance)(JNIEnv *env, jclass, jint mode, jint curve, jint inset,
                                          jfloat density, jintArray out) {
    if (!fits(env, out, 3)) return 1;
    struct widget_style s = widget_style(mode, curve, inset, density);
    jint words[] = {s.frame, s.inset, s.padding};
    (*env)->SetIntArrayRegion(env, out, 0, 3, words);
    return s.curve;
}

JNIEXPORT jlong JNICALL SLOTS(contentSize)(JNIEnv *, jclass, jint width, jint height, jint inset) {
    struct widget_size s = widget_content(width, height, inset);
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
