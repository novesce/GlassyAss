// SPDX-License-Identifier: GPL-3.0-only
#include "gnu23.h"
#include "setting_plan.h"
#include "look.h"
#include "preview.h"
#include "prefsmodel.h"
#include <jni.h>

#define HUB(f) Java_org_glassyass_launcher_SettingsHub_##f
#define PREVIEW(f) Java_org_glassyass_launcher_SettingsPreview_##f

static void write_plan(JNIEnv *env, jintArray out, const jint *data, int n) {
    if (out && (*env)->GetArrayLength(env, out) >= n)
        (*env)->SetIntArrayRegion(env, out, 0, n, data);
}

JNIEXPORT jint JNICALL HUB(restorePage)(JNIEnv *, jclass, jint page, jboolean themed, jboolean profile) {
    return setting_restore(page, themed, profile);
}

JNIEXPORT void JNICALL HUB(planPage)(JNIEnv *env, jclass, jintArray out, jint page, jfloat density,
        jboolean pinned, jboolean functions, jint settings, jint tools, jboolean themed) {
    struct setting_page_plan p = setting_page_plan(page, density, pinned, functions, settings, tools);
    struct setting_menu m = setting_menu(themed, density);
    jint data[SET_PAGE_WORDS] = {p.root, p.back_to_animations, p.top, p.bottom, p.saved, p.nav_pad, p.nav_height,
        p.nav_stroke, p.title_inset, p.pin, p.preview_width, p.preview_height, p.preview_top,
        p.preview_bottom, m.change_icon, m.calculator_second, m.hero_bitmap, m.icon_bitmap, m.hero_height,
        m.icon_height, m.text_height, m.hero_edge, m.icon_edge, SET_SIZE_MAX - SET_SIZE_MIN, SET_SIZE_MIN,
        m.hero.gap, m.hero.title_dp, m.hero.radius, m.icon.gap, m.icon.title_dp, m.icon.radius,
        m.icon_inset, m.text_inset, m.app_pad, m.app_gap, m.app_height};
    // Smaller callers still receive exactly the original 25-word plan.
    if (!out) return;
    jsize capacity = (*env)->GetArrayLength(env, out);
    if (capacity >= SET_FONT_MIN) setting_styles(data);
    if (capacity >= 25) (*env)->SetIntArrayRegion(env, out, 0,
        capacity >= SET_PAGE_WORDS ? SET_PAGE_WORDS : capacity >= SET_FONT_MIN ? SET_FONT_MIN :
        capacity >= SET_NORMAL_STYLE ? SET_NORMAL_STYLE : 25, data);
}

JNIEXPORT void JNICALL HUB(planTab)(JNIEnv *env, jclass, jintArray out, jboolean home,
        jint settings, jint tools) {
    struct setting_tab tab = setting_tab(home, settings, tools);
    jint data[] = {tab.scroll, tab.ltr, tab.rtl, tab.functions};
    write_plan(env, out, data, gnu_countof(data));
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_Welcome_planGuide(JNIEnv *env, jclass,
        jintArray out, jboolean is_home, jint wallpaper, jint size) {
    struct setting_guide_page pages[SET_GUIDE_PAGES];
    if (!out) return;
    jsize capacity = (*env)->GetArrayLength(env, out);
    jint data[SET_GUIDE_PAGES * SET_GUIDE_BOUND];
    static_assert(sizeof pages == SET_GUIDE_PAGES * SET_GUIDE_WORDS * sizeof(jint));
    setting_guide(pages, is_home, wallpaper, size);
    if (capacity >= (jsize)gnu_countof(data)) {
        setting_guide_bindings(data, pages);
        (*env)->SetIntArrayRegion(env, out, 0, gnu_countof(data), data);
    } else if (capacity >= SET_GUIDE_PAGES * SET_GUIDE_WORDS) {
        __builtin_memcpy(data, pages, sizeof pages);
        (*env)->SetIntArrayRegion(env, out, 0, SET_GUIDE_PAGES * SET_GUIDE_WORDS, data);
    }
}

JNIEXPORT void JNICALL Java_org_glassyass_launcher_Welcome_measure(JNIEnv *env, jclass,
        jintArray out, jint width, jint height, jfloat density, jint size) {
    jint layout[SET_WELCOME_LAYOUT];
    setting_guide_layout(layout, width, height, density, size);
    write_plan(env, out, layout, gnu_countof(layout));
}

// Preview both sliders in one batch using the same fractional pixels as Home.
JNIEXPORT jboolean JNICALL PREVIEW(sizeChange)(JNIEnv *env, jclass, jintArray out, jint edge, jint pitch,
        jfloat density, jboolean compact, jint progress, jint font, jboolean fixed, jboolean hidden,
        jint saved, jint saved_font, jboolean live, jboolean user, jboolean tracking, jboolean release) {
    struct setting_size s = setting_size(progress, saved, live, user, tracking, release);
    struct setting_size t = setting_text_size(font, saved_font, live, user, tracking, release);
    struct cell_metrics m = cell_metrics(edge, pitch, density, compact, s.percent, fixed, hidden);
    float label = look_label_size(m.label, t.percent);
    jint sizes[] = {m.icon, 0, s.percent, t.percent};
    __builtin_memcpy(&sizes[1], &label, sizeof label);
    write_plan(env, out, sizes, gnu_countof(sizes));
    return s.commit || t.commit;
}

JNIEXPORT jlong JNICALL PREVIEW(layoutCard)(JNIEnv *env, jclass, jfloatArray out, jint width,
        jint height, jintArray palette) {
    struct setting_card c = setting_card(width, height, palette != nullptr);
    jfloat values[PREVIEW_WORDS * PREVIEW_TILES + 2];
    int n = PREVIEW_WORDS * preview_tiles(values, width, c.tile_height, 4, BOTH_WIDGETS);
    values[n] = c.unit;
    values[n + 1] = c.dock_y;
    if (!out || (*env)->GetArrayLength(env, out) < n + 2) return 0;
    int count = n / PREVIEW_WORDS;
    if (palette && count > PREFS_SWATCHES) {
        if ((*env)->GetArrayLength(env, palette) < count + 2) return 0;
        jint colors[PREVIEW_TILES];
        (*env)->GetIntArrayRegion(env, palette, 2, PREFS_SWATCHES, colors);
        setting_swatches(colors, count);
        (*env)->SetIntArrayRegion(env, palette, 2 + PREFS_SWATCHES,
                                  count - PREFS_SWATCHES, colors + PREFS_SWATCHES);
    }
    (*env)->SetFloatArrayRegion(env, out, 0, n + 2, values);
    return (jlong)(((uint64_t)(uint32_t)c.height << 32) | (unsigned)n);
}

JNIEXPORT void JNICALL PREVIEW(projectGrid)(JNIEnv *env, jclass, jfloatArray rects,
        jint words, jint width, jint height) {
    if (!rects || words <= 0 || words > MAX_COMMANDS * 5 ||
        words > (*env)->GetArrayLength(env, rects)) return;
    jfloat *r = (*env)->GetPrimitiveArrayCritical(env, rects, nullptr);
    if (!r) return;
    setting_project(r, words, width, height);
    (*env)->ReleasePrimitiveArrayCritical(env, rects, r, 0);
}

JNIEXPORT jstring JNICALL HUB(settingsCopy)(JNIEnv *env, jclass) {
    return (*env)->NewStringUTF(env, setting_copy);
}

JNIEXPORT jint JNICALL HUB(planContents)(JNIEnv *env, jclass, jintArray out, jint page,
        jboolean home, jboolean themed, jboolean seen, jint ready, jboolean lite,
        jboolean widgets, jboolean moving, jboolean official, jboolean history,
        jboolean has_results, jboolean dark, jboolean glass, jint mode, jint light,
        jint night, jfloat density) {
    if (!out) return 0;
    jint data[SET_CONTENT_WORDS];
    int n = setting_contents(data, page, (struct setting_state){
        .home = home, .themed = themed, .seen = seen, .ready = ready, .lite = lite,
        .widgets = widgets, .moving = moving, .official = official, .history = history,
        .has_results = has_results, .dark = dark, .glass = glass, .mode = mode,
        .light = light, .night = night, .density = density
    });
    if (!n || (*env)->GetArrayLength(env, out) < n) return 0;
    (*env)->SetIntArrayRegion(env, out, 0, n, data);
    return n;
}

JNIEXPORT void JNICALL HUB(planEffects)(JNIEnv *env, jclass, jintArray out, jint saved,
        jint requested, jfloat density) {
    struct setting_effects p = setting_effects(saved, requested, density);
    jint data[] = {p.selected, p.changed, p.start, p.vertical, p.end, p.check_inset,
                   p.stroke, p.first, p.joint, p.last};
    write_plan(env, out, data, gnu_countof(data));
}

#ifdef __ANDROID__
#include "mini.h"
#include <android/bitmap.h>

// The two menus share a construction pass. Local drawables and live tiles
// never enter this batch. Each unique missing glyph is rasterized once.
JNIEXPORT void JNICALL HUB(paintMenu)(JNIEnv *env, jclass, jobjectArray images, jobjectArray names) {
    if (!images || !names) return;
    jsize n = (*env)->GetArrayLength(env, images);
    if (n != (*env)->GetArrayLength(env, names)) return;
    for (jsize i = 0; i < n; ++i) {
        jobject image = (*env)->GetObjectArrayElement(env, images, i);
        if (!image) return;
        jstring name = (*env)->GetObjectArrayElement(env, names, i);
        if (!name) return;
        const char *key = (*env)->GetStringUTFChars(env, name, nullptr);
        if (!key) return;
        AndroidBitmapInfo b;
        void *pixels;
        if (!AndroidBitmap_getInfo(env, image, &b) && b.format == ANDROID_BITMAP_FORMAT_RGBA_8888 &&
            b.width == b.height && b.width <= 128 && !AndroidBitmap_lockPixels(env, image, &pixels)) {
            if (!setting_icon(pixels, b.width, b.stride / 4, key))
                setting_icon(pixels, b.width, b.stride / 4, "ic_settings_icon");
            AndroidBitmap_unlockPixels(env, image);
        }
        (*env)->ReleaseStringUTFChars(env, name, key);
        (*env)->DeleteLocalRef(env, name);
        (*env)->DeleteLocalRef(env, image);
        if ((*env)->ExceptionCheck(env)) return;
    }
}
#endif

JNIEXPORT jstring JNICALL Java_org_glassyass_launcher_Language_tag(JNIEnv *env, jclass, jint i) {
    const char *tag = setting_language(i);
    return tag ? (*env)->NewStringUTF(env, tag) : nullptr;
}
JNIEXPORT jint JNICALL Java_org_glassyass_launcher_Language_index(JNIEnv *env, jclass, jstring input) {
    const char *tag = (*env)->GetStringUTFChars(env, input, nullptr);
    if (!tag) return 0;
    int index = setting_locale(tag);
    (*env)->ReleaseStringUTFChars(env, input, tag);
    return index;
}

JNIEXPORT jint JNICALL Java_org_glassyass_launcher_Welcome_swipeTarget(JNIEnv *, jclass,
        jfloat x, jfloat y, jfloat up_x, jfloat up_y, jfloat density, jboolean rtl,
        jint previous, jint next) {
    return setting_guide_swipe(x, y, up_x, up_y, density, rtl, previous, next);
}

JNIEXPORT jfloat JNICALL Java_org_glassyass_launcher_Welcome_measurePreview(JNIEnv *env, jclass,
        jintArray out, jint width, jint height, jint box_height, jint hero_height,
        jint surface_width, jint surface_height, jfloat density, jint size, jboolean glass) {
    jint layout[SET_WELCOME_LAYOUT];
    float scale = setting_guide_preview(layout, width, height, box_height, hero_height,
                                       surface_width, surface_height, density, size, glass);
    write_plan(env, out, layout, gnu_countof(layout));
    return scale;
}

JNIEXPORT jfloat JNICALL Java_org_glassyass_launcher_Welcome_planSlide(JNIEnv *env, jclass,
        jintArray out, jintArray guide, jint offset, jint width, jint surface_width,
        jint surface_height, jfloat density, jint size, jboolean lite, jboolean labels) {
    if (!guide || offset < 0 || offset % SET_GUIDE_BOUND ||
        offset > (*env)->GetArrayLength(env, guide) - SET_GUIDE_BOUND) return 0;
    jint row[SET_GUIDE_BOUND], slide[GUIDE_SLIDE_WORDS];
    (*env)->GetIntArrayRegion(env, guide, offset, SET_GUIDE_BOUND, row);
    float scale = setting_guide_slide(slide, row, width, surface_width, surface_height,
                                     density, size, lite, labels);
    write_plan(env, out, slide, GUIDE_SLIDE_WORDS);
    return scale;
}
