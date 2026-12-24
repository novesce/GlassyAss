// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.Dialog;
import android.content.Intent;
import android.content.res.*;
import android.graphics.*;
import android.graphics.drawable.*;
import android.media.AudioManager;
import android.os.Build;
import android.provider.Settings;
import android.util.LongSparseArray;
import android.util.TypedValue;
import android.view.*;
import android.widget.*;

// Local shortcut surface. No notification listener, overlay service or settings writes.
final class ControlPanel {
    private final Home h;
    private final AudioManager audio;
    private final boolean blur;
    private final TileArt art;
    private static final int MUSIC = AudioManager.STREAM_MUSIC;
    private int base, small, gap, big;
    private FrameLayout grid;
    private SeekBar mediaVolume;

    ControlPanel(Home home) {
        h = home;
        audio = h.getSystemService(AudioManager.class);
        blur = h.prefs.getBoolean("blur", true);
        boolean dark = (h.getResources().getConfiguration().uiMode & Configuration.UI_MODE_NIGHT_MASK)
            == Configuration.UI_MODE_NIGHT_YES;
        art = blur && h.glass.controls() ? new TileArt(h.density, dark, h.glass.launcher()) : null;
    }

    private void settings(String action) {
        h.close();
        Runnable open = () -> {
            try {
                h.startActivity(new Intent(action));
            } catch (android.content.ActivityNotFoundException | SecurityException e) {
                h.safe(new Intent(Settings.ACTION_SETTINGS));
            }
        };
        if (h.guard.locked.contains("com.android.settings"))
            h.guard.authenticate(open);
        else
            open.run();
    }
    private void key(int code) {
        if (audio == null)
            return;
        try {
            audio.dispatchMediaKeyEvent(new KeyEvent(KeyEvent.ACTION_DOWN, code));
            audio.dispatchMediaKeyEvent(new KeyEvent(KeyEvent.ACTION_UP, code));
        } catch (SecurityException denied) {
            settings(Settings.ACTION_SOUND_SETTINGS);
        }
    }

    void show() {
        h.close();
        Dialog dialog = new Dialog(h, android.R.style.Theme_Material_NoActionBar);
        h.popup = dialog;
        Window w = dialog.getWindow();
        w.setWindowAnimations(0);
        w.setBackgroundDrawable(new ColorDrawable(0xff172039));
        w.setStatusBarColor(Color.TRANSPARENT);
        w.setNavigationBarColor(Color.TRANSPARENT);
        FrameLayout root = new FrameLayout(h) {
            final Paint paint = new Paint(Paint.FILTER_BITMAP_FLAG);
            final RectF area = new RectF();
            @Override
            protected void dispatchDraw(Canvas c) {
                Bitmap background = blur ? h.surface.controlBlur : null;
                if (background == null || background.isRecycled())
                    background = h.surface.wallpaper;
                if (background != null && !background.isRecycled()) {
                    float width = getWidth(), height = getHeight();
                    float scale = Math.max(width / background.getWidth(), height / background.getHeight());
                    float dx = (width - background.getWidth() * scale) * .5f;
                    float dy = (height - background.getHeight() * scale) * .5f;
                    area.set(dx, dy, width - dx, height - dy);
                    c.drawBitmap(background, null, area, paint);
                }
                c.drawColor(0x70000000);
                super.dispatchDraw(c);
            }
        };
        if (Build.VERSION.SDK_INT >= 30) {
            w.setDecorFitsSystemWindows(false);
            root.setOnApplyWindowInsetsListener((v, insets) -> {
                Insets safe =
                    insets.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
                v.setPadding(safe.left, safe.top, safe.right, safe.bottom);
                return insets;
            });
        }
        Configuration config = h.getResources().getConfiguration();
        int width = h.surface.getWidth(), height = h.surface.getHeight();
        base = Math.min(width, height);
        if (base <= 0)
            base = h.dp(config.screenWidthDp);
        if (config.smallestScreenWidthDp >= 500 || config.screenWidthDp >= 600)
            base /= 2;
        // Retain touch targets on short and split windows.
        base = Math.min(Math.max(base, h.dp(300)), width > 0 ? width : h.dp(360));
        small = base * 18 / 100;
        big = base * 2 / 5;
        gap = base / 25;
        int span = big * 2 + gap;
        ScrollView scroll = new ScrollView(h);
        scroll.setVerticalScrollBarEnabled(false);
        LinearLayout content = h.column();
        content.setGravity(Gravity.CENTER_HORIZONTAL);
        content.setPadding(0, gap, 0, gap * 2);
        LinearLayout top = new LinearLayout(h);
        top.setGravity(Gravity.CENTER_VERTICAL);
        TextView title = h.title("Control Center", 22);
        top.addView(title, new LinearLayout.LayoutParams(0, -2, 1));
        top.addView(button("×", "Close", 25, h::close), h.dp(44), h.dp(44));
        content.addView(top, span, -2);
        grid = new FrameLayout(h);
        grid.setLayoutDirection(View.LAYOUT_DIRECTION_LTR);
        grid.setClipChildren(false);
        int step = small + gap;
        put(network(), 0, 0, big, big);
        put(media(), big + gap, 0, big, big);
        put(tile("↻", "Rotation", () -> settings(Settings.ACTION_DISPLAY_SETTINGS)), 0, big + gap, small,
            small);
        put(tile("♪", "Sound", () -> settings(Settings.ACTION_SOUND_SETTINGS)), step, big + gap, small,
            small);
        int seconds =
            Settings.System.getInt(h.getContentResolver(), Settings.System.SCREEN_OFF_TIMEOUT, -1) / 1000;
        String timeout = seconds <= 0 || seconds > 86400 ? ""
            : seconds % 60 == 0 ? seconds / 60 + " min · " : seconds + "s · ";
        put(button(timeout + "Screen timeout", "Screen timeout", 13,
                   () -> settings(Settings.ACTION_DISPLAY_SETTINGS)),
            0, big + gap + step, big, small);
        int brightness =
            Settings.System.getInt(h.getContentResolver(), Settings.System.SCREEN_BRIGHTNESS, -1);
        put(meter(false, brightness), big + gap, big + gap, small, big);
        put(meter(true, 0), big + gap + step, big + gap, small, big);

        int next = 0;
        next = addApp(next, "ic_clock_adaptive", "◷", "Alarms");
        shortcut(next++, "±", "Calculator", () -> Calculator.show(h));
        next = addApp(next, "camera_icon", "◉", "Camera");
        shortcut(next++, "◐", "Display", () -> settings(Settings.ACTION_DISPLAY_SETTINGS));
        shortcut(next++, "▰", "Battery", () -> settings(Settings.ACTION_BATTERY_SAVER_SETTINGS));
        next = addApp(next, "voice_icon", "≋", "Recorder");
        shortcut(next++, "⚙", "Settings", () -> settings(Settings.ACTION_SETTINGS));
        shortcut(next++, "⊖", "Focus", () -> settings("android.settings.ZEN_MODE_SETTINGS"));
        shortcut(next++, "≡", "Volume",
                 ()
                     -> settings(Build.VERSION.SDK_INT >= 29 ? Settings.Panel.ACTION_VOLUME
                                                             : Settings.ACTION_SOUND_SETTINGS));
        content.addView(grid, span, span + gap + ((next + 3) / 4) * step);
        scroll.addView(content, -1, -2);
        root.addView(scroll, -1, -1);
        dialog.setContentView(root);
        dialog.setOnDismissListener(d -> {
            if (h.popup == dialog)
                h.popup = null;
        });
        dialog.show();
        w.setLayout(-1, -1);
    }

    private void put(View v, int x, int y, int width, int height) {
        FrameLayout.LayoutParams p = new FrameLayout.LayoutParams(width, height);
        p.leftMargin = x;
        p.topMargin = y + gap;
        grid.addView(v, p);
        if (!h.reduced) {
            v.setScaleX(.8f);
            v.setScaleY(.8f);
            v.setAlpha(0);
            v.animate().scaleX(1).scaleY(1).alpha(1).setDuration(250).start();
        }
    }

    private int addApp(int index, String style, String symbol, String label) {
        for (Home.Item app : h.apps) {
            if (!h.visible(app) || !style.equals(app.style))
                continue;
            if (style.equals("voice_icon") && !app.component.getPackageName().contains("record") &&
                !app.component.getPackageName().contains("voicenote"))
                continue;
            View source = tile(symbol, label, null);
            source.setOnClickListener(view -> {
                Home.Launch origin = h.capture(view);
                h.close();
                if (style.equals("ic_clock_adaptive")) {
                    Intent alarms = new Intent(android.provider.AlarmClock.ACTION_SHOW_ALARMS)
                                        .setPackage(app.component.getPackageName());
                    if (alarms.resolveActivity(h.getPackageManager()) != null) {
                        Runnable open = () -> {
                            if (h.visible(app))
                                h.safe(alarms, origin);
                        };
                        if (h.guard.requires(app))
                            h.guard.authenticate(open);
                        else
                            open.run();
                        return;
                    }
                }
                h.launch(app, origin);
            });
            placeShortcut(index, source);
            return index + 1;
        }
        return index;
    }
    private void shortcut(int index, String symbol, String label, Runnable run) {
        placeShortcut(index, tile(symbol, label, run));
    }
    private void placeShortcut(int index, View source) {
        int step = small + gap;
        put(source, index % 4 * step, 2 * (big + gap) + index / 4 * step, small, small);
    }

    // Per-dialog cache of transparent tile artwork only. A software canvas keeps the
    // blurred DST_OUT mask isolated from wallpaper, labels and control contents.
    private static final class TileArt {
        private static final int[] COLORS = {0x0affffff, 0xffffffff, 0x00ffffff, 0xffffffff, 0x00ffffff};
        private static final float[] STOPS = {.08f, .42f, .58f, .92f, 1f};
        private final LongSparseArray<Bitmap> shapes = new LongSparseArray<>();
        private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Paint rim = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Paint cut = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Matrix rotation = new Matrix();
        private final Path mask = new Path();
        private final Canvas canvas = new Canvas();
        private final int tint;

        private final boolean launcher;
        TileArt(float density, boolean dark, boolean launcher) {
            this.launcher = launcher;
            tint = dark ? 0x66555555 : 0x33efefef;
            rim.setStyle(Paint.Style.STROKE);
            rim.setStrokeWidth(density);
            rim.setAlpha(128);
            cut.setColor(0x80000000);
            cut.setMaskFilter(new BlurMaskFilter(6 * density, BlurMaskFilter.Blur.NORMAL));
            cut.setXfermode(new PorterDuffXfermode(PorterDuff.Mode.DST_OUT));
        }

        private Bitmap shape(int width, int height, int radius) {
            long key = ((long)radius << 48) | ((long)width << 24) | height;
            Bitmap result = shapes.get(key);
            if (result != null)
                return result;
            result = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
            if (launcher && Home.rim(result, radius, rim.getStrokeWidth(), tint, true)) {
                shapes.put(key, result);
                return result;
            }
            canvas.setBitmap(result);
            fill.setColor(0x80868686);
            canvas.drawRoundRect(0, 0, width, height, radius, radius, fill);
            fill.setColor(tint);
            canvas.drawRoundRect(0, 0, width, height, radius, radius, fill);

            float cx = width * .5f, cy = height * .5f, inset = rim.getStrokeWidth() * .5f;
            SweepGradient sweep = new SweepGradient(cx, cy, COLORS, STOPS);
            rotation.setRotate(90, cx, cy);
            sweep.setLocalMatrix(rotation);
            rim.setShader(sweep);
            canvas.drawRoundRect(inset, inset, width - inset, height - inset, radius, radius, rim);

            mask.rewind();
            mask.addRoundRect(0, 0, width, height, radius, radius, Path.Direction.CW);
            canvas.drawPath(mask, cut);
            canvas.setBitmap(null);
            shapes.put(key, result);
            return result;
        }

        Drawable tile(int radius) {
            return new Drawable() {
                private final Paint paint = new Paint(Paint.FILTER_BITMAP_FLAG);
                private Bitmap bitmap;

                @Override
                protected void onBoundsChange(Rect bounds) {
                    bitmap = bounds.isEmpty() ? null : shape(bounds.width(), bounds.height(), radius);
                }
                @Override
                public void draw(Canvas c) {
                    if (bitmap != null)
                        c.drawBitmap(bitmap, null, getBounds(), paint);
                }
                @Override
                public void getOutline(Outline outline) {
                    outline.setRoundRect(getBounds(), radius);
                }
                @Override
                public void setAlpha(int alpha) {
                    paint.setAlpha(alpha);
                    invalidateSelf();
                }
                @Override
                public int getAlpha() {
                    return paint.getAlpha();
                }
                @Override
                public void setColorFilter(ColorFilter filter) {
                    paint.setColorFilter(filter);
                    invalidateSelf();
                }
                @Override
                public int getOpacity() {
                    return PixelFormat.TRANSLUCENT;
                }
            };
        }
    }

    private Drawable glass(int radius) {
        if (art != null)
            return art.tile(h.dp(radius));
        GradientDrawable plain = h.rounded(0xec22232b, radius);
        plain.setStroke(Math.max(1, h.dp(.7f)), 0x48ffffff);
        return plain;
    }
    private void bind(View v, String label, Drawable d, Runnable run) {
        v.setContentDescription(label);
        v.setBackground(new RippleDrawable(ColorStateList.valueOf(0x50ffffff), d, null));
        if (run != null)
            v.setOnClickListener(b -> run.run());
        v.setFocusable(true);
    }
    private TextView label(String s, int size) {
        TextView v = h.title(s, size);
        v.setGravity(Gravity.CENTER);
        v.setIncludeFontPadding(false);
        v.setTypeface(h.art.font);
        v.setTextSize(TypedValue.COMPLEX_UNIT_DIP, size);
        return v;
    }
    private TextView button(String symbol, String name, int size, Runnable run) {
        TextView v = label(symbol, size);
        bind(v, name, glass(100), run);
        return v;
    }
    private View tile(String symbol, String name, Runnable run) {
        LinearLayout v = h.column();
        v.setGravity(Gravity.CENTER);
        v.addView(label(symbol, 23));
        v.addView(label(name, 10));
        bind(v, name, glass(100), run);
        return v;
    }

    private TextView networkButton(String symbol, String name, int size, Runnable run) {
        TextView v = label(symbol, size);
        bind(v, name, h.rounded(0x30ffffff, 100), run);
        return v;
    }

    private View network() {
        LinearLayout v = h.column();
        v.setBackground(glass(28));
        v.setGravity(Gravity.CENTER);
        int side = base * 14 / 100;
        LinearLayout a = new LinearLayout(h), b = new LinearLayout(h);
        a.addView(networkButton("✈", "Airplane mode", 21, () -> settings(Settings.ACTION_AIRPLANE_MODE_SETTINGS)),
                  side, side);
        a.addView(new Space(h), gap, 1);
        a.addView(networkButton("⇅", "Mobile data", 23, () -> settings(Settings.ACTION_DATA_ROAMING_SETTINGS)), side,
                  side);
        b.addView(
            networkButton("Wi-Fi", "Internet", 13,
                   ()
                       -> settings(Build.VERSION.SDK_INT >= 29 ? Settings.Panel.ACTION_INTERNET_CONNECTIVITY
                                                               : Settings.ACTION_WIFI_SETTINGS)),
            side, side);
        b.addView(new Space(h), gap, 1);
        b.addView(networkButton("BT", "Bluetooth", 14, () -> settings(Settings.ACTION_BLUETOOTH_SETTINGS)), side,
                  side);
        v.addView(a, -2, -2);
        v.addView(new Space(h), 1, gap);
        v.addView(b, -2, -2);
        return v;
    }

    private View media() {
        LinearLayout v = h.column();
        v.setGravity(Gravity.CENTER);
        v.setBackground(glass(28));
        TextView title = label("Media", 14);
        title.setTextSize(TypedValue.COMPLEX_UNIT_PX, base * .0378f);
        v.addView(title);
        TextView state = label("", 13);
        state.setTextSize(TypedValue.COMPLEX_UNIT_PX, base * .035f);
        state.setTextColor(Home.DIM);
        v.addView(state);
        LinearLayout keys = new LinearLayout(h);
        v.addView(keys, -1, base * 14 / 100);
        String[] names = {"Previous", "Play or pause", "Next"};
        String[] symbols = {"◀◀", "▶", "▶▶"};
        int[] codes = {KeyEvent.KEYCODE_MEDIA_PREVIOUS, KeyEvent.KEYCODE_MEDIA_PLAY_PAUSE,
                       KeyEvent.KEYCODE_MEDIA_NEXT};
        for (int i = 0; i < 3; i++) {
            int code = codes[i];
            TextView key = label(symbols[i], i == 1 ? 22 : 13);
            bind(key, names[i], h.rounded(0, 30), () -> key(code));
            key.setEnabled(audio != null);
            keys.addView(key, new LinearLayout.LayoutParams(0, -1, 1));
        }
        Runnable update = new Runnable() {
            public void run() {
                if (!v.isAttachedToWindow())
                    return;
                boolean playing = audio != null && audio.isMusicActive();
                if (mediaVolume != null && !mediaVolume.isPressed())
                    mediaVolume.setProgress(audio.getStreamVolume(MUSIC));
                state.setText(playing ? "Playing" : "Not playing");
                ((TextView)keys.getChildAt(1)).setText(playing ? "Ⅱ" : "▶");
                v.postDelayed(this, 1000);
            }
        };
        v.post(update);
        return v;
    }

    private View meter(boolean volume, int brightness) {
        boolean adjustable = volume && audio != null && !audio.isVolumeFixed();
        FrameLayout box = new FrameLayout(h);
        box.setBackground(glass(100));
        box.setClipToOutline(true);
        int max = volume && audio != null ? audio.getStreamMaxVolume(MUSIC) : 255;
        int level =
            volume && audio != null ? audio.getStreamVolume(MUSIC) : Math.max(0, Math.min(max, brightness));
        View fill = new View(h);
        fill.setBackgroundColor(0xe0ffffff);
        box.addView(fill, new FrameLayout.LayoutParams(-1, Math.round(big * level / (float)Math.max(1, max)),
                                                       Gravity.BOTTOM));
        TextView icon = label(volume ? "♫" : "☀", 24);
        icon.setTextColor(volume ? 0xff207baf : 0xffc88700);
        box.addView(icon, new FrameLayout.LayoutParams(-1, small, Gravity.BOTTOM));
        if (!adjustable) {
            box.setContentDescription(volume ? "Sound settings" : "Brightness · Display settings");
            box.setOnClickListener(
                v -> settings(volume ? Settings.ACTION_SOUND_SETTINGS : Settings.ACTION_DISPLAY_SETTINGS));
            return box;
        }
        SeekBar slider = new SeekBar(h) {
            @Override
            protected synchronized void onDraw(Canvas c) {}
            @Override
            public boolean onTouchEvent(MotionEvent e) {
                int a = e.getActionMasked();
                if (a == MotionEvent.ACTION_CANCEL) {
                    setPressed(false);
                    return true;
                }
                if (a == MotionEvent.ACTION_DOWN) {
                    getParent().requestDisallowInterceptTouchEvent(true);
                    setPressed(true);
                }
                if (!isPressed())
                    return true;
                int value = Math.round(getMax() * (1 - e.getY() / Math.max(1, getHeight())));
                setProgress(value);
                if (a == MotionEvent.ACTION_UP) {
                    setPressed(false);
                    performClick();
                }
                return true;
            }
        };
        mediaVolume = slider;
        slider.setBackground(null);
        slider.setContentDescription("Media volume");
        slider.setMax(max);
        slider.setProgress(level);
        slider.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            public void onStartTrackingTouch(SeekBar bar) {}
            public void onStopTrackingTouch(SeekBar bar) {}
            public void onProgressChanged(SeekBar bar, int value, boolean user) {
                try {
                    // Touch uses setProgress. Key and accessibility changes carry fromUser.
                    if (user || bar.isPressed())
                        audio.setStreamVolume(MUSIC, value, 0);
                    fill.getLayoutParams().height =
                        Math.round(big * audio.getStreamVolume(MUSIC) / (float)Math.max(1, max));
                    fill.requestLayout();
                } catch (SecurityException denied) {
                    settings(Settings.ACTION_SOUND_SETTINGS);
                }
            }
        });
        box.addView(slider, -1, -1);
        return box;
    }
}
