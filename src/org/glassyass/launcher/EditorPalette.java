// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.content.res.ColorStateList;
import android.graphics.drawable.RippleDrawable;
import android.view.*;
import android.widget.*;

// Resolve once per editor using the same native schedule and user color
// overrides as Settings. Only style standard editor controls, never previews,
// app artwork, hosted widgets or the wallpaper behind the sheet.
final class EditorPalette implements ViewGroup.OnHierarchyChangeListener {
    final Home h;
    final int[] colors = new int[19];
    final boolean dark;
    final int ink, paper, card, muted, rule, selected, accent;

    EditorPalette(Home h) {
        this.h = h;
        dark = SettingsHub.readMode(h, colors);
        ink = colors[0];
        paper = colors[1];
        card = colors[2];
        muted = colors[3];
        rule = colors[4];
        selected = colors[9];
        accent = dark ? 0xff64b5ff : 0xff0064cc;
    }
    int theme() {
        return dark ? android.R.style.Theme_Material_NoActionBar
                    : android.R.style.Theme_Material_Light_NoActionBar;
    }
    void sheet(LinearLayout box, boolean tall, EditText focus) {
        style(box);
        h.sheet(box,tall,focus,false,this);
    }
    // Widget providers arrive after opening. Category reordering also
    // appends rows to an already visible sheet.
    void watch(LinearLayout rows) {
        rows.setOnHierarchyChangeListener(this);
    }
    @Override public void onChildViewAdded(View parent,View child) {
        if (child instanceof LinearLayout) watch((LinearLayout)child);
        else style(child);
    }
    @Override public void onChildViewRemoved(View parent,View child) {}
    void style(View v) {
        if (v instanceof LinearLayout || v instanceof ScrollView) {
            ViewGroup box = (ViewGroup)v;
            for (int i=0;i<box.getChildCount();++i) style(box.getChildAt(i));
        } else if (v instanceof SeekBar) {
            SeekBar bar = (SeekBar)v;
            bar.setProgressTintList(ColorStateList.valueOf(accent));
            bar.setProgressBackgroundTintList(ColorStateList.valueOf(rule));
            bar.setThumbTintList(ColorStateList.valueOf(accent));
        } else if (v instanceof TextView) {
            TextView t = (TextView)v;
            int color = t.getCurrentTextColor();
            if (v instanceof EditText) {
                t.setTextColor(ink);
                t.setHintTextColor(muted);
                t.setBackground(h.rounded(selected,16));
            } else if (v instanceof Switch) {
                SettingsHub.styleSwitch(h,(Switch)v,colors);
            } else if (v instanceof CheckBox) {
                t.setTextColor(ink);
                ((CheckBox)t).setButtonTintList(new ColorStateList(
                    new int[][] {{android.R.attr.state_checked},{}}, new int[] {accent,muted}));
            } else if (color == Home.DIM) t.setTextColor(muted);
            else if (color == Home.INK && !t.isSelected()) {
                t.setTextColor(ink);
                if (t.getBackground() instanceof RippleDrawable)
                    t.setBackground(new RippleDrawable(ColorStateList.valueOf(rule),h.rounded(selected,15),null));
            } else if (color == 0xffff807a && !dark) t.setTextColor(0xffb01320);
        }
    }
}
