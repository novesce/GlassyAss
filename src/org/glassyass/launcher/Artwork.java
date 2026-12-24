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
    final Context context;
    final boolean local, bundled;
    final File imported;
    final Typeface font, bold;
    final Bitmap[] face = new Bitmap[4];
    Artwork(Context c) {
        context = c;
        File dir = IconPack.directory(c.getFilesDir());
        imported = dir.isDirectory() ? dir : null;
        clear.setXfermode(new PorterDuffXfermode(PorterDuff.Mode.CLEAR));
        font = c.getResources().getFont(R.font.freesans);
        bold = c.getResources().getFont(R.font.freesans_bold);
        String[] parts = {"clock_bg", "hour", "minute", "second"};
        int loaded = 0;
        while (loaded < face.length) {
            Bitmap part = read(parts[loaded] + ".png");
            if (part == null)
                break;
            face[loaded++] = part;
        }
        local = loaded == face.length;
        bundled = local && imported == null;
        if (!local) {
            for (int i = 0; i < loaded; i++) {
                face[i].recycle();
                face[i] = null;
            }
        }
    }
    Bitmap read(String path) {
        return read(path, 1);
    }
    private Bitmap read(String path, int subsample) {
        if (path.indexOf('/') >= 0) return null;
        try (InputStream stream = imported == null ? context.getAssets().open("local/" + path)
                                                   : new FileInputStream(new File(imported, path))) {
            if (subsample == 1)
                return BitmapFactory.decodeStream(stream);
            BitmapFactory.Options options = new BitmapFactory.Options();
            options.inSampleSize = subsample;
            return BitmapFactory.decodeStream(stream, null, options);
        } catch (IOException ignored) {
            return null;
        }
    }
    static final int STARTER = 5;
    Bitmap starter(int palette, boolean thumbnail) {
        int number = palette - STARTER + 1;
        return bundled && number >= 1 && number <= 8
            ? read("start_wallpaper_" + number + ".webp", thumbnail ? 16 : 1)
            : null;
    }
    void starters(Home h, LinearLayout box) {
        HorizontalScrollView strip = new HorizontalScrollView(h);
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
    Bitmap application(PackageManager pm, ResolveInfo ri, String style, int edge) {
        if (local && !style.isEmpty()) {
            Bitmap themed = render(style, null, edge);
            if (themed != null)
                return themed;
        }
        ActivityInfo app = ri.activityInfo;
        int id = ri.icon != 0 && ri.resolvePackageName == null ? ri.icon : app.getIconResource();
        if (id != 0) {
            try {
                Resources res = pm.getResourcesForApplication(app.applicationInfo);
                Drawable raw = res.getDrawableForDensity(id, edge > 144 ? 640 : 480, null);
                if (raw != null)
                    return render("", raw, edge);
            } catch (PackageManager.NameNotFoundException | RuntimeException ignored) {
                // A package update, split or OEM overlay can invalidate an ID.
            }
        }
        return render("", ri.loadIcon(pm), edge);
    }

    // The icon loader and the icon picker share a single worker. Reuse one
    // transparent staging image, separate from the immutable displayed tiles.
    private Bitmap scratch;
    private Canvas stage;
    private final int[] crop = new int[4];
    private final Rect previous = new Rect(), from = new Rect();
    private final RectF target = new RectF();
    private final Paint brush = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Paint clear = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Path mask = new Path();
    private int maskEdge;
    private void drawSource(Canvas canvas, Paint paint, Drawable src, int edge) {
        if (src == null)
            return;
        if (scratch == null || scratch.getWidth() != edge) {
            if (scratch != null) {
                stage.setBitmap(null);
                scratch.recycle();
                scratch = null;
            }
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
                int w = src.getIntrinsicWidth(), h = src.getIntrinsicHeight();
                if (w <= 0 || h <= 0)
                    w = h = edge;
                float scale = edge / (float) Math.max(w, h);
                w = Math.max(1, Math.round(w * scale));
                h = Math.max(1, Math.round(h * scale));
                int l = (edge - w) / 2, t = (edge - h) / 2;
                src.setBounds(l, t, l + w, t + h);
                src.draw(stage);
            }
        } finally {
            src.setBounds(previous);
        }
        boolean fills = Home.iconCrop(scratch, crop);
        from.set(crop[0], crop[1], crop[2], crop[3]);
        if (from.isEmpty()) {
            src.setBounds(0, 0, edge, edge);
            try {
                src.draw(canvas);
            } finally {
                src.setBounds(previous);
            }
            return;
        }
        float scale = (fills ? edge : .73f * edge) / Math.max(from.width(), from.height());
        float l = (edge - scale * from.width()) * .5f, t = (edge - scale * from.height()) * .5f;
        target.set(l, t, edge - l, edge - t);
        canvas.drawBitmap(scratch, from, target, paint);
    }
    // The local pack keeps the original adaptive layers. Crop their safe area
    // before applying the continuous corners, never a second system mask.
    Bitmap render(String style, Drawable fallback, int edge) {
        return render(style, fallback, edge, local);
    }
    Bitmap render(String style, Drawable fallback, int edge, boolean usePack) {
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
        if (layer != null) {
            float inset = edge * .25f;
            target.set(-inset, -inset, edge + inset, edge + inset);
            // This is a software canvas. Release the full-resolution background
            // before opening the foreground, without sampling either layer.
            drawLayer(canvas, layer);
            if (background) {
                Bitmap foreground = read(style + "_foreground.webp");
                if (foreground != null)
                    drawLayer(canvas, foreground);
            }
        } else if (!themed && "photos_icon".equals(style)) {
            Paint p = new Paint(brush);
            p.setShader(new LinearGradient(0, 0, edge, edge, 0xff95ddff, 0xff3555ae, Shader.TileMode.CLAMP));
            canvas.drawPaint(p);
            p.setShader(null);
            p.setColor(0xffffdd81);
            canvas.drawCircle(edge * .68f, edge * .3f, edge * .123f, p);
            p.setColor(0xffd5fbf2);
            Path hills = new Path();
            hills.moveTo(0, edge * .73f);
            hills.lineTo(edge * .33f, edge * .34f);
            hills.lineTo(edge * .65f, edge * .75f);
            hills.lineTo(edge * .84f, edge * .55f);
            hills.lineTo(edge, edge * .7f);
            hills.lineTo(edge, edge);
            hills.lineTo(0, edge);
            hills.close();
            canvas.drawPath(hills, p);
        } else if (!themed && !style.isEmpty()) {
            paint = new Paint(brush);
            String symbol;
            switch (style) {
                case "launcher_settings_icon":
                    symbol = "⚙";
                    break;
                case "weather_icon":
                    symbol = "☀";
                    break;
                case "calculator_icon":
                    symbol = "±";
                    break;
                case "ic_app_lock":
                    symbol = "Lock";
                    break;
                case "ic_game_hub":
                    symbol = "♟";
                    break;
                case "ic_control_center":
                    symbol = "☰";
                    break;
                case "ic_app_hub":
                    symbol = "▦";
                    break;
                default:
                    symbol = "◐";
            }
            float hue = Math.floorMod(style.hashCode(), 360);
            paint.setShader(
                new LinearGradient(0, 0, edge, edge, Color.HSVToColor(new float[] {hue, .57f, .86f}),
                    Color.HSVToColor(new float[] {hue, .83f, .52f}), Shader.TileMode.CLAMP));
            canvas.drawPaint(paint);
            paint.setShader(null);
            paint.setTypeface(font);
            paint.setTextSize(edge * (symbol.length() > 1 ? .31f : .56f));
            paint.setTextAlign(Paint.Align.CENTER);
            paint.setColor(Color.WHITE);
            canvas.drawText(symbol, edge * .5f, (edge - paint.descent() - paint.ascent()) * .5f, paint);
        } else
            drawSource(canvas, paint, fallback, edge);
        if (maskEdge != edge) {
            outline(mask, edge);
            mask.setFillType(Path.FillType.INVERSE_WINDING);
            maskEdge = edge;
        }
        canvas.drawPath(mask, clear);
        return bitmap;
    }
    private void drawLayer(Canvas canvas, Bitmap layer) {
        try {
            canvas.drawBitmap(layer, null, target, brush);
        } finally {
            layer.recycle();
        }
    }
    static void outline(Path p, float e) {
        p.rewind();
        float r = e * .299f, k = e * .092f;
        p.moveTo(r, 0);
        p.lineTo(e - r, 0);
        p.cubicTo(e - k, 0, e, k, e, r);
        p.lineTo(e, e - r);
        p.cubicTo(e, e - k, e - k, e, e - r, e);
        p.lineTo(r, e);
        p.cubicTo(k, e, 0, e - k, 0, e - r);
        p.lineTo(0, r);
        p.cubicTo(0, k, k, 0, r, 0);
        p.close();
    }
    void choose(Home h, Home.Item item) {
        LinearLayout outer = h.column();
        h.header(outer, "Change icon", "Reset", () -> {
            h.prefs.edit().remove("icon." + item.key).apply();
            h.close();
            h.scan();
        });
        // The native table starts with no override and ends with the live calendar.
        String[] names = Roles.styles;
        GridLayout grid = new GridLayout(h);
        grid.setColumnCount(4);
        ScrollView scroll = new ScrollView(h);
        scroll.addView(grid);
        outer.addView(scroll, new LinearLayout.LayoutParams(-1, 0, 1));
        int edge = Math.min(h.dp(96), (h.surface.getWidth() - h.dp(64)) / 4);
        for (int i = 1; i < names.length - 1; i++) {
            String name = names[i];
            ImageView icon = new ImageView(h);
            icon.setPadding(h.dp(6), h.dp(6), h.dp(6), h.dp(6));
            icon.setContentDescription(name.replace('_', ' '));
            icon.setOnClickListener(v -> {
                h.prefs.edit().putString("icon." + item.key, name).apply();
                h.close();
                h.scan();
            });
            grid.addView(icon, Math.max(32, edge), Math.max(32, edge));
            h.icons.execute(() -> {
                if (Thread.currentThread().isInterrupted())
                    return;
                Bitmap image = render(name, h.getDrawable(R.drawable.launcher), Math.max(32, edge));
                h.ui.post(() -> {
                    if (h.ptr != 0)
                        icon.setImageBitmap(image);
                });
            });
        }
        h.sheet(outer, true, null);
    }
}
