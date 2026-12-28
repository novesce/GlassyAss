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
    private GlassOptions.Draft draft;
    private Dock dock;
    private Runnable cancelTuning;

    GlassEditor(Home home, Dialog owner, View content, int width, boolean dark) {
        h = home;
        this.width = width;
        dialog = owner;
        root = content;
        ink = dark ? 0xfff5f5fa : 0xff141418;
        blue = dark ? 0xff75b8ff : 0xff1764cc;
        panel = dark ? 0xff1c1c1e : Color.WHITE;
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
        boolean dark = h.night;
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
        int paper = dark ? 0xff101014 : 0xfff2f2f7;
        w.setBackgroundDrawable(new ColorDrawable(paper));
        w.setStatusBarColor(paper);
        w.setNavigationBarColor(paper);
        if (!dark) w.getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR |
                View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR);
        if (Build.VERSION.SDK_INT >= 30) w.setDecorFitsSystemWindows(false);
        ScrollView root = new SpringScroll(d.getContext());
        root.setLayoutDirection(h.language.direction);
        insets(root);
        int width = Math.max(1, Math.min(h.dp(520), h.surface.getWidth()
                - h.surface.left - h.surface.right) - h.dp(40));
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
        body.setPadding(0, h.dp(10), 0, h.dp(24));
        page.addView(body, -1, -2);
        LinearLayout top = new LinearLayout(h);
        top.setGravity(Gravity.CENTER_VERTICAL);
        Runnable close = () -> { dialog.dismiss(); returnTo.run(); };
        top.addView(fineAction("Cancel", close));
        TextView title = text("Liquid Glass", 19, ink);
        title.setTypeface(h.art.bold);
        top.addView(title, new LinearLayout.LayoutParams(0, -2, 1));
        top.addView(fineAction("Save", () -> { apply(); close.run(); }));
        body.addView(top, width, -2);
        LinearLayout.LayoutParams sample = new LinearLayout.LayoutParams(width, width * 2 / 5);
        sample.setMargins(0, h.dp(12), 0, h.dp(16));
        body.addView(dock, sample);
        LinearLayout form = h.column();
        form.setBackground(h.rounded(panel, 18));
        form.setPadding(h.dp(16), h.dp(8), h.dp(16), h.dp(12));
        body.addView(form, width, -2);
        bind(form, true);
        if (h.lite()) {
            TextView note = text("These settings apply in Full rendering mode.", 14, ink);
            note.setPadding(0, h.dp(16), 0, 0);
            body.addView(note, width, -2);
        }
    }
    static Switch toggle(Home h, Dialog dialog, int ink, LinearLayout card, String title, boolean checked) {
        Switch option = new Switch(dialog.getContext());
        option.setText(h.tr(title));
        option.setTextSize(15);
        option.setTypeface(h.art.font);
        option.setTextColor(ink);
        option.setMinHeight(h.dp(48));
        option.setSwitchPadding(h.dp(10));
        option.setChecked(checked);
        ColorStateList tint = new ColorStateList(new int[][]{{android.R.attr.state_checked}, {}},
            new int[]{0xff34c759, 0xffc7c7cc});
        GradientDrawable track = h.rounded(Color.WHITE, 14);
        track.setSize(h.dp(48), h.dp(28));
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
            outline.addRoundRect(clip, h.dp(18), h.dp(18), android.graphics.Path.Direction.CW);
            canvas.clipPath(outline);
            super.onDraw(canvas);
            canvas.concat(getImageMatrix());
            for (int i = 0; i < tiles.length; ++i) {
                Bitmap icon = tiles[i];
                if (icon == null || icon.isRecycled()) continue;
                int x = PAD + (W - PAD * 2) / tiles.length * i + 14;
                dest.set(x, (H - EDGE) / 2, x + EDGE, (H + EDGE) / 2);
                canvas.drawBitmap(icon, null, dest, brush);
                if (rim != null) canvas.drawBitmap(rim, null, dest, brush);
            }
            canvas.restoreToCount(saved);
        }
        void refresh() {
            if (busy) { pending = true; return; }
            int[] style = draft.sample();
            boolean rims = draft.rims();
            busy = true;
            h.optics.execute(() -> {
                Bitmap result = backdrop, edge = null;
                try {
                    if (style[0] != 0 && style[1] > 0) {
                        Bitmap lit = Bitmap.createBitmap(W, H, Bitmap.Config.ARGB_8888);
                        if (Home.lens(backdrop, lit, PAD, 50, .2f, 1.5f, style, 0)) result = lit;
                        if (rims) {
                            Bitmap layer = Bitmap.createBitmap(EDGE, EDGE, Bitmap.Config.ARGB_8888);
                            if (Home.iconRim(layer, 1.5f, style)) edge = layer;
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
        LinearLayout top = new LinearLayout(h);
        top.setGravity(Gravity.CENTER_VERTICAL);
        top.addView(fineAction("Cancel", cancelTuning));
        TextView heading = text("Fine tune", 18, ink);
        heading.setTypeface(h.art.bold);
        top.addView(heading, new LinearLayout.LayoutParams(0, -2, 1));
        top.addView(fineAction("Done", back));
        main.addView(top, width, -2);
        dock = new Dock();
        main.addView(dock, width, Math.min(h.dp(122), h.surface.getHeight() / 5));
        ScrollView scrollBars = new SpringScroll(dialog.getContext());
        LinearLayout list = h.column();
        list.setPadding(h.dp(12), h.dp(10), h.dp(12), h.dp(14));
        list.setBackground(h.rounded(panel, 18));
        scrollBars.addView(list, -1, -2);
        LinearLayout.LayoutParams slot = new LinearLayout.LayoutParams(width, 0, 1);
        slot.setMargins(0, h.dp(10), 0, h.dp(12));
        main.addView(scrollBars, slot);
        int[] keys = draft.keys();
        SeekBar[] sliders = new SeekBar[GlassOptions.labels.length];
        for (int key : keys) {
            String label = h.tr(GlassOptions.labels[key]);
            TextView value = text("", 15, ink);
            list.addView(value, -1, -2);
            SeekBar slider = sliders[key] = new SeekBar(dialog.getContext());
            slider.setMax(100);
            slider.setContentDescription(label);
            slider.setProgressTintList(ColorStateList.valueOf(blue));
            slider.setThumbTintList(ColorStateList.valueOf(blue));
            slider.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
                public void onProgressChanged(SeekBar b, int n, boolean user) {
                    value.setText(label + "   " + n + "%");
                    if (user) { draft.adjust(key, n); dock.refresh(); }
                }
                public void onStartTrackingTouch(SeekBar b) {}
                public void onStopTrackingTouch(SeekBar b) {}
            });
            value.setText(label + "   " + draft.value(key) + "%");
            slider.setProgress(draft.value(key));
            list.addView(slider, -1, h.dp(46));
        }
        Switch reduce = toggle(h, dialog, ink, list, "Reduce glass on controls", draft.reduced());
        reduce.setOnCheckedChangeListener((v, on) -> draft.reduce(on));
        list.addView(fineAction("Reset", () -> {
            draft.reset();
            for (int key : keys) sliders[key].setProgress(draft.value(key));
            reduce.setChecked(draft.reduced());
            dock.refresh();
            scrollBars.smoothScrollTo(0, 0);
        }), -1, -2);
        dialog.setContentView(main);
        dock.refresh();
    }

    private final class Level {
        final TextView title;
        final SeekBar bar;
        final String label;
        final int key;
        Level(LinearLayout form, int key) {
            this.key = key;
            label = h.tr(GlassOptions.labels[key]);
            title = text("", 14, ink);
            LinearLayout row = new LinearLayout(h);
            row.setGravity(Gravity.CENTER_VERTICAL);
            row.addView(title, new LinearLayout.LayoutParams(0, -2, 2));
            bar = new SeekBar(dialog.getContext());
            bar.setMax(100);
            bar.setContentDescription(label);
            bar.setProgressTintList(ColorStateList.valueOf(blue));
            bar.setThumbTintList(ColorStateList.valueOf(blue));
            row.addView(bar, new LinearLayout.LayoutParams(0, h.dp(46), 3));
            form.addView(row, -1, -2);
            bar.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
                public void onProgressChanged(SeekBar b, int n, boolean user) {
                    if (!user) return;
                    draft.adjust(key, n);
                    title.setText(label + "   " + n + "%");
                    dock.refresh();
                }
                public void onStartTrackingTouch(SeekBar b) {}
                public void onStopTrackingTouch(SeekBar b) {}
            });
        }
        void sync() {
            boolean active = draft.enabled() && !draft.launcher();
            int n = key == 1 ? draft.intensity() : draft.value(key);
            bar.setEnabled(active);
            bar.setProgress(n);
            title.setAlpha(active ? 1 : .45f);
            title.setText(label + "   " + n + "%");
        }
    }

    void bind(LinearLayout form, boolean settings) {
        Switch enable = toggle(h, dialog, ink, form, "Liquid Glass", draft.enabled());
        TextView style = text("", 15, blue);
        style.setBackgroundResource(android.R.drawable.list_selector_background);
        LinearLayout styleRow = new LinearLayout(h);
        styleRow.setGravity(Gravity.CENTER_VERTICAL);
        styleRow.addView(style, new LinearLayout.LayoutParams(0, -2, 1));
        style.setMinHeight(h.dp(46));
        Button tune = fineAction("Fine tune", null);
        styleRow.addView(tune, new LinearLayout.LayoutParams(0, -2, 1));
        form.addView(styleRow, -1, -2);
        Switch rims = toggle(h, dialog, ink, form, "App icon rims", draft.rims());
        Level intensity = new Level(form, 1);
        Level refraction = settings ? new Level(form, 4) : null;
        Runnable sync = () -> {
            boolean on = draft.enabled();
            style.setText(h.tr(draft.title(draft.style())) + "  ▾");
            style.setContentDescription(h.tr("Style") + "   " + h.tr(draft.title(draft.style())));
            tune.setEnabled(on && !draft.launcher());
            tune.setAlpha(tune.isEnabled() ? 1 : .45f);
            style.setEnabled(on);
            rims.setChecked(draft.rims());
            rims.setEnabled(on);
            style.setAlpha(on ? 1 : .45f);
            rims.setAlpha(on ? 1 : .45f);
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
