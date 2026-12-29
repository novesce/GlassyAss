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
    // preview_welcome.h. These immutable bindings survive every remeasure.
    private static final int BLUE = 0, PAPER = 1, INK = 2, MUTED = 3, LANGUAGE_TITLE = 4,
        LANGUAGE_NOTE = 5, LANGUAGE_ROW = 6, LANGUAGE_BUTTON = 7, TITLE_TOP = 8, TITLE_BOTTOM = 9,
        NOTE_BOTTOM = 10, LIST_RADIUS = 11, GO_RADIUS = 12, GO_TOP = 13, GO_BOTTOM = 14,
        ROW_HEIGHT = 15, ROW_START = 16, ROW_END = 17, LIST_X = 18, LIST_Y = 19, SCROLL_LIFT = 20,
        BAKE_WIDTH = 21, BAKE_HEIGHT = 22, NOTES = 23, BUTTONS = 24, PAPERS = 25, LANGUAGES = 26,
        LANGUAGE_ACTION = 27, BODY_BASE = 28, HANDLERS = 4, BODY_WORDS = HANDLERS + 9;
    private static final int PHONE = 0, WALLPAPERS = 1, SIZE = 2, CONTROLS = 3, GLASS = 4;
    private static final int ARRANGE = 1, EDGE_HINT = 2, TIPS = 3;
    private static final int ADVANCE = 1, SAVE_ARRANGE = 2, SAVE_WALLPAPER = 3, SAVE_SIZE = 4,
        SAVE_GLASS = 5, CLOSE = 6, SETUP = 7, DEFAULT = 8;
    private final int[] plan = new int[BODY_BASE + 7 * BODY_WORDS];
    private final String[] copy;
    private int body;
    private static native String initialize(int[] guide, int[] plan, boolean home, boolean onlyLanguage, float density);
    private static final int PREVIOUS = 0, NEXT = 1, NUMBER = 4, RAIL = 5;
    private static final int PAGE = RAIL + TITLES.length, WORDS = PAGE + 4;
    // setting_guide_slot. Remeasurement rewrites only the first nine words.
    private static final int CONTENT = 0, HERO = 1, PHONE_W = 2, PHONE_H = 3, POSITION = 4,
        RANGE = 5, BUTTON = 6, INSET = 7, BODY = 9, NOTE = 10, LABEL_VISIBILITY = 11,
        TOP = 12, BOTTOM = 13, DOT_SIZE = 14, DOT_MARGIN = 15, DOT_RADIUS = 16, RAIL_HEIGHT = 17,
        TITLE_SP = 18, TITLE_GAP = 19, NOTE_SP = 20, NOTE_GAP = 21, HERO_GAP = 22,
        HERO_RADIUS = 23, HERO_FILL = 24, PHONE_RADIUS = 25, PHONE_FILL = 26, PHONE_STROKE = 27,
        CARD_GAP = 28, CARD_PADDING = 29, CARD_RADIUS = 30, HINT_SP = 31, HINT_GAP = 32,
        STRIP_HEIGHT = 33, THUMB_INSET = 34, THUMB_RADIUS = 35, THUMB_STROKE = 36,
        LABEL_SP = 37, VALUE_SP = 38, VALUE_HEIGHT = 39, SLIDER_HEIGHT = 40, FOOTER_GAP = 41,
        BUTTON_GAP = 42, BUTTON_RADIUS = 43, BUTTON_SP = 44, RIPPLE = 45,
        FIRST_BUTTON = 46, SECOND_BUTTON = FIRST_BUTTON + 3;
    private static final int PASS_THROUGH = -2;
    private static native int swipeTarget(float x, float y, float upX, float upY, float density,
        boolean rtl, int previous, int next);
    private static native float measurePreview(int[] out, int width, int height, int boxHeight,
        int heroHeight, int surfaceWidth, int surfaceHeight, float density, int size, boolean glass);
    private static native float planSlide(int[] out, int[] guide, int offset, int width,
        int surfaceWidth, int surfaceHeight, float density, int size, boolean lite, boolean labels);
    // The shared guide-only JNI entry point also supports older row widths.
    private static native void planGuide(int[] out, boolean isHome, int wallpaper, int iconSize);
    private static native void measure(int[] out, int width, int height, float density, int size);
    private final int[] guide = new int[WORDS * TITLES.length], layout = new int[SECOND_BUTTON + 3];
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
        copy = initialize(guide, plan, new SettingsHub(h).isDefaultHome(), onlyLanguage, h.density).split("\n", -1);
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
        w.setBackgroundDrawable(new ColorDrawable(plan[PAPER]));
        w.setStatusBarColor(plan[PAPER]);
        w.setNavigationBarColor(plan[PAPER]);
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
                    int target = swipeTarget(x, y, e.getX(), e.getY(), h.density,
                        h.language.direction == View.LAYOUT_DIRECTION_RTL, state(PREVIOUS), state(NEXT));
                    if (target != PASS_THROUGH) {
                        MotionEvent cancel = MotionEvent.obtain(e);
                        cancel.setAction(MotionEvent.ACTION_CANCEL);
                        super.dispatchTouchEvent(cancel);
                        cancel.recycle();
                        select(target);
                        return true;
                    }
                }
                return super.dispatchTouchEvent(e);
            }
            @Override protected void onMeasure(int width, int height) {
                super.onMeasure(width, height);
                if (hero == null) return;
                float controlScale = measurePreview(layout, getMeasuredWidth() - getPaddingLeft() - getPaddingRight(),
                    getMeasuredHeight() - getPaddingTop() - getPaddingBottom(), box.getMeasuredHeight(),
                    hero.getMeasuredHeight(), h.surface.getWidth(), h.surface.getHeight(), h.density,
                    h.percent, glass != null);
                if (hero.getLayoutParams().height == layout[HERO]) return;
                hero.getLayoutParams().height = layout[HERO];
                if (device != null) {
                    device.getLayoutParams().width = layout[PHONE_W];
                    device.getLayoutParams().height = layout[PHONE_H];
                    device.forceLayout();
                }
                if (controls != null) scaleControls(controlScale);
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
        measure(layout, h.surface.getWidth() - h.surface.left - h.surface.right, 0, h.density, h.percent);
        String submit = copy[plan[LANGUAGE_ACTION]];
        TextView title = text(copy[0], plan[LANGUAGE_TITLE], plan[INK]);
        title.setTypeface(h.art.bold);
        title.setPadding(0, plan[TITLE_TOP], 0, plan[TITLE_BOTTOM]);
        main.addView(title, layout[CONTENT], -2);
        TextView note = text(copy[1], plan[LANGUAGE_NOTE], plan[MUTED]);
        note.setPadding(0, 0, 0, plan[NOTE_BOTTOM]);
        main.addView(note, layout[CONTENT], -2);
        LinearLayout list = h.column();
        list.setBackground(rounded(Color.WHITE, plan[LIST_RADIUS]));
        ScrollView choices = new SpringScroll(dialog.getContext());
        choices.addView(list, -1, -2);
        main.addView(choices, new LinearLayout.LayoutParams(layout[CONTENT], 0, 1));
        Button go = button(submit, plan[LANGUAGE_BUTTON], Color.WHITE);
        go.setBackground(rounded(plan[BLUE], plan[GO_RADIUS]));
        LinearLayout.LayoutParams slot = new LinearLayout.LayoutParams(layout[CONTENT], -2);
        slot.setMargins(0, plan[GO_TOP], 0, plan[GO_BOTTOM]);
        main.addView(go, slot);
        Language[] staged = {h.language};
        View.OnClickListener selectLanguage = v -> {
            ((RadioButton)list.getChildAt(staged[0].selected)).setChecked(false);
            ((RadioButton)v).setChecked(true);
            Language language = staged[0] = new Language(h, list.indexOfChild(v));
            title.setText(language.text(copy[0]));
            note.setText(language.text(copy[1]));
            go.setText(language.text(submit));
            main.setLayoutDirection(language.direction);
            title.setTextDirection(textDirection(language));
            note.setTextDirection(textDirection(language));
        };
        ColorStateList tint = ColorStateList.valueOf(plan[BLUE]);
        for (int i = plan[LANGUAGES]; i + 1 < copy.length; i += 2) {
            java.util.Locale l = java.util.Locale.forLanguageTag(copy[i]);
            RadioButton row = new RadioButton(dialog.getContext());
            String name = copy[i+1].isEmpty() ? l.getDisplayLanguage(l) : copy[i+1];
            row.setText(name.substring(0,1).toUpperCase(l) + name.substring(1));
            row.setTextLocale(l);
            row.setTextSize(plan[LANGUAGE_ROW]);
            row.setTextColor(plan[INK]);
            row.setMinHeight(plan[ROW_HEIGHT]);
            row.setPaddingRelative(plan[ROW_START], 0, plan[ROW_END], 0);
            row.setButtonTintList(tint);
            row.setBackgroundResource(android.R.drawable.list_selector_background);
            row.setChecked(list.getChildCount() == h.language.selected);
            row.setOnClickListener(selectLanguage);
            list.addView(row, -1, -2);
        }
        list.setPadding(plan[LIST_X], plan[LIST_Y], plan[LIST_X], plan[LIST_Y]);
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
        choices.post(() -> choices.scrollTo(0, list.getChildAt(h.language.selected).getTop() - plan[SCROLL_LIFT]));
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
        lp.topMargin = gap;
        box.addView(v, lp);
    }
    private static GradientDrawable rounded(int color, int radiusPx) {
        GradientDrawable shape = new GradientDrawable();
        shape.setColor(color);
        shape.setCornerRadius(radiusPx);
        return shape;
    }
    private Button button(String name, int size, int ink) {
        Button b = new Button(dialog.getContext());
        b.setAllCaps(false);
        b.setText(h.tr(name));
        b.setTextSize(size);
        b.setTypeface(h.art.bold);
        b.setTextColor(ink);
        b.setMinHeight(layout[BUTTON]);
        return b;
    }
    private void button(int slot) {
        int label = layout[slot];
        if (label == 0) return;
        Button b = button(copy[plan[BUTTONS] + label], layout[BUTTON_SP], layout[slot + 1]);
        b.setBackground(new android.graphics.drawable.RippleDrawable(ColorStateList.valueOf(layout[RIPPLE]),
            rounded(layout[slot + 2], layout[BUTTON_RADIUS]), null));
        b.setOnClickListener(v -> perform(plan[body + HANDLERS + label]));
        add(b, -2, layout[BUTTON_GAP]);
    }
    private LinearLayout card() {
        LinearLayout card = h.column();
        card.setBackground(rounded(Color.WHITE, layout[CARD_RADIUS]));
        card.setPadding(layout[INSET], layout[CARD_PADDING], layout[INSET], layout[CARD_PADDING]);
        add(card, -2, layout[CARD_GAP]);
        return card;
    }
    private void toggle(LinearLayout card, String title, String key, boolean initial) {
        option = GlassEditor.toggle(h, dialog, plan[INK], card, title, h.prefs.getBoolean(key, initial));
    }

    // No new decodes, snapshots, or writes to the live arrangement.
    private final class Sample extends View {
        final float[] cells = new float[SettingsPreview.TILE_WORDS];
        final Paint paint = new Paint(Paint.FILTER_BITMAP_FLAG);
        final RectF rect = new RectF();
        int end;
        Sample() { super(h); }
        void refresh() {
            boolean gaps = plan[body+1] == ARRANGE && !option.isChecked();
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
    private void scaleControls(float controlScale) {
        controls.setScaleX(controlScale);
        controls.setScaleY(controlScale);
    }
    private FrameLayout illustration() {
        FrameLayout pad = new FrameLayout(h);
        pad.setBackground(rounded(layout[HERO_FILL], layout[HERO_RADIUS]));
        pad.setClipToOutline(true);
        add(pad, layout[HERO], layout[HERO_GAP]);
        hero = pad;
        return pad;
    }
    private ImageView phone() {
        int radius = layout[PHONE_RADIUS];
        FrameLayout frame = new FrameLayout(h) {
            final android.graphics.Path clip = new android.graphics.Path();
            @Override protected void onSizeChanged(int w, int height, int oldW, int oldH) {
                clip.rewind();
                clip.addRoundRect(0, 0, w, height, radius, radius, android.graphics.Path.Direction.CW);
            }
            @Override protected void dispatchDraw(Canvas canvas) {
                int saved = canvas.save();
                canvas.clipPath(clip);
                super.dispatchDraw(canvas);
                canvas.restoreToCount(saved);
            }
        };
        device = frame;
        frame.setBackground(rounded(layout[PHONE_FILL], radius));
        frame.setClipToOutline(true);
        illustration().addView(frame, new FrameLayout.LayoutParams(layout[PHONE_W], layout[PHONE_H], Gravity.CENTER));
        int stroke = layout[PHONE_STROKE];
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
        add(strip, layout[STRIP_HEIGHT], layout[CARD_GAP]);
        for (int i = 0; i < papers.length; i++) {
            final int id = i;
            ImageView thumb = new ImageView(h);
            thumb.setClipToOutline(true);
            thumb.setScaleType(ImageView.ScaleType.CENTER_CROP);
            thumb.setContentDescription(copy[plan[PAPERS] + i]);
            int p = layout[THUMB_INSET];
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
                Bitmap preview = Bitmap.createBitmap(plan[BAKE_WIDTH], plan[BAKE_HEIGHT], Bitmap.Config.ARGB_8888);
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
            GradientDrawable rim = rounded(layout[HERO_FILL], layout[THUMB_RADIUS]);
            if (v.isSelected()) rim.setStroke(layout[THUMB_STROKE], plan[BLUE]);
            v.setBackground(rim);
        }
    }
    private static native void planSizes(int[] out, int edge, int pitch, float density, boolean compact,
        int font, boolean labels);

    private void size(String toggleLabel) {
        LinearLayout preview = h.column();
        preview.setGravity(Gravity.CENTER);
        illustration().addView(preview, -1, -1);
        Home.Tile tile = h.new Tile();
        for (Home.Item app : h.apps) if (h.visible(app)) {
            if (tile.item == null || app.style.equals("message_icon")) tile.item = app;
            if (app.style.equals("message_icon")) break;
        }
        preview.addView(tile);
        TextView name = text("", layout[LABEL_SP], plan[INK]);
        if (tile.item != null) name.setText(tile.item.name);
        name.setVisibility(layout[LABEL_VISIBILITY]);
        preview.addView(name);
        LinearLayout controls = card();
        toggle(controls, toggleLabel, "flexible", true);
        TextView value = text("", layout[VALUE_SP], plan[INK]);
        controls.addView(value, -1, layout[VALUE_HEIGHT]);
        SeekBar slider = sizeSlider = new SeekBar(dialog.getContext());
        slider.setMax(layout[RANGE]);
        slider.setProgress(layout[POSITION]);
        slider.setContentDescription(h.tr(TITLES[state(PAGE)]));
        ColorStateList tint = ColorStateList.valueOf(plan[BLUE]);
        slider.setProgressTintList(tint);
        slider.setThumbTintList(tint);
        controls.addView(slider, -1, layout[SLIDER_HEIGHT]);
        int[] metrics = new int[10], sizes = new int[2 + 4 * (layout[RANGE] + 1)];
        SettingsHub.measureLayout(h, metrics);
        Runnable update = () -> {
            int font = h.look.v[Look.FONT];
            if (sizes[0] != font || sizes[1] != (h.labels ? 1 : -1))
                planSizes(sizes, metrics[SettingsHub.SHORT_EDGE], metrics[SettingsHub.PITCH], h.density,
                    metrics[SettingsHub.COMPACT] != 0, font, h.labels);
            int at = 2 + 4 * slider.getProgress();
            percent = sizes[at];
            tile.getLayoutParams().width = tile.getLayoutParams().height = sizes[at+1];
            tile.requestLayout();
            name.setTextSize(TypedValue.COMPLEX_UNIT_PX, Float.intBitsToFloat(sizes[at + (option.isChecked() ? 2 : 3)]));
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

    private void perform(int action) {
        int next = state(NEXT);
        boolean changed = false;
        switch (action) {
        case CLOSE: dialog.dismiss(); return;
        case DEFAULT:
            dialog.dismiss();
            h.chooseDefault();
            return;
        case SETUP:
            dialog.dismiss();
            ControlSettings.setup(h, () -> {
                h.close();
                new Welcome(h, false, next);
            });
            return;
        case SAVE_WALLPAPER:
            if (h.palette != palette) {
                h.palette = palette;
                h.prefs.edit().putInt("palette", palette).apply();
                changed = true;
            }
            break;
        case SAVE_SIZE:
            boolean flexible = option.isChecked();
            changed = h.percent != percent || flexible != h.prefs.getBoolean("flexible", true);
            h.percent = percent;
            h.prefs.edit().putInt("size", percent).putBoolean("flexible", flexible).apply();
            break;
        case SAVE_GLASS: glass.apply(); break;
        case SAVE_ARRANGE: h.prefs.edit().putBoolean("arrange", option.isChecked()).apply(); break;
        case ADVANCE: break;
        }
        if (changed && h.ptr != 0) h.surface.layoutScene(true);
        if (next >= 0) select(next);
        else dialog.dismiss();
    }

    private void select(int offset) {
        if (offset < 0 || offset >= guide.length) return;
        row = offset;
        box.setLayoutDirection(h.language.direction);
        palette = h.palette;
        percent = h.percent;
        float controlScale = planSlide(layout, guide, row, h.surface.getWidth() - h.surface.left - h.surface.right,
            h.surface.getWidth(), h.surface.getHeight(), h.density, h.percent, h.lite(), h.labels);
        box.setPadding(0, layout[TOP], 0, layout[BOTTOM]);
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
            dot.setBackground(rounded(state(RAIL + i), layout[DOT_RADIUS]));
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(layout[DOT_SIZE], layout[DOT_SIZE]);
            lp.setMargins(layout[DOT_MARGIN], 0, layout[DOT_MARGIN], 0);
            rail.addView(dot, lp);
        }
        add(rail, layout[RAIL_HEIGHT], 0);
        int page = state(PAGE);
        TextView title = text(TITLES[page], layout[TITLE_SP], plan[INK]);
        title.setTypeface(h.art.bold);
        title.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);
        if (Build.VERSION.SDK_INT >= 28) title.setAccessibilityHeading(true);
        title.setContentDescription(title.getText() + ", " + state(NUMBER) + " / " + TITLES.length);
        add(title, -2, layout[TITLE_GAP]);
        add(text(copy[plan[NOTES] + layout[NOTE]], layout[NOTE_SP], plan[MUTED]), -2, layout[NOTE_GAP]);
        body = BODY_BASE + layout[BODY] * BODY_WORDS;
        String hint = copy[plan[body+2]];
        switch (plan[body]) {
        case PHONE: phone().setImageBitmap(h.surface.wallpaper); break;
        case WALLPAPERS: wallpaper(); break;
        case SIZE: size(hint); break;
        case GLASS: glassStep(); break;
        case CONTROLS:
            controls = new ControlPanel(h).preview();
            illustration().addView(controls, new FrameLayout.LayoutParams(
                h.surface.getWidth(), h.surface.getHeight(), Gravity.CENTER));
            scaleControls(controlScale);
            break;
        }
        switch (plan[body+1]) {
        case ARRANGE:
            toggle(card(), hint, "arrange", false);
            option.setOnCheckedChangeListener((v, checked) -> icons.refresh());
            break;
        case EDGE_HINT:
            card().addView(text(ControlPosition.enabled(h) && h.language.selected == 0
                ? ControlPosition.hint(h) : hint, layout[HINT_SP], plan[INK]));
            break;
        case TIPS:
            LinearLayout form = card();
            form.addView(text(hint, layout[HINT_SP], plan[INK]), -1, -2);
            form.addView(new Space(h), 0, layout[HINT_GAP]);
            form.addView(text(copy[plan[body+3]], layout[HINT_SP], plan[INK]), -1, -2);
            break;
        }
        box.addView(new Space(h), 0, layout[FOOTER_GAP]);
        button(FIRST_BUTTON);
        button(SECOND_BUTTON);
        scroll.post(() -> scroll.scrollTo(0, 0));
    }
}
