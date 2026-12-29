// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.content.*;
import android.content.pm.*;
import android.content.res.Resources;
import android.graphics.*;
import android.graphics.drawable.*;
import android.view.*;
import android.widget.*;
import java.io.*;
import java.util.*;

final class Artwork {
    final Home context;
    ThemeChoice selection = ThemeChoice.NONE;
    final boolean local, bundled, starters;
    final File downloaded;
    final Typeface font, bold;
    private final Bitmap[] face = new Bitmap[4];
    private static final String[] CLOCK = {"clock_bg.png", "hour.png", "minute.png", "second.png"};
    private static native byte[] packHands(Bitmap hour, Bitmap minute, Bitmap second);
    private static native boolean restoreHand(Bitmap target, byte[] packed, int index);
    static native byte[] packMonth(Bitmap bitmap);
    static native boolean monthLayer(Bitmap bitmap, byte[] month, boolean clear);
    private byte[] hands, paintedMonth;
    private int handWidth, handHeight;

    // Only an immediate software canvas can share the clock's transparent
    // work plane. Keep incompatible color spaces and all recording paths separate.
    boolean shareMonth(Bitmap month) {
        return hands != null && month.getWidth() == 512 && face[1].getWidth() >= 512
            && face[1].getHeight() >= 512 && face[1].getRowBytes() == face[1].getWidth() * 4
            && face[1].getColorSpace() != null && face[1].getColorSpace().isSrgb()
            && Objects.equals(month.getColorSpace(), face[1].getColorSpace());
    }

    Bitmap calendar(byte[] month) {
        if (hands == null) return null;
        if (paintedMonth == month) return face[1];
        clearMonth();
        // Skia uses different filtering for a subset of a wider bitmap.
        // Reinterpret the same storage with the original month dimensions.
        if (!restoreHand(face[1], hands, 3)) return null;
        handWidth = face[1].getWidth();
        handHeight = face[1].getHeight();
        face[1].reconfigure(512, 512, Bitmap.Config.ARGB_8888);
        paintedMonth = month;
        if (!monthLayer(face[1], month, false)) {
            clearMonth();
            return null;
        }
        return face[1];
    }

    void clearMonth() {
        if (paintedMonth == null) return;
        boolean clean = monthLayer(face[1], paintedMonth, true);
        face[1].reconfigure(handWidth, handHeight, Bitmap.Config.ARGB_8888);
        if (!clean) face[1].eraseColor(Color.TRANSPARENT);
        paintedMonth = null;
    }

    Artwork(Home c) {
        this(c, true);
    }
    Artwork(Home c, boolean keepClock) {
        context = c;
        clear.setXfermode(new PorterDuffXfermode(PorterDuff.Mode.CLEAR));
        boolean hasAsset = false;
        try (InputStream ignored = c.getAssets().open("local/clock_bg.png")) {
            hasAsset = true;
        } catch (IOException ignored) {}
        File dir = IconPack.directory(c.getFilesDir());
        downloaded = !hasAsset && dir.isDirectory() ? dir : null;
        font = LauncherFonts.face(c,false);
        bold = LauncherFonts.face(c,true);
        boolean compact = keepClock && c.powerBudget.direct;
        int loaded = 0;
        while (loaded < face.length) {
            Bitmap part = read(CLOCK[loaded], 1, compact && loaded == 1);
            if (part == null)
                break;
            if (!keepClock) part.recycle();
            else face[loaded] = part;
            ++loaded;
        }
        local = loaded == face.length;
        bundled = local && downloaded == null;
        boolean hasStarters = false;
        if (bundled) {
            try (InputStream ignored = c.getAssets().open("local/start_wallpaper_1.webp")) {
                hasStarters = true;
            } catch (IOException ignored) {}
        }
        starters = hasStarters;
        if (!keepClock) return;
        if (local && compact && face[1].isMutable() && compatible(face[2]) && compatible(face[3])) {
            hands = packHands(face[1], face[2], face[3]);
            if (hands != null) {
                face[2].recycle();
                face[3].recycle();
                face[2] = face[3] = null;
            }
        }
        if (!local) {
            for (int i = 0; i < loaded; i++) {
                face[i].recycle();
                face[i] = null;
            }
        }
    }
    private boolean compatible(Bitmap other) {
        return face[1].hasAlpha() && other.hasAlpha() && face[1].isPremultiplied()
            && other.isPremultiplied() && face[1].getDensity() == other.getDensity()
            && Objects.equals(face[1].getColorSpace(), other.getColorSpace());
    }
    // A raster canvas consumes the pixels before drawBitmap returns. A
    // recording canvas needs independent images for deferred playback.
    Bitmap clockLayer(int layer, Canvas canvas) {
        if (layer == 0 || hands == null) return face[layer];
        clearMonth();
        if (!canvas.isHardwareAccelerated() && restoreHand(face[1], hands, layer - 1)) return face[1];
        for (int i = 1; i <= 3; ++i) {
            Bitmap b = i == 1 ? face[1] : Bitmap.createBitmap(face[1].getWidth(), face[1].getHeight(),
                Bitmap.Config.ARGB_8888, true, face[1].getColorSpace());
            b.setDensity(face[1].getDensity());
            face[i] = restoreHand(b, hands, i - 1) ? b : read(CLOCK[i]);
        }
        hands = null;
        return face[layer];
    }
    Bitmap read(String path) {
        return read(path, 1);
    }
    private Bitmap read(String path, int subsample) {
        return read(path, subsample, false);
    }
    private Bitmap read(String path, int subsample, boolean mutable) {
        if (path.indexOf('/') >= 0) return null;
        try (InputStream stream = downloaded == null ? context.getAssets().open("local/" + path)
                                                     : new FileInputStream(new File(downloaded, path))) {
            if (subsample == 1 && !mutable)
                return BitmapFactory.decodeStream(stream);
            BitmapFactory.Options options = new BitmapFactory.Options();
            options.inSampleSize = subsample;
            options.inMutable = mutable;
            return BitmapFactory.decodeStream(stream, null, options);
        } catch (IOException ignored) {
            return null;
        }
    }
    static final int STARTER = 5;
    Bitmap starter(int palette, boolean thumbnail) {
        if (ThemeChoice.optional(palette)) return ThemeChoice.wallpaper(context, palette, thumbnail);
        int number = palette - STARTER + 1;
        return starters && number >= 1 && number <= 8
            ? read("start_wallpaper_" + number + ".webp", thumbnail ? 16 : 1)
            : null;
    }
    void starters(Home h, LinearLayout box) {
        HorizontalScrollView strip = new SpringScroll.Row(h);
        strip.setHorizontalScrollBarEnabled(false);
        LinearLayout row = new LinearLayout(h);
        strip.addView(row);
        box.addView(strip, -1, h.dp(114));
        for (int i = 0; i < 8; i++) {
            final int id = STARTER + i;
            ImageView preview = new ImageView(h);
            preview.setScaleType(ImageView.ScaleType.CENTER_CROP);
            preview.setClipToOutline(true);
            preview.setContentDescription("Wallpaper " + (i + 1));
            preview.setSelected(id == h.palette);
            preview.setBackground(h.rounded(preview.isSelected() ? 0xffa5f3e4 : 0x22ffffff, 12));
            int pad = h.dp(3);
            preview.setPadding(pad, pad, pad, pad);
            preview.setCropToPadding(true);
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(h.dp(62), -1);
            lp.setMargins(h.dp(3), h.dp(6), h.dp(3), h.dp(6));
            row.addView(preview, lp);
            preview.setOnClickListener(v -> {
                h.palette = id;
                h.applyOptions();
            });
            h.icons.execute(() -> {
                if (Thread.currentThread().isInterrupted())
                    return;
                Bitmap image = starter(id, true);
                h.ui.post(() -> {
                    if (h.ptr != 0)
                        preview.setImageBitmap(image);
                });
            });
        }
        if (h.palette >= STARTER)
            strip.post(
                ()
                    -> strip.scrollTo(
                        Math.max(0, (h.palette - STARTER) * h.dp(68) - strip.getWidth() / 2 + h.dp(34)), 0));
    }

    // One batch in PackageManager order, followed by the launcher's shortcuts.
    // Only the strings are shared across scans. The rows belong to this scan.
    static final class Roles {
        static final String[] styles = Home.roleNames(false);
        static final String[] shortcuts = Home.roleNames(true); // ID, label, icon
        static final int FIELDS = 4; // style, preload, live period, theme
        static final int PHOTOS = 2;
        final int[] fields;
        final long[] placement;
        final int include;

        Roles(ComponentName key) {
            fields = new int[FIELDS];
            placement = new long[1];
            include = Home.classify(new String[] {key.getPackageName(), key.getClassName()},
                null, false, fields, placement);
        }
        Roles(List<ResolveInfo> visible, String[] handlers, String launcher, boolean themed) {
            int size = visible.size() + shortcuts.length / 3;
            String[] names = new String[2 * size];
            int i = 0;
            for (ResolveInfo ri : visible) {
                ActivityInfo a = ri.activityInfo;
                if (a != null && a.exported) {
                    names[i * 2] = a.packageName;
                    names[i * 2 + 1] = a.name;
                }
                i++;
            }
            for (int j = 0; j < shortcuts.length; j += 3, i++) {
                names[i * 2] = launcher;
                names[i * 2 + 1] = shortcuts[j];
            }
            fields = new int[size * FIELDS];
            placement = new long[size];
            include = Home.classify(names, handlers, themed, fields, placement);
        }
        String style(int row) {
            return styles[fields[row * FIELDS]];
        }
        int theme(int row) {
            return fields[row * FIELDS + 3];
        }
    }

    // loadIcon() on One UI can return an already masked and padded bitmap.
    // Ask for the activity's original resource first, respecting icon aliases.
    Bitmap application(PackageManager pm, ResolveInfo ri, String style, int edge, String label) {
        if (personal(style) || (!style.isEmpty() && (local || selection != ThemeChoice.NONE))) {
            Bitmap themed = render(style, null, edge, true, label);
            if (themed != null)
                return themed;
        }
        ActivityInfo app = ri.activityInfo;
        int id = ri.icon != 0 && ri.resolvePackageName == null ? ri.icon : app.getIconResource();
        if (id != 0) {
            try {
                Resources res = pm.getResourcesForApplication(app.applicationInfo);
                Drawable raw = res.getDrawableForDensity(id, prepareTile(edge), null);
                if (raw != null)
                    return render("", raw, edge, false, label);
            } catch (PackageManager.NameNotFoundException | RuntimeException ignored) {
                // A package update, split or OEM overlay can invalidate an ID.
            }
        }
        return render("", ri.loadIcon(pm), edge, false, label);
    }

    // The icon loader and the icon picker share a single worker. Reuse one
    // transparent staging image, separate from the immutable displayed tiles.
    IconCache.Tiles recent;
    private Bitmap scratch;
    private Canvas stage;
    private static native boolean iconCrop(Bitmap bitmap, float[] rects);
    private final float[] crop = new float[8];
    private final Rect previous = new Rect(), from = new Rect();
    private final RectF target = new RectF();
    private final Paint brush = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Paint clear = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Path mask = new Path();
    private static native int shapePlan(float[] out, float size, int edge);
    private static native void sourceBounds(int[] out, int edge, int width, int height);
    private final int[] bounds = new int[4];
    private final float[] shape = new float[14];
    private int maskEdge, density;

    private int prepareTile(int edge) {
        if (maskEdge != edge) {
            density = shapePlan(shape, edge, edge);
            outline(mask, edge, shape);
            mask.setFillType(Path.FillType.INVERSE_WINDING);
            maskEdge = edge;
        }
        return density;
    }
    void releaseScratch() {
        if (scratch == null) return;
        stage.setBitmap(null);
        scratch.recycle();
        scratch = null;
        stage = null;
    }

    private void drawSource(Canvas canvas, Paint paint, Drawable src, int edge) {
        if (src == null)
            return;
        if (scratch == null || scratch.getWidth() != edge) {
            releaseScratch();
            scratch = Bitmap.createBitmap(edge, edge, Bitmap.Config.ARGB_8888);
            scratch.setDensity(Bitmap.DENSITY_NONE);
            stage = new Canvas(scratch);
        } else
            scratch.eraseColor(Color.TRANSPARENT);
        src.copyBounds(previous);
        try {
            if (src instanceof AdaptiveIconDrawable) {
                AdaptiveIconDrawable adaptive = (AdaptiveIconDrawable) src;
                // Android computes overscan for the layers when bounds change.
                // Drawing them directly avoids the system shape baked into draw().
                adaptive.setBounds(0, 0, edge, edge);
                if (adaptive.getBackground() != null)
                    adaptive.getBackground().draw(stage);
                if (adaptive.getForeground() != null)
                    adaptive.getForeground().draw(stage);
            } else {
                sourceBounds(bounds, edge, src.getIntrinsicWidth(), src.getIntrinsicHeight());
                src.setBounds(bounds[0], bounds[1], bounds[2], bounds[3]);
                src.draw(stage);
            }
        } finally {
            src.setBounds(previous);
        }
        if (!iconCrop(scratch, crop)) {
            src.setBounds(0, 0, edge, edge);
            try {
                src.draw(canvas);
            } finally {
                src.setBounds(previous);
            }
            return;
        }
        from.set((int) crop[0], (int) crop[1], (int) crop[2], (int) crop[3]);
        target.set(crop[4], crop[5], crop[6], crop[7]);
        canvas.drawBitmap(scratch, from, target, paint);
    }
    // The local pack keeps the original adaptive layers. Crop their safe area
    // before applying the continuous corners, never a second system mask.
    Bitmap render(String style, Drawable fallback, int edge) {
        return render(style, fallback, edge, local || selection != ThemeChoice.NONE);
    }
    Bitmap render(String style, Drawable fallback, int edge, boolean usePack) {
        return render(style, fallback, edge, usePack, style);
    }
    Bitmap render(String style, Drawable fallback, int edge, boolean usePack, String label) {
        boolean personal = personal(style);
        Bitmap image = personal ? BitmapFactory.decodeFile(iconFile(context, style).getPath())
            : usePack ? selection.icon(style) : null;
        if (personal || image != null) {
            if (image == null) return null;
            try {
                Bitmap tile = Bitmap.createBitmap(edge, edge, Bitmap.Config.ARGB_8888);
                tile.setDensity(Bitmap.DENSITY_NONE);
                Canvas canvas = new Canvas(tile);
                target.set(0, 0, edge, edge);
                canvas.drawBitmap(image, null, target, brush);
                prepareTile(edge);
                if (personal && !style.startsWith("icon-pack-")) canvas.drawPath(mask, clear);
                return personal ? tile : selection.finish(tile, label);
            } finally {
                image.recycle();
            }
        }
        boolean themed = local && usePack && !style.isEmpty();
        Bitmap layer = themed ? read(style + "_background.webp") : null;
        boolean background = layer != null;
        if (themed && !background)
            layer = read(style + "_foreground.webp");
        if (layer == null && fallback == null)
            return null;
        Bitmap bitmap = Bitmap.createBitmap(edge, edge, Bitmap.Config.ARGB_8888);
        bitmap.setDensity(Bitmap.DENSITY_NONE);
        Canvas canvas = new Canvas(bitmap);
        Paint paint = brush;
        canvas.drawColor(Color.WHITE);
        prepareTile(edge);
        if (layer != null) {
            target.set(shape[10], shape[11], shape[12], shape[13]);
            // This is a software canvas. Release the full-resolution background
            // before opening the foreground, without sampling either layer.
            drawLayer(canvas, layer);
            if (background) {
                Bitmap foreground = read(style + "_foreground.webp");
                if (foreground != null)
                    drawLayer(canvas, foreground);
            }
        } else if (style.isEmpty() || !Mini.settingIcon(bitmap,style)) {
            drawSource(canvas,paint,fallback,edge);
        }
        canvas.drawPath(mask, clear);
        return selection.finish(bitmap, label);
    }
    private void drawLayer(Canvas canvas, Bitmap layer) {
        try {
            canvas.drawBitmap(layer, null, target, brush);
        } finally {
            layer.recycle();
        }
    }
    // Keep the clock's most recent fractional size separate from the icons worker.
    private static final float[] clock = new float[14];
    private static float clockSize = Float.NaN;
    static synchronized void outline(Path p, float e) {
        if (clockSize != e) {
            shapePlan(clock, e, 0);
            clockSize = e;
        }
        outline(p, e, clock);
    }
    private static void outline(Path p, float e, float[] v) {
        p.rewind();
        float r = v[0], k = v[1];
        p.moveTo(r, 0);
        p.lineTo(v[2], 0);
        p.cubicTo(v[3], 0, e, k, e, r);
        p.lineTo(e, v[4]);
        p.cubicTo(e, v[5], v[6], e, v[7], e);
        p.lineTo(r, e);
        p.cubicTo(k, e, 0, v[8], 0, v[9]);
        p.lineTo(0, r);
        p.cubicTo(0, k, k, 0, r, 0);
        p.close();
    }
    // Mini apps share a package but have different component keys. Resolve
    // the same per-component selection before either kind of cache lookup.
    static String chosenIcon(Map<String, ?> settings, String component, String fallback, boolean usePack) {
        Object choice = settings.get("icon." + component);
        if (!(choice instanceof String)) return fallback;
        String name = (String) choice;
        return usePack || personal(name) ? name : fallback;
    }

    // Each import has a fresh cache identity. Never interpret a document name as a path.
    static boolean personal(String name) {
        return name != null && name.startsWith("icon-") && name.endsWith(".png")
            && name.indexOf('/') < 0 && name.indexOf('\\') < 0;
    }
    static File iconFile(Context context, String name) {
        if (!personal(name)) throw new IllegalArgumentException();
        return new File(context.getFilesDir(), name);
    }
    static void select(Context context, String key, String name) {
        SharedPreferences prefs = context.getSharedPreferences("home", Context.MODE_PRIVATE);
        String previous = prefs.getString("icon." + key, null);
        prefs.edit().putString("icon." + key, name).apply();
        if (personal(previous) && !previous.equals(name)) iconFile(context, previous).delete();
    }
    void choose(Home h, Home.Item item) {
        LinearLayout outer = h.column();
        h.header(outer, "Change icon", "Reset", () -> {
            select(h, item.key, null);
            h.iconChanged(item);
        });
        TextView photos = h.row(outer, h.tr("Choose from photos"), () -> IconEditor.open(h, item, false));
        photos.setCompoundDrawablesWithIntrinsicBounds(android.R.drawable.ic_menu_gallery, 0, 0, 0);
        photos.setCompoundDrawablePadding(h.dp(12));
        TextView files = h.row(outer, h.tr("Browse files"), () -> IconEditor.open(h, item, true));
        files.setCompoundDrawablesWithIntrinsicBounds(android.R.drawable.ic_menu_upload, 0, 0, 0);
        files.setCompoundDrawablePadding(h.dp(12));
        h.row(outer, "Downloaded icons", () -> ThemePicker.choose(h,item));
        if (!h.themed) {
            new EditorPalette(h).sheet(outer,false,null);
            return;
        }
        // The native table starts with no override and ends with the live calendar.
        String[] names = Roles.styles;
        GridLayout grid = new GridLayout(h);
        grid.setColumnCount(4);
        ScrollView scroll = new SpringScroll(h);
        scroll.addView(grid);
        outer.addView(scroll, new LinearLayout.LayoutParams(-1, 0, 1));
        int edge = Math.max(32, Math.min(h.dp(96), (h.surface.getWidth() - h.dp(64)) / 4));
        for (int i = 1; i < names.length - 1; i++) {
            String name = names[i];
            ImageView icon = new ImageView(h);
            icon.setPadding(h.dp(6), h.dp(6), h.dp(6), h.dp(6));
            icon.setContentDescription(name.replace('_', ' '));
            icon.setOnClickListener(v -> {
                select(h, item.key, name);
                h.iconChanged(item);
            });
            grid.addView(icon, edge, edge);
            h.icons.execute(() -> {
                if (Thread.currentThread().isInterrupted())
                    return;
                Bitmap image = render(name, h.getDrawable(R.drawable.launcher), edge);
                h.ui.post(() -> {
                    if (h.ptr != 0)
                        icon.setImageBitmap(image);
                });
            });
        }
        new EditorPalette(h).sheet(outer,true,null);
    }
}
