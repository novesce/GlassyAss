// SPDX-License-Identifier: GPL-3.0-only
#include "gnu23.h"
#include "ported.h"
#include "roles.h"
#include "home.h"
#include <stdlib.h>
#include <string.h>

#define COUNT(a) gnu_countof(a)

// Picker order, followed by the live calendar (not a picker option).
enum style {
    ORIGINAL, CALL, MESSAGE, WEATHER, CONTACT, STORE, CAMERA, MUSIC, PHOTOS,
    CLOCK_FACE, CALCULATOR, SETTINGS_ICON, THEME_PACK, MYFILE, APP_LOCK, VOICE,
    MAIL, HOME_ICON, NOTES, FACETIME, BATTERY, RADIO, CONTROL_CENTER, APP_HUB,
    GAME_HUB, LAUNCHER_SETTINGS, SIRI, HEATH, CALENDAR, STYLE_COUNT
};
static const struct {
    const char *name;
    int rank, period;
} styles[STYLE_COUNT] = {
    [ORIGINAL] = {"", ROLE_UNRANKED, 0},
    [CALL] = {"call_icon", ROLE_UNRANKED, 0},
    [MESSAGE] = {"message_icon", ROLE_UNRANKED, 0},
    [WEATHER] = {"weather_icon", 1, 0},
    [CONTACT] = {"contact_icon", 19, 0},
    [STORE] = {"store_icon", ROLE_UNRANKED, 0},
    [CAMERA] = {"camera_icon", ROLE_UNRANKED, 0},
    [MUSIC] = {"music_icon", 17, 0},
    [PHOTOS] = {"photos_icon", 3, 0},
    [CLOCK_FACE] = {"ic_clock_adaptive", 5, 1000},
    [CALCULATOR] = {"calculator_icon", 4, 0},
    [SETTINGS_ICON] = {"settings_icon", ROLE_UNRANKED, 0},
    [THEME_PACK] = {"ic_theme_pack", ROLE_UNRANKED, 0},
    [MYFILE] = {"myfile_icon", ROLE_UNRANKED, 0},
    [APP_LOCK] = {"ic_app_lock", ROLE_UNRANKED, 0},
    [VOICE] = {"voice_icon", 16, 0},
    [MAIL] = {"mail_icon", ROLE_UNRANKED, 0},
    [HOME_ICON] = {"home_icon", ROLE_UNRANKED, 0},
    [NOTES] = {"notes_icon", ROLE_UNRANKED, 0},
    [FACETIME] = {"facetime_icon", ROLE_UNRANKED, 0},
    [BATTERY] = {"battery_icon", ROLE_UNRANKED, 0},
    [RADIO] = {"radio_icon", ROLE_UNRANKED, 0},
    [CONTROL_CENTER] = {"ic_control_center", ROLE_UNRANKED, 0},
    [APP_HUB] = {"ic_app_hub", ROLE_UNRANKED, 0},
    [GAME_HUB] = {"ic_game_hub", ROLE_UNRANKED, 0},
    [LAUNCHER_SETTINGS] = {"launcher_settings_icon", ROLE_UNRANKED, 0},
    [SIRI] = {"siri_icon", ROLE_UNRANKED, 0},
    [HEATH] = {"heath_icon", ROLE_UNRANKED, 0},
    [CALENDAR] = {"calendar_icon", 2, 60000},
};
const int role_style_count = STYLE_COUNT;

const struct role_shortcut role_shortcuts[] = {
    {"HomeSettings", "Settings Launcher", LAUNCHER_SETTINGS, 0, ALWAYS},
    {"Forecast", "Weather", WEATHER, 1, FALLBACK},
    {"Calculator", "Calculator", CALCULATOR, 4, FALLBACK},
    {"Themes", "Themes", THEME_PACK, 6, ALWAYS},
    {"Security", "App Lock", APP_LOCK, 8, ALWAYS},
    {"GamePicks", "Game Picks", GAME_HUB, 9, ALWAYS},
    {"Controls", "Control Center", CONTROL_CENTER, 10, ALWAYS},
    {"Library", "App Picks", APP_HUB, 11, ALWAYS},
    {"Gallery", "Gallery", PHOTOS, 3, OPT_IN}
};
const int role_shortcut_count = COUNT(role_shortcuts);
static_assert(COUNT(role_shortcuts) <= 31, "shortcut mask must fit in a positive int");

// Exact, case-sensitive package identities in strcmp order. Broad suffix
// rules such as ".music" would replace unrelated applications' artwork.
static const char popup_calculator[] = "com.sec.android.app.popupcalculator";
static const struct {
    const char *name;
    enum style style;
} packages[] = {
    {"com.android.calculator2", CALCULATOR},
    {"com.android.calendar", CALENDAR},
    {"com.android.camera", CAMERA},
    {"com.android.camera2", CAMERA},
    {"com.android.contacts", CONTACT},
    {"com.android.deskclock", CLOCK_FACE},
    {"com.android.dialer", CALL},
    {"com.android.documentsui", MYFILE},
    {"com.android.email", MAIL},
    {"com.android.fmradio", RADIO},
    {"com.android.gallery", PHOTOS},
    {"com.android.gallery3d", PHOTOS},
    {"com.android.incallui", CALL},
    {"com.android.messaging", MESSAGE},
    {"com.android.mms", MESSAGE},
    {"com.android.music", MUSIC},
    {"com.android.phone", CALL},
    {"com.android.settings", SETTINGS_ICON},
    {"com.android.vending", STORE},
    {"com.android.weather", WEATHER},
    {"com.bbk.calendar", CALENDAR},
    {"com.google.android.GoogleCamera", CAMERA},
    {"com.google.android.apps.accessibility.voiceaccess", VOICE},
    {"com.google.android.apps.chromecast.app", HOME_ICON},
    {"com.google.android.apps.fitness", HEATH},
    {"com.google.android.apps.messaging", MESSAGE},
    {"com.google.android.apps.nbu.files", MYFILE},
    {"com.google.android.apps.photos", PHOTOS},
    {"com.google.android.apps.weather", WEATHER},
    {"com.google.android.calculator", CALCULATOR},
    {"com.google.android.calendar", CALENDAR},
    {"com.google.android.contacts", CONTACT},
    {"com.google.android.deskclock", CLOCK_FACE},
    {"com.google.android.dialer", CALL},
    {"com.google.android.documentsui", MYFILE},
    {"com.google.android.gm", MAIL},
    {"com.google.android.keep", NOTES},
    {"com.google.android.music", MUSIC},
    {"com.google.android.wearable.healthservices", HEATH},
    {"com.hihonor.calendar", CALENDAR},
    {"com.hihonor.camera", CAMERA},
    {"com.hihonor.hnmusicplayer", MUSIC},
    {"com.hihonor.notepad", NOTES},
    {"com.hihonor.soundrecorder", VOICE},
    {"com.huawei.calendar", CALENDAR},
    {"com.lge.camera", CAMERA},
    {"com.lge.lifetracker", HEATH},
    {"com.lgeha.nuts", HOME_ICON},
    {"com.mi.android.globalFileexplorer", MYFILE},
    {"com.miui.calendar", CALENDAR},
    {"com.miui.player", MUSIC},
    {"com.samsung.android.app.contacts", CONTACT},
    {"com.samsung.android.app.notes", NOTES},
    {"com.samsung.android.calendar", CALENDAR},
    {"com.samsung.android.contacts", CONTACT},
    {"com.samsung.android.dialer", CALL},
    {"com.samsung.android.email.provider", MAIL},
    {"com.samsung.android.messaging", MESSAGE},
    {"com.samsung.android.oneconnect", HOME_ICON},
    {"com.samsung.android.snote", NOTES},
    {"com.sec.android.app.camera", CAMERA},
    {"com.sec.android.app.clockpackage", CLOCK_FACE},
    {"com.sec.android.app.fm", RADIO},
    {"com.sec.android.app.music", MUSIC},
    {"com.sec.android.app.myfiles", MYFILE},
    {popup_calculator, CALCULATOR},
    {"com.sec.android.app.shealth", HEATH},
    {"com.sec.android.app.voicenote", VOICE},
    {"com.sec.android.daemonapp", WEATHER},
    {"com.sec.android.gallery3d", PHOTOS},
    {"com.sonyericsson.android.camera", CAMERA},
    {"com.sonyericsson.conversations", MESSAGE},
    {"com.sonymobile.android.contacts", CONTACT},
    {"com.sonymobile.android.dialer", CALL},
    {"com.sonymobile.email", MAIL},
    {"com.vivo.calendarsubmodule", CALENDAR},
    {"org.codeaurora.snapcam", CAMERA},
};
static_assert(COUNT(packages) <= UINT8_MAX, "mail identity must fit in one byte");

static int lookup(const char *pkg) {
    int lo = 0, hi = COUNT(packages);
    while (lo < hi) {
        int mid = lo + (hi - lo) / 2;
        int cmp = strcmp(pkg, packages[mid].name);
        if (!cmp) return mid;
        if (cmp < 0) hi = mid;
        else lo = mid + 1;
    }
    return -1;
}

int role_style(const char *pkg) {
    int i = lookup(pkg);
    return i < 0 ? ORIGINAL : packages[i].style;
}

const char *role_style_name(int style) {
    return styles[style].name;
}

static bool ends(const char *pkg, const char *suffix) {
    size_t n = strlen(pkg), len = strlen(suffix);
    return n >= len && !memcmp(pkg + n - len, suffix, len);
}

static int dock_role(const char *pkg, int style) {
    if (style == CALL) return 0;
    if (style == MESSAGE) return 1;
    if (ends(pkg, ".webview.shell") || strstr(pkg, ".fenix") || strstr(pkg, ".firefox") ||
        ends(pkg, ".browser") || ends(pkg, ".sbrowser") || ends(pkg, ".chrome")) return 2;
    return style == STORE ? 3 : ROLE_OTHER;
}

int role_dock(const char *pkg) {
    return dock_role(pkg, role_style(pkg));
}

static int rank_of(const char *pkg, const char *activity, int style) {
    for (int i = 0; i < role_shortcut_count; ++i)
        if (!strcmp(activity, role_shortcuts[i].id)) return role_shortcuts[i].rank;
    if (styles[style].rank != ROLE_UNRANKED) return styles[style].rank;
    if (strstr(pkg, "reminder") || ends(pkg, ".tasks")) return 18;
    if (!strcmp(pkg, "com.instagram.android")) return 13;
    if (!strcmp(pkg, "com.zhiliaoapp.musically") || !strcmp(pkg, "com.ss.android.ugc.trill")) return 14;
    if (!strcmp(pkg, "org.telegram.messenger")) return 15;
    return ROLE_UNRANKED;
}

struct role_info role_classify(const char *pkg, const char *activity,
                               const char *const handlers[ROLE_HANDLERS]) {
    int index = lookup(pkg);
    int style = index < 0 ? ORIGINAL : packages[index].style;
    int role = dock_role(pkg, style);
    int dock = role;
    // Only default dock placement used Locale.ROOT lowercase. All identity,
    // artwork, first-load and scoring comparisons use the original spelling.
    if (strpbrk(pkg, "ABCDEFGHIJKLMNOPQRSTUVWXYZ")) {
        char lower[256];
        size_t n = strlen(pkg);
        char *copy = n < sizeof lower ? lower : malloc(n + 1);
        if (copy) {
            for (size_t i = 0; i <= n; ++i) {
                char c = pkg[i];
                copy[i] = c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
            }
            dock = role_dock(copy);
            if (copy != lower) free(copy);
        }
    }
    unsigned matches = 0;
    if (handlers)
        for (int j = 0; j < ROLE_HANDLERS; ++j)
            if (!strcmp(pkg, handlers[j])) matches |= 1u << j;
    bool samsung = !strncmp(pkg, "com.samsung.", 12);
    bool stock = samsung || !strncmp(pkg, "com.sec.", 8);
    int google = google_rank(pkg);
    int score = !strcmp(pkg, "org.mozilla.fenix") ? 1 : samsung ? 2 :
                ends(pkg, ".webview.shell") ? 99 : 5;
    int theme = 4;
    if (style && strcmp(pkg, popup_calculator) && (google < 0 || style == PHOTOS))
        theme = google >= 0 ? 3 : (matches & 3) ? 0 : stock ? 1 : 2;
    return (struct role_info){
        .placement = {.style = style, .rank = rank_of(pkg, activity, style), .dock = dock,
                      .score = score, .priority = !stock, .handlers = matches,
                      .mail_id = style == MAIL ? index + 1 : 0, .google = google},
        .role = role, .period = styles[style].period, .theme_score = theme
    };
}

bool role_preload(const struct role_info *app) {
    return app->placement.rank < ROLE_UNRANKED || app->role < ROLE_OTHER;
}

struct role_columns role_columns(int index) {
    return (struct role_columns){port_mainui_shortcut_id(index), port_mainui_shortcut_label(index), port_mainui_shortcut_style(index)};
}

static int pulse(int period, bool lite) {
    if (port_mainui_live_period(period) && lite) period = port_mainui_lite_period(period);
    return port_mainui_idle_period(period) ? 0 : period == 60000 ? ROLE_MINUTES : ROLE_SECONDS;
}

void role_fields(const struct role_info *rows, int count, int shortcuts, int mask, int *out) {
    for (int i = 0; i < count; ++i) {
        const struct role_info *app = &rows[i];
        int shortcut = i - (count - shortcuts);
        int flags = role_preload(app) ? ROLE_PRELOAD : 0;
        if (shortcut >= 0 && (mask & port_mainui_shortcut_bit(shortcut))) flags |= ROLE_INCLUDED;
        flags |= pulse(app->period, false) | (pulse(app->period, true) << ROLE_LITE_SHIFT);
        int offset = i * ROLE_FIELDS;
        out[offset] = app->placement.style;
        out[port_offset_1(offset)] = flags;
        out[port_offset_2(offset)] = port_mainui_original_artwork(app->theme) ? ORIGINAL : app->placement.style;
        out[offset + 3] = app->theme;
    }
}

void role_folders(int *plan, int size) {
    for (int i = 2 + plan[0] + plan[1]; i < size; ++i) {
        int index = plan[i];
        if (port_mainui_google_folder(index)) plan[i] = plan[2];
        else if (port_mainui_games_folder(index)) plan[i] = plan[2 + plan[0]];
    }
}

int roles_choose(struct role_info *apps, int count, bool themed) {
    bool present[STYLE_COUNT] = {false};
    int winner[STYLE_COUNT] = {};
    for (int i = 0; i < count; ++i) {
        int style = apps[i].placement.style;
        apps[i].theme = ROLE_ORIGINAL;
        if (!style) continue;
        present[style] = true;
        int prev = winner[style] - 1;
        if (themed && apps[i].theme_score < (prev < 0 ? 4 : apps[prev].theme_score))
            winner[style] = i + 1;
    }
    for (int s = 1; s < STYLE_COUNT; ++s)
        if (winner[s])
            apps[winner[s] - 1].theme = s == PHOTOS ? ROLE_PHOTOS : ROLE_THEMED;
    int mask = 0;
    for (int i = 0; i < role_shortcut_count; ++i) {
        const struct role_shortcut *entry = &role_shortcuts[i];
        if (entry->policy == ALWAYS || (entry->policy == FALLBACK && !present[entry->icon]))
            mask |= port_mainui_shortcut_bit(i);
    }
    return mask;
}

static int hint(struct role_placement a, int mail, int camera, bool is_mail) {
    // Play Store was the fixed fourth handler, overriding any earlier match.
    if (a.style == STORE) return 300;
    int role = a.dock;
    if (role == ROLE_OTHER || role == mail) role = -1;
    if (camera >= 0 && a.style == CAMERA) role = camera;
    if (is_mail) role = mail;
    // On a five-slot dock the mail handler takes over the messaging slot.
    // For a package handling multiple intents the last matching slot wins.
    unsigned handlers = a.handlers & ((1u << ROLE_EMAIL) - 1);
    if (mail == 1) handlers = (handlers & ~2u) | (is_mail ? 2u : 0);
    for (int j = ROLE_DIAL; j <= ROLE_WEB; ++j)
        if (handlers & (1u << j)) role = j;
    if (role < 0) return (10 + a.rank) * 100 + a.priority;
    return role * 100 + (handlers ? 0 : a.score);
}

static int layout(const struct role_placement *apps, const uint8_t *games, int count,
                  int columns, int dock, int *out, bool stream) {
    if (count < 0 || count > INT32_MAX - 4) return -1;
    out[0] = out[1] = 0;
    if (!count) return 2;
    int *scratch = calloc((size_t)count, 3 * sizeof(int));
    if (!scratch) return -1;
    int *codes = scratch, *indices = codes + count, *order = indices + count;
    int mail = dock == 5 ? 1 : dock >= 6 ? 4 : -1;
    int camera = dock == 5 ? 4 : dock >= 6 ? 5 : -1;
    bool other_photos = false, preferred = false;
    int fallback = 0;
    for (int i = 0; i < count; ++i) {
        struct role_placement a = apps[i];
        if (a.handlers & (1 << ROLE_EMAIL)) preferred = true;
        if (!fallback) fallback = a.mail_id;
        if (a.style == PHOTOS && a.google < 0) other_photos = true;
    }
    int *google = out + 2, picks[4], ng = 0, np = 0;
    for (int i = 0; i < count; ++i) {
        struct role_placement a = apps[i];
        bool is_mail = mail >= 0 && (preferred ? (a.handlers & (1 << ROLE_EMAIL)) :
                                      fallback && a.mail_id == fallback);
        bool game = stream ? (a.priority & ROLE_GAME) != 0 : games[i] != 0;
        if (stream) a.priority &= ~ROLE_GAME;
        codes[i] = hint(a, mail, camera, is_mail);
        if (!is_mail && a.google >= 0 && (other_photos || a.style != PHOTOS)) {
            // A small fixed set of packages, stable across activity aliases.
            int j = ng++;
            while (j && apps[google[j - 1]].google > a.google) {
                google[j] = google[j - 1];
                --j;
            }
            google[j] = i;
        } else if (game && np < 4) {
            picks[np++] = i;
        }
    }
    if (ng < 2) ng = 0;
    if (np < 2) np = 0;
    out[0] = ng;
    out[1] = np;
    for (int i = 0; i < np; ++i) google[ng + i] = picks[i];
    for (int i = 0; i < ng + np; ++i) codes[google[i]] = -1;
    int n = 0;
    for (int i = 0; i < count; ++i) {
        if (codes[i] < 0) continue;
        indices[n] = i;
        codes[n++] = codes[i];
    }
    if (ng) {
        indices[n] = ROLE_GOOGLE_FOLDER;
        codes[n++] = 1700;
    }
    if (np) {
        indices[n] = ROLE_GAMES_FOLDER;
        codes[n++] = 2200;
    }
    for (int i = 0; i < n; ++i)
        if (codes[i] >= 1000)
            codes[i] = 100 * workspace_slot(codes[i] / 100 - 10, columns, dock) + codes[i] % 100;
    workspace_order(codes, n, order);
    // The ranking codes are dead. Borrow their space for the two member
    // runs so the UI can consume the result in one forward pass.
    if (stream) memcpy(codes, google, (size_t)(ng + np) * sizeof *codes);
    int at = stream ? 2 : 2 + ng + np;
    for (int i = 0; i < n; ++i) {
        int index = indices[order[i]];
        out[at++] = index;
        if (stream && index < 0) {
            int offset = index == ROLE_GOOGLE_FOLDER ? 0 : ng;
            int members = out[~index];
            memcpy(out + at, codes + offset, (size_t)members * sizeof *out);
            at += members;
        }
    }
    free(scratch);
    return at;
}

int roles_layout(const struct role_placement *apps, const uint8_t *games, int count,
                 int columns, int dock, int *out) {
    return layout(apps, games, count, columns, dock, out, false);
}

int role_stream(const struct role_placement *apps, int count, int columns, int dock, int *out) {
    return layout(apps, nullptr, count, columns, dock, out, true);
}

unsigned role_inventory(int *scratch, int count, int row, const char *package,
                        role_compare compare, role_alias_hash alias_hash, void *context) {
    // Only the first activity owns a package. Additional activities use a
    // separate index in the same four-word scratch budget. A row belongs to
    // exactly one chain, so both use the same hash and next arrays.
    unsigned hash = 0;
    for (const unsigned char *p = (const unsigned char *)package; *p; ++p)
        hash = hash * 31u + *p;
    int *aliases = scratch + count, *next = aliases + count, *hashes = next + count;
    int *head = scratch + hash % (unsigned)count;
    int owner = row;
    for (int i = *head - 1; i >= 0; i = next[i] - 1) {
        if ((unsigned)hashes[i] != hash) continue;
        enum role_match match = compare(context, row, i);
        if (match == MATCH_FAILED) return 0;
        if (match == DIFFERENT_PACKAGE) continue;
        owner = i;
        unsigned tag = (unsigned)(owner + 1) << ROLE_PACKAGE_SHIFT;
        if (match == SAME_COMPONENT) return tag | ROLE_DUPLICATE;
        // Only packages with aliases pay to hash a fully qualified class.
        hash = (unsigned)owner;
        if (!alias_hash(context, row, &hash)) return 0;
        head = aliases + hash % (unsigned)count;
        for (int j = *head - 1; j >= 0; j = next[j] - 1) {
            if ((unsigned)hashes[j] != hash) continue;
            match = compare(context, row, j);
            if (match == MATCH_FAILED) return 0;
            if (match == SAME_COMPONENT) return tag | ROLE_DUPLICATE;
        }
        break;
    }
    hashes[row] = (int)hash;
    next[row] = *head;
    *head = row + 1;
    return (unsigned)(owner + 1) << ROLE_PACKAGE_SHIFT;
}
