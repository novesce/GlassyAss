// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.Dialog;
import android.content.SharedPreferences;
import android.graphics.*;
import android.graphics.drawable.ColorDrawable;
import android.os.Build;
import android.view.*;
import android.widget.*;
import java.nio.ByteBuffer;

/** Edit cell requests. The same native plan drives the preview, hit map and saved workspace. */
final class WidgetEditor extends View {
    private static final String[] KEYS = {"widgetCells0", "widgetCells1"};
    static { System.loadLibrary("glassyass"); }
    // Keep the original grip/drag bindings. The editor now handles each
    // sample with its collision priority and rollback in the same call.
    private static final int CAPTURE = 0, SWAP = 1, RESIZE = 2, CANCEL = 4, TRACK = 5;
    private static native void loadCells(int[] profile, int mask, int left, int right, int id0, int id1);
    private static native int saveCells(int[] profile, int mask, int[] initial, int[] saved);
    private static native int editorBytes();
    private static native boolean editable(int slot, int rows, int mask);
    private static native boolean beginEdit(ByteBuffer state, int[] profile, int slot,
        int[] initial, int[] preview);
    private static native boolean change(ByteBuffer state, int[] profile, int[] preview, long ptr,
        int action, int preset, float dx, float dy);
    private static native void toolbar(int[] profile, int mask, float density, int[] out);
    private static native int geometry(ByteBuffer state, int[] profile, float density, int dx, int dy,
        float[] bounds, float x, float y);
    private static native int grip(float x, float y, float width, float height, float reach);
    private static native int drag(long ptr, int start, int handle, float dx, float dy);
    private final Home home;
    private final Surface surface;
    private final Dialog dialog;
    private final Paint brush = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final ByteBuffer state = ByteBuffer.allocateDirect(editorBytes());
    // Frame, center, stroke, corner radius and the two grip radii.
    private final float[] bounds = new float[10];
    private final int[] origin = new int[2], offset = new int[2];
    private final TextView hint;
    private final int buttonHeight, buttonMargin;
    private final int[] preview = new int[9];
    private final int[] initial = new int[2];
    private int selected, pointer = -1;
    private String hintLabel;
    private int hintWidth, hintHeight;

    static void requests(SharedPreferences prefs, int[] preview, int[] profile) {
        if (preview != null) {
            System.arraycopy(preview, 0, profile, 30, preview.length);
            return;
        }
        loadCells(profile, profile[13], prefs.getInt(KEYS[0], 0), prefs.getInt(KEYS[1], 0),
            prefs.getInt("slot0", -1), prefs.getInt("slot1", -1));
    }
    static void open(Home h, int slot) {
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
        selected = slot;
        if (beginEdit(state, surface.screenProfile, slot, initial, preview)) {
            surface.widgetPreview = preview;
            surface.layoutScene(false);
            change(state, surface.screenProfile, preview, h.ptr, CAPTURE, 0, 0, 0);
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
        // Side, width, hint, swap, four preset triples and shared control dimensions.
        int[] tools = new int[21];
        toolbar(surface.screenProfile, h.slots.mask(), h.density, tools);
        controls.setPadding(tools[16], tools[17], tools[16], tools[17]);
        buttonHeight = tools[19];
        buttonMargin = tools[20];
        boolean rail = tools[0] != 0;
        if (tools[2] != 0) controls.addView(hint, -1, tools[18]);
        LinearLayout sizes = rail ? controls : new LinearLayout(h);
        if (!rail) controls.addView(sizes);
        for (int at = 4; at < 16; at += 3) {
            int preset = (at - 4) / 3;
            TextView button = action(sizes, tools[at] + "×" + tools[at + 1],
                () -> edit(RESIZE, preset));
            if (tools[at + 2] == 0) {
                button.setEnabled(false);
                button.setAlpha(.35f);
            }
        }
        LinearLayout actions = rail ? controls : new LinearLayout(h);
        if (!rail) controls.addView(actions);
        action(actions, "Cancel", dialog::dismiss);
        if (tools[3] != 0) action(actions, "Swap", () -> edit(SWAP, 0));
        action(actions, "Done", this::commit).setTextColor(0xff89f5d9);
        if (rail) {
            ScrollView scroll = new ScrollView(h);
            scroll.addView(controls);
            FrameLayout.LayoutParams bar = new FrameLayout.LayoutParams(tools[1], -2,
                Gravity.CENTER_VERTICAL | (tools[0] < 0 ? Gravity.LEFT : Gravity.RIGHT));
            bar.setMargins(surface.left + tools[17], surface.top, surface.right + tools[17], surface.bottom);
            root.addView(scroll, bar);
        } else {
            FrameLayout.LayoutParams bar = new FrameLayout.LayoutParams(
                tools[1], -2, Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL);
            bar.bottomMargin = surface.bottom + tools[17];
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
        dialog.show();
        w.setLayout(-1, -1);
        updateHint();
    }
    private TextView action(LinearLayout bar, String label, Runnable click) {
        TextView button = home.button(label, click);
        button.setPadding(0, 0, 0, 0);
        button.setMinWidth(0);
        button.setMaxLines(1);
        button.setAutoSizeTextTypeUniformWithConfiguration(10, 15, 1, android.util.TypedValue.COMPLEX_UNIT_SP);
        button.setFocusable(true);
        boolean rail = bar.getOrientation() == LinearLayout.VERTICAL;
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(rail ? -1 : 0, buttonHeight, rail ? 0 : 1);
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
        int[] saved = new int[2];
        int changed = saveCells(p, mask, initial, saved);
        if (changed == 0) return;
        SharedPreferences.Editor edit = prefs.edit();
        for (int i = 0; i < saved.length; i++)
            if ((changed & (1 << i)) != 0) edit.putInt(KEYS[i], saved[i]);
        edit.apply();
    }
    private void updateHint() {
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
                + "  ·  Drag center or edges");
            setContentDescription(hint.getText());
        }
        invalidate();
    }
    private void edit(int action, int preset) {
        if (pointer < 0) apply(action, preset, 0, 0);
    }
    private void apply(int action, int preset, float dx, float dy) {
        if (!change(state, surface.screenProfile, preview, home.ptr, action, preset, dx, dy)) return;
        surface.widgetPreview = preview;
        surface.layoutScene(false);
        updateHint();
    }
    private int geometry(float[] out, float x, float y) {
        surface.getLocationOnScreen(origin);
        getLocationOnScreen(offset);
        return geometry(state, surface.screenProfile, home.density, origin[0] - offset[0],
            origin[1] - offset[1], out, x, y);
    }
    @Override protected void onDraw(Canvas c) {
        geometry(bounds, 0, 0);
        brush.setStyle(Paint.Style.STROKE);
        brush.setColor(0xff89f5d9);
        brush.setStrokeWidth(bounds[6]);
        c.drawRoundRect(bounds[0], bounds[1], bounds[2], bounds[3], bounds[7], bounds[7], brush);
        brush.setStyle(Paint.Style.FILL);
        dot(c, bounds[0], bounds[5]);
        dot(c, bounds[2], bounds[5]);
        dot(c, bounds[4], bounds[1]);
        dot(c, bounds[4], bounds[3]);
    }
    private void dot(Canvas c, float x, float y) {
        brush.setColor(0xff162d30);
        c.drawCircle(x, y, bounds[8], brush);
        brush.setColor(0xff89f5d9);
        c.drawCircle(x, y, bounds[9], brush);
    }
    @Override public boolean onTouchEvent(MotionEvent e) {
        int action = e.getActionMasked();
        if (action == MotionEvent.ACTION_DOWN) {
            int slot = geometry(null, e.getX(), e.getY());
            if (slot < 0) return true;
            if (selected != slot) {
                selected = slot;
                updateHint();
            }
            pointer = e.getPointerId(0);
            return true;
        }
        if (pointer < 0) return true;
        int index = e.findPointerIndex(pointer);
        if (action == MotionEvent.ACTION_CANCEL || index < 0) {
            pointer = -1;
            apply(CANCEL, 0, 0, 0);
            return true;
        }
        boolean released = action == MotionEvent.ACTION_UP ||
            (action == MotionEvent.ACTION_POINTER_UP && index == e.getActionIndex());
        if (action == MotionEvent.ACTION_MOVE || released)
            apply(TRACK, 0, e.getX(index), e.getY(index));
        if (released) pointer = -1;
        return true;
    }
}
