// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;
import android.content.SharedPreferences;
import android.graphics.*;
import android.view.*;
import android.widget.*;
import java.util.Arrays;

final class GlassOptions {
    // Pear Music native/preferences.c. Extra slots are tint and reduced chrome.
    static final String[] names = {"Apple 26", "Liquid", "Glass", "Clear Ice", "Prism", "Cider"};
    static final int[][] recipes = {{2, 70, 50, 50, 55, 50, 22, 50, 50, 0, 50, 48, 36, 45, 50, 0, 75, 0, 0},
        {3, 95, 18, 88, 92, 84, 48, 88, 72, 82, 86, 88, 62, 12, 82, 45, 63, 0, 0},
        {2, 90, 36, 78, 76, 78, 30, 92, 84, 94, 78, 75, 68, 22, 58, 28, 63, 0, 0},
        {3, 94, 4, 56, 82, 70, 44, 98, 64, 92, 88, 72, 54, 8, 62, 38, 61, 0, 0},
        {6, 96, 10, 80, 96, 88, 96, 84, 68, 76, 80, 92, 52, 10, 92, 55, 63, 0, 0},
        {4, 46, 62, 52, 18, 24, 4, 34, 28, 0, 24, 26, 38, 68, 64, 0, 75, 0, 1}};
    // Handset appearance uses a one-dp inner highlight. Keep the wallpaper
    // refraction, but avoid the wider specular band of the desktop presets.
    static final int[] defaults = {2, 72, 65, 50, 16, 28, 3, 2, 22, 0, 9, 4, 4, 45, 50, 0, 63, 0, 0};
    static final String[] labels = {"Style", "Intensity", "Diffusion", "Roundness", "Refraction",
        "Bevel depth", "Dispersion", "Specular", "Rim width", "Edge caustic", "Fresnel sheen", "Outer rim",
        "Glass shadow", "Surface fill", "Saturation", "Magnify", "Light angle", "Accent tint"};
    final Home h;
    // This independent switch leaves fine tuning and the previous recipe intact.
    static final int LAUNCHER = 7;
    private boolean launcher;
    boolean launcher() { return enabled && launcher; }
    boolean controls() { return launcher() || (enabled && values[1] != 0 && values[18] == 0); }
    final int[] values = defaults.clone();
    boolean enabled, fine, pro;
    int preset;
    View preview;
    GlassOptions(Home home) {
        h = home;
        for (int i = 0; i < values.length; i++) values[i] = h.prefs.getInt("optic" + i, defaults[i]);
        enabled = h.prefs.getBoolean("glassOn", true);
        preset = h.prefs.getInt("recipe", -1);
        launcher = h.prefs.getBoolean("launcherGlass", false);
    }
    private String iconKey() { return launcher ? "launcherIconRims" : "pearIconRims"; }
    private boolean rimsSelected() { return h.prefs.getBoolean(iconKey(), true); }
    boolean iconRims() {
        return enabled && (launcher || values[1] > 0) && rimsSelected();
    }
    int[] snapshot() {
        int[] v = launcher ? defaults.clone() : values.clone();
        if (launcher) {
            v[0] = LAUNCHER;
            v[1] = 100;
            v[2] = 25;
        }
        if (!enabled)
            v[0] = 0;
        if (!h.prefs.getBoolean("blur", true))
            v[2] = -1;
        return v;
    }
    void save(boolean refresh) {
        SharedPreferences.Editor e = h.prefs.edit().putBoolean("glassOn", enabled).putInt("recipe", preset);
        e.putBoolean("launcherGlass", launcher);
        for (int i = 0; i < values.length; i++) e.putInt("optic" + i, values[i]);
        e.apply();
        h.surface.layoutScene(true);
        if (refresh)
            panel();
    }
    void recipe(int i) {
        if (i < 0)
            h.prefs.edit().remove("pearIconRims").remove("launcherIconRims").apply();
        launcher = false;
        System.arraycopy(i < 0 ? defaults : recipes[i], 0, values, 0, values.length);
        enabled = true;
        preset = i;
        save(true);
    }
    void slider(LinearLayout box, int key) {
        TextView label = h.title(labels[key] + "   " + values[key] + "%", 14);
        label.setPadding(h.dp(4), h.dp(10), 0, 0);
        box.addView(label);
        SeekBar bar = new SeekBar(h);
        bar.setMax(100);
        bar.setProgress(values[key]);
        bar.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            public void onStartTrackingTouch(SeekBar b) {}
            public void onStopTrackingTouch(SeekBar b) {
                save(false);
            }
            public void onProgressChanged(SeekBar b, int n, boolean user) {
                if (!user)
                    return;
                values[key] = n;
                preset = -1;
                label.setText(labels[key] + "   " + n + "%");
                b.removeCallbacks(commit);
                b.postDelayed(commit, 220);
            }
            final Runnable commit = () -> save(false);
        });
        box.addView(bar, -1, h.dp(38));
    }
    void panel() {
        LinearLayout outer = h.column(), box = h.column();
        h.header(outer, "Liquid Ass", "Reset", () -> recipe(-1));
        preview = new View(h) {
            protected void onDraw(Canvas c) {
                int y = h.surface.getHeight() - h.surface.bottom;
                float scale = (float) getWidth() / Math.max(1, h.surface.getWidth());
                c.scale(scale, scale);
                c.translate(0, getHeight() / scale - y);
                h.surface.draw(c);
            }
        };
        outer.addView(preview, -1, h.dp(90));
        ScrollView scroll = new ScrollView(h);
        scroll.addView(box);
        outer.addView(scroll, new LinearLayout.LayoutParams(-1, 0, 1));
        Switch sw = new Switch(h);
        sw.setTypeface(h.art.font);
        sw.setText("Liquid Glass");
        sw.setTextColor(Home.INK);
        sw.setMinHeight(h.dp(48));
        sw.setChecked(enabled);
        sw.setOnCheckedChangeListener((v, b) -> {
            enabled = b;
            save(true);
        });
        box.addView(sw);
        if (enabled) {
            Switch mode = new Switch(h);
            mode.setText("Launcher glass");
            mode.setTypeface(h.art.font);
            mode.setTextColor(Home.INK);
            mode.setTextSize(16);
            mode.setMinHeight(h.dp(48));
            mode.setChecked(launcher);
            mode.setOnCheckedChangeListener((v, checked) -> {
                launcher = checked;
                h.prefs.edit().putBoolean("launcherGlass", checked).apply();
                h.surface.layoutScene(true);
                panel();
            });
            box.addView(mode);
            Switch rims = new Switch(h);
            rims.setText("App icon rims");
            rims.setTypeface(h.art.font);
            rims.setTextColor(Home.INK);
            rims.setTextSize(16);
            rims.setMinHeight(h.dp(48));
            final String key = iconKey();
            rims.setChecked(rimsSelected());
            rims.setOnCheckedChangeListener((v, checked) -> {
                h.prefs.edit().putBoolean(key, checked).apply();
                h.surface.layoutScene(true);
            });
            box.addView(rims);
        }
        if (enabled && launcher) {
            TextView info = h.title("A thin, directional rim with wallpaper refraction. Turn this off to return to your previous style.", 14);
            info.setTextColor(Home.DIM);
            info.setSingleLine(false);
            info.setPadding(0, h.dp(6), 0, h.dp(12));
            box.addView(info);
        } else if (enabled) {
            h.group(box, "Style", new String[] {"Regular", "Clear", "Frosted", "Vivid", "Crystal"},
                values[0] - 2, i -> {
                    preset = -1;
                    values[0] = i + 2;
                    values[2] = new int[] {50, 20, 85, 45, 0}[i];
                    save(true);
                });
            slider(box, 1);
            Switch small = new Switch(h);
            small.setTypeface(h.art.font);
            small.setText("Reduce glass on controls");
            small.setTextColor(Home.INK);
            small.setMinHeight(h.dp(46));
            small.setChecked(values[18] != 0);
            small.setOnCheckedChangeListener((v, b) -> {
                values[18] = b ? 1 : 0;
                save(false);
            });
            box.addView(small);
            h.row(box, fine ? "Hide fine tuning" : "Fine tune", () -> {
                fine = !fine;
                panel();
            });
            if (fine) {
                slider(box, 2);
                slider(box, 17);
                slider(box, 3);
                h.group(box, "Recipes", Arrays.copyOfRange(names, 0, 3), preset, this::recipe);
                h.group(box, "", Arrays.copyOfRange(names, 3, 6), preset - 3, i -> recipe(i + 3));
                h.row(box, pro ? "Hide full optics" : "Full optics", () -> {
                    pro = !pro;
                    panel();
                });
                if (pro)
                    for (int i = 4; i <= 16; i++) slider(box, i);
            }
        }
        h.sheet(outer, true, null);
    }
}
