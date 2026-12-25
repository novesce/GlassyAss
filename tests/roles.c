// SPDX-License-Identifier: GPL-3.0-only
#include "roles.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define COUNT(a) (int)(sizeof(a) / sizeof((a)[0]))

static const char *const handlers[ROLE_HANDLERS] = {
    "com.android.dialer", "com.android.mms", "default.web", "preferred.mail"
};

static struct role_info app(const char *name) {
    return role_classify(name, "Main", handlers);
}

static void identities(void) {
    static const struct {
        const char *pkg, *style;
        int role, rank;
    } cases[] = {
        {"com.sonymobile.android.dialer", "call_icon", 0, 50},
        {"com.sonyericsson.conversations", "message_icon", 1, 50},
        {"com.android.vending", "store_icon", 3, 50},
        {"com.bbk.calendar", "calendar_icon", 4, 2},
        {"com.sec.android.app.clockpackage", "ic_clock_adaptive", 4, 5},
        {"com.android.contacts", "contact_icon", 4, 19},
        {"com.google.android.GoogleCamera", "camera_icon", 4, 50},
        {"com.google.android.googlecamera", "", 4, 50},
        {"com.android.settings", "settings_icon", 4, 50},
        {"com.google.android.apps.photos", "photos_icon", 4, 3},
        {"com.sec.android.daemonapp", "weather_icon", 4, 1},
        {"com.google.android.gm", "mail_icon", 4, 50},
        {"com.sec.android.app.popupcalculator", "calculator_icon", 4, 4},
        {"com.mi.android.globalFileexplorer", "myfile_icon", 4, 50},
        {"com.hihonor.notepad", "notes_icon", 4, 50},
        {"com.sec.android.app.voicenote", "voice_icon", 4, 16},
        {"com.android.music", "music_icon", 4, 17},
        {"com.android.fmradio", "radio_icon", 4, 50},
        {"com.sec.android.app.shealth", "heath_icon", 4, 50},
        {"com.lgeha.nuts", "home_icon", 4, 50},
        {"com.google.android.apps.youtube.music", "", 4, 50},
        {"com.instagram.android", "", 4, 13},
        {"com.zhiliaoapp.musically", "", 4, 14},
        {"com.ss.android.ugc.trill", "", 4, 14},
        {"org.telegram.messenger", "", 4, 15},
        {"a.reminders", "", 4, 18}, {"a.tasks", "", 4, 18},
        {"a.tasks.extra", "", 4, 50}, {"a.firefox.beta", "", 2, 50},
        {"a.fenixbeta", "", 2, 50}, {"a.webview.shell", "", 2, 50},
        {"a.sbrowser", "", 2, 50}, {"abc.browser", "", 2, 50},
        {"abc.chrome", "", 2, 50}, {"abc.chrome.dev", "", 4, 50},
        {"COM.ANDROID.DIALER", "", 4, 50}, {"org.FIREFOX", "", 4, 50}
    };
    for (int i = 0; i < COUNT(cases); ++i) {
        struct role_info r = app(cases[i].pkg);
        assert(r.placement.style == role_style(cases[i].pkg));
        assert(!strcmp(cases[i].style, role_style_name(r.placement.style)));
        assert(r.role == cases[i].role && role_dock(cases[i].pkg) == r.role);
        assert(r.placement.rank == cases[i].rank);
        assert(role_preload(&r) == (cases[i].rank < 50 || cases[i].role < 4));
    }
    assert(app("COM.ANDROID.DIALER").placement.dock == 0);
    assert(app("org.FIREFOX").placement.dock == 2);
    assert(app("com.android.deskclock").period == 1000);
    assert(app("com.android.calendar").period == 60000);
    assert(!app("com.android.gallery").period);
    int ranks[] = {0, 1, 4, 6, 8, 9, 10, 11, 3};
    assert(role_shortcut_count == COUNT(ranks));
    for (int i = 0; i < role_shortcut_count; ++i) {
        struct role_info r = role_classify("com.android.music", role_shortcuts[i].id, nullptr);
        assert(r.placement.rank == ranks[i]); // Class takes priority over package.
    }
}

static void themes(void) {
    struct role_info rows[] = {
        app("com.samsung.android.dialer"), app("com.android.dialer"), app("com.android.dialer"),
        app("com.google.android.apps.photos"), app("com.android.gallery"), app("com.sec.android.gallery3d"),
        app("com.google.android.gm"), app("com.sec.android.app.popupcalculator"), {.role = 0},
        app("com.android.weather"), app("com.google.android.apps.weather")
    };
    int mask = roles_choose(rows, COUNT(rows), true);
    assert(!strcmp(role_shortcuts[8].id, "Gallery"));
    assert(!(mask & (1 << 8)));
    assert(roles_choose(nullptr, 0, false) == 255); // Gallery always requires opt-in.
    assert(!(mask & 2) && !(mask & 4)); // Both fallbacks suppressed even for an excluded theme.
    for (int i = 0; i < COUNT(rows); ++i)
        assert(rows[i].theme == (i == 5 ? ROLE_PHOTOS : i == 1 || i == 9 ? ROLE_THEMED : ROLE_ORIGINAL));
    assert(roles_choose(rows, COUNT(rows), false) == mask);
    for (int i = 0; i < COUNT(rows); ++i) assert(!rows[i].theme);
    assert(roles_choose(rows, 4, true) == 255);
    assert(rows[3].theme == ROLE_PHOTOS);
}

static void docks(void) {
    const char *pkgs[] = {"org.mozilla.fenix", "com.samsung.android.dialer", "com.android.mms",
        "com.android.vending", "com.android.dialer", "com.android.email", "com.android.camera",
        "preferred.mail", "default.web", "com.samsung.android.sbrowser", "a.webview.shell"};
    struct role_placement apps[COUNT(pkgs)];
    uint8_t games[COUNT(pkgs)] = {};
    int out[COUNT(pkgs) + 4];
    assert(roles_layout(nullptr, nullptr, 0, 4, 4, out) == 2 && !out[0] && !out[1]);
    for (int i = 0; i < COUNT(pkgs); ++i) apps[i] = app(pkgs[i]).placement;
    int expected[][6] = {{4, 2, 8, 3}, {4, 7, 8, 3, 6}, {4, 2, 8, 3, 7, 6}};
    for (int dock = 4; dock <= 6; ++dock) {
        assert(roles_layout(apps, games, COUNT(pkgs), dock, dock, out) == COUNT(pkgs) + 2);
        assert(!out[0] && !out[1]);
        for (int i = 0; i < dock; ++i) assert(out[2 + i] == expected[dock - 4][i]);
    }
    roles_layout(apps, games, 7, 5, 5, out); // Preferred mail and browser hidden.
    assert(out[3] == 5 && out[4] == 0 && out[6] == 6);
}

static void folders(void) {
    const char *pkgs[] = {"com.google.android.apps.maps", "com.google.android.gm",
        "com.google.android.apps.photos", "com.google.android.youtube", "com.google.android.gm",
        "a", "b", "c", "d", "e", "com.android.gallery"};
    struct role_placement apps[COUNT(pkgs)];
    uint8_t games[COUNT(pkgs)] = {0, 0, 0, 0, 0, 1, 1, 1, 1, 1};
    for (int i = 0; i < COUNT(pkgs); ++i) apps[i] = app(pkgs[i]).placement;
    int out[COUNT(pkgs) + 4];
    int n = roles_layout(apps, games, COUNT(pkgs), 4, 4, out);
    int members[] = {5, 4, 1, 4, 3, 2, 0, 5, 6, 7, 8};
    assert(n == COUNT(out) && !memcmp(members, out, sizeof members));
    int google = 0, picks = 0;
    for (int i = COUNT(members); i < n; ++i) {
        google += out[i] == ROLE_GOOGLE_FOLDER;
        picks += out[i] == ROLE_GAMES_FOLDER;
    }
    assert(google == 1 && picks == 1);
    // Both aliases of fallback mail stay out. Keep Photos on Home without another gallery.
    roles_layout(apps, games, COUNT(pkgs) - 1, 5, 5, out);
    assert(out[0] == 2 && out[1] == 4 && out[2] == 3 && out[3] == 0);
    assert(roles_layout(apps, games, 2, 5, 5, out) == 4 && !out[0] && !out[1]);
}

int main(void) {
    for (int i = 1; i < role_style_count; ++i)
        assert(whitesur_icon("example.app", "Main", i));
    for (int i = 0; i < role_shortcut_count; ++i)
        assert(whitesur_icon("org.glassyass.launcher", role_shortcuts[i].id, 0));
    assert(!strcmp(whitesur_icon("org.mozilla.fenix", "", 0), "ws:firefox-nightly"));
    assert(!strcmp(whitesur_icon("ai.perplexity.app.android", "", 0), "ws:perplexity"));
    assert(!strcmp(whitesur_icon("com.microsoft.copilot", "", 0), "ws:copilot"));
    assert(!strcmp(whitesur_icon("us.zoom.videomeetings", "", 0), "ws:Zoom"));
    assert(!strcmp(whitesur_icon("com.sec.android.app.samsungapps", "", 0), "ws:softwarecenter"));
    assert(!strcmp(whitesur_icon("org.localsend.localsend_app", "", 0), "ws:localsend"));
    assert(!strcmp(whitesur_icon("com.retroarch.aarch64", "", 0), "ws:retroarch"));
    assert(!strcmp(whitesur_icon("com.spotify.lite", "", 0), "ws:spotify-client"));
    assert(!strcmp(whitesur_icon("net.thunderbird.android", "", 0), "ws:thunderbird"));
    assert(!strcmp(whitesur_icon("com.android.settings", "", role_style("com.android.settings")),
                   "ws:preferences-system"));
    assert(!whitesur_icon("other.firefox", "", 0));
    assert(!whitesur_icon("unrelated.android.music", "Calculator", 0));
    identities();
    themes();
    docks();
    folders();
    puts("roles tests passed");
    return 0;
}
