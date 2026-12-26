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
    private final int[] state = new int[FLAGS + 3 * values.length];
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
    boolean hasLens() { return !h.lite() && state[RIMS] != 0; }
    boolean active() { return enabled && !h.lite(); }
    boolean launcher() { return !h.lite() && state[MODE_ACTIVE] != 0; }
    boolean controls() { return !h.lite() && state[CONTROLS] != 0; }
    private String iconKey() { return state[MODE_SELECTED] != 0 ? "launcherIconRims" : "pearIconRims"; }
    private boolean rimsSelected() { return h.prefs.getBoolean(iconKey(), true); }
    boolean iconRims() { return !h.lite() && state[RIMS] != 0 && rimsSelected(); }
    // Pane construction and shader publication run synchronously on the UI thread.
    final int[] paneStyle = new int[5];
    final Matrix shaderMatrix = new Matrix();
    static native void planRim(int[] out, int w, int h, float r, float d, boolean moving);
    private static native boolean planPane(int[] state, boolean blur, boolean folder, int[] out,
        int w, int height, float density, int flags, int color, int minTint,
        int x, int y, int fullW, int fullH, int imageW, int imageH, float radius);
    boolean sample(int[] out, int w, int height, int flags, boolean folder, int color, int minTint,
                   int x, int y, int fullW, int fullH, Bitmap wallpaper, float radius) {
        return !h.lite() && planPane(state, h.blur(), folder, out, w, height, h.density, flags, color,
            minTint, x, y, fullW, fullH, wallpaper == null ? 0 : wallpaper.getWidth(),
            wallpaper == null ? 0 : wallpaper.getHeight(), radius);
    }
    int[] snapshot() {
        // Callers can change diffusion on their own copies, including on workers.
        int start = FLAGS + (h.blur() ? 0 : values.length);
        int[] style = Arrays.copyOfRange(state, start, start + values.length);
        if (h.lite()) style[0] = style[1] = style[2] = 0;
        return style;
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
        bar.setProgressTintList(android.content.res.ColorStateList.valueOf(0xff0a84ff));
        bar.setThumbTintList(android.content.res.ColorStateList.valueOf(Color.WHITE));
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
    private static final int FULL_MODE=0, SHOW_MODE=1, LAUNCHER_INFO=2, REDUCED=3,
        STYLE_INDEX=4, FIRST_ROW=5, SECOND_ROW=6, TUNING_COUNT=7, TUNING_KEYS=8, EXTRA=3;
    private static native void planPanel(int[] values, int[] state, boolean lite, boolean fine,
        boolean pro, int[] out);

    void panel() {
        int[] panel = new int[TUNING_KEYS + 16];
        planPanel(values, state, h.lite(), fine, pro, panel);
        LinearLayout outer = h.column(), box = h.column();
        LinearLayout heading = new LinearLayout(h);
        heading.setGravity(Gravity.CENTER_VERTICAL);
        TextView name = Mini.text(h,"Themes",34,Color.WHITE,true);
        name.setGravity(Gravity.START);
        heading.addView(name,new LinearLayout.LayoutParams(0,-2,1));
        if (panel[FULL_MODE] != 0) heading.addView(Mini.button(h,"Reset","Reset Liquid Ass",() -> recipe(-1)));
        heading.addView(new Space(h),h.dp(8),1);
        heading.addView(Mini.button(h,"×","Close themes", h::close));
        heading.setPadding(0,0,0,h.dp(14));
        outer.addView(heading);
        int[] theme = new int[18];
        SettingsHub.readMode(h,theme);
        // The live wallpaper preview sits on an always-dark surface.
        theme[0]=Color.WHITE;
        theme[11]=0x44ffffff;
        preview = new View(h) {
            protected void onDraw(Canvas c) {
                int y = h.surface.getHeight() - h.surface.bottom;
                float scale = (float) getWidth() / Math.max(1, h.surface.getWidth());
                c.scale(scale, scale);
                c.translate(0, getHeight() / scale - y);
                h.surface.draw(c);
            }
        };
        preview.setBackground(h.rounded(0xff1c1c1e,22));
        preview.setClipToOutline(true);
        outer.addView(preview, -1, h.dp(90));
        ScrollView scroll = new ScrollView(h);
        scroll.setVerticalScrollBarEnabled(false);
        scroll.addView(box);
        outer.addView(scroll, new LinearLayout.LayoutParams(-1, 0, 1));
        h.row(box, "Surface finishes & colors", () -> new Customize(h).materials());
        TextView section=h.title("Liquid Ass",21);
        section.setPadding(h.dp(3),h.dp(18),0,h.dp(10));
        box.addView(section);

        String[] modes = {"Auto", "Full", "Frost", "Aero", "Fast"};
        PowerBudget budget = h.powerBudget;
        h.group(box, "Rendering", modes, budget.choice, selected -> {
            budget.choose(h, selected);
            if (!budget.automaticLegacy()) panel();
        });
        String auto = budget.choice == PowerBudget.AUTO ? "Auto chose " + modes[budget.mode] + ". " : "";
        String explanation = h.fast() ? "Fast uses a small static wallpaper and opaque panels. Switch back to restore your wallpaper."
            : h.aero() ? "Frutiger Aero uses glossy highlights without blur or refraction."
            : h.frost() ? "Classic Frost uses a single soft wallpaper for the dock and panels."
            : "Full uses your saved Liquid Glass and animation settings.";
        TextView detail = h.title(auto + explanation + (h.lite()
            ? " Motion is reduced. Choose Full to restore your effects." : ""), 14);
        detail.setTextColor(Home.DIM);
        detail.setSingleLine(false);
        detail.setPadding(h.dp(5), h.dp(10), h.dp(5), h.dp(14));
        box.addView(detail);
        h.row(box, "Use Legacy Home", () -> new android.app.AlertDialog.Builder(h.owner())
                .setTitle("Use Legacy Home?")
                .setMessage("Get a simpler Home with a four-app dock. Your regular layout stays saved. Swipe up and tap Regular Home to return.")
                .setPositiveButton("Switch", (dialog, which) -> h.useLegacy(true))
                .setNegativeButton("Cancel", null).show());
        if (panel[FULL_MODE] == 0) {
            outer.setPadding(h.dp(18),h.dp(10),h.dp(18),h.dp(6));
            Mini.full(h,outer,0xff000000);
            return;
        }
        LinearLayout options = h.column();
        options.setBackground(h.rounded(0xff1c1c1e,22));
        box.addView(options);
        Switch sw = new Switch(h);
        sw.setTypeface(h.art.font);
        sw.setText("Liquid Glass");
        sw.setTextColor(Home.INK);
        sw.setMinHeight(h.dp(48));
        sw.setChecked(enabled);
        sw.setOnCheckedChangeListener((v, b) -> setEnabled(b, true));
        options.addView(SettingsHub.styleSwitch(h,sw,theme));
        if (panel[SHOW_MODE] != 0) {
            Switch mode = new Switch(h);
            mode.setText("Launcher glass");
            mode.setTypeface(h.art.font);
            mode.setTextColor(Home.INK);
            mode.setTextSize(16);
            mode.setMinHeight(h.dp(48));
            mode.setChecked(panel[LAUNCHER_INFO] != 0);
            mode.setOnCheckedChangeListener((v, checked) -> {
                edit(MODE, 0, checked ? 1 : 0);
                h.prefs.edit().putBoolean("launcherGlass", checked).apply();
                h.surface.layoutScene(true);
                panel();
            });
            options.addView(SettingsHub.styleSwitch(h,mode,theme));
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
            options.addView(SettingsHub.styleSwitch(h,rims,theme));
        }
        if (panel[LAUNCHER_INFO] != 0) {
            TextView info = h.title("A thin, directional rim with wallpaper refraction. Turn this off to return to your previous style.", 14);
            info.setTextColor(Home.DIM);
            info.setSingleLine(false);
            info.setPadding(0, h.dp(6), 0, h.dp(12));
            box.addView(info);
        } else if (panel[SHOW_MODE] != 0) {
            h.group(box, "Style", new String[] {"Regular", "Clear", "Frosted", "Vivid", "Crystal"},
                panel[STYLE_INDEX], i -> {
                    edit(STYLE, 0, i);
                    save(true);
                });
            slider(box, 1);
            Switch small = new Switch(h);
            small.setTypeface(h.art.font);
            small.setText("Reduce glass on controls");
            small.setTextColor(Home.INK);
            small.setMinHeight(h.dp(46));
            small.setChecked(panel[REDUCED] != 0);
            small.setOnCheckedChangeListener((v, b) -> {
                edit(REDUCE, 0, b ? 1 : 0);
                save(false);
            });
            small.setBackground(h.rounded(0xff1c1c1e,18));
            box.addView(SettingsHub.styleSwitch(h,small,theme));
            h.row(box, fine ? "Hide fine tuning" : "Fine tune", () -> {
                fine = !fine;
                panel();
            });
            if (panel[TUNING_COUNT] != 0) {
                for (int i = 0; i < EXTRA; i++) slider(box, panel[TUNING_KEYS + i]);
                h.group(box, "Recipes", Arrays.copyOfRange(names, 0, 3), panel[FIRST_ROW], this::recipe);
                h.group(box, "", Arrays.copyOfRange(names, 3, 6), panel[SECOND_ROW], i -> recipe(i + 3));
                h.row(box, pro ? "Hide full optics" : "Full optics", () -> {
                    pro = !pro;
                    panel();
                });
                for (int i = EXTRA; i < panel[TUNING_COUNT]; i++) slider(box, panel[TUNING_KEYS + i]);
            }
        }
        outer.setPadding(h.dp(18),h.dp(10),h.dp(18),h.dp(6));
        Mini.full(h,outer,0xff000000);
    }
}
