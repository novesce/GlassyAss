// SPDX-License-Identifier: GPL-3.0-only
#include "theme_pack.h"
#include "roles.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static bool role(const char *key) {
    for (int r = 1; r < role_style_count; r++)
        if (!strcmp(key, role_style_name(r))) return true;
    return false;
}

int main(void) {
    size_t icons = 0, wallpapers = 0, themes = 0, models = 0, splits = 0, extras = 0;
    assert(theme_pack_count == 18 && !theme_pack_pin(theme_pack_count));
    for (size_t i = 0; i < theme_pack_count; i++) {
        const struct theme_pack *p = &theme_packs[i];
        const struct theme_pin *pin = theme_pack_pin(i);
        assert(pin && pin->bytes > 0 && pin->bytes <= 1024 * 1024);
        assert(strlen(pin->sha256) == 64 && strspn(pin->sha256, "0123456789abcdef") == 64);
        assert(*p->title && *p->id && !p->id[strspn(p->id, "abcdefghijklmnopqrstuvwxyz-0123456789")]);
        for (size_t j = 0; j < i; j++) {
            assert(strcmp(p->id, theme_packs[j].id));
            assert(strcmp(pin->sha256, theme_pack_pin(j)->sha256));
        }
        bool model = !strcmp(p->kind, "model"), icon = !strcmp(p->kind, "icon");
        if (icon) icons += p->count;
        else if (!strcmp(p->kind, "wallpaper")) wallpapers += p->count;
        else if (!strcmp(p->kind, "theme")) {
            assert(p->count == 3 && !strcmp(p->assets[0].key, "wallpaper"));
            assert(!strcmp(p->assets[1].key, "strip") && !strcmp(p->assets[2].key, "widget"));
            themes++;
        } else {
            assert(model && p->count == 1 && !strcmp(p->id, "presets"));
            models++;
        }
        for (size_t j = 0; j < p->count; j++) {
            const struct theme_asset *a = &p->assets[j];
            const char *name = theme_filename(a), *ext = strrchr(name, '.');
            assert(*a->key && ext && name != ext && !strchr(name, '\\') && !strstr(name, ".."));
            assert(model ? !strcmp(name, "model.json") :
                   !strcmp(ext, ".jpg") || !strcmp(ext, ".webp") || !strcmp(ext, ".png"));
            for (size_t k = 0; k < j; k++) {
                assert(strcmp(a->key, p->assets[k].key));
                assert(strcmp(name, theme_filename(&p->assets[k])));
            }
            if (a->split) {
                assert(!strcmp(name, "photos_icon.png") && !strcmp(p->id, "classic"));
                splits++;
            }
            if (icon && !role(a->key)) {
                assert(!strcmp(a->key, "maps_icon") || !strcmp(a->key, "safari_icon") ||
                       !strcmp(a->key, "reminder_icon") || !strcmp(a->key, "ai_widget_icon") ||
                       !strcmp(a->key, "ic_ai_page_launcher"));
                extras++;
            }
        }
    }
    assert(icons == 106 && wallpapers == 13 && themes == 10 && models == 1);
    assert(splits == 1 && extras == 7);
    puts("Optional catalog, role and pin checks passed");
}
