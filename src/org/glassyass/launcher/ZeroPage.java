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

// Contents only. The enclosing Home panel owns insets, scrolling and dismissal.
final class ZeroPage {
    private final Home h;
    private final LinearLayout stack;
    private final int cell, row, icon, pad, buttonW, buttonH, top;
    private final ScrollView viewport;
    private final View panel;
    private boolean editing, clock;
    private EditText filter;
    private View bar;
    private int columns;

    static void populate(Home h, LinearLayout box) {
        attach(h, box);
    }

    static ZeroPage attach(Home h, LinearLayout box) {
        ZeroPage page = new ZeroPage(h, box);
        page.render();
        return page;
    }

    private ZeroPage(Home home, LinearLayout box) {
        h = home;
        viewport = box.getParent() instanceof ScrollView ? (ScrollView) box.getParent() : null;
        panel = viewport != null && viewport.getParent() instanceof View ? (View) viewport.getParent() : box;
        Surface s = h.surface;
        Configuration config = h.getResources().getConfiguration();
        boolean phone = config.smallestScreenWidthDp < 500 && config.screenWidthDp < 600;
        boolean landscape = config.orientation == Configuration.ORIENTATION_LANDSCAPE;
        int width = s.getWidth() - s.left - s.right;
        if (width <= 0)
            width = h.getResources().getDisplayMetrics().widthPixels;
        cell = Math.max(1, Math.min(width / 4, s.cellWidth > 0 ? s.cellWidth : width / 4));
        row = s.cellHeight > 0 ? s.cellHeight : cell;
        icon = Math.min(Math.min(row, cell), s.iconSize > 0 ? s.iconSize : h.dp(58));
        pad = (cell - icon) / 2;
        int base = (int) (Math.min(width, s.getHeight() > 0 ? s.getHeight() : width)
            * (phone && !landscape ? .153f : .10f));
        buttonW = (int) (base * (phone ? 1.2f : 1.1f));
        buttonH = (int) (base * (phone ? .5f : .4f));
        top = Math.max(h.dp(phone && landscape ? 10 : 20), h.dp(12) + buttonH + h.dp(8) - s.top);
        columns = h.prefs.getInt("zero.columns", 4);
        if (columns != 0 && columns != 2 && columns != 4)
            columns = 4;
        clock = h.prefs.getBoolean("zero.clock", false);
        stack = h.column();
        stack.setPadding(0, 0, 0, h.dp(60));
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(4 * cell, -2);
        lp.gravity = Gravity.CENTER_HORIZONTAL;
        box.addView(stack, lp);
        if (viewport != null) {
            // Only the tail of the top gradient lies inside the inset viewport.
            int tail = (top + (row - icon) / 2) / 2;
            int alpha = 204 * tail / Math.max(1, s.top + tail);
            GradientDrawable shade = new GradientDrawable(
                GradientDrawable.Orientation.TOP_BOTTOM, new int[] {(alpha << 24) | 0x000c0c0c, 0});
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
        return filter == null;
    }

    boolean back() {
        if (filter != null) {
            hidePicker();
            render();
            return true;
        }
        if (!editing)
            return false;
        editing = false;
        if (h.reduced)
            render();
        else
            bar.animate().alpha(0).setDuration(100).withEndAction(this::render).start();
        return true;
    }

    void reset() {
        hidePicker();
        editing = false;
        if (bar != null)
            bar.animate().cancel();
        if (viewport != null)
            viewport.scrollTo(0, 0);
    }

    private boolean edit(View v) {
        if (editing)
            return true;
        if (viewport != null)
            viewport.smoothScrollTo(0, 0);
        editing = true;
        render();
        return true;
    }

    private void save() {
        h.prefs.edit().putInt("zero.columns", columns).putBoolean("zero.clock", clock).apply();
        render();
    }

    private TextView control(String label, Runnable run) {
        TextView b = h.button(label, run);
        b.setMinHeight(0);
        b.setPadding(0, 0, 0, 0);
        b.setSingleLine();
        b.setTextSize(TypedValue.COMPLEX_UNIT_PX, Math.min(h.dp(16), buttonH * .63f));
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
        if (!editing || filter != null)
            return;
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
        h.row(choices, "App suggestions · 4 × 2", () -> choose(4));
        h.row(choices, "App suggestions · 2 × 2", () -> choose(2));
        if (!clock)
            h.row(choices, "Digital clock", () -> choose(17));
        TextView empty = h.title("No matching widgets", 16);
        empty.setGravity(Gravity.CENTER);
        empty.setVisibility(View.GONE);
        sheet.addView(empty, -1, h.dp(60));
        filter.addTextChangedListener(new TextWatcher() {
            public void beforeTextChanged(CharSequence s, int start, int count, int after) {}
            public void afterTextChanged(Editable s) {}
            public void onTextChanged(CharSequence s, int start, int before, int count) {
                String query = Home.fold(s.toString().trim());
                boolean any = false;
                for (int i = 0; i < choices.getChildCount(); i++) {
                    TextView choice = (TextView) choices.getChildAt(i);
                    boolean match = Home.fold(choice.getText().toString()).contains(query);
                    choice.setVisibility(match ? View.VISIBLE : View.GONE);
                    any |= match;
                }
                empty.setVisibility(any ? View.GONE : View.VISIBLE);
            }
        });
        if (viewport != null)
            viewport.scrollTo(0, 0);
    }

    private void choose(int type) {
        hidePicker();
        if (type == 17)
            clock = true;
        else
            columns = type;
        save();
    }

    private void render() {
        stack.removeAllViews();
        LinearLayout bar = new LinearLayout(h);
        this.bar = bar;
        bar.setGravity(Gravity.CENTER_VERTICAL);
        bar.setPadding(pad, 0, pad, 0);
        int height = editing ? Math.max(top, buttonH + h.dp(8)) : top;
        stack.addView(bar, -1, height);
        if (editing) {
            TextView add = control("+", this::picker);
            add.setContentDescription("Add widget");
            bar.addView(add, buttonW, buttonH);
            bar.addView(new View(h), new LinearLayout.LayoutParams(0, 1, 1));
            bar.addView(control("Done", this::back), buttonW, buttonH);
            if (!h.reduced) {
                bar.setAlpha(0);
                bar.animate().alpha(1).setDuration(100).start();
            }
        }
        LinearLayout line = new LinearLayout(h);
        stack.addView(line, -1, -2);
        if (columns > 0)
            line.addView(widget(suggestions(), columns, false), columns * cell, 2 * row);
        if (clock) {
            if (columns == 4) {
                line = new LinearLayout(h);
                stack.addView(line, -1, -2);
            }
            TextClock time = new TextClock(h);
            time.setFormat12Hour("h:mm");
            time.setFormat24Hour("HH:mm");
            time.setTextColor(Home.INK);
            time.setTypeface(h.art.bold);
            time.setTextSize(TypedValue.COMPLEX_UNIT_PX, icon * .68f);
            time.setGravity(Gravity.CENTER);
            time.setOnClickListener(v -> search());
            for (Home.Item app : h.apps)
                if ("ic_clock_adaptive".equals(app.style) && h.visible(app) && !h.hidden.contains(app.key)) {
                    time.setOnClickListener(v -> launch(app, v));
                    break;
                }
            line.addView(widget(time, 2, true), 2 * cell, 2 * row);
        }
        if (!editing && columns == 0 && !clock)
            stack.addView(control("Add widget", () -> edit(stack)), -1, h.dp(44));
    }

    private FrameLayout widget(View content, int span, boolean isClock) {
        FrameLayout frame = new FrameLayout(h);
        int fill = (h.getResources().getConfiguration().uiMode & Configuration.UI_MODE_NIGHT_MASK)
                == Configuration.UI_MODE_NIGHT_YES
            ? 0x40868587
            : 0x33efefef;
        GradientDrawable glass =
            isClock ? h.rounded(fill, 0) : GlassPane.wallpaper(h, content, fill, .474f * icon, .2f);
        glass.setCornerRadius(.474f * icon);
        content.setBackground(glass);
        content.setOnLongClickListener(this::edit);
        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(span * cell - 2 * pad, 2 * row - 2 * pad);
        lp.setMargins(pad, pad, pad, pad);
        frame.addView(content, lp);
        if (editing) {
            int edge = (int) (.4f * icon);
            TextView remove = control("−", () -> {
                if (isClock)
                    clock = false;
                else
                    columns = 0;
                save();
            });
            remove.setTextColor(0xff242426);
            remove.setBackground(h.rounded(0xffeeeeee, 20));
            remove.setContentDescription(isClock ? "Remove clock" : "Remove app suggestions");
            FrameLayout.LayoutParams corner =
                new FrameLayout.LayoutParams(edge, edge, Gravity.START | Gravity.TOP);
            corner.topMargin = Math.max(0, pad - edge / 2);
            corner.setMarginStart(corner.topMargin);
            frame.addView(remove, corner);
        }
        return frame;
    }

    private View suggestions() {
        FrameLayout grid = new FrameLayout(h);
        int w = (columns * cell - 2 * pad) / columns, half = row - pad;
        int trim = Math.max(0, w - half);
        int index = 0;
        java.util.List<Home.Item> ranked = h.prefs.getBoolean("suggest", true)
            ? h.catalog.available(true) : java.util.Collections.emptyList();
        for (Home.Item item : ranked) {
            int r = index / columns;
            FrameLayout slot = new FrameLayout(h);
            Home.Tile tile = h.new Tile();
            tile.item = item;
            slot.addView(tile, new FrameLayout.LayoutParams(icon, icon, Gravity.CENTER));
            slot.setContentDescription(item.name);
            slot.setOnClickListener(v -> launch(item, tile));
            slot.setOnLongClickListener(this::edit);
            FrameLayout.LayoutParams lp =
                new FrameLayout.LayoutParams(w, half - trim, Gravity.TOP | Gravity.START);
            lp.setMarginStart((index % columns) * w);
            lp.topMargin = r == 0 ? trim : half;
            grid.addView(slot, lp);
            if (++index == columns * 2)
                break;
        }
        if (index == 0)
            grid.addView(control("Search", this::search), new FrameLayout.LayoutParams(-1, -1));
        return grid;
    }

    private void launch(Home.Item item, View source) {
        if (!editing && h.visible(item) && !h.hidden.contains(item.key) && h.apps.contains(item)) {
            h.launchFrom(item, source);
        }
    }

    private void search() {
        if (!editing) {
            h.close();
            h.library(true, null);
        }
    }
}
