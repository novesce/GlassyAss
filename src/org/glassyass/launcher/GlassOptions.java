// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;
import android.content.SharedPreferences;
import android.graphics.*;
import android.view.*;
import android.widget.*;
import java.util.Arrays;

final class GlassOptions {
    static final String[] names = {"Apple 26", "Liquid", "Glass", "Clear Ice", "Prism", "Cider"};
    static final String[] labels = {"Style", "Intensity", "Diffusion", "Roundness", "Refraction",
        "Bevel depth", "Dispersion", "Specular", "Rim width", "Edge caustic", "Fresnel sheen", "Outer rim",
        "Glass shadow", "Surface fill", "Saturation", "Magnify", "Light angle", "Accent tint"};
    final Home h;
    static final int LAUNCHER = 7;
    // prefs_edit actions and the state prefix written by editOptics.
    private static final int LOAD = 0, RECIPE = 1, STYLE = 2, SLIDER = 3, REDUCE = 4, ENABLE = 5, MODE = 6;
    private static final int PRESET = 0, ENABLED = 1, MODE_SELECTED = 2, MODE_ACTIVE = 3,
        CONTROLS = 4, RIMS = 5, FLAGS = 6;
    final int[] values = new int[19];
    private final int[] state = new int[FLAGS + 2 * values.length];
    boolean enabled, fine, pro;
    View preview;

    private static native boolean editOptics(int[] values, int[] state, int action, int key, int value);

    GlassOptions(Home home) {
        h = home;
        // Seed missing preferences with handset defaults without applying a reset.
        editOptics(values, state, RECIPE, 0, -1);
        for (int i = 0; i < values.length; i++) values[i] = h.prefs.getInt("optic" + i, values[i]);
        state[ENABLED] = h.prefs.getBoolean("glassOn", true) ? 1 : 0;
        state[PRESET] = h.prefs.getInt("recipe", -1);
        state[MODE_SELECTED] = h.prefs.getBoolean("launcherGlass", false) ? 1 : 0;
        edit(LOAD, 0, 0);
    }
    private void edit(int action, int key, int value) {
        boolean resetRims = editOptics(values, state, action, key, value);
        enabled = state[ENABLED] != 0;
        if (resetRims)
            h.prefs.edit().remove("pearIconRims").remove("launcherIconRims").apply();
    }
    void setEnabled(boolean on, boolean refresh) {
        if (!refresh && enabled == on) return;
        edit(ENABLE, 0, on ? 1 : 0);
        save(refresh);
    }
    boolean launcher() { return state[MODE_ACTIVE] != 0; }
    boolean controls() { return state[CONTROLS] != 0; }
    private String iconKey() { return state[MODE_SELECTED] != 0 ? "launcherIconRims" : "pearIconRims"; }
    private boolean rimsSelected() { return h.prefs.getBoolean(iconKey(), true); }
    boolean iconRims() { return state[RIMS] != 0 && rimsSelected(); }
    int[] snapshot() {
        // Callers can change diffusion on their own copies, including on workers.
        int start = FLAGS + (h.prefs.getBoolean("blur", true) ? 0 : values.length);
        return Arrays.copyOfRange(state, start, start + values.length);
    }
    void save(boolean refresh) {
        SharedPreferences.Editor e = h.prefs.edit().putBoolean("glassOn", enabled).putInt("recipe", state[PRESET]);
        e.putBoolean("launcherGlass", state[MODE_SELECTED] != 0);
        for (int i = 0; i < values.length; i++) e.putInt("optic" + i, values[i]);
        e.apply();
        h.surface.layoutScene(true);
        if (refresh)
            panel();
    }
    void recipe(int i) {
        edit(RECIPE, 0, i);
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
                edit(SLIDER, key, n);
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
        sw.setOnCheckedChangeListener((v, b) -> setEnabled(b, true));
        box.addView(sw);
        if (enabled) {
            Switch mode = new Switch(h);
            mode.setText("Launcher glass");
            mode.setTypeface(h.art.font);
            mode.setTextColor(Home.INK);
            mode.setTextSize(16);
            mode.setMinHeight(h.dp(48));
            mode.setChecked(launcher());
            mode.setOnCheckedChangeListener((v, checked) -> {
                edit(MODE, 0, checked ? 1 : 0);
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
        if (launcher()) {
            TextView info = h.title("A thin, directional rim with wallpaper refraction. Turn this off to return to your previous style.", 14);
            info.setTextColor(Home.DIM);
            info.setSingleLine(false);
            info.setPadding(0, h.dp(6), 0, h.dp(12));
            box.addView(info);
        } else if (enabled) {
            h.group(box, "Style", new String[] {"Regular", "Clear", "Frosted", "Vivid", "Crystal"},
                values[0] - 2, i -> {
                    edit(STYLE, 0, i);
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
                edit(REDUCE, 0, b ? 1 : 0);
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
                h.group(box, "Recipes", Arrays.copyOfRange(names, 0, 3), state[PRESET], this::recipe);
                h.group(box, "", Arrays.copyOfRange(names, 3, 6), state[PRESET] - 3, i -> recipe(i + 3));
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
