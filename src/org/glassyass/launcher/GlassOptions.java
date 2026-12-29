// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;
import android.content.SharedPreferences;
import android.graphics.*;
import android.view.*;
import android.widget.*;
import java.util.Arrays;

final class GlassOptions {
    // The seed call supplies the editor's dimensions and all option names.
    // Split the catalog only if a guide or theme screen is actually opened.
    static final int DOCK=24, KEYS=40, LEVELS=17;
    private static final int TOP=10, SLIDER_HEIGHT=21, LABEL_PAD=22, PREVIEW=23;
    final int[] editor = new int[KEYS+LEVELS];
    private final String captions;
    private String[] labels;
    private String[][] groups;
    private static final int STYLES=0, FIRST=1, SECOND=2, MODES=3, STYLE_LABEL=18, LAUNCHER_LABEL=23;
    private String[] labels() {
        if (labels == null) labels = captions.split("\n");
        return labels;
    }
    String label(int key) { return labels()[key]; }
    private String[] choices(int group) {
        if (groups == null) {
            String[] names = labels();
            groups = new String[][]{Arrays.copyOfRange(names, STYLE_LABEL, LAUNCHER_LABEL),
                Arrays.copyOfRange(names, 24, 27), Arrays.copyOfRange(names, 27, 30),
                Arrays.copyOfRange(names, 30, 35)};
        }
        return groups[group];
    }
    private static final String[] RIM_KEYS = {"pearIconRims", "launcherIconRims"};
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

    private static final int STYLE_MASK=7, TUNE=8, CLEAR_RIMS=16, DRAW_LENS=32, IS_REDUCED=64;
    private int binding;
    private static native String seed(int[] values, int[] editor, float density);
    private static native int editOptics(int[] values, int[] state, int action, int key, int value);

    GlassOptions(Home home) {
        h = home;
        // Seed missing preferences with handset defaults without applying a reset.
        captions = seed(values, editor, h.density);
        for (int i = 0; i < values.length; i++) values[i] = h.prefs.getInt("optic" + i, values[i]);
        state[ENABLED] = h.prefs.getBoolean("glassOn", true) ? 1 : 0;
        state[PRESET] = h.prefs.getInt("recipe", -1);
        state[MODE_SELECTED] = h.prefs.getBoolean("launcherGlass", false) ? 1 : 0;
        edit(LOAD, 0, 0);
    }
    private void edit(int action, int key, int value) {
        binding = editOptics(values, state, action, key, value);
        enabled = state[ENABLED] != 0;
        if ((binding & CLEAR_RIMS) != 0)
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
    boolean iconRims() { return hasLens() && h.prefs.getBoolean(RIM_KEYS[state[MODE_SELECTED]], true); }
    // Pane construction and shader publication run synchronously on the UI thread.
    final GlassPane.Cache paneCache = new GlassPane.Cache();
    final int[] paneStyle = new int[5];
    final Matrix shaderMatrix = new Matrix();
    final int[] position = new int[2], base = new int[2];
    final Rect clip = new Rect();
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
    // Guide edits use the same native recipes as Settings on an isolated copy.
    // A swipe, Back, or Skip discards it without changing the running scene.
    final class Draft {
        private static final int GUIDE_STYLE = 7;
        private final int[] tuning, flags;
        private final boolean[] rims;
        private int controls;
        Draft() { this(null); }
        private Draft(Draft prior) {
            tuning = (prior == null ? values : prior.tuning).clone();
            flags = (prior == null ? state : prior.flags).clone();
            controls = prior == null ? binding : prior.controls;
            rims = prior == null ? new boolean[]{h.prefs.getBoolean(RIM_KEYS[0], true),
                h.prefs.getBoolean(RIM_KEYS[1], true)} : prior.rims.clone();
        }
        Draft copy() { return new Draft(this); }
        boolean enabled() { return flags[ENABLED] != 0; }
        boolean adjustable() { return (controls & TUNE) != 0; }
        boolean drawLens() { return (controls & DRAW_LENS) != 0; }
        boolean reduced() { return (controls & IS_REDUCED) != 0; }
        boolean rims() { return rims[flags[MODE_SELECTED]]; }
        void rims(boolean on) { rims[flags[MODE_SELECTED]] = on; }
        int style() { return controls & STYLE_MASK; }
        String title(int i) { return label(i >= 0 && i < count() ? STYLE_LABEL+i : LAUNCHER_LABEL); }
        int count() { return LAUNCHER_LABEL-STYLE_LABEL+1; }
        int value(int key) { return tuning[key]; }
        int display(int key) { return key == 1 ? flags[FLAGS+key] : tuning[key]; }
        private void change(int action, int key, int n) {
            controls = editOptics(tuning, flags, action, key, n);
        }
        void enable(boolean on) { change(ENABLE, 0, on ? 1 : 0); }
        void adjust(int key, int n) { change(SLIDER, key, n); }
        void reduce(boolean b) { change(REDUCE, 0, b ? 1 : 0); }
        void reset() { change(RECIPE, 0, -1); }
        void style(int i) { change(GUIDE_STYLE, 0, i); }
        int[] sample() {
            int start = FLAGS + (h.prefs.getBoolean("blur", true) ? 0 : tuning.length);
            return Arrays.copyOfRange(flags, start, start + tuning.length);
        }
        void apply() {
            SharedPreferences.Editor e = h.prefs.edit();
            boolean changed = false;
            for (int i = 0; i < rims.length; i++) {
                String key = RIM_KEYS[i];
                if (rims[i] != h.prefs.getBoolean(key, true)) {
                    changed = true;
                    e.putBoolean(key, rims[i]);
                }
            }
            if (!changed && Arrays.equals(state, flags) && Arrays.equals(values, tuning)) return;
            System.arraycopy(tuning, 0, values, 0, tuning.length);
            System.arraycopy(flags, 0, state, 0, flags.length);
            binding = controls;
            GlassOptions.this.enabled = enabled();
            save(e, false);
        }
    }
    void save(boolean refresh) { save(h.prefs.edit(), refresh); }
    private void save(SharedPreferences.Editor e, boolean refresh) {
        e.putBoolean("glassOn", enabled).putInt("recipe", state[PRESET]);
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
        TextView label = h.title(h.tr(label(key)) + "   " + values[key] + "%", 14);
        label.setPadding(editor[LABEL_PAD], editor[TOP], 0, 0);
        box.addView(label);
        SeekBar bar = new SeekBar(h);
        bar.setMax(100);
        bar.setProgress(values[key]);
        bar.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            public void onStartTrackingTouch(SeekBar b) {}
            public void onStopTrackingTouch(SeekBar b) {
                // The immediate save already rebuilds the scene. Leave the
                // delayed path for pauses and input without a touch release.
                b.removeCallbacks(commit);
                save(false);
            }
            public void onProgressChanged(SeekBar b, int n, boolean user) {
                if (!user)
                    return;
                edit(SLIDER, key, n);
                label.setText(h.tr(label(key)) + "   " + n + "%");
                b.removeCallbacks(commit);
                b.postDelayed(commit, 220);
            }
            final Runnable commit = () -> save(false);
        });
        box.addView(bar, -1, editor[SLIDER_HEIGHT]);
    }
    // Positive plan words are optical keys. Widgets have one argument,
    // including negative selection indices for unselected recipe rows.
    private static final int GLASS=-1, LAUNCHER_SWITCH=-2, ICONS=-3, NOTE=-4, STYLE_ROW=-5,
        REDUCE_ROW=-6, FINE=-7, FIRST_ROW=-8, SECOND_ROW=-9, PRO=-10;
    private static native String planPanel(int preset, boolean enabled, boolean launcher,
        int style, int reduced, int mode, boolean automatic, boolean fine, boolean pro, int[] out);

    private Switch toggle(int[] theme, String name, boolean checked, boolean rounded,
                          CompoundButton.OnCheckedChangeListener change) {
        Switch sw = new Switch(h);
        sw.setTypeface(h.art.font);
        sw.setText(name);
        sw.setChecked(checked);
        sw.setOnCheckedChangeListener(change);
        if (rounded) sw.setBackground(h.rounded(theme[2],18));
        return sw;
    }
    void panel() {
        EditorPalette palette = new EditorPalette(h);
        PowerBudget budget = h.powerBudget;
        int[] panel = new int[1 + LEVELS + 2*9];
        String explanation = planPanel(state[PRESET], enabled, state[MODE_SELECTED] != 0, values[0],
            values[18], budget.mode, budget.choice == PowerBudget.AUTO, fine, pro, panel);
        LinearLayout outer = h.column(), box = h.column();
        LinearLayout heading = new LinearLayout(h);
        heading.setGravity(Gravity.CENTER_VERTICAL);
        TextView name = Mini.text(h,"Themes",34,palette.ink,true);
        name.setGravity(Gravity.START);
        heading.addView(name,new LinearLayout.LayoutParams(0,-2,1));
        if (panel[0] > 1) heading.addView(h.button(h.tr("Reset"),() -> recipe(-1)));
        heading.addView(new Space(h),h.dp(8),1);
        TextView close = h.button("×",h::close);
        close.setContentDescription(h.tr("Close themes"));
        close.setMinWidth(h.dp(48));
        close.setMinHeight(h.dp(48));
        heading.addView(close);
        palette.style(heading);
        Mini.symbol(close,R.drawable.mark_close);
        heading.setPadding(0,0,0,h.dp(14));
        outer.addView(heading);
        preview = new View(h) {
            protected void onDraw(Canvas c) {
                int y = h.surface.getHeight() - h.surface.bottom;
                float scale = (float) getWidth() / Math.max(1, h.surface.getWidth());
                c.scale(scale, scale);
                c.translate(0, getHeight() / scale - y);
                h.surface.draw(c);
            }
        };
        preview.setBackground(h.rounded(palette.card,22));
        preview.setClipToOutline(true);
        outer.addView(preview, -1, editor[PREVIEW]);
        ScrollView scroll = new SpringScroll(h);
        scroll.setVerticalScrollBarEnabled(false);
        scroll.addView(box);
        outer.addView(scroll, new LinearLayout.LayoutParams(-1, 0, 1));
        h.row(box, h.tr("Liquid Glass") + "    ›", () -> GlassEditor.open(h, this::panel));
        h.row(box, "Surface finishes & colors", () -> new Customize(h).materials());
        h.row(box, "Optional themes & icons    ›", () -> ThemePicker.open(h));
        h.row(box, h.tr("Wallpaper") + "    ›", () -> Wallpapers.open(h));
        TextView section=h.title("Liquid Ass",21);
        section.setPadding(h.dp(3),h.dp(18),0,h.dp(10));
        box.addView(section);

        h.group(box, "Rendering", choices(MODES), budget.choice, selected -> {
            budget.choose(h, selected);
            if (!budget.automaticLegacy()) panel();
        });
        TextView detail = h.title(explanation, 14);
        detail.setTextColor(Home.DIM);
        detail.setSingleLine(false);
        detail.setPadding(h.dp(5), h.dp(10), h.dp(5), h.dp(14));
        box.addView(detail);
        h.row(box, "Use Legacy Home", () -> h.editorAlert()
                .setTitle("Use Legacy Home?")
                .setMessage("Get a simpler Home with a four-app dock. Your regular layout stays saved. Swipe up and tap Regular Home to return.")
                .setPositiveButton("Switch", (dialog, which) -> h.useLegacy(true))
                .setNegativeButton("Cancel", null).show());
        if (panel[0] > 1) bindOptions(box, panel, palette.colors);
        palette.style(box);
        outer.setPadding(h.dp(18),h.dp(10),h.dp(18),h.dp(6));
        Mini.full(h,outer,palette.paper,!palette.dark);
    }

    private void bindOptions(LinearLayout box, int[] panel, int[] theme) {
        LinearLayout options = h.column();
        options.setBackground(h.rounded(theme[2],22));
        box.addView(options);
        for (int at = 1; at < panel[0];) {
            int op = panel[at++];
            if (op > 0) {
                slider(box, op);
                continue;
            }
            int arg = panel[at++];
            switch (op) {
            case GLASS:
                options.addView(toggle(theme, "Liquid Glass", arg != 0, false, (v,b) -> setEnabled(b,true)));
                break;
            case LAUNCHER_SWITCH:
            case ICONS:
                boolean mode = op == LAUNCHER_SWITCH;
                String key = mode ? "launcherGlass" : RIM_KEYS[arg];
                String name = mode ? label(LAUNCHER_LABEL) : "App icon rims";
                boolean selected = mode ? arg != 0 : h.prefs.getBoolean(key, true);
                options.addView(toggle(theme, name, selected, false, (v, checked) -> {
                    if (mode) edit(MODE, 0, checked ? 1 : 0);
                    h.prefs.edit().putBoolean(key, checked).apply();
                    h.surface.layoutScene(true);
                    if (mode) panel();
                }));
                break;
            case NOTE:
                TextView info = h.title("A thin, directional rim with wallpaper refraction. Turn this off to return to your previous style.", 14);
                info.setTextColor(Home.DIM);
                info.setSingleLine(false);
                info.setPadding(0, h.dp(6), 0, h.dp(12));
                box.addView(info);
                break;
            case STYLE_ROW:
                h.group(box, label(0), choices(STYLES), arg, i -> {
                    edit(STYLE, 0, i);
                    save(true);
                });
                break;
            case REDUCE_ROW:
                box.addView(toggle(theme, "Reduce glass on controls", arg != 0, true, (v, b) -> {
                    edit(REDUCE, 0, b ? 1 : 0);
                    save(false);
                }));
                break;
            case FIRST_ROW:
            case SECOND_ROW:
                boolean first = op == FIRST_ROW;
                h.group(box, first ? "Recipes" : "", choices(first ? FIRST : SECOND), arg,
                    i -> recipe(first ? i : i + 3));
                break;
            case FINE:
            case PRO:
                h.row(box, label(arg), () -> {
                    if (op == FINE) fine = !fine;
                    else pro = !pro;
                    panel();
                });
                break;
            default: throw new AssertionError(op);
            }
        }
    }
}
