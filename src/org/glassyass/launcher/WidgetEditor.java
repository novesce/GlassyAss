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
    private static final int MOVE = 0;
    private static native int grip(float x, float y, float width, float height, float reach);
    private static native int drag(long ptr, int start, int handle, float dx, float dy);
    private final Home home;
    private final Surface surface;
    private final Dialog dialog;
    private final Paint brush = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF frame = new RectF();
    private int start, target;
    private final int[] origin = new int[2], offset = new int[2];
    private final TextView hint;
    private final int[] preview = new int[9];
    private final int[] initial = new int[2];
    private final int[] beforeDrag = new int[9];
    private int selected, handle, pointer = -1;
    private float downX, downY;

    // Eight bits per field leave ample room for all supported grid dimensions.
    private static int pack(int[] cells, int at) {
        return cells[at] | cells[at+1] << 8 | cells[at+2] << 16 | cells[at+3] << 24;
    }
    private static void unpack(int value, int[] cells, int at) {
        for (int j = 0; j < 4; j++)
            cells[at + j] = (value >>> (8 * j)) & 255;
    }
    private static int stock(int slot) {
        return (2 << 24) | (2 << 16) | (2 * slot);
    }
    private static boolean bound(int id) {
        return id > 0 || id == PhotoWidget.ID;
    }
    static void requests(SharedPreferences prefs, int[] preview, int[] profile) {
        if (preview != null) {
            System.arraycopy(preview, 0, profile, 30, preview.length);
            return;
        }
        profile[38] = 0;
        int mask = profile[13];
        int a = prefs.getInt(KEYS[0], 0), b = prefs.getInt(KEYS[1], 0);
        // Keep a bound widget visible on short windows that suppress the
        // stock row. Never give it priority over an explicit placement.
        if (((mask & 1) == 0 || a == 0) && ((mask & 2) == 0 || b == 0)) {
            if (a == 0 && bound(prefs.getInt("slot0", -1))) a = stock(0);
            if (b == 0 && bound(prefs.getInt("slot1", -1))) b = stock(1);
        }
        unpack(a, profile, 30);
        unpack(b, profile, 34);
    }
    static void open(Home h, int slot) {
        int[] p = h.surface.screenProfile;
        if (p == null || p[38] <= 0 || (h.slots.mask() & (1 << slot)) == 0) {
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
        capture();
        for (int i = 0; i < 2; i++) initial[i] = pack(preview, 4*i);
        if (initial[slot] == 0) {
            // Explicitly arranging the stock row opts into a compact fit.
            // Cancel drops the preview and leaves the original row hidden.
            for (int i = 0; i < 2; i++) unpack(stock(i), preview, 4*i);
            surface.widgetPreview = preview;
            surface.layoutScene(false);
            capture();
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
        controls.setPadding(h.dp(6), h.dp(4), h.dp(6), h.dp(4));
        hint = h.title("", 13);
        hint.setGravity(Gravity.CENTER);
        hint.setMaxLines(1);
        hint.setEllipsize(android.text.TextUtils.TruncateAt.END);
        // With a vertical dock the last row ends just above Search. Keep
        // the toolbar in the dock gutter so every bottom grip stays reachable.
        int[] p = surface.screenProfile;
        int left = p[40] - surface.left;
        int right = surface.getWidth() - surface.right - p[40] - p[17]*p[18];
        int below = surface.getHeight() - surface.bottom - p[39] - p[38]*p[27];
        boolean rail = below < h.dp(118) && Math.max(left, right) >= h.dp(64);
        if (!rail && below >= h.dp(118)) controls.addView(hint, -1, h.dp(20));
        LinearLayout sizes = rail ? controls : new LinearLayout(h);
        if (!rail) controls.addView(sizes);
        for (int[] size : new int[][]{{1,1},{2,2},{4,2},{4,4}}) {
            int x = size[0], y = size[1];
            TextView button = action(sizes, x + "×" + y, () -> resize(x, y));
            if (x > p[17] || y > p[38] || x*y + Integer.bitCount(h.slots.mask()) > p[17]*p[38]) {
                button.setEnabled(false);
                button.setAlpha(.35f);
            }
        }
        LinearLayout actions = rail ? controls : new LinearLayout(h);
        if (!rail) controls.addView(actions);
        action(actions, "Cancel", dialog::dismiss);
        if (h.slots.mask() == 3) action(actions, "Swap", this::swap);
        action(actions, "Done", this::commit).setTextColor(0xff89f5d9);
        if (rail) {
            ScrollView scroll = new ScrollView(h);
            scroll.addView(controls);
            int width = Math.min(h.dp(104), Math.max(left, right) - h.dp(8));
            FrameLayout.LayoutParams bar = new FrameLayout.LayoutParams(width, -2,
                Gravity.CENTER_VERTICAL | (left > right ? Gravity.LEFT : Gravity.RIGHT));
            bar.setMargins(surface.left + h.dp(4), surface.top, surface.right + h.dp(4), surface.bottom);
            root.addView(scroll, bar);
        } else {
            int width = surface.getWidth() - surface.left - surface.right - h.dp(20);
            FrameLayout.LayoutParams bar = new FrameLayout.LayoutParams(
                Math.max(1, Math.min(width, h.dp(408))), -2, Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL);
            bar.bottomMargin = surface.bottom + h.dp(4);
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
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(rail ? -1 : 0, home.dp(39), rail ? 0 : 1);
        p.setMargins(home.dp(2), home.dp(2), home.dp(2), home.dp(2));
        bar.addView(button, p);
        return button;
    }
    private void commit() {
        if (surface.widgetPreview == preview)
            save(home.prefs, home.slots.mask(), initial, surface.screenProfile);
        dialog.dismiss();
    }
    static void save(SharedPreferences prefs, int mask, int[] initial, int[] p) {
        // The grid may have clamped a portrait request after rotation.
        // Opening the editor or just selecting a slot must not persist that fit.
        if (pack(p, 30) == initial[0] && pack(p, 34) == initial[1]) return;
        SharedPreferences.Editor edit = prefs.edit();
        for (int i = 0; i < 2; i++) {
            if ((mask & (1 << i)) != 0)
                edit.putInt(KEYS[i], pack(p, 30 + 4*i));
        }
        edit.apply();
    }
    private void capture() {
        System.arraycopy(surface.screenProfile, 30, preview, 0, 8);
        preview[8] = -selected;
    }
    private void updateHint() {
        if (surface.selectedWidget != selected) {
            surface.selectedWidget = selected;
            surface.invalidate();
        }
        int[] p = surface.screenProfile;
        int i = 30 + 4 * selected;
        hint.setText(home.slots.label(selected) + "  ·  " + p[i+2] + "×" + p[i+3] + "  ·  Drag center or edges");
        setContentDescription(hint.getText());
        invalidate();
    }
    private void apply() {
        surface.widgetPreview = preview;
        surface.layoutScene(false);
        updateHint();
    }
    private void swap() {
        if (pointer >= 0) return;
        capture();
        for (int i = 0; i < 4; i++) {
            int value = preview[i];
            preview[i] = preview[i+4];
            preview[i+4] = value;
        }
        apply();
    }
    private void resize(int cols, int rows) {
        if (pointer >= 0) return;
        if (preview[8] != -selected) capture();
        preview[4*selected+2] = cols;
        preview[4*selected+3] = rows;
        apply();
    }
    private void bounds(int slot) {
        surface.getLocationOnScreen(origin);
        getLocationOnScreen(offset);
        int[] p = surface.screenProfile;
        int i = 30 + slot * 4;
        float x = p[40] + origin[0] - offset[0] + p[i]*p[18];
        float y = p[39] + origin[1] - offset[1] + p[i+1]*p[27];
        frame.set(x, y, x + p[i+2]*p[18], y + p[i+3]*p[27]);
        float pad = Math.max(home.dp(4), (surface.cellWidth - surface.iconSize) * .25f);
        pad = Math.min(pad, Math.min(frame.width(), frame.height()) * .25f);
        frame.inset(pad, pad);
    }
    @Override protected void onDraw(Canvas c) {
        bounds(selected);
        brush.setStyle(Paint.Style.STROKE);
        brush.setColor(0xff89f5d9);
        brush.setStrokeWidth(home.dp(2));
        c.drawRoundRect(frame, home.dp(18), home.dp(18), brush);
        brush.setStyle(Paint.Style.FILL);
        dot(c, frame.left, frame.centerY());
        dot(c, frame.right, frame.centerY());
        dot(c, frame.centerX(), frame.top);
        dot(c, frame.centerX(), frame.bottom);
    }
    private void dot(Canvas c, float x, float y) {
        brush.setColor(0xff162d30);
        c.drawCircle(x, y, home.dp(8), brush);
        brush.setColor(0xff89f5d9);
        c.drawCircle(x, y, home.dp(6), brush);
    }
    @Override public boolean onTouchEvent(MotionEvent e) {
        int action = e.getActionMasked();
        if (action == MotionEvent.ACTION_DOWN) {
            downX = e.getX();
            downY = e.getY();
            bounds(selected);
            handle = grip(downX - frame.centerX(), downY - frame.centerY(),
                frame.width(), frame.height(), home.dp(22));
            if (handle == MOVE && !frame.contains(downX, downY)) {
                bounds(1 - selected);
                if (!frame.contains(downX, downY)) return true;
                selected = 1 - selected;
                updateHint();
            }
            pointer = e.getPointerId(0);
            System.arraycopy(preview, 0, beforeDrag, 0, preview.length);
            start = target = pack(surface.screenProfile, 30 + 4*selected);
            return true;
        }
        if (pointer < 0) return true;
        int index = e.findPointerIndex(pointer);
        if (action == MotionEvent.ACTION_CANCEL || index < 0) {
            pointer = -1;
            if (target != start) {
                System.arraycopy(beforeDrag, 0, preview, 0, preview.length);
                apply();
            }
            return true;
        }
        boolean released = action == MotionEvent.ACTION_UP ||
            (action == MotionEvent.ACTION_POINTER_UP && index == e.getActionIndex());
        if (action == MotionEvent.ACTION_MOVE || released) {
            int next = drag(home.ptr, start, handle, e.getX(index) - downX, e.getY(index) - downY);
            if (target != next) {
                // Keep a displaced neighbor's original request across successive
                // drags. It can expand again when the selected tile moves away.
                if (next == start)
                    System.arraycopy(beforeDrag, 0, preview, 0, preview.length);
                else {
                    if (preview[8] != -selected) capture();
                    unpack(next, preview, 4*selected);
                }
                target = next;
                apply();
            }
        }
        if (released) pointer = -1;
        return true;
    }
}
