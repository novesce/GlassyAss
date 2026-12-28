// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.Dialog;
import android.content.res.ColorStateList;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.RectF;
import android.graphics.Paint;
import android.graphics.Color;
import android.graphics.drawable.ColorDrawable;
import android.graphics.drawable.GradientDrawable;
import android.os.Build;
import android.util.TypedValue;
import android.view.*;
import android.widget.*;

// One staged page at a time. Only Continue changes Home. Replay reads
// existing choices, including a photo that is outside the preset range.
final class Welcome {
    private static final String[] TITLES = {
        "Welcome to GlassyAss", "Choose a wallpaper", "Icon size", "Control Center", "Liquid Glass", "Your Home screen"
    };
    private static final String[] NOTES = {
        "Choose how icons move when you rearrange your Home screen.",
        "Pick a background for GlassyAss. Your system wallpaper stays the same.",
        "Adjust your icons and see how the labels fit.",
        "Get to brightness, volume and music with a swipe.",
        "Preview the dock and choose your glass style.",
        "Choose GlassyAss as your Home app to return here from other apps."
    };
    private static final int BLUE = 0xff3080ea, PAPER = 0xfff2f2f7, INK = 0xff141418, MUTED = 0xff67676d;
    private static final int PREVIOUS = 0, NEXT = 1, PANEL = 2, CONTROLS = 3, NUMBER = 4, RAIL = 5;
    private static final int PAGE = RAIL + TITLES.length, HOME_NOTE = PAGE + 1, ACTION = PAGE + 2,
        SKIP = PAGE + 3, WORDS = PAGE + 4;
    private static final int WALLPAPER = 1, ICON_SIZE = 2, GLASS = 3;
    private static final int CONTENT = 0, HERO = 1, PHONE_W = 2, PHONE_H = 3, POSITION = 4,
        RANGE = 5, BUTTON = 6, INSET = 7, DOCK_HEIGHT = 8;
    private static native void planGuide(int[] out, boolean isHome, int wallpaper, int iconSize);
    private static native void measure(int[] out, int width, int height, float density, int size);
    private final int[] guide = new int[WORDS * TITLES.length], layout = new int[DOCK_HEIGHT+1];
    private final Home h;
    private final Dialog dialog;
    private final ScrollView scroll;
    private final LinearLayout box;
    private int row, palette, percent;
    private Switch option;
    private SeekBar sizeSlider;
    private FrameLayout hero, device;
    private View controls;
    private Sample icons;
    private GlassEditor glass;
    private LinearLayout glassControls;
    private final Bitmap[] papers = new Bitmap[Artwork.STARTER];
    private int state(int field) { return guide[row + field]; }

    static void show(Home h) {
        h.close();
        new Welcome(h, false, 0);
    }

    static void language(Home h) {
        h.close();
        new Welcome(h, true, 0);
    }

    private boolean choosing;
    private final boolean onlyLanguage;
    private Welcome(Home home, boolean onlyLanguage, int start) {
        this.onlyLanguage = onlyLanguage;
        h = home;
        planGuide(guide, new SettingsHub(h).isDefaultHome(), WALLPAPER, ICON_SIZE);
        dialog = new Dialog(h.owner(), android.R.style.Theme_Material_Light_NoActionBar) {
            @Override public void onBackPressed() {
                if (glass != null && glass.back()) return;
                if (choosing) {
                    if (onlyLanguage) { dismiss(); new SettingsHub(h).show(); }
                    else cancel();
                } else if (state(PREVIOUS) >= 0) select(state(PREVIOUS));
                else chooseLanguage();
            }
        };
        h.popup = h.setupDialog = dialog;
        Window w = dialog.getWindow();
        w.setWindowAnimations(0);
        w.setBackgroundDrawable(new ColorDrawable(PAPER));
        w.setStatusBarColor(PAPER);
        w.setNavigationBarColor(PAPER);
        w.getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR |
            View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR);
        scroll = new SpringScroll(dialog.getContext()) {
            private float x, y;
            private boolean canPage;
            private final android.graphics.Rect hit = new android.graphics.Rect();
            private boolean inControl(View v, MotionEvent e) {
                return v != null && v.getGlobalVisibleRect(hit) &&
                    hit.contains((int)e.getRawX(), (int)e.getRawY());
            }
            @Override public boolean dispatchTouchEvent(MotionEvent e) {
                if (e.getActionMasked() == MotionEvent.ACTION_DOWN) {
                    x = e.getX(); y = e.getY();
                    canPage = !inControl(sizeSlider, e) && !inControl(option, e) && !inControl(glassControls, e);
                } else if (e.getPointerCount() > 1) canPage = false;
                else if (canPage && e.getActionMasked() == MotionEvent.ACTION_UP) {
                    float dx = e.getX() - x, dy = e.getY() - y;
                    if (Math.abs(dx) >= h.dp(42) && Math.abs(dx) > Math.abs(dy)) {
                        MotionEvent cancel = MotionEvent.obtain(e);
                        cancel.setAction(MotionEvent.ACTION_CANCEL);
                        super.dispatchTouchEvent(cancel);
                        cancel.recycle();
                        boolean forward = (dx < 0) != (h.language.direction == View.LAYOUT_DIRECTION_RTL);
                        select(state(forward ? NEXT : PREVIOUS));
                        return true;
                    }
                }
                return super.dispatchTouchEvent(e);
            }
            @Override protected void onMeasure(int width, int height) {
                super.onMeasure(width, height);
                if (hero == null) return;
                int room = getMeasuredHeight() - getPaddingTop() - getPaddingBottom()
                    - box.getMeasuredHeight() + hero.getMeasuredHeight();
                measurePage(getMeasuredWidth() - getPaddingLeft() - getPaddingRight(), room);
                if (glass != null) layout[HERO] = layout[DOCK_HEIGHT];
                if (hero.getLayoutParams().height == layout[HERO]) return;
                hero.getLayoutParams().height = layout[HERO];
                if (device != null) {
                    device.getLayoutParams().width = layout[PHONE_W];
                    device.getLayoutParams().height = layout[PHONE_H];
                    device.forceLayout();
                }
                if (controls != null) scaleControls();
                hero.forceLayout();
                box.forceLayout();
                super.onMeasure(width, height);
            }
        };
        scroll.setFillViewport(false);
        scroll.setVerticalScrollBarEnabled(false);
        if (Build.VERSION.SDK_INT >= 30) {
            w.setDecorFitsSystemWindows(false);
            scroll.setOnApplyWindowInsetsListener((v, in) -> {
                android.graphics.Insets bars = in.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
                v.setPadding(bars.left, bars.top, bars.right, bars.bottom);
                return in;
            });
        }
        box = h.column();
        box.setGravity(Gravity.CENTER_HORIZONTAL);
        box.setPadding(0, h.dp(14), 0, h.dp(16));
        scroll.addView(box, -1, -2);
        dialog.setOnDismissListener(d -> {
            if (h.popup == dialog) h.popup = null;
            if (h.setupDialog == dialog) h.setupDialog = null;
        });
        dialog.show();
        w.setLayout(-1, -1);
        h.prefs.edit().putBoolean("guide_seen", true).apply();
        if (start == 0) chooseLanguage();
        else { dialog.setContentView(scroll); select(start); }
    }

    private void chooseLanguage() {
        choosing = true;
        hero = device = null;
        LinearLayout main = h.column();
        main.setGravity(Gravity.CENTER_HORIZONTAL);
        main.setLayoutDirection(h.language.direction);
        GlassEditor.insets(main);
        measurePage(h.surface.getWidth() - h.surface.left - h.surface.right, 0);
        TextView title = text("Choose language", 24, INK);
        title.setTypeface(h.art.bold);
        title.setPadding(0, h.dp(18), 0, h.dp(6));
        main.addView(title, layout[CONTENT], -2);
        TextView note = text("You can change this later in Settings.", 16, MUTED);
        note.setPadding(0, 0, 0, h.dp(16));
        main.addView(note, layout[CONTENT], -2);
        LinearLayout list = h.column();
        list.setBackground(h.rounded(Color.WHITE, 18));
        ScrollView choices = new SpringScroll(dialog.getContext());
        choices.addView(list, -1, -2);
        main.addView(choices, new LinearLayout.LayoutParams(layout[CONTENT], 0, 1));
        Button go = new Button(dialog.getContext());
        go.setAllCaps(false);
        go.setTextColor(Color.WHITE);
        go.setTypeface(h.art.bold);
        go.setTextSize(16);
        go.setBackground(h.rounded(BLUE, 24));
        LinearLayout.LayoutParams slot = new LinearLayout.LayoutParams(layout[CONTENT], -2);
        slot.setMargins(0, h.dp(12), 0, h.dp(14));
        go.setMinHeight(layout[BUTTON]);
        main.addView(go, slot);
        Language[] staged = {h.language};
        for (int i = 0;; ++i) {
            String tag = Language.tag(i);
            if (tag == null) break;
            final int id = i;
            java.util.Locale l = java.util.Locale.forLanguageTag(tag);
            RadioButton row = new RadioButton(dialog.getContext());
            String name = l.getDisplayLanguage(l);
            if (tag.equals("id-ID")) name = "Bahasa Indonesia";
            if (tag.equals("fil-PH")) name = "Filipino / Tagalog";
            row.setText(name.substring(0,1).toUpperCase(l) + name.substring(1));
            row.setTextLocale(l);
            row.setTextSize(17);
            row.setTextColor(INK);
            row.setMinHeight(h.dp(51));
            row.setPaddingRelative(h.dp(8), 0, h.dp(12), 0);
            row.setButtonTintList(ColorStateList.valueOf(BLUE));
            row.setBackgroundResource(android.R.drawable.list_selector_background);
            row.setChecked(i == h.language.selected);
            row.setOnClickListener(v -> {
                ((RadioButton)list.getChildAt(staged[0].selected)).setChecked(false);
                row.setChecked(true);
                staged[0] = new Language(h, id);
                title.setText(staged[0].text("Choose language"));
                note.setText(staged[0].text("You can change this later in Settings."));
                go.setText(staged[0].text(onlyLanguage ? "Save" : "Continue"));
                main.setLayoutDirection(staged[0].direction);
                title.setTextDirection(textDirection(staged[0]));
                note.setTextDirection(textDirection(staged[0]));
            });
            list.addView(row, -1, -2);
        }
        list.setPadding(h.dp(12), h.dp(4), h.dp(12), h.dp(4));
        go.setText(h.tr(onlyLanguage ? "Save" : "Continue"));
        go.setOnClickListener(v -> {
            staged[0].save(h);
            if (onlyLanguage) {
                dialog.dismiss();
                new SettingsHub(h).show();
            } else {
                choosing = false;
                scroll.setLayoutDirection(h.language.direction);
                dialog.setContentView(scroll);
                select(0);
            }
        });
        dialog.setContentView(main);
        choices.post(() -> choices.scrollTo(0, list.getChildAt(h.language.selected).getTop() - h.dp(48)));
    }

    // A Latin brand at the start of a sentence must not reverse the
    // reading order of Urdu or Persian instructions.
    private static int textDirection(Language language) {
        return language.direction == View.LAYOUT_DIRECTION_RTL ? View.TEXT_DIRECTION_RTL : View.TEXT_DIRECTION_LTR;
    }
    private TextView text(String value, int size, int color) {
        TextView t = h.title(h.tr(value), size);
        t.setTextDirection(textDirection(h.language));
        t.setTextColor(color);
        t.setGravity(Gravity.CENTER);
        return t;
    }
    private void add(View v, int height, int gap) {
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(layout[CONTENT], height);
        lp.topMargin = h.dp(gap);
        box.addView(v, lp);
    }
    private void button(String name, boolean primary, Runnable click) {
        Button b = new Button(dialog.getContext());
        b.setAllCaps(false);
        b.setText(h.tr(name));
        b.setTextSize(16);
        b.setTypeface(h.art.bold);
        b.setTextColor(primary ? Color.WHITE : INK);
        b.setMinHeight(layout[BUTTON]);
        b.setBackground(new android.graphics.drawable.RippleDrawable(ColorStateList.valueOf(0x30000000),
            h.rounded(primary ? BLUE : 0xffe4e4ea, 24), null));
        b.setOnClickListener(v -> click.run());
        add(b, -2, 10);
    }
    private LinearLayout card() {
        LinearLayout card = h.column();
        card.setBackground(h.rounded(Color.WHITE, 18));
        card.setPadding(layout[INSET], h.dp(8), layout[INSET], h.dp(8));
        add(card, -2, 14);
        return card;
    }
    private void toggle(LinearLayout card, String title, String key, boolean initial) {
        option = GlassEditor.toggle(h, dialog, INK, card, title, h.prefs.getBoolean(key, initial));
    }
    private void measurePage(int width, int room) {
        measure(layout, width, room, h.density, h.percent);
    }

    // No new decodes, snapshots, or writes to the live arrangement.
    private final class Sample extends View {
        final float[] cells = new float[SettingsPreview.TILE_WORDS];
        final Paint paint = new Paint(Paint.FILTER_BITMAP_FLAG);
        final RectF rect = new RectF();
        int end;
        Sample() { super(h); }
        void refresh() {
            boolean gaps = state(PAGE) == 0 && !option.isChecked();
            end = SettingsPreview.layoutTiles(cells, getWidth(), getHeight(), 4, gaps ? -2 : -1);
            invalidate();
        }
        @Override protected void onSizeChanged(int w, int height, int oldW, int oldH) { refresh(); }
        @Override protected void onDraw(Canvas canvas) {
            int index = 0;
            for (int i = 0; i < h.apps.size() && index < end; ++i) {
                Home.Item app = h.apps.get(i);
                Bitmap image = app.image;
                if (image == null || image.isRecycled() || !h.visible(app)) continue;
                rect.set(cells[index], cells[index+1], cells[index+2], cells[index+3]);
                canvas.drawBitmap(image, null, rect, paint);
                index += 5;
            }
        }
    }
    private void scaleControls() {
        float scale = Math.min((float)layout[CONTENT] / h.surface.getWidth(),
            (float)layout[HERO] / h.surface.getHeight());
        controls.setScaleX(scale);
        controls.setScaleY(scale);
    }
    private FrameLayout illustration() {
        FrameLayout pad = new FrameLayout(h);
        pad.setBackground(h.rounded(0xffe4e4eb, 24));
        pad.setClipToOutline(true);
        add(pad, layout[HERO], 18);
        hero = pad;
        return pad;
    }
    private ImageView phone() {
        FrameLayout frame = new FrameLayout(h) {
            final android.graphics.Path clip = new android.graphics.Path();
            @Override protected void onSizeChanged(int w, int height, int oldW, int oldH) {
                clip.rewind();
                clip.addRoundRect(0, 0, w, height, h.dp(15), h.dp(15), android.graphics.Path.Direction.CW);
            }
            @Override protected void dispatchDraw(Canvas canvas) {
                int saved = canvas.save();
                canvas.clipPath(clip);
                super.dispatchDraw(canvas);
                canvas.restoreToCount(saved);
            }
        };
        device = frame;
        frame.setBackground(h.rounded(0xff1b1b20, 15));
        frame.setClipToOutline(true);
        illustration().addView(frame, new FrameLayout.LayoutParams(layout[PHONE_W], layout[PHONE_H], Gravity.CENTER));
        int stroke = h.dp(3);
        frame.setPadding(stroke, stroke, stroke, stroke);
        ImageView wall = new ImageView(h) {
            @Override protected void onDraw(Canvas canvas) {
                // While the worker bakes a preset Android can wrap a null bitmap.
                if (getDrawable() instanceof android.graphics.drawable.BitmapDrawable) {
                    Bitmap current = ((android.graphics.drawable.BitmapDrawable)getDrawable()).getBitmap();
                    if (current == null || current.isRecycled()) return;
                }
                super.onDraw(canvas);
            }
        };
        wall.setScaleType(ImageView.ScaleType.CENTER_CROP);
        frame.addView(wall, -1, -1);
        icons = new Sample();
        frame.addView(icons, -1, -1);
        return wall;
    }

    private void wallpaper() {
        ImageView wall = phone();
        LinearLayout strip = new LinearLayout(h);
        strip.setGravity(Gravity.CENTER);
        add(strip, h.dp(76), 14);
        String[] names = {"Tide", "Dusk", "Jade", "Iris", "Night"};
        for (int i = 0; i < papers.length; i++) {
            final int id = i;
            ImageView thumb = new ImageView(h);
            thumb.setClipToOutline(true);
            thumb.setScaleType(ImageView.ScaleType.CENTER_CROP);
            thumb.setContentDescription(names[i]);
            int p = h.dp(4);
            thumb.setPadding(p,p,p,p);
            thumb.setCropToPadding(true);
            LinearLayout.LayoutParams slot = new LinearLayout.LayoutParams(0, -1, 1);
            slot.setMargins(p,0,p,0);
            strip.addView(thumb, slot);
            thumb.setOnClickListener(v -> {
                palette = id;
                if (papers[id] != null) wall.setImageBitmap(papers[id]);
                highlight(strip);
            });
            if (papers[id] != null) thumb.setImageBitmap(papers[id]);
            else h.icons.execute(() -> {
                if (Thread.currentThread().isInterrupted()) return;
                Bitmap preview = Bitmap.createBitmap(144, 288, Bitmap.Config.ARGB_8888);
                Home.bake(preview, null, 1, null, id, null);
                h.ui.post(() -> {
                    if (!dialog.isShowing()) return;
                    papers[id] = preview;
                    thumb.setImageBitmap(preview);
                    if (id == palette) wall.setImageBitmap(preview);
                });
            });
        }
        highlight(strip);
        Bitmap ready = palette >= 0 && palette < papers.length ? papers[palette] : null;
        wall.setImageBitmap(ready != null ? ready : h.surface.wallpaper);
    }
    private void highlight(LinearLayout strip) {
        for (int i = 0; i < strip.getChildCount(); i++) {
            View v = strip.getChildAt(i);
            v.setSelected(palette == i);
            GradientDrawable rim = h.rounded(0xffe4e4eb, 12);
            if (v.isSelected()) rim.setStroke(h.dp(3), BLUE);
            v.setBackground(rim);
        }
    }
    private void size() {
        LinearLayout preview = h.column();
        preview.setGravity(Gravity.CENTER);
        illustration().addView(preview, -1, -1);
        Home.Tile tile = h.new Tile();
        for (Home.Item app : h.apps) if (h.visible(app)) {
            if (tile.item == null || app.style.equals("message_icon")) tile.item = app;
            if (app.style.equals("message_icon")) break;
        }
        preview.addView(tile);
        TextView name = text("", 13, INK);
        if (tile.item != null) name.setText(tile.item.name);
        name.setVisibility(h.labels ? View.VISIBLE : View.GONE);
        preview.addView(name);
        LinearLayout controls = card();
        toggle(controls, "Flexible Text Size", "flexible", true);
        TextView value = text("", 16, INK);
        controls.addView(value, -1, h.dp(28));
        SeekBar slider = sizeSlider = new SeekBar(dialog.getContext());
        slider.setMax(layout[RANGE]);
        slider.setProgress(layout[POSITION]);
        slider.setContentDescription(h.tr("Icon size"));
        slider.setProgressTintList(ColorStateList.valueOf(BLUE));
        slider.setThumbTintList(ColorStateList.valueOf(BLUE));
        controls.addView(slider, -1, h.dp(46));
        int[] metrics = new int[9], sizes = new int[4];
        SettingsHub.measureLayout(h, metrics);
        Runnable update = () -> {
            SettingsPreview.sizeChange(sizes, metrics[SettingsHub.SHORT_EDGE], metrics[SettingsHub.PITCH],
                h.density, metrics[SettingsHub.COMPACT] != 0, slider.getProgress(),
                h.look.v[Look.FONT], !option.isChecked(), !h.labels, h.percent, h.look.v[Look.FONT],
                false, false, true, false);
            tile.getLayoutParams().width = tile.getLayoutParams().height = sizes[0];
            tile.requestLayout();
            name.setTextSize(TypedValue.COMPLEX_UNIT_PX, Float.intBitsToFloat(sizes[1]));
            percent = sizes[2];
            value.setText(percent + "%");
        };
        option.setOnCheckedChangeListener((v, checked) -> update.run());
        slider.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            public void onProgressChanged(SeekBar b, int n, boolean user) { update.run(); }
            public void onStartTrackingTouch(SeekBar b) {}
            public void onStopTrackingTouch(SeekBar b) {}
        });
        update.run();
    }

    private void glassStep() {
        glass = new GlassEditor(h, dialog, scroll, layout[CONTENT], false);
        FrameLayout stage = illustration();
        stage.setBackground(null);
        stage.addView(glass.preview(), -1, -1);
        glassControls = card();
        glass.bind(glassControls, false);
    }

    private void advance() {
        boolean changed = false;
        if (state(PANEL) == WALLPAPER && h.palette != palette) {
            h.palette = palette;
            h.prefs.edit().putInt("palette", palette).apply();
            changed = true;
        } else if (state(PANEL) == ICON_SIZE) {
            boolean flexible = option.isChecked();
            changed = h.percent != percent || flexible != h.prefs.getBoolean("flexible", true);
            h.percent = percent;
            h.prefs.edit().putInt("size", percent).putBoolean("flexible", flexible).apply();
        } else if (state(PANEL) == GLASS) {
            glass.apply();
        } else if (state(PAGE) == 0) {
            h.prefs.edit().putBoolean("arrange", option.isChecked()).apply();
        }
        if (changed && h.ptr != 0) h.surface.layoutScene(true);
        if (state(NEXT) >= 0) select(state(NEXT));
        else dialog.dismiss();
    }

    private void select(int offset) {
        if (offset < 0 || offset >= guide.length) return;
        row = offset;
        box.setLayoutDirection(h.language.direction);
        palette = h.palette;
        percent = h.percent;
        measurePage(h.surface.getWidth() - h.surface.left - h.surface.right, 0);
        hero = device = null;
        controls = null;
        icons = null;
        glass = null;
        glassControls = null;
        sizeSlider = null;
        option = null;
        box.removeAllViews();
        LinearLayout rail = new LinearLayout(h);
        rail.setGravity(Gravity.CENTER);
        for (int i = 0; i < TITLES.length; i++) {
            View dot = new View(h);
            dot.setBackground(h.rounded(state(RAIL + i), 4));
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(h.dp(7), h.dp(7));
            lp.setMargins(h.dp(4),0,h.dp(4),0);
            rail.addView(dot, lp);
        }
        add(rail, h.dp(12), 0);
        int page = state(PAGE);
        boolean setup = state(CONTROLS) == View.VISIBLE, home = state(HOME_NOTE) != 0;
        TextView title = text(TITLES[page], 24, INK);
        title.setTypeface(h.art.bold);
        title.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);
        if (Build.VERSION.SDK_INT >= 28) title.setAccessibilityHeading(true);
        title.setContentDescription(title.getText() + ", " + state(NUMBER) + " / " + TITLES.length);
        add(title, -2, 14);
        String note = home ? "GlassyAss is already your Home app." : NOTES[page];
        if (state(PANEL) == GLASS && h.lite()) note = "These settings apply in Full rendering mode.";
        add(text(note, 16, MUTED), -2, 8);
        if (page == 0) {
            phone().setImageBitmap(h.surface.wallpaper);
            LinearLayout form = card();
            toggle(form, "Auto Arrange Home Screen", "arrange", false);
            option.setOnCheckedChangeListener((v, checked) -> icons.refresh());
        } else if (state(PANEL) == WALLPAPER) wallpaper();
        else if (state(PANEL) == ICON_SIZE) size();
        else if (state(PANEL) == GLASS) glassStep();
        else if (setup) {
            controls = new ControlPanel(h).preview();
            illustration().addView(controls, new FrameLayout.LayoutParams(
                h.surface.getWidth(), h.surface.getHeight(), Gravity.CENTER));
            scaleControls();
            card().addView(text(ControlPosition.enabled(h) && h.language.selected == 0 ? ControlPosition.hint(h)
                : "Set up the edge gesture and choose which controls to enable.", 15, INK));
        } else {
            phone().setImageBitmap(h.surface.wallpaper);
            LinearLayout form = card();
            form.addView(text(home ? "Swipe left past your last page for App Library."
                : "1. Open the Home app chooser.", 15, INK), -1, -2);
            form.addView(new Space(h), 0, h.dp(12));
            form.addView(text(home ? "Swipe down on Home to search."
                : "2. Choose GlassyAss and confirm.", 15, INK), -1, -2);
        }
        box.addView(new Space(h), 0, h.dp(6));
        if (state(ACTION) == View.VISIBLE) {
            button(setup ? "Set up Control Center" : "Set as default", true, () -> {
                dialog.dismiss();
                if (setup) {
                    int next = state(NEXT);
                    ControlSettings.setup(h, () -> {
                        h.close();
                        new Welcome(h, false, next);
                    });
                }
                else h.chooseDefault();
            });
        }
        if (state(SKIP) == View.INVISIBLE) {
            button(home ? "Done" : "Not now", home, dialog::dismiss);
        } else {
            button(state(PANEL) == WALLPAPER ? "Set Wallpaper" : "Continue", !setup, this::advance);
            if (!setup) button(page == 0 ? "Skip setup" : "Skip", false, () -> {
                if (page == 0) dialog.dismiss();
                else select(state(NEXT));
            });
        }
        scroll.post(() -> scroll.scrollTo(0, 0));
    }
}
