// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.Dialog;
import android.content.SharedPreferences;
import android.graphics.*;
import android.graphics.drawable.ColorDrawable;
import android.os.Build;
import android.view.*;
import android.widget.*;

/** Edit cell requests. The same native plan drives the preview, hit map and saved workspace. */
final class WidgetEditor extends View {
    private static final String[] KEYS = {"widgetCells0", "widgetCells1"};
    static { System.loadLibrary("glassyass"); }
    // Negative inputs are toolbar commands. Touch actions use Android's masked values.
    private static final int SWAP = -2, RESIZE = -1, LAYOUT = 2, POINTER = 9;
    private static native void loadCells(int[] profile, int mask, int left, int right, int id0, int id1);
    private static native int saveCells(int[] profile, int mask, int[] initial, int[] saved);
    private static native boolean editable(int slot, int rows, int mask);
    private static native int[] beginEdit(int[] profile, int slot, int[] initial);
    private static native void toolbar(int[] compact, int[] profile, int mask, float density, int[] out);
    private static native int input(int[] preview, int[] profile, long ptr, int action, int argument,
        int actionIndex, float x, float y, float density, int dx, int dy, float[] bounds);
    private static native int grip(float x, float y, float width, float height, float reach);
    private static native int drag(long ptr, int start, int handle, float dx, float dy);
    private final Home home;
    private final Surface surface;
    private final Dialog dialog;
    private final Paint brush = new Paint(Paint.ANTI_ALIAS_FLAG);
    // Frame, center, stroke, corner radius and the two grip radii.
    private final float[] bounds = new float[10];
    private final int[] location = new int[2];
    private final TextView hint;
    private final int buttonWidth, buttonHeight, buttonWeight, buttonMargin;
    private final int[] preview, initial = new int[4];
    private String hintLabel;
    private int hintWidth, hintHeight;

    static void requests(SharedPreferences prefs, int[] preview, int[] profile) {
        if (preview != null) {
            System.arraycopy(preview, 0, profile, 30, 9);
            return;
        }
        loadCells(profile, profile[13], prefs.getInt(KEYS[0], 0), prefs.getInt(KEYS[1], 0),
            prefs.getInt("slot0", -1), prefs.getInt("slot1", -1));
    }
    static void open(Home h, int slot) {
        if (h.tool!=null) {
            // The transparent editor must own the Home window, even when
            // settings was opened in a separate task over another app.
            h.pendingWidget=slot;
            MiniTask task=h.tool;
            h.close();
            h.startActivity(new android.content.Intent(h,Home.class)
                .setAction(android.content.Intent.ACTION_MAIN).addCategory(android.content.Intent.CATEGORY_HOME)
                .addFlags(android.content.Intent.FLAG_ACTIVITY_NEW_TASK));
            task.finishAndRemoveTask();
            return;
        }
        int[] p = h.surface.screenProfile;
        if (p == null || !editable(slot, p[38], h.slots.mask())) {
            Toast.makeText(h, "Make the Home grid taller to arrange widgets.", Toast.LENGTH_SHORT).show();
            return;
        }
        h.close();
        h.surface.event(5, 0, 0, 0);
        new WidgetEditor(h, slot);
    }

    private WidgetEditor(Home h, int slot) {
        super(h);
        home = h;
        surface = h.surface;
        preview = beginEdit(surface.screenProfile, slot, initial);
        if (initial[slot] == 0) {
            surface.widgetPreview = preview;
            surface.layoutScene(false);
        }
        dialog = new Dialog(h, android.R.style.Theme_Material_NoActionBar);
        h.popup = dialog;
        Window w = dialog.getWindow();
        w.setBackgroundDrawable(new ColorDrawable(Color.TRANSPARENT));
        w.clearFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND);
        w.setStatusBarColor(Color.TRANSPARENT);
        w.setNavigationBarColor(Color.TRANSPARENT);
        if (Build.VERSION.SDK_INT >= 30) w.setDecorFitsSystemWindows(false);
        else w.getDecorView().setSystemUiVisibility(SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                | SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | SYSTEM_UI_FLAG_LAYOUT_STABLE);
        FrameLayout root = new FrameLayout(h);
        root.addView(this, -1, -1);
        LinearLayout controls = h.column();
        controls.setBackground(h.rounded(0xf320222c, 24));
        hint = h.title("", 13);
        hint.setGravity(Gravity.CENTER);
        hint.setMaxLines(1);
        hint.setEllipsize(android.text.TextUtils.TruncateAt.END);
        // Side, width, hint, swap, four preset triples, control dimensions and bar margins.
        int[] tools = new int[27];
        toolbar(surface.widgetPreview == preview ? preview : null, surface.screenProfile, h.slots.mask(), h.density, tools);
        controls.setPadding(tools[16], tools[17], tools[16], tools[17]);
        buttonHeight = tools[19];
        buttonMargin = tools[20];
        buttonWidth = tools[21];
        buttonWeight = tools[22];
        boolean rail = tools[0] != 0;
        if (tools[2] != 0) controls.addView(hint, -1, tools[18]);
        LinearLayout sizes = rail ? controls : new LinearLayout(h);
        if (!rail) controls.addView(sizes);
        for (int at = 4; at < 16; at += 3) {
            int preset = (at - 4) / 3;
            TextView button = action(sizes, tools[at] + "×" + tools[at + 1],
                () -> edit(RESIZE, preset, null, null));
            if (tools[at + 2] == 0) {
                button.setEnabled(false);
                button.setAlpha(.35f);
            }
        }
        LinearLayout actions = rail ? controls : new LinearLayout(h);
        if (!rail) controls.addView(actions);
        action(actions, "Cancel", dialog::dismiss);
        if (tools[3] != 0) action(actions, "Swap", () -> edit(SWAP, 0, null, null));
        action(actions, "Done", this::commit).setTextColor(0xff89f5d9);
        int gravity = rail ? Gravity.CENTER_VERTICAL | (tools[0] < 0 ? Gravity.LEFT : Gravity.RIGHT)
                           : Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL;
        FrameLayout.LayoutParams bar = new FrameLayout.LayoutParams(tools[1], -2, gravity);
        bar.setMargins(tools[23], tools[24], tools[25], tools[26]);
        if (rail) {
            ScrollView scroll = new SpringScroll(h);
            scroll.addView(controls);
            root.addView(scroll, bar);
        } else {
            root.addView(controls, bar);
        }
        dialog.setContentView(root);
        dialog.setOnDismissListener(d -> {
            if (home.popup == dialog) home.popup = null;
            surface.selectedWidget = -1;
            surface.invalidate();
            if (surface.widgetPreview == preview) {
                surface.widgetPreview = null;
                if (home.ptr != 0) surface.layoutScene(false);
            }
        });
        SpringMotion.enter(controls,0,h.dp(24),.97f,SpringMotion.SHEET);
        w.setWindowAnimations(0);
        dialog.show();
        w.setLayout(-1, -1);
        updateHint(slot);
    }
    private TextView action(LinearLayout bar, String label, Runnable click) {
        TextView button = home.button(label, click);
        button.setPadding(0, 0, 0, 0);
        button.setMinWidth(0);
        button.setMaxLines(1);
        button.setAutoSizeTextTypeUniformWithConfiguration(10, 15, 1, android.util.TypedValue.COMPLEX_UNIT_SP);
        button.setFocusable(true);
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(buttonWidth, buttonHeight, buttonWeight);
        p.setMargins(buttonMargin, buttonMargin, buttonMargin, buttonMargin);
        bar.addView(button, p);
        return button;
    }
    private void commit() {
        if (surface.widgetPreview == preview)
            save(home.prefs, home.slots.mask(), initial, surface.screenProfile);
        dialog.dismiss();
    }
    static void save(SharedPreferences prefs, int mask, int[] initial, int[] p) {
        int[] saved = initial.length >= 4 ? initial : new int[4];
        int end = saveCells(p, mask, initial, saved);
        if (end == 0) return;
        SharedPreferences.Editor edit = prefs.edit();
        for (int at = 0; at < end;) edit.putInt(KEYS[saved[at++]], saved[at++]);
        edit.apply();
    }
    private void updateHint(int selected) {
        if (surface.selectedWidget != selected) {
            surface.selectedWidget = selected;
            surface.invalidate();
        }
        int[] p = surface.screenProfile;
        int i = 30 + 4 * selected;
        String label = home.slots.label(selected);
        if (label != hintLabel || p[i+2] != hintWidth || p[i+3] != hintHeight) {
            hintLabel = label;
            hintWidth = p[i+2];
            hintHeight = p[i+3];
            hint.setText(label + "  ·  " + hintWidth + "×" + hintHeight
                + "  ·  Drag center, edges or corners");
            setContentDescription(hint.getText());
        }
        invalidate();
    }
    private void edit(int action, int argument, MotionEvent e, float[] outline) {
        int dx = 0, dy = 0;
        if (action == MotionEvent.ACTION_DOWN || outline != null) {
            surface.getLocationOnScreen(location);
            dx = location[0];
            dy = location[1];
            getLocationOnScreen(location);
            dx -= location[0];
            dy -= location[1];
        }
        int i = action == MotionEvent.ACTION_DOWN ? 0 : argument;
        int result = input(preview, surface.screenProfile, home.ptr, action, argument,
            e == null ? 0 : e.getActionIndex(), e == null || i < 0 ? 0 : e.getX(i),
            e == null || i < 0 ? 0 : e.getY(i), home.density, dx, dy, outline);
        if (result < 0) return;
        if ((result & LAYOUT) != 0) {
            if (action==MotionEvent.ACTION_MOVE && !home.reduced)
                performHapticFeedback(HapticFeedbackConstants.CLOCK_TICK);
            surface.widgetPreview = preview;
            surface.layoutScene(false);
        }
        updateHint(result & 1);
    }
    @Override protected void onDraw(Canvas c) {
        edit(0, 0, null, bounds);
        // Leave a gap between corner and edge dots on compact grids.
        float side = Math.min(bounds[2] - bounds[0], bounds[3] - bounds[1]);
        if (side <= 0) return;
        float scale = Math.min(1f, side / (5 * bounds[8]));
        float radius = Math.min(bounds[7], 1.5f * bounds[8] * scale);
        brush.setStyle(Paint.Style.STROKE);
        brush.setColor(0xff89f5d9);
        brush.setStrokeWidth(bounds[6]);
        c.drawRoundRect(bounds[0], bounds[1], bounds[2], bounds[3], radius, radius, brush);
        brush.setStyle(Paint.Style.FILL);
        dot(c, bounds[0], bounds[1], scale);
        dot(c, bounds[4], bounds[1], scale);
        dot(c, bounds[2], bounds[1], scale);
        dot(c, bounds[0], bounds[5], scale);
        dot(c, bounds[2], bounds[5], scale);
        dot(c, bounds[0], bounds[3], scale);
        dot(c, bounds[4], bounds[3], scale);
        dot(c, bounds[2], bounds[3], scale);
    }
    private void dot(Canvas c, float x, float y, float scale) {
        brush.setColor(0xff162d30);
        c.drawCircle(x, y, bounds[8] * scale, brush);
        brush.setColor(0xff89f5d9);
        c.drawCircle(x, y, bounds[9] * scale, brush);
    }
    @Override public boolean onTouchEvent(MotionEvent e) {
        int action = e.getActionMasked();
        int argument = action == MotionEvent.ACTION_DOWN ? e.getPointerId(0)
            : e.findPointerIndex(preview[POINTER]);
        edit(action, argument, e, null);
        return true;
    }
}
