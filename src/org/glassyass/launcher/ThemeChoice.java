// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.content.SharedPreferences;
import android.graphics.*;
import java.io.*;

// Immutable for an entire icon scan. Never parse metadata or transform a
// bitmap from the animation loop. The empty selection needs no catalog.
final class ThemeChoice {
    static final String ICONS = "optionalIcons", STYLE = "optionalStyle",
        BEFORE = "paletteBeforePack";
    static final ThemeChoice NONE = new ThemeChoice(null, null, null);
    private final File files;
    private final ThemePacks.Pack icons;
    private final IconPreset style;
    final String identity;

    private ThemeChoice(File dir, ThemePacks.Pack pack, IconPreset effect) {
        files = dir;
        icons = pack;
        style = effect;
        identity = (pack == null ? "" : "/" + pack.sha256)
            + (effect == null ? "" : "/" + ThemePacks.find("presets").sha256 + "/" + effect.id);
    }

    static String selected(SharedPreferences prefs) {
        return prefs.getBoolean("icons",true) ? prefs.getString(ICONS,"") : "";
    }

    static IconPreset[] presets(File dir, ThemePacks.Pack pack) throws IOException {
        File model = pack.file(dir, "presets");
        if (model == null) throw new IOException("No icon styles");
        try (InputStream stream = new FileInputStream(model)) {
            return IconPreset.parse(stream);
        }
    }

    static ThemeChoice load(Home h, ThemeChoice previous) {
        String id = selected(h.prefs);
        int key = h.prefs.getInt(STYLE, -1);
        if (id.isEmpty() && key < 0) return NONE;
        File files = h.getFilesDir();
        ThemePacks.Pack icons = id.isEmpty() ? null : ThemePacks.installed(files, id);
        if (icons != null && !"icon".equals(icons.kind)) icons = null;
        IconPreset effect = null;
        if (key >= 0) {
            if (previous.style != null && previous.style.id == key) effect = previous.style;
            else {
                ThemePacks.Pack pack = ThemePacks.installed(files, "presets");
                if (pack != null) try {
                    for (IconPreset p : presets(files, pack))
                        if (p.id == key) { effect = p; break; }
                } catch (IOException ignored) {} // A partial restore keeps the original icon.
            }
        }
        return icons == null && effect == null ? NONE : new ThemeChoice(files, icons, effect);
    }

    Bitmap icon(String role) {
        if (icons == null || role.isEmpty()) return null;
        File file = icons.file(files, role);
        return file == null ? null : BitmapFactory.decodeFile(file.getPath());
    }

    boolean shaped(String key) {
        return Artwork.personal(key) ? key.startsWith("icon-pack-")
            : style != null || (icons != null && icons.assets.containsKey(key));
    }

    Bitmap finish(Bitmap tile, String label) {
        if (style != null) try { style.apply(tile, label); }
        catch (IllegalStateException ignored) { /* Keep the unmodified tile if native scratch is unavailable. */ }
        return tile;
    }

    // Distinct persistent IDs also partition Surface's disk cache. Never
    // replace the user's selected photo or repurpose a private starter ID.
    static final int FIRST = 20;
    static boolean optional(int palette) { return palette >= FIRST && palette < FIRST + 23; }
    static int palette(ThemePacks.Pack pack, String key) {
        if ("theme".equals(pack.kind)) return FIRST + 13 + (pack.id.charAt(6) - '0');
        int i = FIRST + ("backgrounds".equals(pack.id) ? 10 : 0);
        for (String name : pack.assets.keySet()) {
            if (name.equals(key)) return i;
            i++;
        }
        throw new IllegalArgumentException(key);
    }
    static String owner(int palette) {
        int slot = palette - FIRST;
        return !optional(palette) ? "" : slot < 10 ? "wallpapers"
            : slot < 13 ? "backgrounds" : "intro-" + (slot - 13);
    }
    static File wallpaperFile(Home h, int palette) {
        ThemePacks.Pack pack = ThemePacks.find(owner(palette));
        if (pack == null) return null;
        for (String key : pack.assets.keySet()) {
            if (palette(pack, key) != palette) continue;
            return pack.file(h.getFilesDir(), key);
        }
        return null;
    }
    static Bitmap wallpaper(Home h, int palette, boolean thumbnail) {
        File file = wallpaperFile(h, palette);
        if (file == null) return null;
        BitmapFactory.Options o = new BitmapFactory.Options();
        if (thumbnail) o.inSampleSize = 8;
        else if (h.lite()) {
            o.inJustDecodeBounds = true;
            BitmapFactory.decodeFile(file.getPath(),o);
            o.inJustDecodeBounds = false;
            o.inSampleSize = 1 << PowerBudget.shift(o.outWidth, o.outHeight, h.powerBudget.tiny);
        }
        return BitmapFactory.decodeFile(file.getPath(),o);
    }
}
