// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.content.res.ColorStateList;
import android.graphics.drawable.RippleDrawable;
import android.view.*;
import android.widget.*;

// Shared grouped lists. Let the same settings palette drive light, dark and custom themes.
final class StyleSheet {
    final Home h;
    final LinearLayout shell, list;
    private LinearLayout group;
    final int[] colors = new int[19];
    final int accent;
    private final ScrollView scroll;
    StyleSheet(Home home, String title) {
        h = home;
        accent = SettingsHub.readMode(h, colors) ? 0xff64b5ff : 0xff0064cc;
        shell = h.column();
        LinearLayout bar = new LinearLayout(h);
        bar.setGravity(Gravity.CENTER_VERTICAL);
        TextView label = text(title, 23, colors[0]);
        label.setTypeface(h.art.bold);
        bar.addView(label, new LinearLayout.LayoutParams(0, -2, 1));
        TextView done = text("Done", 17, accent);
        done.setMinHeight(h.dp(46));
        done.setPadding(h.dp(10), 0, h.dp(4), 0);
        done.setOnClickListener(v -> h.close());
        SpringMotion.press(done, .055f);
        bar.addView(done);
        shell.addView(bar);
        scroll = new SpringScroll(h);
        list = h.column();
        scroll.addView(list);
        shell.addView(scroll, new LinearLayout.LayoutParams(-1, 0, 1));
    }
    TextView text(String label, int size, int ink) {
        TextView t = h.title(label, size);
        t.setTextColor(ink);
        t.setGravity(Gravity.START | Gravity.CENTER_VERTICAL);
        return t;
    }
    void note(String label) {
        TextView t = text(label, 14, colors[3]);
        t.setPadding(h.dp(8), h.dp(9), h.dp(6), h.dp(10));
        list.addView(t);
        group = null;
    }
    void section(String title) {
        TextView t = text(title, 16, colors[0]);
        t.setTypeface(h.art.bold);
        t.setPadding(h.dp(8), h.dp(18), 0, h.dp(8));
        list.addView(t);
        group = null;
    }
    TextView row(String title, String subtitle, boolean selected, Runnable click) {
        return row(title, subtitle, selected, click, null);
    }
    TextView row(String title, String subtitle, boolean selected, Runnable click, View preview) {
        if (group == null) {
            group = h.column();
            group.setBackground(h.rounded(colors[2], 17));
            list.addView(group);
        } else {
            View separator = new View(h);
            separator.setBackgroundColor(colors[4]);
            LinearLayout.LayoutParams line = new LinearLayout.LayoutParams(-1, 1);
            line.setMarginStart(h.dp(16));
            group.addView(separator, line);
        }
        LinearLayout item = new LinearLayout(h);
        item.setGravity(Gravity.CENTER_VERTICAL);
        item.setPaddingRelative(h.dp(16), h.dp(10), h.dp(14), h.dp(10));
        item.setMinimumHeight(h.dp(50));
        if (preview != null) {
            LinearLayout.LayoutParams size = new LinearLayout.LayoutParams(h.dp(50),h.dp(50));
            size.setMarginEnd(h.dp(12));
            item.addView(preview, size);
        }
        LinearLayout labels = h.column();
        TextView name = text(title, 16, colors[0]);
        labels.addView(name);
        if (subtitle != null) labels.addView(text(subtitle, 13, colors[3]));
        item.addView(labels, new LinearLayout.LayoutParams(0, -2, 1));
        ImageView mark = Mini.indicator(h, selected ? R.drawable.mark_check : R.drawable.mark_next,
            selected ? accent : colors[3]);
        LinearLayout.LayoutParams indicator = new LinearLayout.LayoutParams(h.dp(18), h.dp(18));
        indicator.setMarginStart(h.dp(8));
        item.addView(mark, indicator);
        item.setSelected(selected);
        item.setFocusable(true);
        item.setOnClickListener(v -> click.run());
        item.setBackground(new RippleDrawable(ColorStateList.valueOf(0x26888888), null, h.rounded(-1, 14)));
        SpringMotion.press(item, .025f);
        group.addView(item);
        return name;
    }
    void show() {
        h.sheet(shell, true, null);
        shell.setBackground(h.rounded(colors[1], 28));
    }
}
