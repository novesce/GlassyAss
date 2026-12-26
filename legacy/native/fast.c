// SPDX-License-Identifier: GPL-3.0-only
#include <jni.h>
#include <stdint.h>
#include "legacy_kernels.h"

#if !defined(__GNUC__) || defined(__clang__) || defined(__STRICT_ANSI__) || \
    !defined(__STDC_VERSION__) || __STDC_VERSION__ < 202311L
#error "Expected GCC in GNU23 mode (-std=gnu23)"
#endif

// Bits 0..7 columns, 8..15 icon pixels, 16..23 LRU capacity.
// Density is Q8. Each size tier rounds a square ARGB icon up to a
// power-of-two byte cost so even ARMv5 needs no runtime division.
[[gnu::const]]
static jint layout(jint width, jint height, jint density, jint heap) {
    const int columns = port_legacy_columns(width);
    const int dp = port_legacy_icon_dp(height, width);
    const int px = port_legacy_icon_px(heap, port_legacy_scale(density, dp));
    const int count = port_legacy_capacity(port_legacy_cache_kb(heap), px);
    return port_legacy_layout(columns, px, count);
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_legacy_Workspace_plan(
        JNIEnv *, jclass, jint width, jint height, jint density, jint heap) {
    return layout(width, height, density, heap);
}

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

enum catalog_read { UNSORTED, SORTED, PROJECTION };
static bool batch(JNIEnv *env, jobject buffer, LegacyCatalog *c, enum catalog_read mode) {
    if (!buffer) return false;
    jlong size = (*env)->GetDirectBufferCapacity(env, buffer);
    if (size < 0 || size > 0x7fffffff) return false;
    unsigned *data = (*env)->GetDirectBufferAddress(env, buffer);
    return mode == PROJECTION ? legacy_storage(c, data, size) : legacy_catalog(c, data, size, mode == SORTED);
}

// A scan supplies alternating component keys and locale-folded labels.
// Size just the key savings first. Long keys stay wide so neither pass
// needs a variable-sized stack frame or a VM copy of an entire string.
enum { LOCAL_KEY = 256 };
static bool catalog_fields(JNIEnv *env, jobjectArray fields, unsigned n, unsigned *units,
        unsigned *offsets, jchar *text) {
    jchar key[LOCAL_KEY];
    unsigned used = 0, saved = 0;
    for (unsigned i = 0; i < 2 * n; i += text ? 1 : 2) {
        jstring field = (*env)->GetObjectArrayElement(env, fields, i);
        if (!field) return false;
        unsigned length = (*env)->GetStringLength(env, field);
        bool component = !(i & 1);
        if (length > TEXT_OFFSET || (component && !length)) return false;
        bool local = component && length <= LOCAL_KEY;
        unsigned format = 0;
        if (local) {
            (*env)->GetStringRegion(env, field, 0, length, key);
            if ((*env)->ExceptionCheck(env)) return false;
            format = legacy_key_format(key, length);
        }
        unsigned reduction = format ? length / 2 : 0;
        if (!text) {
            if (reduction > *units - saved) return false;
            saved += reduction;
        } else {
            unsigned words = length - reduction;
            if (words > *units - used) return false;
            if (local) legacy_pack_key(text + used, key, length, format);
            else if (length) {
                (*env)->GetStringRegion(env, field, 0, length, text + used);
                if ((*env)->ExceptionCheck(env)) return false;
            }
            used += words;
            offsets[i + 1] = used | format;
        }
        (*env)->DeleteLocalRef(env, field);
    }
    if (text) return used == *units;
    *units -= saved;
    return true;
}

JNIEXPORT jobject JNICALL Java_org_glassyass_launcher_legacy_Workspace_legacyPack(
        JNIEnv *env, jclass, jobjectArray fields, jint total) {
    if (!fields || total < 0) return NULL;
    unsigned length = (*env)->GetArrayLength(env, fields), n = length / 2;
    if ((length & 1) || n > (INT32_MAX - 28) / 16) return NULL;
    unsigned header = port_legacy_catalog_header(n), units = total;
    if (units > (INT32_MAX - header) / 2 ||
        !catalog_fields(env, fields, n, &units, NULL, NULL)) return NULL;
    int bytes = port_legacy_catalog_bytes(header, units);
    jclass type = (*env)->FindClass(env, "java/nio/ByteBuffer");
    if (!type) return NULL;
    jmethodID allocate = (*env)->GetStaticMethodID(env, type, "allocateDirect", "(I)Ljava/nio/ByteBuffer;");
    if (!allocate) return NULL;
    jobject buffer = (*env)->CallStaticObjectMethod(env, type, allocate, bytes);
    if ((*env)->ExceptionCheck(env) || !buffer) return NULL;
    unsigned *data = (*env)->GetDirectBufferAddress(env, buffer);
    if (!data || ((uintptr_t)data & 3u)) return NULL;
    data[0] = n;
    data[1] = 0;
    if (!catalog_fields(env, fields, n, &units, data + 1, (jchar *)data + header / 2)) return NULL;
    LegacyCatalog c;
    if (!legacy_catalog(&c, data, bytes, false)) return NULL;
    legacy_sort(&c);
    return buffer;
}

JNIEXPORT jboolean JNICALL Java_org_glassyass_launcher_legacy_Workspace_arrange(
        JNIEnv *env, jclass cls, jobject buffer) {
    (void)cls;
    LegacyCatalog c;
    if (!batch(env, buffer, &c, UNSORTED)) return 0;
    legacy_sort(&c);
    return JNI_TRUE;
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_legacy_Workspace_select(
        JNIEnv *env, jclass cls, jobject buffer, jstring text, jboolean dock) {
    (void)cls;
    LegacyCatalog c;
    if (!batch(env, buffer, &c, SORTED) || (!text && !dock)) return -1;
    unsigned length = text ? (unsigned)(*env)->GetStringLength(env, text) : 0;
    const jchar *p = text ? (*env)->GetStringChars(env, text, NULL) : NULL;
    if (text && !p) return -1;
    LegacyText input = {p, length, false};
    unsigned count = dock ? legacy_dock(&c, input) : (unsigned)legacy_matches(&c, input, c.scratch, -1);
    if (text) (*env)->ReleaseStringChars(env, text, p);
    return dock && count > 4 ? -1 : (int)count;
}

// The UI can store search results in the unused high halves of order.
// Standalone queries and larger catalogs use the caller's own row array.
static int legacy_search(JNIEnv *env, jobject buffer, jstring text, jintArray rows, jint previous,
        bool packed, LegacyCatalog *c) {
    if (!text || !batch(env, buffer, c, SORTED) || previous < -1 || previous > (jint)c->n)
        return -1;
    if (packed ? rows || c->n > 65536 : !rows || (*env)->GetArrayLength(env, rows) < (jint)c->n)
        return -1;
    if (!previous || !c->n) return 0;
    unsigned length = (*env)->GetStringLength(env, text);
    jchar small[64];
    const jchar *p = small;
    if (length <= sizeof small / sizeof *small) {
        (*env)->GetStringRegion(env, text, 0, length, small);
        if ((*env)->ExceptionCheck(env)) return -1;
    } else {
        p = (*env)->GetStringChars(env, text, NULL);
        if (!p) return -1;
    }
    LegacyText query = {p, length, false};
    // Avoid copying a catalog-sized array in both directions on VMs
    // without pinning. Most prefixes narrow to a small handful of rows.
    jint local[128];
    unsigned candidates = previous < 0 ? c->n : (unsigned)previous;
    jint *ids = local;
    int count = -1;
    if (packed) {
        count = legacy_matches(c, query, NULL, previous);
    } else if (candidates > sizeof local / sizeof *local) {
        ids = (*env)->GetIntArrayElements(env, rows, NULL);
        if (ids) {
            count = legacy_matches(c, query, (unsigned *)ids, previous);
            (*env)->ReleaseIntArrayElements(env, rows, ids, count < 0 ? JNI_ABORT : 0);
        }
    } else {
        if (previous > 0) (*env)->GetIntArrayRegion(env, rows, 0, previous, ids);
        if (!(*env)->ExceptionCheck(env)) {
            count = legacy_matches(c, query, (unsigned *)ids, previous);
            if (count > 0 && count != previous)
                (*env)->SetIntArrayRegion(env, rows, 0, count, ids);
        }
    }
    if (p != small) (*env)->ReleaseStringChars(env, text, p);
    return count;
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_legacy_Workspace_legacySearch(
        JNIEnv *env, jclass, jobject buffer, jstring text, jintArray rows, jint previous) {
    LegacyCatalog c;
    return legacy_search(env, buffer, text, rows, previous, false, &c);
}

// Touch uses the full MotionEvent action, including pointer index bits. The
// other input sources use negative numbers. Return the requested offset in
// the high word, leaving the low word for ordered Android side effects.
enum {
    INPUT_PREV = -1, INPUT_NEXT = -2,
    LEGACY_DOWN = 0, LEGACY_UP = 1, LEGACY_MOVE = 2,
    LIBRARY = 1, TRACK = 1, EAT = 2, CANCEL_GRID = 4, SHOW = 8, VERTICAL = 16, FOCUS = 32
};

// Absolute IEEE binary32 bit patterns sort like non-negative floats.
// Java supplies the actual float deltas, including fractional pixels. No
// rounding, libm, or ARM soft-float comparisons are needed in libfast.
static unsigned float_bits(jfloat f) {
    union { jfloat f; uint32_t bits; } value = {.f = f};
    return value.bits;
}

// One call on attach. Keep the platform's rounded display division and
// compute the bitmap tier separately from the full-precision UI dimensions.
// Leave unusual densities (including old VMs' sub-half rounding) to Java.
static jint display_pixels(jint w, jint h, jfloat density, jint heap, jint *px) {
    unsigned bits = float_bits(density);
    if (bits < float_bits(.5f) || bits > float_bits(16.f)) return 0;
    static constexpr unsigned char units[] = {
        4, 6, 16, 20, 24, 28, 32, 36, 50, // geometry
        1, 2, 8, 14, 15, 18, 23, 40, 46, 52, 54
    };
    static_assert(sizeof units == PX_NARROW - PX_FIRST);
    for (unsigned i = 0; i < sizeof units; ++i)
        px[port_legacy_pixel_slot(i)] = legacy_pixels(bits, units[i]);
    // Scaling the exponent by powers of two is exact.
    unsigned eight = bits + (3u << 23);
    px[PX_NARROW] = legacy_pixels(eight, 36);
    px[PX_SHORT] = legacy_pixels(eight, 45);
    jint sizes = layout(w, h, legacy_pixels(bits + (8u << 23), 1), heap);
    int edge = port_legacy_icon_size(sizes);
    px[PX_RADIUS] = (jint)legacy_product(float_bits(.23f), edge);
    px[PX_END] = port_legacy_icon_end(edge);
    return sizes;
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_legacy_Workspace_legacyPixels(
        JNIEnv *env, jclass, jint w, jint h, jfloat density, jint heap, jintArray metrics) {
    if (!metrics || (*env)->GetArrayLength(env, metrics) < PX_WORDS) return 0;
    jint px[PX_WORDS];
    jint sizes = display_pixels(w, h, density, heap, px);
    if (sizes)
        (*env)->SetIntArrayRegion(env, metrics, PX_FIRST, PX_WORDS - PX_FIRST, px + PX_FIRST);
    return sizes;
}

static bool exceeds(unsigned magnitude, jfloat limit) {
    unsigned bits = float_bits(limit);
    if ((bits & 0x7fffffffu) > 0x7f800000u) return false;
    return bits > 0x80000000u || magnitude > (bits & 0x7fffffffu);
}

JNIEXPORT jlong JNICALL Java_org_glassyass_launcher_legacy_Workspace_input(
        JNIEnv *, jclass, jint action, jint state, jint first, jint size,
        jfloat dx, jfloat dy, jfloat horizontal, jfloat vertical) {
    bool library = port_legacy_input_library(state);
    int flags = SHOW;
    if (port_legacy_input_text(action)) return port_legacy_text_command(state);
    if (port_legacy_input_open_search(action, library)) return SHOW | VERTICAL | FOCUS;
    if (port_legacy_input_unhandled_back(action, first, state)) return 0;
    if (port_legacy_input_home(action)) return port_legacy_home_command(library, state);
    if (port_legacy_input_pointer(action)) {
        if (action == LEGACY_DOWN) return TRACK;
        if (port_legacy_input_cancelled(state)) return EAT;
        if (library || (action != LEGACY_MOVE && action != LEGACY_UP)) return 0;
        unsigned x = float_bits(dx) & 0x7fffffffu, y = float_bits(dy) & 0x7fffffffu;
        if (x > 0x7f800000u || y > 0x7f800000u) return 0;
        bool swipe = x > y && exceeds(x, horizontal);
        bool up = y > x && (float_bits(dy) >> 31) && exceeds(y, vertical);
        if (port_legacy_no_swipe(swipe, up)) return 0;
        flags |= CANCEL_GRID | EAT;
        if (up) return port_legacy_swipe_library(flags);
        action = float_bits(dx) >> 31 ? INPUT_NEXT : INPUT_PREV;
    }
    uint32_t offset = port_legacy_turn_offset(action, first, size);
    return (jlong)(((uint64_t)offset << 32) | (unsigned)flags);
}

// One plan per layout/page change, never one JNI crossing per bound cell.
// Slots and flags match Workspace.javaFrame. A remeasure stages the new
// cell geometry immediately but leaves the anchor alone until the posted
// page change, just as GridView expects during onSizeChanged.
enum {
    F_FIRST, F_NUMBER, F_TOTAL, F_COUNT, F_PREVIOUS,
    F_FOLLOWING, F_HEADER, F_TRAY, F_TITLE, F_EMPTY,
    F_REVEAL, F_HEIGHT, F_TOP, F_INK, F_SHADOW,
    F_SHADE, F_BACKGROUND, F_ACCENT, F_HINT, F_GLASS_TOP,
    F_GLASS_BOTTOM, F_BAKED, F_SCROLL, FRAME_WORDS,
    FRAME_INPUTS = 11,
    STAGE = 16, PACKED_SEARCH = 32, LIVE_PAGE = 64, PAGE_ROWS = 56,
    VISIBLE = 0, INVISIBLE = 4, GONE = 8
};
static bool legacy_frame_valid(const jint *v) {
    return v[1] >= 0 && v[2] > 0 && v[3] >= 0 && (unsigned)v[5] <= 5;
}

static bool page(jint *v) {
    const int offset = v[0], old = v[1], size = v[2], count = v[3], state = v[4];
    const int shadow = v[6], height = v[7], top = v[8];
    const int libraryHeight = v[9], libraryTop = v[10];
    if (!legacy_frame_valid(v)) return false;
    const bool library = port_legacy_frame_library(state), changed = port_legacy_view_changed(library, state);
    const bool labels = port_legacy_labels(library, state);
    const int total = port_legacy_frame_empty(count) ? 1 : 1 + (int)legacy_div(port_legacy_last_row(count), size);
    int current = library || offset <= 0 ? 0 : (int)legacy_div(offset, size);
    if (current >= total) current = port_legacy_last_page(total);
    const int first = port_legacy_first(state, old, current, size);
    v[F_FIRST] = first;
    v[F_NUMBER] = port_legacy_page_number(current);
    v[F_TOTAL] = total;
    v[F_COUNT] = port_legacy_visible(library, count, size, first);
    v[F_PREVIOUS] = port_legacy_has_previous(current) ? VISIBLE : INVISIBLE;
    v[F_FOLLOWING] = port_legacy_has_next(library, current, total) ? VISIBLE : INVISIBLE;
    v[F_HEADER] = changed ? (library ? VISIBLE : GONE) : -1;
    v[F_TRAY] = library ? GONE : VISIBLE;
    v[F_TITLE] = port_legacy_nav(library, total);
    v[F_EMPTY] = port_legacy_app_mode(state, library);
    v[F_REVEAL] = port_legacy_redraw(changed, old, first, count);
    v[F_HEIGHT] = port_legacy_row_height(library, libraryHeight, height);
    v[F_TOP] = port_legacy_row_top(library, libraryTop, top);
    v[F_INK] = labels ? -1 : 0;
    v[F_SHADOW] = port_legacy_label_shadow(labels, shadow);
    v[F_SHADE] = port_legacy_label_shade(labels);
    v[F_SCROLL] = port_legacy_scroll_enabled(library);
    return true;
}

// Only a layout or a caller requesting a standalone frame needs paint.
static bool frame(jint *v) {
    int palette = v[5];
    if (!page(v)) return false;
    static const unsigned base[] = {
        0xff0a142c, 0xff101932, 0xff093a39, 0xff392456, 0xff572d27, 0xff17181d
    };
    static const unsigned light[] = {
        0xffe0f5ff, 0xffa3c7ff, 0xff9aefd4, 0xffe2c5ff, 0xffffc49b, 0xffd0d4df
    };
    v[F_BACKGROUND] = base[palette];
    v[F_ACCENT] = light[palette];
    v[F_HINT] = port_legacy_original_hint(palette) ? 0xffc3e3ed : light[palette];
    v[F_GLASS_TOP] = port_legacy_glass_top(palette);
    v[F_GLASS_BOTTOM] = port_legacy_original_glass_bottom(palette) ? 0x44305575 : base[palette];
    v[F_BAKED] = port_legacy_baked_backdrop(palette); // baked sky and glass strip
    return true;
}

static void frame_inputs(jint *v, const jint *m, int offset, int first, int count,
        int state, int shadow) {
    v[0] = offset;
    v[1] = first;
    v[2] = m[3];
    v[3] = count;
    v[4] = state;
    v[5] = m[0];
    v[6] = shadow;
    for (int i = 0; i < 4; ++i) v[7 + i] = m[4 + i];
}

JNIEXPORT jboolean JNICALL Java_org_glassyass_launcher_legacy_Workspace_frame(
        JNIEnv *env, jclass, jintArray plan) {
    if (!plan || (*env)->GetArrayLength(env, plan) < FRAME_WORDS) return JNI_FALSE;
    jint v[FRAME_WORDS];
    (*env)->GetIntArrayRegion(env, plan, 0, FRAME_INPUTS, v);
    if ((*env)->ExceptionCheck(env) || !frame(v)) return JNI_FALSE;
    (*env)->SetIntArrayRegion(env, plan, 0, FRAME_WORDS, v);
    return JNI_TRUE;
}

static bool stage_layout(jint *m, bool initial, jint *v, int first, int count,
        int state, int shadow) {
    if (initial ? !legacy_surface(m) : !legacy_geometry(m)) return false;
    m[11] += m[2]; // Rounded 20dp label space plus the scaled icon.
    frame_inputs(v, m, first, first, count, port_legacy_stage_layout(state), shadow);
    return frame(v);
}

// On attach, style changes and GridView remeasurement, stage cell bounds,
// tray height and the matching adapter frame together. Keep the old anchor
// until the posted page change. The first surface has a distinct top inset.
JNIEXPORT jboolean JNICALL Java_org_glassyass_launcher_legacy_Workspace_legacyLayout(
        JNIEnv *env, jclass, jintArray measured, jboolean initial, jintArray plan,
        jint first, jint count, jint state, jint shadow) {
    int inputs = initial ? LEGACY_SURFACE_WORDS : LEGACY_METRICS;
    if (!measured || !plan || (*env)->GetArrayLength(env, measured) < inputs ||
            (*env)->GetArrayLength(env, plan) < FRAME_WORDS ||
            (*env)->IsSameObject(env, measured, plan)) return JNI_FALSE;
    jint m[LEGACY_SURFACE_WORDS];
    (*env)->GetIntArrayRegion(env, measured, 0, inputs, m);
    if ((*env)->ExceptionCheck(env)) return JNI_FALSE;
    jint v[FRAME_WORDS];
    if (!stage_layout(m, initial, v, first, count, state, shadow)) return JNI_FALSE;
    (*env)->SetIntArrayRegion(env, measured, 0, 12, m);
    (*env)->SetIntArrayRegion(env, plan, 0, FRAME_WORDS, v);
    return JNI_TRUE;
}

// Build the display-lifetime pixels, initial geometry and first frame
// together. Only publish a complete plan. A rejected style (-1) still
// permits native catalog/search on a supported density.
JNIEXPORT jint JNICALL Java_org_glassyass_launcher_legacy_Workspace_legacyAttach(
        JNIEnv *env, jclass, jintArray metrics, jintArray measured, jintArray plan,
        jint w, jint h, jfloat density, jint heap, jint screen_height, jint sdk,
        jboolean animate, jint first, jint count, jint state) {
    if (!metrics || !measured || !plan ||
            (*env)->GetArrayLength(env, metrics) < PX_WORDS ||
            (*env)->GetArrayLength(env, measured) < LEGACY_SURFACE_WORDS ||
            (*env)->GetArrayLength(env, plan) < FRAME_WORDS ||
            (*env)->IsSameObject(env, metrics, measured) ||
            (*env)->IsSameObject(env, metrics, plan) ||
            (*env)->IsSameObject(env, measured, plan)) return 0;
    jint px[PX_WORDS], m[LEGACY_SURFACE_WORDS], v[FRAME_WORDS];
    jint sizes = display_pixels(w, h, density, heap, px);
    if (!sizes) return 0;
    (*env)->GetIntArrayRegion(env, metrics, 0, PX_FIRST, px);
    if ((*env)->ExceptionCheck(env)) return 0;
    px[3] = port_legacy_unpack_columns(sizes); // Automatic columns before user overrides.
    px[6] = px[PX_STEP_WIDTH];
    for (int i = 0; i < LEGACY_METRICS; ++i) m[i] = px[i];
    m[17] = screen_height;
    m[18] = px[PX_NARROW];
    m[19] = px[PX_SHORT];
    m[20] = legacy_platform(sdk);
    m[21] = port_legacy_enable_animation(animate);
    m[LEGACY_BITMAP_EDGE] = port_legacy_attach_edge(sizes);
    if (!stage_layout(m, true, v, first, count, state, px[PX_CELL_INSET])) return -1;
    px[6] = m[8]; // Keep the unscaled icon for later style changes.
    m[LEGACY_CACHE_LIMIT] = port_legacy_cache_limit(sizes);
    (*env)->SetIntArrayRegion(env, metrics, 0, PX_WORDS, px);
    (*env)->SetIntArrayRegion(env, measured, 0, LEGACY_SURFACE_WORDS, m);
    (*env)->SetIntArrayRegion(env, plan, 0, FRAME_WORDS, v);
    return 1;
}

// A changed query produces the projection and the exact corresponding
// visibility, text, reveal and row geometry in one trip. Validate the frame
// first so a bad destination cannot partially compact a prefix projection.
JNIEXPORT jint JNICALL Java_org_glassyass_launcher_legacy_Workspace_legacyLibrary(
        JNIEnv *env, jclass, jobject buffer, jstring text, jintArray rows, jint previous,
        jintArray plan) {
    if (!plan || (*env)->GetArrayLength(env, plan) < FRAME_WORDS ||
            (*env)->IsSameObject(env, plan, rows)) return -1;
    jint v[FRAME_WORDS];
    (*env)->GetIntArrayRegion(env, plan, 0, FRAME_INPUTS, v);
    if ((*env)->ExceptionCheck(env) || !legacy_frame_valid(v) ||
            (v[4] & (LIBRARY | STAGE)) != LIBRARY) return -1;
    LegacyCatalog c;
    int count = legacy_search(env, buffer, text, rows, previous, false, &c);
    if (port_legacy_search_failed(count) || (*env)->ExceptionCheck(env)) return -1;
    v[3] = count;
    if (!frame(v)) return -1;
    (*env)->SetIntArrayRegion(env, plan, 0, FRAME_WORDS, v);
    return count;
}

// Compare only published controls. A staged measure has updated cell
// geometry, but its rail has not reached the views yet (negative title).
enum { STEP_BACK = 1, STEP_FORWARD = 2, CAPTION = 4, PLACEHOLDER = 8, SCROLLBAR = 16 };
static int page_changes(const jint *old, const jint *v) {
    if (old[F_TITLE] < 0) return STEP_BACK | STEP_FORWARD | CAPTION | PLACEHOLDER | SCROLLBAR;
    bool numbered = v[F_TITLE] == 1 &&
        (old[F_NUMBER] != v[F_NUMBER] || old[F_TOTAL] != v[F_TOTAL]);
    return (old[F_PREVIOUS] != v[F_PREVIOUS] ? STEP_BACK : 0)
         | (old[F_FOLLOWING] != v[F_FOLLOWING] ? STEP_FORWARD : 0)
         | (old[F_TITLE] != v[F_TITLE] || numbered ? CAPTION : 0)
         | (old[F_EMPTY] != v[F_EMPTY] ? PLACEHOLDER : 0)
         | (v[F_HEADER] >= 0 ? SCROLLBAR : 0);
}

// Copy at most one automatic grid (8 columns x 7 rows). A long library
// keeps its packed backing for later scrolls. Only read the projection on
// cached pages, never rescan UTF-16 labels just to turn a page.
static int page_rows(const LegacyCatalog *c, jint *out, bool search, int first, int count) {
    if (search ? c->n > 65536 : c->scratch[4] > c->n) return -1;
    int limit = search ? (int)c->n : (int)c->scratch[4];
    int n = gp_min(count, PAGE_ROWS);
    for (int i = 0; i < n; ++i) {
        int row = port_legacy_adapter_row(first, i);
        if (port_legacy_projection_outside(row, limit)) return -1;
        int id = port_legacy_projection_desktop(search) ? c->scratch[port_legacy_projection_slot(row)] : c->order[row] >> 16;
        if (port_legacy_row_outside(id, c->n)) return -1;
        out[i] = id;
    }
    return n;
}

// The live frame retains the eight measured words alongside paint. One
// region read and write cover geometry, controls and any projected rows.
// Standalone callers keep the original separate measured/plan contract.
JNIEXPORT jint JNICALL Java_org_glassyass_launcher_legacy_Workspace_legacyPage(
        JNIEnv *env, jclass, jintArray measured, jintArray plan, jint offset, jint count,
        jint state, jint shadow, jobject buffer, jstring query, jintArray rows, jint previous) {
    enum { ROW_START = FRAME_WORDS + LEGACY_GEOMETRY, LIVE_WORDS = ROW_START + PAGE_ROWS };
    bool live = state & LIVE_PAGE, library = state & LIBRARY, packed = state & PACKED_SEARCH;
    if (!plan || (state & STAGE) ||
            (*env)->GetArrayLength(env, plan) < (live ? LIVE_WORDS : FRAME_WORDS)) return -1;
    jint old[F_EMPTY + 1], v[LIVE_WORDS];
    if (!live) {
        if (!measured || (*env)->GetArrayLength(env, measured) < LEGACY_GEOMETRY ||
                (*env)->IsSameObject(env, measured, plan)) return -1;
        (*env)->GetIntArrayRegion(env, measured, 0, LEGACY_GEOMETRY, v + FRAME_WORDS);
        if ((*env)->ExceptionCheck(env)) return -1;
    }
    (*env)->GetIntArrayRegion(env, plan, 0, live ? ROW_START : F_SCROLL, v);
    if ((*env)->ExceptionCheck(env)) return -1;
    for (int i = 0; i <= F_EMPTY; ++i) old[i] = v[i];
    frame_inputs(v, v + FRAME_WORDS, offset, old[F_FIRST], count, state, shadow);
    LegacyCatalog c;
    bool project = live && buffer && (!library || packed);
    if (query) {
        if (!library || !legacy_frame_valid(v) || (rows && ((*env)->IsSameObject(env, rows, plan)
                || (*env)->IsSameObject(env, rows, measured)))) return -1;
        int matches = legacy_search(env, buffer, query, rows, previous, packed, &c);
        if (matches < 0 || (*env)->ExceptionCheck(env)) return -1;
        v[3] = matches;
    } else if (project && !batch(env, buffer, &c, PROJECTION)) return -1;
    if (!page(v)) return -1;
    int cached = project ? page_rows(&c, v + ROW_START, library, v[F_FIRST], v[F_COUNT]) : 0;
    if (cached < 0) return -1;
    (*env)->SetIntArrayRegion(env, plan, 0, cached ? ROW_START + cached : FRAME_WORDS, v);
    return page_changes(old, v) | (cached << 5);
}

// Keep service probes staged. An ineligible device never needs the memory
// snapshot or power service. Runtime decisions include both system scales
// and compute the exact ActivityOptions pivot in the same call.
enum {
    DEVICE = 0, MEMORY = 1, REVEAL = 2, OPEN = 3,
    ACCELERATED = 8, SHOWN = 16, SAVING = 32
};

static bool positive(jfloat f) {
    unsigned bits = float_bits(f);
    return bits && bits <= 0x7f800000u;
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_legacy_Workspace_effect(
        JNIEnv *env, jclass, jint stage, jint flags, jint a, jint b, jlong ram,
        jfloat animator, jfloat transition, jint padding, jint edge, jintArray pivot) {
    switch (stage) {
    case DEVICE:
        return port_legacy_motion(flags, a, b);
    case MEMORY:
        return port_legacy_power(flags) && ram > (1LL << 30);
    case REVEAL:
    case OPEN:
        if ((flags & (ACCELERATED | SHOWN | SAVING)) != (ACCELERATED | SHOWN)
                || !positive(animator)) return 0;
        if (stage == REVEAL) return 145;
        if (!positive(transition) || a < edge || b < edge ||
                !pivot || (*env)->GetArrayLength(env, pivot) < 2) return 0;
        // Java subtraction wraps if a corrupt icon preference gives a
        // negative edge. The normal case is a centered, top-padded tile.
        jint xy[] = {port_legacy_center(a, edge), port_legacy_inset(padding, b, edge)};
        (*env)->SetIntArrayRegion(env, pivot, 0, 2, xy);
        return 1;
    default:
        return 0;
    }
}

// The UI snapshots the sorted dock indices when resolving preferences.
// Catalog scratch can then be reused by arbitrary intervening searches.
// Compare component keys, not indices: duplicate activities are legal.
// Return new count in bits 0..2 and feedback in the high bits. An imported
// dock with more than four entries is edited during serialization below.
enum { DOCK_FULL = 8 };
static int legacy_edit(const LegacyCatalog *c, jint *ids, int count, int target, bool library) {
    LegacyText key = legacy_key(c, target);
    int match = -1;
    for (int i = 0; i < count; ++i) {
        if ((unsigned)ids[i] >= c->n) return -1;
        if (match < 0 && legacy_key_equal(key, legacy_key(c, ids[i]))) match = i;
    }
    bool remove = match >= 0;
    if (port_legacy_check_dock_space(remove) && count == 4) return DOCK_FULL;
    if (port_legacy_add_pin(remove)) ids[count++] = target;
    else {
        --count;
        for (int i = match; i < count; ++i) ids[i] = ids[i + 1];
    }
    return count | port_legacy_pin_feedback(library, remove);
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_legacy_Workspace_editDock(
        JNIEnv *env, jclass, jobject buffer, jintArray order, jint count, jint target,
        jboolean library) {
    LegacyCatalog c;
    if (count < 0 || count > 4 || !order || (*env)->GetArrayLength(env, order) < 4 ||
            !batch(env, buffer, &c, SORTED) || (unsigned)target >= c.n) return -1;
    jint ids[4];
    (*env)->GetIntArrayRegion(env, order, 0, count, ids);
    if ((*env)->ExceptionCheck(env)) return -1;
    int edit = legacy_edit(&c, ids, count, target, library);
    if (edit >= 0 && edit != DOCK_FULL)
        (*env)->SetIntArrayRegion(env, order, 0, edit & 7, ids);
    return edit;
}

JNIEXPORT jboolean JNICALL Java_org_glassyass_launcher_legacy_Workspace_legacySurface(
        JNIEnv *env, jclass, jintArray plan) {
    if (!plan || (*env)->GetArrayLength(env, plan) < LEGACY_SURFACE_WORDS) return JNI_FALSE;
    jint v[LEGACY_SURFACE_WORDS];
    (*env)->GetIntArrayRegion(env, plan, 0, LEGACY_SURFACE_WORDS, v);
    if ((*env)->ExceptionCheck(env) || !legacy_surface(v)) return JNI_FALSE;
    (*env)->SetIntArrayRegion(env, plan, 0, LEGACY_SURFACE_OUTPUTS, v);
    return JNI_TRUE;
}

// The first tap either opens a selector (negative choice) or applies an
// immediate action. Store the requested columns, even on narrow screens
// where the effective count will be capped by legacy_geometry.
JNIEXPORT jint JNICALL Java_org_glassyass_launcher_legacy_Workspace_legacyStyle(
        JNIEnv *, jclass, jint action, jint choice, jboolean names) {
    if (port_legacy_style_toggle(action)) return port_legacy_toggle_labels(names);
    if (port_legacy_style_reset(action)) return 0;
    if (port_legacy_style_missing_choice(choice) || choice >= (port_legacy_style_palette_limit(action) ? 6 : 4)) return -1;
    if (port_legacy_style_palette(action)) return choice;
    if (port_legacy_style_columns(action)) return port_legacy_style_column_value(choice);
    return port_legacy_style_scale(action, choice);
}

// Serialize directly from sorted IDs. The normal path needs only the
// stack. Preserve arbitrary UTF-16, including NUL and unpaired surrogates.
static jstring legacy_serialize(JNIEnv *env, const LegacyCatalog *c, const jint *ids,
        int count, int target, bool bounded) {
    unsigned units = 0;
    int skip = -1;
    bool remove = port_legacy_has_pin_target(target);
    LegacyText selected = remove ? legacy_key(c, target) : (LegacyText){0};
    for (int i = 0; i < count; ++i) {
        if ((unsigned)ids[i] >= c->n) return NULL;
        LegacyText key = legacy_key(c, ids[i]);
        if (remove && skip < 0 && legacy_key_equal(key, selected)) {
            skip = i;
            continue;
        }
        unsigned add = key.length + (units != 0);
        if (add > INT32_MAX - units) return NULL;
        units += add;
    }
    if (port_legacy_remove_target(target) && skip < 0) return NULL;
    jchar local[512], *out = local;
    local[0] = 0; // Removing the last pin writes an empty string.
    jcharArray storage = NULL;
    if (units > sizeof local / sizeof *local) {
        if (bounded) return NULL;
        storage = (*env)->NewCharArray(env, units);
        if (!storage) return NULL;
        out = (*env)->GetCharArrayElements(env, storage, NULL);
        if (!out) return NULL;
    }
    unsigned used = 0;
    for (int i = 0; i < count; ++i) {
        if (i == skip) continue;
        LegacyText key = legacy_key(c, ids[i]);
        if (used) out[used++] = '\n';
        for (unsigned j = 0; j < key.length; ++j) out[used++] = legacy_unit(key, j);
    }
    jstring result = (*env)->NewString(env, out, used);
    if (storage) (*env)->ReleaseCharArrayElements(env, storage, out, JNI_ABORT);
    return result;
}

// Persist sorted component keys verbatim. No encoding conversion, trailing
// separator, or dependency on the most recent search's scratch contents.
// The original bounded entry point keeps its 512-unit contract.
JNIEXPORT jstring JNICALL Java_org_glassyass_launcher_legacy_Workspace_legacyPinText(
        JNIEnv *env, jclass, jobject buffer, jintArray order, jint count) {
    LegacyCatalog c;
    if (count < 0 || count > 4 || !order || (*env)->GetArrayLength(env, order) < count ||
            !batch(env, buffer, &c, SORTED)) return NULL;
    jint ids[4];
    (*env)->GetIntArrayRegion(env, order, 0, count, ids);
    if ((*env)->ExceptionCheck(env)) return NULL;
    return legacy_serialize(env, &c, ids, count, -1, true);
}

// Imported docks may exceed four entries and can only shrink until they
// reach the normal limit. Remove the first matching key (including aliases
// of the same component), preserving order and repetitions. A target of
// -1 serializes a normal dock that outgrew legacyPinText's stack buffer.
JNIEXPORT jstring JNICALL Java_org_glassyass_launcher_legacy_Workspace_legacyWritePins(
        JNIEnv *env, jclass, jobject buffer, jintArray order, jint count, jint target) {
    LegacyCatalog c;
    if (!order || count < 1 || count > (*env)->GetArrayLength(env, order) ||
            !batch(env, buffer, &c, SORTED) ||
            (target != -1 && (unsigned)target >= c.n)) return NULL;
    jint *ids = (*env)->GetIntArrayElements(env, order, NULL);
    if (!ids) return NULL;
    jstring result = legacy_serialize(env, &c, ids, count, target, false);
    (*env)->ReleaseIntArrayElements(env, order, ids, JNI_ABORT);
    return result;
}

// Edit, serialize and project the next Home in one validated catalog
// visit. The fifth order word carries feedback and the new count. Do not
// publish any row changes on a full dock or a failed conversion.
JNIEXPORT jstring JNICALL Java_org_glassyass_launcher_legacy_Workspace_legacyToggle(
        JNIEnv *env, jclass, jobject buffer, jintArray order, jint count, jint target,
        jboolean library) {
    LegacyCatalog c;
    if (count < 0 || count > 4 || !order || (*env)->GetArrayLength(env, order) < 5 ||
            !batch(env, buffer, &c, SORTED) || (unsigned)target >= c.n) return NULL;
    jint ids[5];
    (*env)->GetIntArrayRegion(env, order, 0, 4, ids);
    if ((*env)->ExceptionCheck(env)) return NULL;
    int edit = legacy_edit(&c, ids, count, target, library);
    if (port_legacy_pin_rejected(edit)) return NULL;
    ids[4] = edit;
    if (port_legacy_dock_full(edit)) {
        (*env)->SetIntArrayRegion(env, order, 4, 1, ids + 4);
        return NULL;
    }
    count = edit & 7;
    // A malformed component containing the delimiter cannot round-trip
    // directly. Let the key fallback serialize and resolve it as before.
    LegacyText keys[4];
    for (int i = 0; i < count; ++i) {
        keys[i] = legacy_key(&c, ids[i]);
        for (unsigned j = 0; j < keys[i].length; ++j)
            if (legacy_unit(keys[i], j) == '\n') return NULL;
    }
    jstring saved = legacy_serialize(env, &c, ids, count, -1, false);
    if (!saved) return NULL;
    legacy_project(&c, count ? keys : NULL, count);
    for (int i = 0; port_legacy_more_pins(i, count); ++i) ids[i] = c.scratch[i];
    (*env)->SetIntArrayRegion(env, order, 0, 5, ids);
    return saved;
}

// Normal docks reuse the caller's four IDs plus count. Only oversized
// imports allocate, including a five-pin dock (distinguished by identity).
static jintArray resolve_dock(JNIEnv *env, jobject buffer, jstring saved, jintArray slots) {
    LegacyCatalog c;
    if (!batch(env, buffer, &c, SORTED)) return NULL;
    unsigned length = saved ? (unsigned)(*env)->GetStringLength(env, saved) : 0;
    const jchar *p = saved ? (*env)->GetStringChars(env, saved, NULL) : NULL;
    if (saved && !p) return NULL;
    LegacyText input = {p, length, false};
    unsigned count = slots ? legacy_dock(&c, input) : legacy_import_pins(&c, input, NULL);
    jintArray result = slots;
    if (count > 4) {
        result = (*env)->NewIntArray(env, count);
        if (result) {
            jint *order = (*env)->GetIntArrayElements(env, result, NULL);
            if (order) {
                legacy_import_pins(&c, input, order);
                (*env)->ReleaseIntArrayElements(env, result, order, 0);
            } else result = NULL;
        }
    } else if (slots) {
        jint ids[5] = {[4] = (jint)count};
        for (unsigned i = 0; i < count; ++i) ids[i] = c.scratch[i];
        (*env)->SetIntArrayRegion(env, slots, 0, 5, ids);
    }
    if (saved) (*env)->ReleaseStringChars(env, saved, p);
    return result;
}

JNIEXPORT jintArray JNICALL Java_org_glassyass_launcher_legacy_Workspace_legacyDock(
        JNIEnv *env, jclass, jobject buffer, jstring saved, jintArray slots) {
    if (!slots || (*env)->GetArrayLength(env, slots) < 5) return NULL;
    return resolve_dock(env, buffer, saved, slots);
}

JNIEXPORT jintArray JNICALL Java_org_glassyass_launcher_legacy_Workspace_legacyImportedPins(
        JNIEnv *env, jclass, jobject buffer, jstring saved) {
    return saved ? resolve_dock(env, buffer, saved, NULL) : NULL;
}
