// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.content.res.Configuration;
import android.graphics.drawable.GradientDrawable;
import android.text.Editable;
import android.text.TextWatcher;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.inputmethod.InputMethodManager;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextClock;
import android.widget.TextView;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;

// Contents only. The enclosing Home panel owns insets, scrolling and dismissal.
final class ZeroPage {
    private final Home h;
    private final LinearLayout stack;
    private static native void measure(ByteBuffer out, int width, int fallback, int height,
        int pitch, int row, int icon, int inset, int smallestDp, int widthDp, int columns,
        boolean landscape, float density);

    private final int icon, pad, buttonW, buttonH, height, innerHeight, edge, margin;
    private final float buttonText, clockText, radius;
    // Keep both spans in the original zero_layout buffer. Offsets are in words.
    private static final int TWO_SPAN = 16, FOUR_SPAN = 37;
    private static final int WIDTH = 0, INNER = 1, PITCH = 2, TILE_HEIGHT = 3, COUNT = 4, OFFSETS = 5;
    private final ByteBuffer layout = ByteBuffer.allocateDirect(58 * 4).order(ByteOrder.nativeOrder());
    private int field(int span, int key) {
        return layout.getInt((span + key) * 4);
    }
    private final ScrollView viewport;
    private final View panel;
    // feed.h events and view effects. Model words are columns, clock,
    // mode (view/edit/picker) and the visible ranked tile count.
    private static final int SHOW = 0, BEGIN = 1, PICK = 2, BACK = 3, RESET = 4,
        TWO = 5, FOUR = 6, CLOCK = 7, CLEAR_APPS = 8, CLEAR_CLOCK = 9;
    private static final int RENDER = 1, OPEN = 2, HIDE = 4, SAVE = 8, TOP = 16,
        FADE_IN = 32, FADE_OUT = 64, WRAP = 128, EMPTY = 256;
    private static final int ALARMS = -1, SEARCH = -2;
    private static native int step(int[] model, int event, boolean reduced);
    private static native int tiles(int[] model, int ranked, int capacity, byte[] clockApps);
    // feed_plan follows the four state words. The final five inputs are
    // resting/edit bar heights, clock size, shade alpha and night mode.
    private static final int FLAGS = 4, DURATION = 5, BAR = 6, CLOCK_MAX = 7, FILL = 8, SHADE = 9;
    private static final int CONTROLS = 1, DISMISSIBLE = 2, APPS = 4, WIDE = 8,
        TIME = 16, OFFER_CLOCK = 32, IMMEDIATE = 64;
    private final int[] model = new int[15];
    private byte[] clocks;
    private boolean has(int flag) {
        return (model[FLAGS] & flag) != 0;
    }
    private EditText filter;
    private View bar;

    static void populate(Home h, LinearLayout box) {
        attach(h, box);
    }

    static ZeroPage attach(Home h, LinearLayout box) {
        return new ZeroPage(h, box);
    }

    private ZeroPage(Home home, LinearLayout box) {
        h = home;
        viewport = box.getParent() instanceof ScrollView ? (ScrollView) box.getParent() : null;
        panel = viewport != null && viewport.getParent() instanceof View ? (View) viewport.getParent() : box;
        Surface s = h.surface;
        Configuration config = h.getResources().getConfiguration();
        // Read struct zero_layout once, including both spans for live edits.
        measure(layout, s.getWidth() - s.left - s.right, h.getResources().getDisplayMetrics().widthPixels,
            s.getHeight(), s.cellWidth, s.cellHeight, s.iconSize, s.top, config.smallestScreenWidthDp,
            config.screenWidthDp, h.prefs.getInt("zero.columns", 4),
            config.orientation == Configuration.ORIENTATION_LANDSCAPE, h.density);
        icon = layout.getInt();
        pad = layout.getInt();
        buttonW = layout.getInt();
        buttonH = layout.getInt();
        model[10] = layout.getInt();
        model[0] = layout.getInt();
        int tail = layout.getInt();
        model[13] = layout.getInt();
        model[11] = layout.getInt();
        height = layout.getInt();
        innerHeight = layout.getInt();
        edge = layout.getInt();
        margin = layout.getInt();
        buttonText = layout.getFloat();
        clockText = layout.getFloat();
        radius = layout.getFloat();
        model[12] = Float.floatToRawIntBits(clockText);
        model[1] = h.prefs.getBoolean("zero.clock", false) ? 1 : 0;
        stack = h.column();
        stack.setPadding(0, 0, 0, h.dp(60));
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(field(FOUR_SPAN, WIDTH), -2);
        lp.gravity = Gravity.CENTER_HORIZONTAL;
        box.addView(stack, lp);
        dispatch(SHOW);
        if (viewport != null) {
            // Only the tail of the top gradient lies inside the inset viewport.
            GradientDrawable shade = new GradientDrawable(
                GradientDrawable.Orientation.TOP_BOTTOM, new int[] {model[SHADE], 0});
            shade.setSize(-1, tail);
            viewport.setForegroundGravity(Gravity.TOP | Gravity.FILL_HORIZONTAL);
            viewport.setForeground(shade);
        }
        if (!box.hasOnClickListeners())
            box.setOnClickListener(v -> {
                if (!back())
                    h.onBackPressed();
            });
        if (!box.isLongClickable())
            box.setOnLongClickListener(this::edit);
    }

    // PanelHost already drives its panel alpha with the normalized opening progress.
    float openFraction() {
        return panel.isAttachedToWindow() ? panel.getAlpha() : 0;
    }

    boolean canDismissLeft() {
        return has(DISMISSIBLE);
    }

    private boolean editing() {
        return has(CONTROLS);
    }

    boolean back() {
        return dispatch(BACK);
    }

    void reset() {
        dispatch(RESET);
    }

    private boolean edit(View v) {
        dispatch(BEGIN);
        return true;
    }

    private boolean dispatch(int event) {
        model[14] = h.night ? 1 : 0;
        int effects = step(model, event, h.reduced);
        if (effects == 0) return false;
        if ((effects & HIDE) != 0) hidePicker();
        if (has(IMMEDIATE) && bar != null) bar.animate().cancel();
        if ((effects & TOP) != 0 && viewport != null) {
            if (has(IMMEDIATE)) viewport.scrollTo(0, 0);
            else viewport.smoothScrollTo(0, 0);
        }
        if ((effects & SAVE) != 0)
            h.prefs.edit().putInt("zero.columns", model[0]).putBoolean("zero.clock", model[1] != 0).apply();
        if ((effects & OPEN) != 0) picker();
        if ((effects & FADE_OUT) != 0) {
            View closing = bar;
            closing.animate().alpha(0).setDuration(model[DURATION]).withEndAction(() -> {
                // A new edit may have replaced this bar during its fade.
                if (bar == closing) render(effects);
            }).start();
        } else if ((effects & RENDER) != 0) {
            render(effects);
        }
        return true;
    }

    private TextView control(String label, Runnable run) {
        TextView b = h.button(label, run);
        b.setMinHeight(0);
        b.setPadding(0, 0, 0, 0);
        b.setSingleLine();
        b.setTextSize(TypedValue.COMPLEX_UNIT_PX, buttonText);
        b.setBackground(GlassPane.frost(h, b, 0x42ffffff, h.dp(20)));
        return b;
    }

    private void hidePicker() {
        if (filter == null)
            return;
        h.getSystemService(InputMethodManager.class).hideSoftInputFromWindow(filter.getWindowToken(), 0);
        filter.clearFocus();
        filter = null;
    }

    private void picker() {
        stack.removeAllViews();
        LinearLayout sheet = h.column();
        sheet.setBackground(GlassPane.wallpaper(h, sheet, 0xda252529, h.dp(22), .1f));
        int inset = h.dp(14);
        sheet.setPadding(inset, h.dp(12), inset, inset);
        sheet.setMinimumHeight(viewport == null ? 0 : viewport.getHeight());
        stack.addView(sheet, -1, -2);
        View handle = new View(h);
        handle.setBackground(h.rounded(0x77ffffff, 2));
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(h.dp(36), h.dp(4));
        lp.gravity = Gravity.CENTER_HORIZONTAL;
        lp.bottomMargin = h.dp(29);
        sheet.addView(handle, lp);
        LinearLayout header = new LinearLayout(h);
        filter = h.field("Search widgets");
        filter.setInputType(
            android.text.InputType.TYPE_CLASS_TEXT | android.text.InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        header.addView(filter, new LinearLayout.LayoutParams(0, -2, 1));
        header.addView(control("Cancel", this::back), h.dp(72), h.dp(48));
        sheet.addView(header, -1, -2);
        LinearLayout choices = h.column();
        sheet.addView(choices, -1, -2);
        h.row(choices, "App suggestions · 4 × 2", () -> dispatch(FOUR));
        h.row(choices, "App suggestions · 2 × 2", () -> dispatch(TWO));
        if (has(OFFER_CLOCK))
            h.row(choices, "Digital clock", () -> dispatch(CLOCK));
        TextView empty = h.title("No matching widgets", 16);
        empty.setGravity(Gravity.CENTER);
        empty.setVisibility(View.GONE);
        sheet.addView(empty, -1, h.dp(60));
        WidgetSlots.PickerFilter labels = new WidgetSlots.PickerFilter(choices.getChildCount());
        for (int i = 0; i < choices.getChildCount(); ++i)
            labels.add(Home.fold(((TextView) choices.getChildAt(i)).getText().toString()));
        filter.addTextChangedListener(new TextWatcher() {
            public void beforeTextChanged(CharSequence s, int start, int count, int after) {}
            public void afterTextChanged(Editable s) {}
            public void onTextChanged(CharSequence s, int start, int before, int count) {
                boolean any = labels.apply(choices, 0, s);
                empty.setVisibility(any ? View.GONE : View.VISIBLE);
            }
        });
        if (viewport != null)
            viewport.scrollTo(0, 0);
    }

    private void render(int effects) {
        stack.removeAllViews();
        LinearLayout bar = new LinearLayout(h);
        this.bar = bar;
        bar.setGravity(Gravity.CENTER_VERTICAL);
        bar.setPadding(pad, 0, pad, 0);
        stack.addView(bar, -1, model[BAR]);
        if (editing()) {
            TextView add = control("+", () -> dispatch(PICK));
            add.setContentDescription("Add widget");
            bar.addView(add, buttonW, buttonH);
            bar.addView(new View(h), new LinearLayout.LayoutParams(0, 1, 1));
            bar.addView(control("Done", this::back), buttonW, buttonH);
            if ((effects & FADE_IN) != 0) {
                bar.setAlpha(0);
                bar.animate().alpha(1).setDuration(model[DURATION]).start();
            }
        }
        LinearLayout line = new LinearLayout(h);
        stack.addView(line, -1, -2);
        int span = has(WIDE) ? FOUR_SPAN : TWO_SPAN;
        java.util.List<Home.Item> ranked = has(APPS) && h.prefs.getBoolean("suggest", true)
            ? h.catalog.available(true) : java.util.Collections.emptyList();
        if (has(TIME)) {
            if (clocks == null || clocks.length != h.apps.size()) clocks = new byte[h.apps.size()];
            for (int i = 0; i < clocks.length; i++) {
                Home.Item app = h.apps.get(i);
                clocks[i] = (byte) (!"ic_clock_adaptive".equals(app.style) ? 0
                    : h.visible(app) && !h.hidden.contains(app.key) ? 2 : 1);
            }
        } else {
            clocks = null;
        }
        int target = tiles(model, ranked.size(), field(span, COUNT), clocks);
        if (has(APPS))
            line.addView(widget(suggestions(span, ranked), span, false), field(span, WIDTH), height);
        if (has(TIME)) {
            if ((effects & WRAP) != 0) {
                line = new LinearLayout(h);
                stack.addView(line, -1, -2);
            }
            TextClock time = new TextClock(h);
            time.setFormat12Hour("h:mm");
            time.setFormat24Hour("HH:mm");
            time.setTextColor(Home.INK);
            time.setTypeface(h.art.bold);
            time.setTextSize(TypedValue.COMPLEX_UNIT_PX, clockText);
            time.setMaxLines(1);
            if (model[CLOCK_MAX] > 0)
                time.setAutoSizeTextTypeUniformWithConfiguration(1, model[CLOCK_MAX], 1,
                    TypedValue.COMPLEX_UNIT_PX);
            time.setGravity(Gravity.CENTER);
            if (target == ALARMS) {
                time.setOnClickListener(v -> {
                    if (editing()) return;
                    h.close();
                    h.safe(new android.content.Intent(android.provider.AlarmClock.ACTION_SHOW_ALARMS));
                });
            } else if (target == SEARCH) {
                time.setOnClickListener(v -> search());
            } else {
                Home.Item app = h.apps.get(target);
                time.setOnClickListener(v -> launch(app, v));
            }
            line.addView(widget(time, TWO_SPAN, true), field(TWO_SPAN, WIDTH), height);
        }
        if ((effects & EMPTY) != 0)
            stack.addView(control("Add widget", () -> edit(stack)), -1, h.dp(44));
    }

    private FrameLayout widget(View content, int span, boolean isClock) {
        FrameLayout frame = new FrameLayout(h);
        int fill = model[FILL];
        GradientDrawable glass =
            isClock ? h.rounded(fill, 0) : GlassPane.wallpaper(h, content, fill, radius, .2f);
        glass.setCornerRadius(radius);
        content.setBackground(glass);
        content.setOnLongClickListener(this::edit);
        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(field(span, INNER), innerHeight);
        lp.setMargins(pad, pad, pad, pad);
        frame.addView(content, lp);
        if (editing()) {
            TextView remove = control("−", () -> dispatch(isClock ? CLEAR_CLOCK : CLEAR_APPS));
            remove.setTextColor(0xff242426);
            remove.setBackground(h.rounded(0xffeeeeee, 20));
            remove.setContentDescription(isClock ? "Remove clock" : "Remove app suggestions");
            FrameLayout.LayoutParams corner =
                new FrameLayout.LayoutParams(edge, edge, Gravity.START | Gravity.TOP);
            corner.topMargin = margin;
            corner.setMarginStart(corner.topMargin);
            frame.addView(remove, corner);
        }
        return frame;
    }

    private View suggestions(int span, java.util.List<Home.Item> ranked) {
        FrameLayout grid = new FrameLayout(h);
        for (int index = 0; index < model[3]; ++index) {
            Home.Item item = ranked.get(index);
            FrameLayout slot = new FrameLayout(h);
            Home.Tile tile = h.new Tile();
            tile.item = item;
            slot.addView(tile, new FrameLayout.LayoutParams(icon, icon, Gravity.CENTER));
            slot.setContentDescription(item.name);
            slot.setOnClickListener(v -> launch(item, tile));
            slot.setOnLongClickListener(this::edit);
            FrameLayout.LayoutParams lp =
                new FrameLayout.LayoutParams(field(span, PITCH), field(span, TILE_HEIGHT), Gravity.TOP | Gravity.START);
            lp.setMarginStart(field(span, OFFSETS + 2 * index));
            lp.topMargin = field(span, OFFSETS + 2 * index + 1);
            grid.addView(slot, lp);
        }
        if (model[3] == 0) {
            TextView empty = control("Search", this::search);
            empty.setOnLongClickListener(this::edit);
            grid.addView(empty, new FrameLayout.LayoutParams(-1, -1));
        }
        return grid;
    }

    private void launch(Home.Item item, View source) {
        if (!editing() && h.visible(item) && !h.hidden.contains(item.key) && h.apps.contains(item)) {
            h.launchFrom(item, source);
        }
    }

    private void search() {
        if (!editing()) {
            h.close();
            h.library(true, null);
        }
    }
}
