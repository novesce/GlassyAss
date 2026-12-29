// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.WallpaperManager;
import android.content.*;
import android.graphics.*;
import android.os.Build;
import android.widget.ImageView;
import java.io.*;

import static android.app.WallpaperManager.FLAG_LOCK;
import static android.app.WallpaperManager.FLAG_SYSTEM;

// -1 is the user's saved photo. -2 is reserved by Surface for an empty cache.
// A pick is staged until the user selects a destination, never used as a palette.
final class Wallpapers {
    static final int SYSTEM = -3, PICKED = -4;
    static final String STAGED = "wallpaper-pick";
    private static final String LAST = "lastLocalWallpaper";
    private static final String[] BUILTIN = {"Tide", "Dusk", "Jade", "Iris", "Night"};
    static native int size(int width, int height, int limit);

    static void open(Home h) {
        StyleSheet page = new StyleSheet(h, h.tr("Wallpaper"));
        boolean system = h.palette == SYSTEM;
        boolean samsung = "samsung".equalsIgnoreCase(Build.MANUFACTURER);
        page.section(samsung ? "Samsung" : "Device");
        page.row("Use system wallpaper", "Follow the Home wallpaper in your phone settings",
            system, () -> select(h, SYSTEM));
        page.row(samsung ? "Samsung wallpapers" : "Open wallpaper settings",
            "Choose a default, live or personal wallpaper", false, () -> picker(h));
        page.note("Use system wallpaper to see changes here. Your GlassyAss wallpaper stays saved.");
        page.section("GlassyAss");
        int last = system ? h.prefs.getInt(LAST, 4) : h.palette;
        page.row(system ? "Last GlassyAss wallpaper" : "Reapply wallpaper",
            "Choose Home, lock screen or both", false, () -> preview(h, last));
        if (last != -1 && new File(h.getFilesDir(), "wallpaper").isFile())
            page.row("Saved photo", null, false, () -> preview(h, -1));
        if (new File(h.getFilesDir(), STAGED).isFile())
            page.row("Last picked photo", null, false, () -> preview(h, PICKED));
        page.row(h.tr("Choose a photo"), null, false, () -> choose(h));
        page.row("Optional themes & icons", "Browse downloaded wallpapers and theme packs",
            false, () -> ThemePicker.open(h));
        page.row("Appearance", "Moving wallpaper, icons and layout", false, h::appearance);
        page.section("Built-in wallpapers");
        for (int i = 0; i < BUILTIN.length; i++) {
            int id = i;
            page.row(BUILTIN[i], null, id == h.palette, () -> preview(h, id));
        }
        page.show();
    }

    private static void picker(Home h) {
        for (String action : new String[]{"android.settings.WALLPAPER_SETTINGS", Intent.ACTION_SET_WALLPAPER,
                                          android.provider.Settings.ACTION_SETTINGS}) {
            try {
                h.owner().startActivity(new Intent(action));
                return;
            } catch (ActivityNotFoundException | SecurityException ignored) {}
        }
        h.slots.message("Open Wallpaper in your phone settings");
    }

    static void choose(Home h) {
        try {
            h.owner().startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT)
                .addCategory(Intent.CATEGORY_OPENABLE).setType("image/*"), 11);
        } catch (ActivityNotFoundException | SecurityException ex) {
            h.slots.message("No image picker");
        }
    }

    static void restore(Home h) {
        select(h, h.prefs.getInt(ThemeChoice.BEFORE, 4));
    }

    private static void select(Home h, int next) {
        if (next == PICKED) {
            if (!new File(h.getFilesDir(), STAGED).renameTo(new File(h.getFilesDir(), "wallpaper"))) {
                h.slots.message("Couldn’t save the selected photo");
                return;
            }
            next = -1;
        }
        SharedPreferences.Editor edit = h.prefs.edit();
        if (next == SYSTEM && h.palette != SYSTEM) edit.putInt(LAST, h.palette);
        if (ThemeChoice.optional(next)) {
            if (!ThemeChoice.optional(h.palette)) edit.putInt(ThemeChoice.BEFORE, h.palette);
        } else edit.remove(ThemeChoice.BEFORE);
        h.palette = next;
        edit.putInt("palette", next).apply();
        h.surface.reloadWallpaper();
        h.close();
    }

    // Render just the artwork, without the dock, icons or glass. Use the
    // original pack file even if the launcher runs at a reduced resolution.
    static Bitmap image(Home h, int id, int w, int height, int limit) {
        if (id >= 0 && id < BUILTIN.length) {
            int packed = size(w, height, limit);
            if (packed == 0) return null;
            Bitmap sky = Bitmap.createBitmap(packed >>> 16, packed & 65535, Bitmap.Config.ARGB_8888);
            if (Home.bake(sky, null, h.density, null, id, null) >= 0) return sky;
            sky.recycle();
            return null;
        }
        if (id >= Artwork.STARTER && !ThemeChoice.optional(id)) return h.art.starter(id, limit <= 512);
        File file = id == -1 || id == PICKED
            ? new File(h.getFilesDir(), id == PICKED ? STAGED : "wallpaper")
            : ThemeChoice.wallpaperFile(h, id);
        if (file == null || !file.isFile()) return null;
        BitmapFactory.Options o = new BitmapFactory.Options();
        o.inJustDecodeBounds = true;
        BitmapFactory.decodeFile(file.getPath(), o);
        if (o.outWidth <= 0 || o.outHeight <= 0) return null;
        o.inJustDecodeBounds = false;
        o.inSampleSize = 1;
        int edge = Math.max(o.outWidth, o.outHeight);
        while (edge / o.inSampleSize > limit) o.inSampleSize *= 2;
        return BitmapFactory.decodeFile(file.getPath(), o);
    }

    static void preview(Home h, int id) {
        if (h.settingWallpaper) { h.slots.message("Applying wallpaper…"); return; }
        if (id == SYSTEM) { open(h); return; }
        StyleSheet page = new StyleSheet(h, "Set wallpaper");
        ImageView cover = new ImageView(h);
        cover.setScaleType(ImageView.ScaleType.FIT_CENTER);
        cover.setContentDescription("Wallpaper preview");
        page.list.addView(cover, -1, h.dp(184));
        page.show();
        int width = h.surface.getWidth(), height = h.surface.getHeight();
        h.optics.execute(() -> {
            Bitmap sample = null;
            try { sample = image(h, id, width, height, 512); }
            catch (RuntimeException | OutOfMemoryError ignored) {}
            Bitmap ready = sample;
            h.ui.post(() -> {
                if (h.ptr == 0 || !page.shell.isAttachedToWindow()) return;
                if (ready == null) {
                    page.list.removeView(cover);
                    page.note("This wallpaper is unavailable. Choose the photo again or reinstall its pack.");
                    page.row("Choose another wallpaper", null, false, () -> open(h));
                    return;
                }
                cover.setImageBitmap(ready);
                page.section("Launcher");
                page.row("GlassyAss only", "Keep both Android wallpapers", false, () -> select(h, id));
                page.section("Set on this device");
                destination(h, page, id, "Home screen", FLAG_SYSTEM);
                destination(h, page, id, "Lock screen", FLAG_LOCK);
                destination(h, page, id, "Home and lock screens", FLAG_SYSTEM | FLAG_LOCK);
                page.note("Your device may crop the image to fit its screen.");
                page.row("Choose another wallpaper", null, false, () -> open(h));
            });
        });
    }

    private static void destination(Home h, StyleSheet page, int id, String label, int flags) {
        String message = flags == FLAG_LOCK ? "Replace only the lock screen wallpaper? Home will stay the same."
            : flags == FLAG_SYSTEM ? "Replace the Home wallpaper in Android and GlassyAss? Your lock screen will stay the same."
            : "Replace the wallpaper on both screens and in GlassyAss?";
        page.row(label, null, false, () -> h.editorAlert().setTitle(label).setMessage(message)
            .setNegativeButton(android.R.string.cancel, null)
            .setPositiveButton("Apply", (d, which) -> apply(h, page, id, flags)).show());
    }

    private static void apply(Home h, StyleSheet page, int id, int flags) {
        if (h.settingWallpaper || !page.shell.isAttachedToWindow()) return;
        h.settingWallpaper = true;
        int width = h.surface.getWidth(), height = h.surface.getHeight();
        h.slots.message("Applying wallpaper…");
        h.optics.execute(() -> {
            String error = null;
            Bitmap bitmap = null;
            try {
                WallpaperManager service = WallpaperManager.getInstance(h);
                if (!service.isWallpaperSupported() || !service.isSetWallpaperAllowed())
                    error = "Wallpaper changes are restricted on this device";
                else {
                    bitmap = image(h, id, width, height, h.powerBudget.tiny ? 1536 : 3072);
                    if (bitmap == null || service.setBitmap(bitmap, null, false, flags) <= 0)
                        error = "Android couldn’t apply this wallpaper";
                }
            } catch (IOException | RuntimeException | OutOfMemoryError ex) {
                error = "Couldn’t set wallpaper. Try your phone’s wallpaper settings.";
            } finally {
                if (bitmap != null) bitmap.recycle();
            }
            String failure = error;
            h.ui.post(() -> {
                h.settingWallpaper = false;
                if (h.ptr == 0) return;
                if (failure != null) { h.slots.message(failure); return; }
                if ((flags & FLAG_SYSTEM) != 0) select(h, id);
                else if (page.shell.isAttachedToWindow()) h.close();
                h.slots.message("Wallpaper applied");
            });
        });
    }
}
