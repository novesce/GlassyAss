// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.content.*;
import android.graphics.*;
import android.graphics.drawable.Drawable;
import android.net.Uri;
import android.view.*;
import android.widget.*;
import java.io.*;
import java.util.*;
import java.util.concurrent.atomic.AtomicBoolean;

// Downloads are explicit. A verified installation is inert until the user
// picks an icon set, style or wallpaper. All three choices are independent.
final class ThemePicker {
    static final int IMPORT = 921;
    private static final AtomicBoolean busy = new AtomicBoolean();
    private final Home h;
    private final File files;
    private final StyleSheet page;
    private final String icons, wallpaper;
    private final int preset;
    private ThemePicker(Home home, String title) {
        h = home;
        page = new StyleSheet(home, title);
        files = h.getFilesDir();
        icons = ThemeChoice.selected(h.prefs);
        wallpaper = ThemeChoice.owner(h.palette);
        preset = h.prefs.getInt(ThemeChoice.STYLE, -1);
    }

    static void open(Home h) {
        ThemePicker picker = new ThemePicker(h, "Optional themes & icons");
        picker.library();
    }

    private boolean visible() { return page.shell.isAttachedToWindow() && !h.isDestroyed(); }
    private boolean active(ThemePacks.Pack p) {
        return p.id.equals(icons) || p.id.equals(wallpaper) || (preset >= 0 && p.kind.equals("model"));
    }

    private void library() {
        page.note("Download a pack to preview it. Your Home layout, widgets and personal icons stay in place.");
        page.row("Import a pack", "Choose a ZIP from GlassyAss-icons", false, () -> {
            Intent pick = new Intent(Intent.ACTION_OPEN_DOCUMENT).setType("application/zip")
                .addCategory(Intent.CATEGORY_OPENABLE);
            try { h.owner().startActivityForResult(pick, IMPORT); }
            catch (ActivityNotFoundException e) { h.slots.message("No file picker available"); }
        });
        if (!icons.isEmpty() || preset >= 0 || !wallpaper.isEmpty()) {
            page.section("Current choices");
            if (!icons.isEmpty()) page.row("Restore original icons", null, false, () -> selectIcons(""));
            if (preset >= 0) page.row("Remove icon style", null, false, () -> selectPreset(-1));
            if (!wallpaper.isEmpty()) page.row("Restore previous wallpaper", null, false, () -> wall(-1));
        }
        page.show();
        h.icons.execute(() -> {
            HashSet<String> installed = new HashSet<>();
            for (ThemePacks.Pack pack : ThemePacks.catalog())
                if (ThemePacks.installed(files, pack.id) != null) installed.add(pack.id);
            h.ui.post(() -> {
                if (!visible()) return;
                group("Icon sets", "icon", installed);
                group("Icon effects", "model", installed);
                group("Wallpapers", "wallpaper", installed);
                group("Theme previews", "theme", installed);
            });
        });
    }

    private void group(String title, String kind, Set<String> installed) {
        page.section(title);
        for (ThemePacks.Pack pack : ThemePacks.catalog()) {
            if (!kind.equals(pack.kind)) continue;
            boolean local = installed.contains(pack.id);
            String summary = local ? "View installed pack" : "Download · " + ((pack.bytes + 1023) / 1024) + " KB";
            page.row(pack.title, summary, active(pack), () -> {
                if (local) detailsFor(h,pack);
                else receive(h, pack, null);
            });
        }
    }

    static void importFile(Home home, Uri source) { receive(home, null, source); }
    private static void receive(Home h, ThemePacks.Pack requested, Uri source) {
        if (!busy.compareAndSet(false,true)) {
            h.slots.message("A theme is already downloading");
            return;
        }
        StyleSheet wait = new StyleSheet(h, requested == null ? "Import pack" : requested.title);
        wait.note(requested == null ? "Checking the selected archive…" : "Downloading and checking the pack…");
        ProgressBar progress = new ProgressBar(h);
        wait.list.addView(progress, -1, h.dp(56));
        wait.show();
        new Thread(() -> {
            android.os.Process.setThreadPriority(android.os.Process.THREAD_PRIORITY_BACKGROUND);
            try {
                ThemePacks.Pack pack;
                if (requested != null) pack = ThemePacks.download(requested.id, h.getFilesDir(), h.getCacheDir());
                else try (InputStream in = h.getContentResolver().openInputStream(source)) {
                    pack = ThemePacks.install(in,h.getFilesDir(),h.getCacheDir());
                }
                h.ui.post(() -> {
                    if (!h.isDestroyed() && wait.shell.isAttachedToWindow()) detailsFor(h, pack);
                });
            } catch (IOException | RuntimeException offline) {
                h.ui.post(() -> {
                    if (h.isDestroyed() || !wait.shell.isAttachedToWindow()) return;
                    wait.list.removeAllViews();
                    wait.note(requested == null ? "Choose an unmodified ZIP from the optional GlassyAss-icons release."
                        : "Couldn’t download or verify this pack. Check your connection and available storage.");
                    if (requested != null) wait.row("Try again",null,false,() -> receive(h,requested,null));
                    wait.row("All packs",null,false,() -> open(h));
                });
            } finally { busy.set(false); }
        }, "Theme download").start();
    }

    private static void detailsFor(Home h, ThemePacks.Pack pack) {
        ThemePicker picker = new ThemePicker(h, pack.title);
        StyleSheet page = picker.page;
        page.row("All packs",null,false,() -> open(h));
        page.show();
        switch (pack.kind) {
        case "icon": picker.icons(pack); break;
        case "model": picker.styles(pack); return;
        default: picker.walls(pack);
        }
        picker.storage(pack);
    }

    private void storage(ThemePacks.Pack pack) {
        if (!active(pack)) {
            page.section("Storage");
            page.row("Remove download",null,false,() -> remove(pack));
        }
    }

    private void remove(ThemePacks.Pack pack) {
        h.icons.execute(() -> {
            try {
                ThemePacks.remove(files,pack.id);
                h.ui.post(() -> { if (visible()) open(h); });
            } catch (IOException e) {
                h.ui.post(() -> { if (visible()) h.slots.message("Couldn’t remove the pack"); });
            }
        });
    }

    private ImageView preview(boolean crop) {
        ImageView v = new ImageView(h);
        v.setScaleType(crop ? ImageView.ScaleType.CENTER_CROP : ImageView.ScaleType.FIT_CENTER);
        v.setBackground(h.rounded(page.colors[2], 10));
        v.setClipToOutline(true);
        v.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
        return v;
    }

    private ImageView photo(ThemePacks.Pack pack, String key, int edge, boolean crop) {
        ImageView v = preview(crop);
        h.icons.execute(() -> {
            File file = pack.file(files,key);
            if (file == null) return;
            BitmapFactory.Options o = new BitmapFactory.Options();
            o.inJustDecodeBounds = true;
            BitmapFactory.decodeFile(file.getPath(),o);
            o.inJustDecodeBounds = false;
            int limit = Math.max(1,h.dp(edge));
            o.inSampleSize = Math.max(1,Integer.highestOneBit(Math.max(o.outWidth,o.outHeight) / limit));
            Bitmap bitmap = BitmapFactory.decodeFile(file.getPath(),o);
            h.ui.post(() -> { if (visible()) v.setImageBitmap(bitmap); });
        });
        return v;
    }

    private void icons(ThemePacks.Pack pack) {
        boolean current = pack.id.equals(icons);
        page.note(pack.id.equals("gold-glass")
            ? "Four original glass tiles from the welcome screen. The sun is used for Weather. Other apps keep their current artwork."
            : "Matching apps use these icons. Live clocks, calendars and custom images keep working. Other apps keep their existing icons.");
        page.row(current ? "Restore original icons" : "Use these icons",null,current,
            () -> selectIcons(current ? "" : pack.id));
        page.section(pack.assets.size() + " icons");
        grid(pack,null);
    }

    static void choose(Home h, Home.Item item) {
        ThemePicker picker = new ThemePicker(h, "Downloaded icons");
        picker.page.note("Choose a single icon for " + item.name + ". It stays in place even if you remove the pack.");
        picker.page.row("Get more icons",null,false,() -> open(h));
        picker.page.show();
        h.icons.execute(() -> {
            for (ThemePacks.Pack pack : ThemePacks.catalog()) {
                if (pack.kind.equals("icon") && ThemePacks.installed(picker.files,pack.id) != null)
                    h.ui.post(() -> {
                        if (!picker.visible()) return;
                        picker.page.section(pack.title);
                        picker.grid(pack,item);
                    });
            }
        });
    }

    private void assign(ThemePacks.Pack pack, String key, Home.Item item) {
        h.icons.execute(() -> {
            File out = null;
            Bitmap image = null;
            try {
                File src = pack.file(files, key);
                if (src == null || (image = BitmapFactory.decodeFile(src.getPath())) == null)
                    throw new IOException();
                out = File.createTempFile("icon-pack-", ".png", files);
                try (FileOutputStream stream = new FileOutputStream(out)) {
                    if (!image.compress(Bitmap.CompressFormat.PNG,100,stream)) throw new IOException();
                }
                File chosen = out;
                h.ui.post(() -> {
                    if (!visible()) { chosen.delete(); return; }
                    Artwork.select(h,item.key,chosen.getName());
                    h.iconChanged(item);
                });
            } catch (IOException | RuntimeException error) {
                if (out != null) out.delete();
                h.ui.post(() -> { if (visible()) h.slots.message("Couldn’t save this icon"); });
            } finally { if (image != null) image.recycle(); }
        });
    }

    private void grid(ThemePacks.Pack pack, Home.Item item) {
        LinearLayout row = null;
        int index = 0;
        for (String key : pack.assets.keySet()) {
            if (index++ % 4 == 0) {
                row = new LinearLayout(h);
                page.list.addView(row,-1,h.dp(68));
            }
            ImageView v = photo(pack,key,64,false);
            v.setBackground(null);
            if (item != null) {
                v.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_YES);
                v.setContentDescription(pack.title + ", " + key.replace('_',' '));
                v.setOnClickListener(clicked -> assign(pack,key,item));
                SpringMotion.press(v,.06f);
            }
            int gap = h.dp(5);
            v.setPadding(gap,gap,gap,gap);
            row.addView(v,new LinearLayout.LayoutParams(0,-1,1));
        }
        while (index++ % 4 != 0) row.addView(new Space(h),new LinearLayout.LayoutParams(0,1,1));
    }

    private void selectIcons(String id) {
        SharedPreferences.Editor edit = h.prefs.edit();
        if (id.isEmpty()) edit.remove(ThemeChoice.ICONS);
        else edit.putString(ThemeChoice.ICONS,id).putBoolean("icons",true);
        edit.apply();
        h.themed = h.art.local && h.prefs.getBoolean("icons",true);
        h.scan();
        h.close();
    }

    private void selectPreset(int id) {
        SharedPreferences.Editor edit = h.prefs.edit();
        if (id < 0) edit.remove(ThemeChoice.STYLE);
        else edit.putInt(ThemeChoice.STYLE,id);
        edit.apply();
        h.scan();
        h.close();
    }

    private void styles(ThemePacks.Pack pack) {
        page.note("Choose a finish for static app icons. Crystal and Glossy Icon add glass highlights. Custom images stay as they are.");
        if (preset >= 0) page.row("Remove icon style", null, false, () -> selectPreset(-1));
        page.section("Choose a style");
        h.icons.execute(() -> {
            try {
                IconPreset[] choices = ThemeChoice.presets(files,pack);
                final int size = Math.min(120,h.dp(50));
                Bitmap base = Bitmap.createBitmap(size,size,Bitmap.Config.ARGB_8888);
                Drawable logo = h.getDrawable(R.drawable.launcher);
                logo.setBounds(0,0,size,size);
                logo.draw(new Canvas(base));
                // Keep the glass finishes easy to find, preserving catalog order within each group.
                Arrays.sort(choices, Comparator.comparingInt(p -> p.id == 13 || p.id == 2 ? 0 : 1));
                for (IconPreset p : choices) {
                    if (Thread.currentThread().isInterrupted()) return;
                    Bitmap bitmap = base.copy(Bitmap.Config.ARGB_8888,true);
                    p.apply(bitmap, "GlassyAss");
                    h.ui.post(() -> {
                        if (!visible()) return;
                        ImageView image = preview(false);
                        image.setImageBitmap(bitmap);
                        page.row(p.name, null, p.id == preset, () -> selectPreset(p.id), image);
                    });
                }
            } catch (IOException | RuntimeException e) {
                h.ui.post(() -> { if (visible()) page.note("Couldn’t load the style previews."); });
            }
            h.ui.post(() -> { if (visible()) storage(pack); });
        });
    }

    private void walls(ThemePacks.Pack pack) {
        if (pack.kind.equals("theme")) {
            page.note("The original widget and icons are a sample image. Only the wallpaper changes.");
            LinearLayout preview = new LinearLayout(h);
            preview.setGravity(Gravity.CENTER_VERTICAL);
            preview.addView(photo(pack,"wallpaper",256,false),new LinearLayout.LayoutParams(0,-1,1));
            LinearLayout right = h.column();
            right.setGravity(Gravity.CENTER);
            right.addView(photo(pack,"widget",160,false), -1, h.dp(106));
            right.addView(photo(pack,"strip",160,false), -1, h.dp(78));
            preview.addView(right,new LinearLayout.LayoutParams(0,-1,1.25f));
            page.list.addView(preview,-1,h.dp(242));
            int id = ThemeChoice.palette(pack,"wallpaper");
            page.row("Use wallpaper",null,id == h.palette,() -> wall(id));
        } else {
            page.section("Choose a wallpaper");
            for (String key : pack.assets.keySet()) {
                int id = ThemeChoice.palette(pack,key);
                String label = key.replace('-',' ');
                if (key.equals("default")) label = "Default wallpaper";
                label = Character.toUpperCase(label.charAt(0)) + label.substring(1);
                page.row(label,null,id == h.palette,() -> wall(id),photo(pack,key,112,true));
            }
        }
        if (active(pack)) page.row("Restore previous wallpaper",null,false,() -> wall(-1));
    }

    private void wall(int next) {
        SharedPreferences.Editor edit = h.prefs.edit();
        if (next < 0) {
            next = h.prefs.getInt(ThemeChoice.BEFORE,4);
            edit.remove(ThemeChoice.BEFORE);
        } else if (!ThemeChoice.optional(h.palette)) edit.putInt(ThemeChoice.BEFORE, h.palette);
        h.palette = next;
        edit.putInt("palette",next).apply();
        h.surface.layoutScene(true);
        h.close();
    }
}
