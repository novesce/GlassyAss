// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.content.SharedPreferences;
import android.content.res.ColorStateList;
import android.graphics.*;
import android.view.*;
import android.widget.*;

// Home and the optional overlay each keep geometry for their own safe frame.
final class ControlPosition {
    private static native int bounds(int[] out, int w, int h, int side, int thickness,
            int length, int offset, int dp, int opacity, int overlayDepth);
    private static native float[] diagrams(float density);
    static native int direction(int side, float dx, float dy, int slop);
    private final Home h;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint outline = new Paint(Paint.ANTI_ALIAS_FLAG);
    private static final int OPACITY = 65;
    private final int[] box = new int[9]; // EDGE_SIZE in control_edge.h
    private final Rect hit = new Rect();
    private int side;
    ControlPosition(Home home) {
        h = home;
        outline.setStyle(Paint.Style.STROKE);
        outline.setStrokeWidth(Math.max(1, h.density));
    }

    static boolean enabled(Home h) { return h.prefs.getBoolean("cc_enabled", true); }

    enum Entry { DISABLED, SETUP, PANEL }
    static Entry entry(SharedPreferences prefs) {
        // Having completed setup is not permission to reopen a disabled panel.
        if (!prefs.getBoolean("cc_enabled", true)) return Entry.DISABLED;
        return prefs.getBoolean("cc_setup_done", prefs.contains("cc_enabled")) ? Entry.PANEL : Entry.SETUP;
    }

    static String hint(Home h) {
        switch (h.prefs.getInt("cc_side", 1)) {
            case 2: return "Swipe up on Home from just above the bottom right edge.";
            case 3: return "Swipe right from the left edge of Home.";
            case 4: return "Swipe left from the right edge of Home.";
            default: return "Swipe down on the upper right of Home. Start below the battery. The status bar opens Android’s panel.";
        }
    }

    void update() {
        Surface s = h.surface;
        update(s.left, s.top, s.getWidth() - s.left - s.right, s.getHeight() - s.top - s.bottom, 0);
    }
    Rect update(int left, int top, int w, int height, int overlayDepth) {
        side = h.prefs.getInt("cc_side", 1);
        if (w <= 0 || height <= 0 || side < 1 || side > 4 || !enabled(h)) {
            hit.setEmpty();
            side = 0;
            return hit;
        }
        int alpha = bounds(box, w, height, side, h.prefs.getInt("cc_width", -1),
            h.prefs.getInt("cc_length", -1), h.prefs.getInt("cc_offset", 20),
            h.dp(7), h.prefs.getInt("cc_opacity", OPACITY), overlayDepth);
        box[0] += left;
        box[1] += top;
        int x = left + box[7], y = top + box[8];
        hit.set(x, y, x + box[4], y + box[5]);
        int tint = h.prefs.getInt("cc_tint", Color.WHITE);
        paint.setColor(tint);
        paint.setAlpha(h.prefs.getBoolean("cc_hide", false) ? 0 : alpha);
        outline.setColor(Color.luminance(tint) > .4f ? Color.BLACK : Color.WHITE);
        outline.setAlpha(alpha / 2);
        return hit;
    }
    int hit(float x, float y) { return hit.contains((int)x, (int)y) ? side : 0; }
    void draw(Canvas c) {
        if (side != 0 && paint.getAlpha() != 0) {
            c.drawRoundRect(box[0], box[1], box[0] + box[2], box[1] + box[3], box[6], box[6], outline);
            c.drawRoundRect(box[0], box[1], box[0] + box[2], box[1] + box[3], box[6], box[6], paint);
        }
    }

    static boolean dark(Home h) {
        return h.night;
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
        ControlSettings settings = new ControlSettings(h);
        LinearLayout page = settings.page("Position", () -> ControlSettings.show(h));
        heading(h, page, "Change The Location Of Control Center");
        LinearLayout choices = new LinearLayout(h);
        group(h, page).addView(choices, -1, -2);
        int[] sides = {3, 1, 2, 4};
        float[] frame = diagrams(h.density);
        Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        String[] names = {"Left", "Top", "Bottom", "Right"};
        int color = dark(h) ? 0xff0a84ff : 0xff007aff;
        for (int i = 0; i < sides.length; ++i) {
            int side = sides[i], grip = 8 + 6*i;
            LinearLayout column = h.column();
            column.setGravity(Gravity.CENTER);
            column.setPadding(0, h.dp(14), 0, h.dp(12));
            View diagram = new View(h) {
                @Override protected void onDraw(Canvas c) {
                    p.setColor(dark(h) ? 0xff48484a : 0xffc7c7cc);
                    c.drawRoundRect(0,0,getWidth(),getHeight(),frame[0],frame[1],p);
                    p.setColor(dark(h) ? 0xff19191c : 0xfff2f2f7);
                    c.drawRoundRect(frame[2],frame[3],getWidth()-frame[4],getHeight()-frame[5],frame[6],frame[7],p);
                    p.setColor(color);
                    int at = grip;
                    c.drawRoundRect(frame[at++],frame[at++],frame[at++],frame[at++],frame[at++],frame[at],p);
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
            android.graphics.drawable.GradientDrawable shape = h.rounded(h.prefs.getInt("cc_tint", Color.WHITE), 16);
            shape.setStroke(Math.max(1,h.dp(1)),0x65888888);
            swatch.setBackground(shape);
        };
        tint.run();
        colors.addView(swatch,h.dp(32),h.dp(32));
        colors.setOnClickListener(v -> pickColor(h, tint));
        block.addView(colors, -1, h.dp(58));
        settings.option(block, "Hide Edge", "cc_hide", false, h.panels::updateControlEdge);
        slider(h, block, "Width", "cc_width", 8);
        slider(h, block, "Length", "cc_length", 65);
        slider(h, block, "Opacity", "cc_opacity", OPACITY);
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
        int color = h.prefs.getInt("cc_tint",Color.WHITE);
        SeekBar[] rgb = {new SeekBar(h),new SeekBar(h),new SeekBar(h)};
        String[] names = {"Red","Green","Blue"};
        SeekBar.OnSeekBarChangeListener update = new SeekBar.OnSeekBarChangeListener() {
            @Override public void onStartTrackingTouch(SeekBar b) {}
            @Override public void onStopTrackingTouch(SeekBar b) {}
            @Override public void onProgressChanged(SeekBar b,int n,boolean user) {
                preview.setBackground(h.rounded(Color.rgb(rgb[0].getProgress(),rgb[1].getProgress(),
                    rgb[2].getProgress()),12));
            }
        };
        for (int i=0;i<3;i++) {
            SeekBar channel = rgb[i];
            channel.setContentDescription(names[i]);
            channel.setMax(255);
            channel.setProgress((color >> (16-8*i)) & 255);
            channel.setProgressTintList(ColorStateList.valueOf(0xff000000 | (255 << (16-8*i))));
            panel.addView(channel,-1,h.dp(48));
            channel.setOnSeekBarChangeListener(update);
        }
        preview.setBackground(h.rounded(color,12));
        android.app.AlertDialog picker = new android.app.AlertDialog.Builder(h.owner()).setTitle("Color").setView(panel)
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
