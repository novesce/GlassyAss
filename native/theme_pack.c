// SPDX-License-Identifier: GPL-3.0-only
#include "gnu23.h"
#include "theme_pack.h"
#include <string.h>

#define MIP "res/mipmap-xxxhdpi-v4/"
#define PNG "res/drawable-xhdpi-v4/"
#define HD "res/drawable-xxhdpi-v4/"
#define INTRO "res/drawable-nodpi-v4/super_intro_"
#define ITEM(key, path) {key, path, false}
#define START(i) ITEM("starter-" #i, HD "start_wallpaper_" #i ".webp")
static const struct theme_asset wallpapers[] = {
    START(1), START(2), START(3), START(4), START(5), START(6), START(7), START(8),
    ITEM("default", HD "wallpaper_default_one.jpg"),
    ITEM("background", HD "im_bg_def.jpg"),
};
static const struct theme_asset extra[] = {
    ITEM("home", INTRO "home_wallpaper.webp"),
    ITEM("crown", INTRO "theme_wallpaper.webp"),
    ITEM("intro", "assets/obd6/intro2_wall.webp"),
};

// Resolve the role before looking up an asset. Keep the historical spelling in
// roles.c, including heath_icon. No guesses based on launcher labels.
#define COMMON(d, s) \
    ITEM("calculator_icon", d "calculator_icon" s), ITEM("calendar_icon", d "calendar_icon" s), \
    ITEM("call_icon", d "call_icon" s), ITEM("camera_icon", d "camera_icon" s), \
    ITEM("contact_icon", d "contact_icon" s), ITEM("facetime_icon", d "facetime_icon" s), \
    ITEM("home_icon", d "home_icon" s), ITEM("mail_icon", d "mail_icon" s), \
    ITEM("message_icon", d "message_icon" s), ITEM("music_icon", d "music_icon" s), \
    ITEM("myfile_icon", d "myfile_icon" s), ITEM("notes_icon", d "notes_icon" s), \
    ITEM("radio_icon", d "radio_icon" s), ITEM("settings_icon", d "settings_icon" s), \
    ITEM("store_icon", d "store_icon" s), ITEM("voice_icon", d "voice_icon" s), \
    ITEM("weather_icon", d "weather_icon" s)
#define WEBP(s) COMMON(MIP, s), \
    ITEM("heath_icon", MIP "heath_icon" s), ITEM("photos_icon", MIP "photos_icon" s), \
    ITEM("battery_icon", MIP "battery_icon" s), ITEM("ic_control_center", MIP "ic_control_center" s), \
    ITEM("ic_clock_adaptive", MIP "ic_clock_adaptive" s), ITEM("ic_theme_pack", MIP "ic_theme_pack_launcher" s), \
    ITEM("launcher_settings_icon", MIP "launcher_settings_icon" s), ITEM("siri_icon", MIP "siri_icon" s), \
    ITEM("ic_ai_page_launcher", MIP "ic_ai_page_launcher" s)
// Four separate glass tiles in the welcome artwork. The sun represents
// weather. No synthetic tiles or associations for unrelated apps.
static const struct theme_asset gold_glass[] = {
    ITEM("camera_icon", "assets/obd6/glass_camera.webp"),
    ITEM("message_icon", "assets/obd6/glass_message.webp"),
    ITEM("music_icon", "assets/obd6/glass_music.webp"),
    ITEM("weather_icon", "assets/obd6/glass_sun.webp"),
};
static const struct theme_asset flat[] = {
    WEBP(".webp"), ITEM("ic_app_lock", MIP "ic_app_lock.webp"),
};
static const struct theme_asset round_icons[] = { WEBP("_round.webp") };
#define CLASSIC(s) COMMON(PNG, s), ITEM("heath_icon", PNG "health_icon" s), \
    ITEM("battery_icon", PNG "battery_widget_icon" s), ITEM("siri_icon", PNG "suggestion_widget_icon" s), \
    ITEM("ai_widget_icon", PNG "ai_widget_icon" s)
static const struct theme_asset classic[] = {
    CLASSIC(".png"), {"photos_icon", PNG "photos_icon.png", true},
    ITEM("ic_theme_pack", PNG "theme_settings_icon.png"),
    ITEM("launcher_settings_icon", PNG "launcher_settings_icon.png"),
    ITEM("maps_icon", PNG "maps_icon.png"), ITEM("reminder_icon", PNG "reminder_icon.png"),
    ITEM("safari_icon", PNG "safari_icon.png"),
};
static const struct theme_asset classic_round[] = {
    CLASSIC("_round.png"), ITEM("photos_icon", PNG "photos_icon_round.png"),
};

// These are static previews. Keep the original three-cell strip intact. The
// widget image must never replace a hosted widget or drive a calendar/clock.
#define TRIO(i) { \
    ITEM("wallpaper", INTRO "theme_" #i "_wall.webp"), \
    ITEM("strip", INTRO "theme_" #i "_icons.webp"), \
    ITEM("widget", INTRO "theme_" #i "_widget.webp") }
static const struct theme_asset trios[][3] = {
    TRIO(0), TRIO(1), TRIO(2), TRIO(3), TRIO(4),
    TRIO(5), TRIO(6), TRIO(7), TRIO(8), TRIO(9),
};
static const struct theme_asset presets[] = {
    ITEM("presets", "assets/default_model/model.json"),
};

#define PACK(id, title, kind, a) {id, title, kind, a, gnu_countof(a)}
#define THEME(i, title) PACK("intro-" #i, title, "theme", trios[i])
const struct theme_pack theme_packs[] = {
    PACK("wallpapers", "Starter wallpapers", "wallpaper", wallpapers),
    PACK("backgrounds", "Intro backgrounds", "wallpaper", extra),
    PACK("gold-glass", "Gold glass", "icon", gold_glass),
    PACK("flat", "Flat icons", "icon", flat),
    PACK("round", "Round icons", "icon", round_icons),
    PACK("classic", "Classic icons", "icon", classic),
    PACK("classic-round", "Classic round icons", "icon", classic_round),
    THEME(0, "Crown"), THEME(1, "Space"), THEME(2, "Snow"), THEME(3, "Rose"),
    THEME(4, "Noir"), THEME(5, "Tulips"), THEME(6, "Monochrome"), THEME(7, "Cats"),
    THEME(8, "Night drive"), THEME(9, "Butterflies"),
    PACK("presets", "Icon style presets", "model", presets),
};
const size_t theme_pack_count = gnu_countof(theme_packs);

const char *theme_filename(const struct theme_asset *asset) {
    return strrchr(asset->path, '/') + 1;
}

// The catalog is compiled into the launcher. A release cannot replace its
// own pins or inject new asset paths, even through a modified catalog.tsv.
static const struct theme_pin pins[] = {
#include "theme_pack_pins.inc"
};
static_assert(gnu_countof(pins) == gnu_countof(theme_packs));

const struct theme_pin *theme_pack_pin(size_t index) {
    if (index >= theme_pack_count || strcmp(pins[index].id, theme_packs[index].id))
        return nullptr;
    return &pins[index];
}
