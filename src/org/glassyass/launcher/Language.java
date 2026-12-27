// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.content.Context;
import android.content.res.Configuration;
import android.text.TextUtils;
import android.view.View;
import java.util.HashMap;
import java.util.Locale;

// A launcher-only choice. Never mutate Android's global locale, app names,
// user-entered text, or the durable IDs used to store categories and icons.
final class Language {
    private static native int index(String tag);
    static native String tag(int index);
    private static final String KEY = "launcher.language";
    private final HashMap<String, String> translations = new HashMap<>();
    final int selected;
    final Locale locale;
    final int direction;
    final Context localized;

    Language(Context context) {
        this(context, index(context.getSharedPreferences("home", Context.MODE_PRIVATE)
            .getString(KEY, Locale.getDefault().toLanguageTag())));
    }
    Language(Context context, int choice) {
        selected = choice;
        locale = Locale.forLanguageTag(tag(choice));
        direction = TextUtils.getLayoutDirectionFromLocale(locale);
        localized = withLocale(context, locale);
        if (choice == 0) return;
        String[] keys = withLocale(context, Locale.US).getResources().getStringArray(R.array.launcher_copy);
        String[] values = localized.getResources().getStringArray(R.array.launcher_copy);
        for (int i = 0; i < values.length; i++) translations.put(keys[i], values[i]);
    }
    private static Context withLocale(Context parent, Locale locale) {
        Configuration config = new Configuration(parent.getResources().getConfiguration());
        config.setLocale(locale);
        return parent.createConfigurationContext(config);
    }
    String text(String value) {
        return translations.getOrDefault(value, value);
    }
    void save(Home h) {
        h.prefs.edit().putString(KEY, tag(selected)).apply();
        if (h.language.selected == selected) return;
        h.language = this;
        h.catalog.languageChanged();
        h.surface.layoutScene(true);
    }
}
