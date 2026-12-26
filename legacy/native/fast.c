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
    unsigned count = dock ? legacy_dock(&c, input) : legacy_filter(&c, input, c.scratch);
    if (text) (*env)->ReleaseStringChars(env, text, p);
    return dock && count > 4 ? -1 : (int)count;
}

// Leave the desktop in catalog scratch. The library has one lazily allocated
// index array, reused across queries. A longer prefix can only lose matches,
// so compact the previous indices in place. No per-match JNI or Java list.
static int legacy_search(JNIEnv *env, jobject buffer, jstring text, jintArray rows, jint previous) {
    LegacyCatalog c;
    if (!text || !rows || !batch(env, buffer, &c, true) ||
            (*env)->GetArrayLength(env, rows) < (jint)c.n ||
            previous < -1 || previous > (jint)c.n) return -1;
    if (!previous || !c.n) return 0;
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
    LegacyText query = {p, length};
    // Avoid copying a catalog-sized array in both directions on VMs
    // without pinning. Most prefixes narrow to a small handful of rows.
    jint local[128];
    unsigned candidates = previous < 0 ? c.n : (unsigned)previous;
    jint *ids = local;
    int count = -1;
    if (candidates > sizeof local / sizeof *local) {
        ids = (*env)->GetIntArrayElements(env, rows, NULL);
    } else if (previous > 0) {
        (*env)->GetIntArrayRegion(env, rows, 0, previous, ids);
        if ((*env)->ExceptionCheck(env)) ids = NULL;
    }
    if (ids) {
        if (previous == -1) count = legacy_filter(&c, query, (unsigned *)ids);
        else {
            count = 0;
            for (int i = 0; i < previous; ++i) {
                unsigned id = ids[i];
                if (id >= c.n) {
                    count = -1;
                    break;
                }
                if (legacy_contains(legacy_field(&c, c.order[id], true), query))
                    ids[count++] = (jint)id;
            }
        }
        if (ids != local)
            (*env)->ReleaseIntArrayElements(env, rows, ids, count < 0 ? JNI_ABORT : 0);
        else if (count > 0 && count != previous)
            (*env)->SetIntArrayRegion(env, rows, 0, count, ids);
    }
    if (p != small) (*env)->ReleaseStringChars(env, text, p);
    return count;
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_legacy_Workspace_legacySearch(
        JNIEnv *env, jclass, jobject buffer, jstring text, jintArray rows, jint previous) {
    return legacy_search(env, buffer, text, rows, previous);
}

// Touch uses the full MotionEvent action, including pointer index bits. The
// other input sources use negative numbers. Return the requested offset in
// the high word, leaving the low word for ordered Android side effects.
enum {
    INPUT_PREV = -1, INPUT_NEXT = -2, INPUT_CENTER = -3, INPUT_BACK = -4,
    INPUT_HOME = -5, INPUT_TEXT = -6,
    LEGACY_DOWN = 0, LEGACY_UP = 1, LEGACY_MOVE = 2,
    LIBRARY = 1, CANCELLED = 2, FOCUSED = 4, TYPED = 8, RESETTING = 16,
    TRACK = 1, EAT = 2, CANCEL_GRID = 4, SHOW = 8, VERTICAL = 16, FOCUS = 32,
    HIDE_IME = 64, CLEAR_TEXT = 128, CLEAR_FOCUS = 256, FOCUS_HOME = 512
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
        px[PX_FIRST + i] = legacy_pixels(bits, units[i]);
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
    unsigned flags = SHOW;
    switch (action) {
    case INPUT_TEXT:
        return state & RESETTING ? 0 : SHOW | VERTICAL;
    case INPUT_CENTER:
        if (!(state & LIBRARY)) return SHOW | VERTICAL | FOCUS;
        break;
    case INPUT_BACK:
        if (!(state & (LIBRARY | TYPED | FOCUSED)) && !first) return 0;
        break;
    case INPUT_HOME:
        break;
    case LEGACY_DOWN:
        return TRACK;
    default: {
        if (state & CANCELLED) return EAT;
        if ((state & LIBRARY) || (action != LEGACY_MOVE && action != LEGACY_UP)) return 0;
        unsigned x = float_bits(dx) & 0x7fffffffu, y = float_bits(dy) & 0x7fffffffu;
        if (x > 0x7f800000u || y > 0x7f800000u) return 0;
        flags |= CANCEL_GRID | EAT;
        if (y > x && (float_bits(dy) >> 31) && exceeds(y, vertical))
            return flags | VERTICAL;
        if (x <= y || !exceeds(x, horizontal)) return 0;
        action = float_bits(dx) >> 31 ? INPUT_NEXT : INPUT_PREV;
        [[fallthrough]];
    }
    case INPUT_NEXT:
    case INPUT_PREV: {
        // Mirror Java int wrapping, even for an imported oversized grid.
        unsigned offset = action == INPUT_NEXT ? (unsigned)first + size : (unsigned)first - size;
        return (jlong)(((uint64_t)offset << 32) | flags);
    }
    }
    return SHOW | FOCUS_HOME | (state & LIBRARY ? HIDE_IME : 0)
        | (state & TYPED ? CLEAR_TEXT : 0) | (state & FOCUSED ? CLEAR_FOCUS : 0);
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
    STAGE = 16,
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
    const bool library = state & LIBRARY, changed = port_legacy_view_changed(library, state);
    const bool labels = port_legacy_labels(library, state);
    const int total = count ? 1 + (int)legacy_div(count - 1, size) : 1;
    int current = library || offset <= 0 ? 0 : (int)legacy_div(offset, size);
    if (current >= total) current = total - 1;
    const int first = port_legacy_first(state, old, current, size);
    v[F_FIRST] = first;
    v[F_NUMBER] = current + 1;
    v[F_TOTAL] = total;
    v[F_COUNT] = port_legacy_visible(library, count, size, first);
    v[F_PREVIOUS] = current ? VISIBLE : INVISIBLE;
    v[F_FOLLOWING] = port_legacy_has_next(library, current, total) ? VISIBLE : INVISIBLE;
    v[F_HEADER] = changed ? (library ? VISIBLE : GONE) : -1;
    v[F_TRAY] = library ? GONE : VISIBLE;
    v[F_TITLE] = port_legacy_nav(library, total);
    v[F_EMPTY] = port_legacy_app_mode(state, library);
    v[F_REVEAL] = port_legacy_redraw(changed, old, first, count);
    v[F_HEIGHT] = library ? libraryHeight : height;
    v[F_TOP] = library ? libraryTop : top;
    v[F_INK] = labels ? -1 : 0;
    v[F_SHADOW] = labels ? shadow : 0;
    v[F_SHADE] = labels ? (jint)0x99000000u : 0;
    v[F_SCROLL] = library;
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
    v[F_HINT] = palette ? light[palette] : 0xffc3e3ed;
    v[F_GLASS_TOP] = palette ? 0x44ffffff : 0x552d567b;
    v[F_GLASS_BOTTOM] = palette ? base[palette] : 0x44305575;
    v[F_BAKED] = !palette; // baked sky and glass strip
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
    frame_inputs(v, m, first, first, count, state | STAGE, shadow);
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
    m[21] = animate;
    m[LEGACY_BITMAP_EDGE] = port_legacy_icon_size(sizes);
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
    int count = legacy_search(env, buffer, text, rows, previous);
    if (count < 0 || (*env)->ExceptionCheck(env)) return -1;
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

// A turn, cached query or incremental filter uses the same page planner.
// Leave the seven layout-time paint words in place. On rejection neither
// the last displayed frame nor a valid search projection is consumed.
JNIEXPORT jint JNICALL Java_org_glassyass_launcher_legacy_Workspace_legacyPage(
        JNIEnv *env, jclass, jintArray measured, jintArray plan, jint offset, jint count,
        jint state, jint shadow, jobject buffer, jstring query, jintArray rows, jint previous) {
    if (!measured || !plan || (state & STAGE) ||
            (*env)->GetArrayLength(env, measured) < LEGACY_GEOMETRY ||
            (*env)->GetArrayLength(env, plan) < FRAME_WORDS ||
            (*env)->IsSameObject(env, measured, plan)) return -1;
    jint m[LEGACY_GEOMETRY], old[F_EMPTY + 1], v[FRAME_WORDS];
    (*env)->GetIntArrayRegion(env, measured, 0, LEGACY_GEOMETRY, m);
    if ((*env)->ExceptionCheck(env)) return -1;
    (*env)->GetIntArrayRegion(env, plan, 0, F_EMPTY + 1, old);
    if ((*env)->ExceptionCheck(env)) return -1;
    frame_inputs(v, m, offset, old[F_FIRST], count, state, shadow);
    if (query) {
        if (!(state & LIBRARY) || !legacy_frame_valid(v) ||
                (*env)->IsSameObject(env, rows, plan) || (*env)->IsSameObject(env, rows, measured))
            return -1;
        int matches = legacy_search(env, buffer, query, rows, previous);
        if (matches < 0 || (*env)->ExceptionCheck(env)) return -1;
        v[3] = matches;
    }
    if (!page(v)) return -1;
    (*env)->SetIntArrayRegion(env, plan, 0, F_BACKGROUND, v);
    (*env)->SetIntArrayRegion(env, plan, F_SCROLL, 1, v + F_SCROLL);
    return page_changes(old, v);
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
enum { DOCK_FULL = 8, PINNED = 16, UNPINNED = 24, REVEAL_DOCK = 32 };
static int legacy_edit(const LegacyCatalog *c, jint *ids, int count, int target, bool library) {
    LegacyText key = legacy_key(c, target);
    int match = -1;
    for (int i = 0; i < count; ++i) {
        if ((unsigned)ids[i] >= c->n) return -1;
        if (match < 0 && legacy_key_equal(key, legacy_key(c, ids[i]))) match = i;
    }
    if (match >= 0) {
        --count;
        for (int i = match; i < count; ++i) ids[i] = ids[i + 1];
    } else {
        if (count == 4) return DOCK_FULL;
        ids[count++] = target;
    }
    return count | (!library ? REVEAL_DOCK : match >= 0 ? UNPINNED : PINNED);
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_legacy_Workspace_editDock(
        JNIEnv *env, jclass, jobject buffer, jintArray order, jint count, jint target,
        jboolean library) {
    LegacyCatalog c;
    if (count < 0 || count > 4 || !order || (*env)->GetArrayLength(env, order) < 4 ||
            !batch(env, buffer, &c, true) || (unsigned)target >= c.n) return -1;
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
    switch (action) {
    case 0: return choice >= 0 && choice < 6 ? choice : -1;
    case 1: return choice >= 0 && choice < 4 ? (choice ? choice + 2 : 0) : -1;
    case 2: return choice >= 0 && choice < 4 ? 80 + choice * 10 : -1;
    case 3: return !names;
    case 4: return 0;
    default: return -1;
    }
}

// Serialize directly from sorted IDs. The normal path needs only the
// stack. Preserve arbitrary UTF-16, including NUL and unpaired surrogates.
static jstring legacy_serialize(JNIEnv *env, const LegacyCatalog *c, const jint *ids,
        int count, int target, bool bounded) {
    unsigned units = 0;
    int skip = -1;
    for (int i = 0; i < count; ++i) {
        if ((unsigned)ids[i] >= c->n) return NULL;
        LegacyText key = legacy_key(c, ids[i]);
        if (target >= 0 && skip < 0 && legacy_key_equal(key, legacy_key(c, target))) {
            skip = i;
            continue;
        }
        unsigned add = key.length + (units != 0);
        if (add > INT32_MAX - units) return NULL;
        units += add;
    }
    if (target >= 0 && skip < 0) return NULL;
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
        for (unsigned j = 0; j < key.length; ++j) out[used++] = key.p[j];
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
            !batch(env, buffer, &c, true)) return NULL;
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
            !batch(env, buffer, &c, true) ||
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
            !batch(env, buffer, &c, true) || (unsigned)target >= c.n) return NULL;
    jint ids[5];
    (*env)->GetIntArrayRegion(env, order, 0, 4, ids);
    if ((*env)->ExceptionCheck(env)) return NULL;
    int edit = legacy_edit(&c, ids, count, target, library);
    if (edit < 0) return NULL;
    ids[4] = edit;
    if (edit == DOCK_FULL) {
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
            if (keys[i].p[j] == '\n') return NULL;
    }
    jstring saved = legacy_serialize(env, &c, ids, count, -1, false);
    if (!saved) return NULL;
    legacy_project(&c, count ? keys : NULL, count);
    for (int i = 0; i < count; ++i) ids[i] = c.scratch[i];
    (*env)->SetIntArrayRegion(env, order, 0, 5, ids);
    return saved;
}

// Normal docks reuse the caller's four IDs plus count. Only oversized
// imports allocate, including a five-pin dock (distinguished by identity).
static jintArray resolve_dock(JNIEnv *env, jobject buffer, jstring saved, jintArray slots) {
    LegacyCatalog c;
    if (!batch(env, buffer, &c, true)) return NULL;
    unsigned length = saved ? (unsigned)(*env)->GetStringLength(env, saved) : 0;
    const jchar *p = saved ? (*env)->GetStringChars(env, saved, NULL) : NULL;
    if (saved && !p) return NULL;
    LegacyText input = {p, length};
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
