// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.content.res.Configuration;
import android.content.res.ColorStateList;
import android.graphics.*;
import android.view.*;
import android.widget.*;

// Home owns the edge. No global overlay, accessibility service or interception
// of touches inside other apps. Recompute only on insets, size or option changes.
final class ControlPosition {
    private static native int bounds(int[] out, int w, int h, int side, int thickness,
            int length, int offset, int dp, int opacity);
    private final Home h;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final int[] box = new int[7];
    private final Rect hit = new Rect();
    private int side;
    ControlPosition(Home home) { h = home; }

    void update() {
        Surface s = h.surface;
        int w = s.getWidth() - s.left - s.right, height = s.getHeight() - s.top - s.bottom;
        if (w <= 0 || height <= 0 || !h.prefs.getBoolean("cc_enabled", false)) {
            hit.setEmpty();
            side = 0;
            return;
        }
        side = h.prefs.getInt("cc_side", 1);
        int alpha = bounds(box, w, height, side, h.prefs.getInt("cc_width", -1),
            h.prefs.getInt("cc_length", -1), h.prefs.getInt("cc_offset", 20),
            h.dp(7), h.prefs.getInt("cc_opacity", 31));
        box[0] += s.left;
        box[1] += s.top;
        int x = side == 4 ? s.left + w - box[4] : box[0];
        int y = side == 2 ? s.top + height - box[5] : box[1];
        hit.set(x, y, x + box[4], y + box[5]);
        paint.setColor(h.prefs.getInt("cc_tint", 0xff000000));
        paint.setAlpha(h.prefs.getBoolean("cc_hide", true) ? 0 : alpha);
    }
    int hit(float x, float y) { return hit.contains((int)x, (int)y) ? side : 0; }
    void draw(Canvas c) {
        if (side != 0 && paint.getAlpha() != 0)
            c.drawRoundRect(box[0], box[1], box[0] + box[2], box[1] + box[3], box[6], box[6], paint);
    }

    static boolean dark(Home h) {
        return (h.getResources().getConfiguration().uiMode & Configuration.UI_MODE_NIGHT_MASK)
                == Configuration.UI_MODE_NIGHT_YES;
    }
    static LinearLayout group(Home h, LinearLayout parent) {
        LinearLayout block = h.column();
        block.setBackground(h.rounded(dark(h) ? 0xff282828 : Color.WHITE, 24));
        block.setClipToOutline(true);
        parent.addView(block, -1, -2);
        return block;
    }
    static TextView label(Home h, String s) {
        TextView v = h.title(s, 14);
        v.setTextColor(dark(h) ? Color.WHITE : Color.BLACK);
        return v;
    }
    private static void heading(Home h, LinearLayout parent, String text) {
        TextView v = label(h, text);
        v.setTextColor(dark(h) ? 0xffaaaaaf : 0xff68686e);
        v.setPadding(h.dp(10), h.dp(20), 0, h.dp(10));
        parent.addView(v, -1, -2);
    }

    static void show(Home h) {
        LinearLayout page = ControlSettings.page(h, "Position", () -> ControlSettings.show(h));
        heading(h, page, "Change The Location Of Control Center");
        LinearLayout choices = new LinearLayout(h);
        group(h, page).addView(choices, -1, -2);
        int[] sides = {3, 1, 2, 4};
        String[] names = {"Left", "Top", "Bottom", "Right"};
        int color = dark(h) ? 0xff0a84ff : 0xff007aff;
        for (int i = 0; i < sides.length; ++i) {
            int side = sides[i];
            LinearLayout column = h.column();
            column.setGravity(Gravity.CENTER);
            column.setPadding(0, h.dp(14), 0, h.dp(12));
            View diagram = new View(h) {
                final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
                @Override protected void onDraw(Canvas c) {
                    float d = h.density;
                    p.setColor(dark(h) ? 0xff48484a : 0xffc7c7cc);
                    c.drawRoundRect(0,0,getWidth(),getHeight(),9*d,9*d,p);
                    p.setColor(dark(h) ? 0xff19191c : 0xfff2f2f7);
                    c.drawRoundRect(2*d,2*d,getWidth()-2*d,getHeight()-2*d,7*d,7*d,p);
                    p.setColor(color);
                    float x = side == 3 ? 3 : side == 4 ? 33 : 21;
                    float y = side == 1 ? 3 : side == 2 ? 65 : 15;
                    c.drawRoundRect(x*d,y*d,(x+(side <= 2 ? 16 : 4))*d,(y+(side <= 2 ? 4 : 24))*d,2*d,2*d,p);
                }
            };
            column.addView(diagram, h.dp(40), h.dp(72));
            TextView name = label(h, names[i]);
            name.setGravity(Gravity.CENTER);
            name.setPadding(0, h.dp(7), 0, 0);
            column.addView(name, -1, -2);
            choices.addView(column, new LinearLayout.LayoutParams(0, -2, 1));
            column.setContentDescription(names[i]);
            column.setOnClickListener(v -> {
                h.prefs.edit().putInt("cc_side", side).apply();
                h.panels.updateControlEdge();
                for (int j = 0; j < sides.length; j++) {
                    LinearLayout col = (LinearLayout)choices.getChildAt(j);
                    col.setSelected(sides[j] == side);
                    ((TextView)col.getChildAt(1)).setTextColor(col.isSelected() ? color
                        : dark(h) ? Color.WHITE : Color.BLACK);
                }
            });
            column.setSelected(h.prefs.getInt("cc_side", 1) == side);
            if (column.isSelected()) name.setTextColor(color);
        }
        heading(h, page, "Edge Settings");
        LinearLayout block = group(h, page);
        LinearLayout colors = new LinearLayout(h);
        colors.setGravity(Gravity.CENTER_VERTICAL);
        colors.setPadding(h.dp(16),0,h.dp(16),0);
        colors.addView(label(h,"Color"),new LinearLayout.LayoutParams(0,-2,1));
        View swatch = new View(h);
        Runnable tint = () -> {
            android.graphics.drawable.GradientDrawable shape = h.rounded(h.prefs.getInt("cc_tint", Color.BLACK), 16);
            shape.setStroke(Math.max(1,h.dp(1)),0x65888888);
            swatch.setBackground(shape);
        };
        tint.run();
        colors.addView(swatch,h.dp(32),h.dp(32));
        colors.setOnClickListener(v -> pickColor(h, tint));
        block.addView(colors, -1, h.dp(58));
        ControlSettings.option(h, block, "Hide Edge", "cc_hide", true, h.panels::updateControlEdge);
        slider(h, block, "Width", "cc_width", 8);
        slider(h, block, "Length", "cc_length", 65);
        slider(h, block, "Opacity", "cc_opacity", 31);
        slider(h, block, "Position Vertical", "cc_offset", 20);
        heading(h, page, "Swipe inward from the selected edge on Home. Hide Edge keeps the gesture active.");
    }

    private static void slider(Home h, LinearLayout group, String name, String key, int initial) {
        LinearLayout line = new LinearLayout(h);
        line.setGravity(Gravity.CENTER_VERTICAL);
        line.setPadding(h.dp(16),0,h.dp(4),0);
        line.addView(label(h,name), h.dp(105), -2);
        SeekBar value = new SeekBar(h);
        value.setContentDescription(name);
        value.setProgress(h.prefs.getInt(key,initial));
        ColorStateList accent = ColorStateList.valueOf(0xff007aff);
        value.setThumbTintList(accent);
        value.setProgressTintList(accent);
        value.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            @Override public void onStartTrackingTouch(SeekBar b) {}
            @Override public void onStopTrackingTouch(SeekBar b) {}
            @Override public void onProgressChanged(SeekBar b, int n, boolean user) {
                if (!user) return;
                h.prefs.edit().putInt(key,n).apply();
                h.panels.updateControlEdge();
            }
        });
        line.addView(value,new LinearLayout.LayoutParams(0,h.dp(52),1));
        group.addView(line,-1,-2);
    }

    private static void pickColor(Home h, Runnable tint) {
        LinearLayout panel = h.column();
        panel.setPadding(h.dp(20),h.dp(12),h.dp(20),h.dp(10));
        View preview = new View(h);
        panel.addView(preview,-1,h.dp(40));
        int color = h.prefs.getInt("cc_tint",Color.BLACK);
        SeekBar[] rgb = {new SeekBar(h),new SeekBar(h),new SeekBar(h)};
        String[] names = {"Red","Green","Blue"};
        for (int i=0;i<3;i++) {
            SeekBar channel = rgb[i];
            channel.setContentDescription(names[i]);
            channel.setMax(255);
            channel.setProgress((color >> (16-8*i)) & 255);
            channel.setProgressTintList(ColorStateList.valueOf(0xff000000 | (255 << (16-8*i))));
            panel.addView(channel,-1,h.dp(48));
            channel.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
                @Override public void onStartTrackingTouch(SeekBar b) {}
                @Override public void onStopTrackingTouch(SeekBar b) {}
                @Override public void onProgressChanged(SeekBar b,int n,boolean user) {
                    preview.setBackground(h.rounded(Color.rgb(rgb[0].getProgress(),rgb[1].getProgress(),
                        rgb[2].getProgress()),12));
                }
            });
        }
        preview.setBackground(h.rounded(color,12));
        android.app.AlertDialog picker = new android.app.AlertDialog.Builder(h).setTitle("Color").setView(panel)
            .setNegativeButton(android.R.string.cancel,null)
            .setPositiveButton(android.R.string.ok,(d,n) -> {
                h.prefs.edit().putInt("cc_tint",Color.rgb(rgb[0].getProgress(),rgb[1].getProgress(),
                    rgb[2].getProgress())).apply();
                tint.run();
                h.panels.updateControlEdge();
            }).show();
        h.popup.getWindow().getDecorView().addOnAttachStateChangeListener(new View.OnAttachStateChangeListener() {
            @Override public void onViewAttachedToWindow(View v) {}
            @Override public void onViewDetachedFromWindow(View v) {
                picker.dismiss();
                v.removeOnAttachStateChangeListener(this);
            }
        });
    }
}
