// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.animation.ValueAnimator;
import android.content.res.Configuration;
import android.graphics.drawable.GradientDrawable;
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

    // Immutable feed_style from the initial SHOW. Float metrics retain their raw bits.
    private static final int ICON=0, PAD=1, BUTTON_W=2, BUTTON_H=3, TAIL=4, HEIGHT=5, INNER_H=6,
        EDGE=7, MARGIN=8, BUTTON_TEXT=9, CLOCK_TEXT=10, RADIUS=11, BOTTOM=12, FROST_RADIUS=13,
        SHEET_RADIUS=14, INSET=15, TOP=16, HANDLE_W=17, HANDLE_H=18, HANDLE_GAP=19, CANCEL_W=20,
        CANCEL_H=21, ADD_H=22, SCROLL_MS=23, FROST=24, SHEET=25, HANDLE=26, REMOVE_INK=27,
        REMOVE_FILL=28, CHOICES=29;
    private final int[] ui=new int[CHOICES+3];
    private static final String[] WIDGET_NAMES={"App suggestions · 4 × 2","App suggestions · 2 × 2","Digital clock"};
    // Byte offsets in native/feed_jni.c. Reuse the measured header for the live page.
    private static final int TWO_SPAN = 64, FOUR_SPAN = 148;
    private final ByteBuffer layout = ByteBuffer.allocateDirect(58 * 4).order(ByteOrder.nativeOrder());
    private final ScrollView viewport;
    private final View panel;
    // feed.h events and view effects. Model words are columns, clock,
    // mode (view/edit/picker) and the suggestion width.
    private static final int SHOW = 0, BEGIN = 1, PICK = 2, BACK = 3, RESET = 4;
    private static native boolean step(ByteBuffer layout, int event, boolean reduced, boolean night, boolean clock,
        float density, int[] style);
    private static native int tiles(ByteBuffer layout, int ranked, boolean foundClock, int available, int flags);
    private static final int WIDTH = 12, FLAGS = 16, DURATION = 20, BAR = 24, CLOCK_MAX = 28,
        FILL = 32, SHADE = 36, CHILDREN = 60;
    // Unused tail of the two-column span (see feed_render_plan).
    private static final int COMMANDS = 116, INNER = 124, CLOCK_INNER = 128, PITCH = 132,
        TILE_HEIGHT = 136, POSITIONS = 140, END = 141, APPS_EVENT = 142, CLOCK_EVENT = 143,
        CLOCK_ACTION = 146, SEARCH = 147;
    private static final int CONTROLS = 1, DISMISSIBLE = 2, APPS = 4, TIME = 16, OFFER_CLOCK = 32;
    private boolean has(int flag) {
        return (layout.getInt(FLAGS) & flag) != 0;
    }
    private EditText filter;
    private View bar;
    private ValueAnimator scrollToTop;

    static void populate(Home h, LinearLayout box) {
        attach(h, box);
    }

    static ZeroPage attach(Home h, LinearLayout box) {
        return new ZeroPage(h, box);
    }

    private static native void predict(ByteBuffer layout, int width, int inset, int top, boolean rtl, boolean night);
    private static void measure(Home h,ByteBuffer layout) {
        Surface s = h.surface;
        Configuration config = h.getResources().getConfiguration();
        measure(layout, s.getWidth() - s.left - s.right, h.getResources().getDisplayMetrics().widthPixels,
            s.getHeight(), s.cellWidth, s.cellHeight, s.iconSize, s.top, config.smallestScreenWidthDp,
            config.screenWidthDp, h.prefs.getInt("zero.columns", 4),
            config.orientation == Configuration.ORIENTATION_LANDSCAPE, h.density);
    }
    static void prewarm(Home h) {
        Surface s=h.surface;
        if (!h.active || !h.glass.active() || (!h.glass.launcher() && h.glass.values[1]==0) ||
            h.powerBudget.tiny || s.wallpaper==null ||
            h.look.get(Look.MENU,Look.MODE)>Look.GLASS || h.prefs.getInt("zero.columns",4)==0) return;
        ByteBuffer preview=ByteBuffer.allocateDirect(58*4).order(ByteOrder.nativeOrder());
        measure(h,preview);
        predict(preview,s.getWidth()-s.left-s.right,s.left,s.top,h.panels.getLayoutDirection()==View.LAYOUT_DIRECTION_RTL,h.night);
        GlassPane.warmSuggestions(h,preview.getInt(),preview.getInt(),preview.getInt(),preview.getInt(),
            preview.getFloat(),preview.getInt());
    }

    private ZeroPage(Home home, LinearLayout box) {
        h = home;
        viewport = box.getParent() instanceof ScrollView ? (ScrollView) box.getParent() : null;
        panel = viewport != null && viewport.getParent() instanceof View ? (View) viewport.getParent() : box;
        measure(h,layout);
        stack = h.column();
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(layout.getInt(FOUR_SPAN), -2);
        lp.gravity = Gravity.CENTER_HORIZONTAL;
        box.addView(stack, lp);
        dispatch(SHOW);
        if (viewport != null) {
            // Only the tail of the top gradient lies inside the inset viewport.
            GradientDrawable shade = new GradientDrawable(
                GradientDrawable.Orientation.TOP_BOTTOM, new int[] {layout.getInt(SHADE), 0});
            shade.setSize(-1, ui[TAIL]);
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

    void stopScroll() {
        if (scrollToTop == null) return;
        scrollToTop.cancel();
        scrollToTop = null;
    }

    private void top(boolean animate) {
        if (viewport == null) return;
        if (!animate || viewport.getScrollY() == 0) {
            viewport.scrollTo(0, 0);
            return;
        }
        scrollToTop = ValueAnimator.ofInt(viewport.getScrollY(), 0);
        scrollToTop.setDuration(ui[SCROLL_MS]);
        scrollToTop.setInterpolator(SpringMotion.TIMING);
        scrollToTop.addUpdateListener(a -> viewport.scrollTo(0, (int) a.getAnimatedValue()));
        scrollToTop.start();
    }

    private boolean dispatch(int event) {
        boolean clock = event == SHOW && h.prefs.getBoolean("zero.clock", false);
        boolean reduced = !Mini.motion(h);
        if (!step(layout, event, reduced, h.night, clock, h.density, ui)) return false;
        if (event==SHOW) stack.setPadding(0, 0, 0, ui[BOTTOM]);
        stopScroll();
        int flags = layout.getInt(FLAGS);
        for (int at = COMMANDS; ; ++at) {
            switch (layout.get(at)) {
            case 0: return true;
            case 1: hidePicker(); break;
            case 2: if (bar != null) bar.animate().cancel(); break;
            case 3: top(false); break;
            case 4: top(!reduced); break;
            case 5:
                h.prefs.edit().putInt("zero.columns", layout.getInt(0))
                    .putBoolean("zero.clock", layout.getInt(4) != 0).apply();
                break;
            case 6: picker(); return true;
            case 7:
                View closing = bar;
                SpringMotion.fade(closing, 0, layout.getInt(DURATION), () -> {
                    if (bar == closing) render(flags, false);
                });
                return true;
            case 8: render(flags, false); return true;
            case 9: render(flags, true); return true;
            }
        }
    }

    private TextView control(String label, Runnable run) {
        TextView b = h.button(label, run);
        b.setMinHeight(0);
        b.setPadding(0, 0, 0, 0);
        b.setSingleLine();
        b.setTextSize(TypedValue.COMPLEX_UNIT_PX, Float.intBitsToFloat(ui[BUTTON_TEXT]));
        b.setBackground(GlassPane.frost(h, b, ui[FROST], ui[FROST_RADIUS]));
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
        sheet.setBackground(GlassPane.wallpaper(h, sheet, ui[SHEET], ui[SHEET_RADIUS], .1f));
        int inset = ui[INSET];
        sheet.setPadding(inset, ui[TOP], inset, inset);
        sheet.setMinimumHeight(viewport == null ? 0 : viewport.getHeight());
        stack.addView(sheet, -1, -2);
        SpringMotion.sheet(sheet);
        View handle = new View(h);
        handle.setBackground(h.rounded(ui[HANDLE], 2));
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(ui[HANDLE_W], ui[HANDLE_H]);
        lp.gravity = Gravity.CENTER_HORIZONTAL;
        lp.bottomMargin = ui[HANDLE_GAP];
        sheet.addView(handle, lp);
        LinearLayout header = new LinearLayout(h);
        filter = h.field("Search widgets");
        filter.setInputType(
            android.text.InputType.TYPE_CLASS_TEXT | android.text.InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        header.addView(filter, new LinearLayout.LayoutParams(0, -2, 1));
        header.addView(control("Cancel", this::back), ui[CANCEL_W], ui[CANCEL_H]);
        sheet.addView(header, -1, -2);
        LinearLayout choices = h.column();
        sheet.addView(choices, -1, -2);
        for (int i=0,n=has(OFFER_CLOCK)?3:2;i<n;i++) {
            int event=ui[CHOICES+i];
            h.row(choices,WIDGET_NAMES[i],() -> dispatch(event));
        }
        TextView empty = h.title("No matching widgets", 16);
        empty.setGravity(Gravity.CENTER);
        empty.setVisibility(View.GONE);
        sheet.addView(empty, -1, ui[BOTTOM]);
        new WidgetSlots.PickerFilter(choices.getChildCount(),
            i -> ((TextView) choices.getChildAt(i)).getText().toString()).watch(filter, choices, empty, null);
        if (viewport != null)
            viewport.scrollTo(0, 0);
    }

    private void render(int effects, boolean fade) {
        stack.removeAllViews();
        LinearLayout bar = new LinearLayout(h);
        this.bar = bar;
        bar.setGravity(Gravity.CENTER_VERTICAL);
        bar.setPadding(ui[PAD], 0, ui[PAD], 0);
        stack.addView(bar, -1, layout.getInt(BAR));
        if (editing()) {
            TextView add = control("+", () -> dispatch(PICK));
            add.setContentDescription("Add widget");
            bar.addView(add, ui[BUTTON_W], ui[BUTTON_H]);
            bar.addView(new View(h), new LinearLayout.LayoutParams(0, 1, 1));
            bar.addView(control("Done", this::back), ui[BUTTON_W], ui[BUTTON_H]);
            if (fade) {
                bar.setAlpha(0);
                SpringMotion.fade(bar, 1, layout.getInt(DURATION), null);
            }
        }
        LinearLayout line = new LinearLayout(h);
        stack.addView(line, -1, -2);
        java.util.List<Home.Item> ranked = has(APPS) && h.prefs.getBoolean("suggest", true)
            ? h.catalog.available(true) : java.util.Collections.emptyList();
        boolean foundClock = false;
        int available = -1;
        if (has(TIME)) {
            for (int i = 0; i < h.apps.size(); ++i) {
                Home.Item app = h.apps.get(i);
                if (!"ic_clock_adaptive".equals(app.style)) continue;
                foundClock = true;
                if (h.visible(app) && !h.hidden.contains(app.key)) {
                    available = i;
                    break;
                }
            }
        }
        int target = tiles(layout, ranked.size(), foundClock, available, effects);
        for (int at=CHILDREN;;at++) {
            switch (layout.get(at)) {
                case 0: return;
                case 1: line.addView(widget(suggestions(ranked),false),layout.getInt(WIDTH),ui[HEIGHT]); break;
                case 2: line.addView(widget(clock(target),true),layout.getInt(TWO_SPAN),ui[HEIGHT]); break;
                case 3:
                    line=new LinearLayout(h);
                    stack.addView(line,-1,-2);
                    break;
                case 4: stack.addView(control("Add widget",() -> edit(stack)),-1,ui[ADD_H]); break;
            }
        }
    }

    private TextClock clock(int target) {
        TextClock time = new TextClock(h);
        time.setFormat12Hour("h:mm");
        time.setFormat24Hour("HH:mm");
        time.setTextColor(Home.INK);
        time.setTypeface(h.art.bold);
        time.setTextSize(TypedValue.COMPLEX_UNIT_PX, Float.intBitsToFloat(ui[CLOCK_TEXT]));
        time.setMaxLines(1);
        if (layout.getInt(CLOCK_MAX) > 0)
            time.setAutoSizeTextTypeUniformWithConfiguration(1, layout.getInt(CLOCK_MAX), 1,
                TypedValue.COMPLEX_UNIT_PX);
        time.setGravity(Gravity.CENTER);
        if (layout.get(CLOCK_ACTION) == 0) {
            time.setOnClickListener(v -> {
                if (editing()) return;
                h.close();
                h.safe(new android.content.Intent(android.provider.AlarmClock.ACTION_SHOW_ALARMS));
            });
        } else if (layout.get(CLOCK_ACTION) == 1) {
            time.setOnClickListener(v -> search());
        } else {
            Home.Item app = h.apps.get(target);
            time.setOnClickListener(v -> launch(app, v));
        }
        return time;
    }

    private FrameLayout widget(View content, boolean isClock) {
        FrameLayout frame = new FrameLayout(h);
        int fill = layout.getInt(FILL), pad=ui[PAD];
        float radius=Float.intBitsToFloat(ui[RADIUS]);
        GradientDrawable glass =
            isClock ? h.rounded(fill, 0) : GlassPane.suggestions(h, content, fill, radius);
        glass.setCornerRadius(radius);
        content.setBackground(glass);
        content.setOnLongClickListener(this::edit);
        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(layout.getInt(isClock ? CLOCK_INNER : INNER), ui[INNER_H]);
        lp.setMargins(pad, pad, pad, pad);
        frame.addView(content, lp);
        if (editing()) {
            int event = layout.get(isClock ? CLOCK_EVENT : APPS_EVENT);
            TextView remove = control("−", () -> dispatch(event));
            remove.setTextColor(ui[REMOVE_INK]);
            remove.setBackground(h.rounded(ui[REMOVE_FILL], 20));
            remove.setContentDescription(isClock ? "Remove clock" : "Remove app suggestions");
            FrameLayout.LayoutParams corner =
                new FrameLayout.LayoutParams(ui[EDGE], ui[EDGE], Gravity.START | Gravity.TOP);
            corner.topMargin = ui[MARGIN];
            corner.setMarginStart(corner.topMargin);
            frame.addView(remove, corner);
        }
        return frame;
    }

    private View suggestions(java.util.List<Home.Item> ranked) {
        FrameLayout grid = new FrameLayout(h);
        int pitch = layout.getInt(PITCH), tileHeight = layout.getInt(TILE_HEIGHT);
        int end = Byte.toUnsignedInt(layout.get(END));
        layout.position(Byte.toUnsignedInt(layout.get(POSITIONS)));
        for (int index = 0; layout.position() < end; ++index) {
            Home.Item item = ranked.get(index);
            FrameLayout slot = new FrameLayout(h);
            Home.Tile tile = h.new Tile();
            tile.item = item;
            slot.addView(tile, new FrameLayout.LayoutParams(ui[ICON], ui[ICON], Gravity.CENTER));
            slot.setContentDescription(item.name);
            slot.setOnClickListener(v -> launch(item, tile));
            slot.setOnLongClickListener(this::edit);
            FrameLayout.LayoutParams lp =
                new FrameLayout.LayoutParams(pitch, tileHeight, Gravity.TOP | Gravity.START);
            lp.setMarginStart(layout.getInt());
            lp.topMargin = layout.getInt();
            grid.addView(slot, lp);
        }
        if (layout.get(SEARCH) != 0) {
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
