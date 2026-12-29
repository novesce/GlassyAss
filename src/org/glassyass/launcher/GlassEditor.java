// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.Dialog;
import android.content.res.ColorStateList;
import android.graphics.*;
import android.graphics.drawable.ColorDrawable;
import android.graphics.drawable.GradientDrawable;
import android.os.Build;
import android.view.*;
import android.widget.*;

// The guide and Settings share a draft, the real dock renderer and the same
// native tuning keys. Only the outer Save/Continue publishes preferences.
final class GlassEditor {
    private final Home h;
    private final Dialog dialog;
    private final View root;
    private final int width, ink, blue, panel;
    // prefs_editor emits two palettes, rounded dimensions, four icon bounds
    // and the common fine-tuning sequence.
    private static final int MAX_WIDTH=8, INSET=9, TOP=10, BOTTOM=11, GAP=12, SIDE=13,
        SMALL=14, SWITCH=15, TRACK=16, CORNER=17, DOCK_MAX=18, FOOT=19, LEVEL=20;
    private final int[] layout;
    private GlassOptions.Draft draft;
    private Dock dock;
    private Runnable cancelTuning;

    GlassEditor(Home home, Dialog owner, View content, int width, boolean dark) {
        h = home;
        this.width = width;
        dialog = owner;
        root = content;
        layout = h.glass.editor;
        int palette = dark ? 4 : 0;
        ink = layout[palette];
        blue = layout[palette+1];
        panel = layout[palette+2];
        draft = h.glass.new Draft();
        dock = new Dock();
    }
    View preview() { return dock; }
    void apply() { draft.apply(); }
    boolean back() {
        if (cancelTuning == null) return false;
        cancelTuning.run();
        return true;
    }
    private TextView text(String label, int size, int color) {
        TextView t = h.title(h.tr(label), size);
        t.setTextColor(color);
        t.setGravity(Gravity.CENTER);
        return t;
    }

    static void insets(View main) {
        if (Build.VERSION.SDK_INT >= 30) main.setOnApplyWindowInsetsListener((v, in) -> {
            android.graphics.Insets bars = in.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
            v.setPadding(bars.left, bars.top, bars.right, bars.bottom);
            return in;
        });
    }
    static void open(Home h, Runnable returnTo) {
        h.close();
        boolean dark = SettingsHub.isDark(h);
        class Sheet extends Dialog {
            GlassEditor editor;
            Sheet() { super(h.owner(), dark ? android.R.style.Theme_Material_NoActionBar
                    : android.R.style.Theme_Material_Light_NoActionBar); }
            @Override public void onBackPressed() {
                if (editor.back()) return;
                dismiss();
                returnTo.run();
            }
        }
        Sheet d = new Sheet();
        Window w = d.getWindow();
        int[] layout = h.glass.editor;
        int paper = layout[dark ? 7 : 3];
        w.setBackgroundDrawable(new ColorDrawable(paper));
        w.setStatusBarColor(paper);
        w.setNavigationBarColor(paper);
        if (!dark) w.getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR |
                View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR);
        if (Build.VERSION.SDK_INT >= 30) w.setDecorFitsSystemWindows(false);
        ScrollView root = new SpringScroll(d.getContext());
        root.setLayoutDirection(h.language.direction);
        insets(root);
        int width = Math.max(1, Math.min(layout[MAX_WIDTH], h.surface.getWidth()
                - h.surface.left - h.surface.right) - layout[INSET]);
        d.editor = new GlassEditor(h, d, root, width, dark);
        h.popup = h.setupDialog = d;
        d.setOnDismissListener(ignored -> {
            if (h.popup == d) h.popup = null;
            if (h.setupDialog == d) h.setupDialog = null;
        });
        d.editor.settings(root, returnTo);
        SpringMotion.sheet(root);
        d.setContentView(root);
        d.show();
        w.setLayout(-1, -1);
    }

    private void settings(ScrollView page, Runnable returnTo) {
        LinearLayout body = h.column();
        body.setGravity(Gravity.CENTER_HORIZONTAL);
        body.setPadding(0, layout[TOP], 0, layout[BOTTOM]);
        page.addView(body, -1, -2);
        Runnable close = () -> { dialog.dismiss(); returnTo.run(); };
        header(body, "Liquid Glass", 19, close, "Save", () -> { apply(); close.run(); });
        LinearLayout.LayoutParams sample = new LinearLayout.LayoutParams(width, width * 2 / 5);
        sample.setMargins(0, layout[GAP], 0, layout[SIDE]);
        body.addView(dock, sample);
        LinearLayout form = h.column();
        form.setBackground(h.rounded(panel, 18));
        form.setPadding(layout[SIDE], layout[SMALL], layout[SIDE], layout[GAP]);
        body.addView(form, width, -2);
        bind(form, true);
        if (h.lite()) {
            TextView note = text("These settings apply in Full rendering mode.", 14, ink);
            note.setPadding(0, layout[SIDE], 0, 0);
            body.addView(note, width, -2);
        }
    }
    static Switch toggle(Home h, Dialog dialog, int ink, LinearLayout card, String title, boolean checked) {
        int[] layout = h.glass.editor;
        Switch option = new Switch(dialog.getContext());
        option.setText(h.tr(title));
        option.setTextSize(15);
        option.setTypeface(h.art.font);
        option.setTextColor(ink);
        option.setMinHeight(layout[SWITCH]);
        option.setSwitchPadding(layout[TOP]);
        option.setChecked(checked);
        ColorStateList tint = new ColorStateList(new int[][]{{android.R.attr.state_checked}, {}},
            new int[]{0xff34c759, 0xffc7c7cc});
        GradientDrawable track = h.rounded(Color.WHITE, 14);
        track.setSize(layout[SWITCH], layout[TRACK]);
        option.setTrackDrawable(track);
        option.setTrackTintList(tint);
        option.setThumbTintList(ColorStateList.valueOf(Color.WHITE));
        card.addView(option, -1, -2);
        return option;
    }
    // Render a small dock on the existing optics executor. Dragging the
    // slider replaces the pending frame instead of queuing a full scene bake.
    private final class Dock extends ImageView {
        private static final int W = 480, H = 192, PAD = 24, EDGE = 80;
        private final Bitmap backdrop = Bitmap.createBitmap(W, H, Bitmap.Config.ARGB_8888);
        private final Bitmap[] tiles = new Bitmap[4];
        private final Paint brush = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
        private final android.graphics.Rect dest = new android.graphics.Rect();
        private final android.graphics.Path outline = new android.graphics.Path();
        private final RectF clip = new RectF();
        private Bitmap rim;
        private boolean busy, pending;
        Dock() {
            super(h);
            setScaleType(ScaleType.FIT_CENTER);
            int n = 0;
            for (Home.Item app : h.apps) {
                if (app.image == null || app.image.isRecycled() || !h.visible(app)) continue;
                tiles[n++] = app.image;
                if (n == tiles.length) break;
            }
            Bitmap wall = h.surface.wallpaper;
            if (wall != null && !wall.isRecycled()) {
                Canvas c = new Canvas(backdrop);
                float scale = Math.max((float)W / wall.getWidth(), (float)H / wall.getHeight());
                c.translate((W - scale * wall.getWidth()) / 2, (H - scale * wall.getHeight()) / 2);
                c.scale(scale, scale);
                c.drawBitmap(wall, 0, 0, brush);
            } else backdrop.eraseColor(0xff384159);
            setImageBitmap(backdrop);
        }
        @Override protected void onDraw(Canvas canvas) {
            int saved = canvas.save();
            clip.set(0, 0, W, H);
            getImageMatrix().mapRect(clip);
            outline.rewind();
            outline.addRoundRect(clip, layout[CORNER], layout[CORNER], android.graphics.Path.Direction.CW);
            canvas.clipPath(outline);
            super.onDraw(canvas);
            canvas.concat(getImageMatrix());
            for (int i = 0; i < tiles.length; ++i) {
                Bitmap icon = tiles[i];
                if (icon == null || icon.isRecycled()) continue;
                int at = GlassOptions.DOCK + 4*i;
                dest.set(layout[at], layout[at+1], layout[at+2], layout[at+3]);
                canvas.drawBitmap(icon, null, dest, brush);
                if (rim != null) canvas.drawBitmap(rim, null, dest, brush);
            }
            canvas.restoreToCount(saved);
        }
        void refresh() {
            if (busy) { pending = true; return; }
            int[] style = draft.sample();
            boolean rims = draft.rims(), lens = draft.drawLens();
            busy = true;
            h.optics.execute(() -> {
                Bitmap result = backdrop, edge = null;
                try {
                    if (lens) {
                        Bitmap lit = Bitmap.createBitmap(W, H, Bitmap.Config.ARGB_8888);
                        if (Home.lens(backdrop, lit, PAD, 50, .2f, 1.5f, style, 0)) result = lit;
                        if (rims) {
                            Bitmap layer = Bitmap.createBitmap(EDGE, EDGE, Bitmap.Config.ARGB_8888);
                            if (Home.iconRim(layer, 1.5f, style) >= 0) edge = layer;
                        }
                    }
                } catch (OutOfMemoryError ignored) { /* The plain wallpaper remains usable. */ }
                Bitmap frame = result, outline = edge;
                h.ui.post(() -> {
                    busy = false;
                    if (dock != this || !dialog.isShowing()) return;
                    if (pending) { pending = false; refresh(); return; }
                    rim = outline;
                    setImageBitmap(frame);
                });
            });
        }
    }

    private void header(LinearLayout main, String title, int size, Runnable cancel, String done, Runnable accept) {
        LinearLayout top = new LinearLayout(h);
        top.setGravity(Gravity.CENTER_VERTICAL);
        top.addView(fineAction("Cancel", cancel));
        TextView heading = text(title, size, ink);
        heading.setTypeface(h.art.bold);
        top.addView(heading, new LinearLayout.LayoutParams(0, -2, 1));
        top.addView(fineAction(done, accept));
        main.addView(top, width, -2);
    }

    private Button fineAction(String title, Runnable action) {
        Button b = new Button(dialog.getContext());
        b.setText(h.tr(title));
        b.setAllCaps(false);
        b.setTextColor(blue);
        b.setTextSize(15);
        b.setTypeface(h.art.bold);
        b.setBackgroundResource(android.R.drawable.list_selector_background);
        if (action != null) b.setOnClickListener(v -> action.run());
        return b;
    }

    // Keep the dock and actions outside the scrolling list. Done only
    // returns edits to the draft. The outer screen decides when to save.
    private void fineTune(Runnable sync) {
        Dock priorDock = dock;
        GlassOptions.Draft prior = draft;
        draft = prior.copy();
        LinearLayout main = h.column();
        main.setGravity(Gravity.CENTER_HORIZONTAL);
        main.setLayoutDirection(h.language.direction);
        insets(main);
        Runnable back = () -> {
            cancelTuning = null;
            dock = priorDock;
            dialog.setContentView(root);
            sync.run();
        };
        cancelTuning = () -> { draft = prior; back.run(); };
        header(main, "Fine tune", 18, cancelTuning, "Done", back);
        dock = new Dock();
        main.addView(dock, width, Math.min(layout[DOCK_MAX], h.surface.getHeight() / 5));
        ScrollView scrollBars = new SpringScroll(dialog.getContext());
        LinearLayout list = h.column();
        list.setPadding(layout[GAP], layout[TOP], layout[GAP], layout[FOOT]);
        list.setBackground(h.rounded(panel, 18));
        scrollBars.addView(list, -1, -2);
        LinearLayout.LayoutParams slot = new LinearLayout.LayoutParams(width, 0, 1);
        slot.setMargins(0, layout[TOP], 0, layout[GAP]);
        main.addView(scrollBars, slot);
        Level[] sliders = new Level[draft.adjustable() ? GlassOptions.LEVELS : 1];
        for (int i = 0; i < sliders.length; ++i)
            sliders[i] = new Level(list, layout[GlassOptions.KEYS+i], true);
        Switch reduce = toggle(h, dialog, ink, list, "Reduce glass on controls", draft.reduced());
        reduce.setOnCheckedChangeListener((v, on) -> draft.reduce(on));
        list.addView(fineAction("Reset", () -> {
            draft.reset();
            for (Level slider : sliders) slider.reset();
            reduce.setChecked(draft.reduced());
            dock.refresh();
            scrollBars.smoothScrollTo(0, 0);
        }), -1, -2);
        dialog.setContentView(main);
        dock.refresh();
    }

    // Compact rows and the full list share the same accessibility label,
    // tint, and draft edit path. Only the list tracks programmatic resets.
    private final class Level implements SeekBar.OnSeekBarChangeListener {
        final TextView title;
        final SeekBar bar = new SeekBar(dialog.getContext());
        final String label;
        final int key;
        final boolean stacked;

        Level(LinearLayout form, int key, boolean stacked) {
            this.key = key;
            this.stacked = stacked;
            label = h.tr(h.glass.label(key));
            title = text("", stacked ? 15 : 14, ink);
            bar.setMax(100);
            bar.setContentDescription(label);
            ColorStateList tint = ColorStateList.valueOf(blue);
            bar.setProgressTintList(tint);
            bar.setThumbTintList(tint);
            bar.setOnSeekBarChangeListener(this);
            if (stacked) {
                form.addView(title, -1, -2);
                show(draft.value(key));
                reset();
                form.addView(bar, -1, layout[LEVEL]);
            } else {
                LinearLayout row = new LinearLayout(h);
                row.setGravity(Gravity.CENTER_VERTICAL);
                row.addView(title, new LinearLayout.LayoutParams(0, -2, 2));
                row.addView(bar, new LinearLayout.LayoutParams(0, layout[LEVEL], 3));
                form.addView(row, -1, -2);
            }
        }
        private void show(int n) { title.setText(label + "   " + n + "%"); }
        void reset() { bar.setProgress(draft.value(key)); }
        public void onProgressChanged(SeekBar bar, int n, boolean user) {
            if (stacked) show(n);
            if (!user) return;
            draft.adjust(key, n);
            if (!stacked) show(n);
            dock.refresh();
        }
        public void onStartTrackingTouch(SeekBar bar) {}
        public void onStopTrackingTouch(SeekBar bar) {}
        void sync() {
            int n = draft.display(key);
            bar.setEnabled(draft.adjustable());
            bar.setProgress(n);
            title.setAlpha(draft.adjustable() ? 1 : .45f);
            show(n);
        }
    }

    private static void available(View view, boolean enabled) {
        view.setEnabled(enabled);
        view.setAlpha(enabled ? 1 : .45f);
    }

    void bind(LinearLayout form, boolean settings) {
        Switch enable = toggle(h, dialog, ink, form, "Liquid Glass", draft.enabled());
        TextView style = text("", 15, blue);
        style.setBackgroundResource(android.R.drawable.list_selector_background);
        LinearLayout styleRow = new LinearLayout(h);
        styleRow.setGravity(Gravity.CENTER_VERTICAL);
        styleRow.addView(style, new LinearLayout.LayoutParams(0, -2, 1));
        style.setMinHeight(layout[LEVEL]);
        Button tune = fineAction("Fine tune", null);
        styleRow.addView(tune, new LinearLayout.LayoutParams(0, -2, 1));
        form.addView(styleRow, -1, -2);
        Switch rims = toggle(h, dialog, ink, form, "App icon rims", draft.rims());
        Level intensity = new Level(form, 1, false);
        Level refraction = settings ? new Level(form, 4, false) : null;
        Runnable sync = () -> {
            boolean on = draft.enabled();
            String selected = h.tr(draft.title(draft.style()));
            style.setText(selected + "  ▾");
            style.setContentDescription(h.tr(h.glass.label(0)) + "   " + selected);
            available(tune, draft.adjustable());
            available(style, on);
            rims.setChecked(draft.rims());
            available(rims, on);
            intensity.sync();
            if (refraction != null) refraction.sync();
            dock.refresh();
        };
        tune.setOnClickListener(v -> fineTune(sync));
        style.setOnClickListener(v -> {
            PopupMenu menu = new PopupMenu(dialog.getContext(), style, Gravity.CENTER_HORIZONTAL);
            for (int i = 0; i < draft.count(); ++i)
                menu.getMenu().add(0, i, i, h.tr(draft.title(i))).setCheckable(true).setChecked(i == draft.style());
            menu.setOnMenuItemClickListener(item -> {
                draft.style(item.getItemId());
                sync.run();
                return true;
            });
            menu.show();
        });
        enable.setOnCheckedChangeListener((v, on) -> { draft.enable(on); sync.run(); });
        rims.setOnCheckedChangeListener((v, on) -> {
            if (draft.rims() != on) { draft.rims(on); dock.refresh(); }
        });
        sync.run();
    }
}
