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
    final boolean local;
    final Typeface font, bold;
    final Bitmap[] face = new Bitmap[4];
    Artwork(Context c) {
        context = c;
        font = c.getResources().getFont(R.font.freesans);
        bold = c.getResources().getFont(R.font.freesans_bold);
        String[] parts = {"clock_bg", "hour", "minute", "second"};
        for (int i = 0; i < 4; i++) face[i] = read(parts[i] + ".png");
        local = face[0] != null && face[1] != null && face[2] != null && face[3] != null;
    }
    Bitmap read(String path) {
        return read(path, 1);
    }
    private Bitmap read(String path, int subsample) {
        try (InputStream stream = context.getAssets().open("local/" + path)) {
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
        return local && number >= 1 && number <= 8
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
    // Match known roles explicitly. A suffix like ".music" is also used by
    // unrelated apps, including YouTube Music. Preserve their own identities.
    static String style(String pkg) {
        switch (pkg) {
            case "com.android.dialer":
            case "com.samsung.android.dialer":
            case "com.android.phone":
            case "com.google.android.dialer":
            case "com.android.incallui":
            case "com.sonymobile.android.dialer":
                return "call_icon";
            case "com.android.mms":
            case "com.samsung.android.messaging":
            case "com.google.android.apps.messaging":
            case "com.sonyericsson.conversations":
                return "message_icon";
            case "com.android.vending":
                return "store_icon";
            case "com.android.calendar":
            case "com.samsung.android.calendar":
            case "com.vivo.calendarsubmodule":
            case "com.hihonor.calendar":
            case "com.huawei.calendar":
            case "com.bbk.calendar":
            case "com.google.android.calendar":
            case "com.miui.calendar":
                return "calendar_icon";
            case "com.android.deskclock":
            case "com.google.android.deskclock":
            case "com.sec.android.app.clockpackage":
                return "ic_clock_adaptive";
            case "com.android.contacts":
            case "com.samsung.android.app.contacts":
            case "com.google.android.contacts":
            case "com.sonymobile.android.contacts":
            case "com.samsung.android.contacts":
                return "contact_icon";
            case "com.lge.camera":
            case "com.android.camera2":
            case "com.android.camera":
            case "com.hihonor.camera":
            case "com.sonyericsson.android.camera":
            case "org.codeaurora.snapcam":
            case "com.sec.android.app.camera":
            case "com.google.android.GoogleCamera":
                return "camera_icon";
            case "com.android.settings":
                return "settings_icon";
            case "com.sec.android.gallery3d":
            case "com.android.gallery3d":
            case "com.google.android.apps.photos":
            case "com.android.gallery":
                return "photos_icon";
            case "com.sec.android.daemonapp":
            case "com.google.android.apps.weather":
            case "com.android.weather":
                return "weather_icon";
            case "com.android.email":
            case "com.google.android.gm":
            case "com.samsung.android.email.provider":
            case "com.sonymobile.email":
                return "mail_icon";
            case "com.android.calculator2":
            case "com.google.android.calculator":
            case "com.sec.android.app.popupcalculator":
                return "calculator_icon";
            case "com.android.documentsui":
            case "com.google.android.apps.nbu.files":
            case "com.sec.android.app.myfiles":
            case "com.mi.android.globalFileexplorer":
            case "com.google.android.documentsui":
                return "myfile_icon";
            case "com.hihonor.notepad":
            case "com.samsung.android.app.notes":
            case "com.google.android.keep":
            case "com.samsung.android.snote":
                return "notes_icon";
            case "com.sec.android.app.voicenote":
            case "com.google.android.apps.accessibility.voiceaccess":
            case "com.hihonor.soundrecorder":
                return "voice_icon";
            case "com.hihonor.hnmusicplayer":
            case "com.miui.player":
            case "com.google.android.music":
            case "com.sec.android.app.music":
            case "com.android.music":
                return "music_icon";
            case "com.sec.android.app.fm":
            case "com.android.fmradio":
                return "radio_icon";
            case "com.lge.lifetracker":
            case "com.google.android.apps.fitness":
            case "com.google.android.wearable.healthservices":
            case "com.sec.android.app.shealth":
                return "heath_icon";
            case "com.lgeha.nuts":
            case "com.samsung.android.oneconnect":
            case "com.google.android.apps.chromecast.app":
                return "home_icon";
            default:
                return "";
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
    private void drawSource(Canvas canvas, Paint paint, Drawable src, int edge) {
        if (src == null)
            return;
        if (scratch == null || scratch.getWidth() != edge) {
            scratch = Bitmap.createBitmap(edge, edge, Bitmap.Config.ARGB_8888);
            scratch.setDensity(Bitmap.DENSITY_NONE);
            stage = new Canvas(scratch);
        } else
            scratch.eraseColor(Color.TRANSPARENT);
        Rect previous = src.copyBounds();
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
        Rect from = new Rect(crop[0], crop[1], crop[2], crop[3]);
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
        canvas.drawBitmap(scratch, from, new RectF(l, t, edge - l, edge - t), paint);
    }
    // The local pack keeps the original adaptive layers. Crop their safe area
    // before applying the continuous corners, never a second system mask.
    Bitmap render(String style, Drawable fallback, int edge) {
        Bitmap bg = null, fg = null;
        if (local && !style.isEmpty()) {
            bg = read(style + "_background.webp");
            fg = read(style + "_foreground.webp");
        }
        if (bg == null && fg == null && fallback == null)
            return null;
        Bitmap bitmap = Bitmap.createBitmap(edge, edge, Bitmap.Config.ARGB_8888);
        bitmap.setDensity(Bitmap.DENSITY_NONE);
        Canvas canvas = new Canvas(bitmap);
        Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
        canvas.drawColor(Color.WHITE);
        if (bg != null || fg != null) {
            float inset = edge * .25f;
            RectF r = new RectF(-inset, -inset, edge + inset, edge + inset);
            if (bg != null) {
                canvas.drawBitmap(bg, null, r, paint);
                bg.recycle();
            }
            if (fg != null) {
                canvas.drawBitmap(fg, null, r, paint);
                fg.recycle();
            }
        } else if (!local && !style.isEmpty()) {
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
        Path p = new Path();
        outline(p, edge);
        p.setFillType(Path.FillType.INVERSE_WINDING);
        paint.setXfermode(new PorterDuffXfermode(PorterDuff.Mode.CLEAR));
        canvas.drawPath(p, paint);
        return bitmap;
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
        String[] names = {"call_icon", "message_icon", "weather_icon", "contact_icon", "store_icon",
            "camera_icon", "music_icon", "photos_icon", "ic_clock_adaptive", "calculator_icon",
            "settings_icon", "ic_theme_pack", "myfile_icon", "ic_app_lock", "voice_icon", "mail_icon",
            "home_icon", "notes_icon", "facetime_icon", "battery_icon", "radio_icon", "ic_control_center",
            "ic_app_hub", "ic_game_hub", "launcher_settings_icon", "siri_icon", "heath_icon"};
        GridLayout grid = new GridLayout(h);
        grid.setColumnCount(4);
        ScrollView scroll = new ScrollView(h);
        scroll.addView(grid);
        outer.addView(scroll, new LinearLayout.LayoutParams(-1, 0, 1));
        int edge = Math.min(h.dp(96), (h.surface.getWidth() - h.dp(64)) / 4);
        for (String name : names) {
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
