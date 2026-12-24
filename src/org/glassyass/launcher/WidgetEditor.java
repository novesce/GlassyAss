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
    private static final int MOVE = 0, LEFT = 1, TOP = 2, RIGHT = 3, BOTTOM = 4;
    private final Home home;
    private final Surface surface;
    private final Dialog dialog;
    private final Paint brush = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final RectF frame = new RectF();
    private final Rect start = new Rect(), target = new Rect();
    private final int[] origin = new int[2], offset = new int[2];
    private final TextView hint;
    private final int[] preview = new int[9];
    private final int[] beforeDrag = new int[9];
    private int selected, handle, pointer = -1;
    private float downX, downY;

    // Eight bits per field leave ample room for all supported grid dimensions.
    static void requests(SharedPreferences prefs, int[] preview, int[] profile) {
        if (preview != null) {
            System.arraycopy(preview, 0, profile, 30, preview.length);
            return;
        }
        for (int i = 0; i < 2; i++) {
            int packed = prefs.getInt(KEYS[i], 0);
            for (int j = 0; j < 4; j++)
                profile[30 + 4 * i + j] = (packed >>> (8 * j)) & 255;
        }
    }
    static void open(Home h, int slot) {
        int[] p = h.surface.screenProfile;
        if (p == null || p[32 + slot * 4] == 0) {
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
        controls.addView(hint, -1, h.dp(20));
        LinearLayout sizes = new LinearLayout(h);
        controls.addView(sizes);
        for (int[] size : new int[][]{{1,1},{2,2},{4,2},{4,4}}) {
            int x = size[0], y = size[1];
            TextView button = action(sizes, x + "×" + y, () -> resize(x, y));
            int[] p = surface.screenProfile;
            if (x > p[17] || y > p[38] || x*y + Integer.bitCount(h.slots.mask()) > p[17]*p[38]) {
                button.setEnabled(false);
                button.setAlpha(.35f);
            }
        }
        LinearLayout actions = new LinearLayout(h);
        controls.addView(actions);
        action(actions, "Cancel", dialog::dismiss);
        if (h.slots.mask() == 3) action(actions, "Swap", this::swap);
        action(actions, "Done", this::commit).setTextColor(0xff89f5d9);
        FrameLayout.LayoutParams bar = new FrameLayout.LayoutParams(
            Math.min(surface.getWidth() - surface.left - surface.right - h.dp(20), h.dp(408)), -2,
            Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL);
        bar.bottomMargin = surface.bottom + h.dp(4);
        root.addView(controls, bar);
        dialog.setContentView(root);
        dialog.setOnDismissListener(d -> {
            if (home.popup == dialog) home.popup = null;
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
        button.setTextSize(15);
        button.setFocusable(true);
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(0, home.dp(39), 1);
        p.setMargins(home.dp(2), home.dp(2), home.dp(2), home.dp(2));
        bar.addView(button, p);
        return button;
    }
    private void commit() {
        capture();
        SharedPreferences.Editor edit = home.prefs.edit();
        for (int i = 0; i < 2; i++) {
            if ((home.slots.mask() & (1 << i)) == 0) continue;
            int packed = 0;
            for (int j = 0; j < 4; j++) packed |= preview[4*i+j] << (8*j);
            edit.putInt(KEYS[i], packed);
        }
        edit.apply();
        dialog.dismiss();
    }
    private void capture() {
        System.arraycopy(surface.screenProfile, 30, preview, 0, 8);
        preview[8] = -selected;
    }
    private void updateHint() {
        int[] p = surface.screenProfile;
        int i = 30 + 4 * selected;
        hint.setText(home.slots.label(selected) + "  ·  " + p[i+2] + "×" + p[i+3] + "  ·  Drag center or edges");
        setContentDescription(hint.getText());
        invalidate();
    }
    private void apply() {
        preview[8] = -selected;
        surface.widgetPreview = preview;
        surface.layoutScene(false);
        updateHint();
    }
    private void swap() {
        capture();
        for (int i = 0; i < 4; i++) {
            int value = preview[i];
            preview[i] = preview[i+4];
            preview[i+4] = value;
        }
        apply();
    }
    private void resize(int cols, int rows) {
        capture();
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
    private int grip(float x, float y) {
        int hit = home.dp(22);
        if (Math.abs(y - frame.centerY()) < hit) {
            if (Math.abs(x - frame.left) < hit) return LEFT;
            if (Math.abs(x - frame.right) < hit) return RIGHT;
        }
        if (Math.abs(x - frame.centerX()) < hit) {
            if (Math.abs(y - frame.top) < hit) return TOP;
            if (Math.abs(y - frame.bottom) < hit) return BOTTOM;
        }
        return MOVE;
    }
    @Override public boolean onTouchEvent(MotionEvent e) {
        int action = e.getActionMasked();
        if (action == MotionEvent.ACTION_DOWN) {
            downX = e.getX();
            downY = e.getY();
            bounds(selected);
            handle = grip(downX, downY);
            if (handle == MOVE && !frame.contains(downX, downY)) {
                bounds(1 - selected);
                if (!frame.contains(downX, downY)) return true;
                selected = 1 - selected;
                updateHint();
            }
            pointer = e.getPointerId(0);
            capture();
            System.arraycopy(preview, 0, beforeDrag, 0, 9);
            int i = 4 * selected;
            start.set(preview[i], preview[i+1], preview[i]+preview[i+2], preview[i+1]+preview[i+3]);
            return true;
        }
        if (pointer < 0) return true;
        if (action == MotionEvent.ACTION_CANCEL) {
            pointer = -1;
            System.arraycopy(beforeDrag, 0, preview, 0, 9);
            apply();
            return true;
        }
        int index = e.findPointerIndex(pointer);
        if (index < 0) return true;
        if (action == MotionEvent.ACTION_MOVE || action == MotionEvent.ACTION_UP) {
            int[] p = surface.screenProfile;
            int dx = Math.round((e.getX(index) - downX) / p[18]);
            int dy = Math.round((e.getY(index) - downY) / p[27]);
            target.set(start);
            switch (handle) {
            case LEFT: target.left = Math.max(0, Math.min(start.right-1, start.left+dx)); break;
            case RIGHT: target.right = Math.min(p[17], Math.max(start.left+1, start.right+dx)); break;
            case TOP: target.top = Math.max(0, Math.min(start.bottom-1, start.top+dy)); break;
            case BOTTOM: target.bottom = Math.min(p[38], Math.max(start.top+1, start.bottom+dy)); break;
            default:
                target.offsetTo(Math.max(0, Math.min(p[17]-start.width(), start.left+dx)),
                    Math.max(0, Math.min(p[38]-start.height(), start.top+dy)));
            }
            int i = selected * 4;
            if (preview[i] != target.left || preview[i+1] != target.top
                    || preview[i+2] != target.width() || preview[i+3] != target.height()) {
                preview[i] = target.left; preview[i+1] = target.top;
                preview[i+2] = target.width(); preview[i+3] = target.height();
                apply();
            }
        }
        if (action == MotionEvent.ACTION_UP ||
                (action == MotionEvent.ACTION_POINTER_UP && index == e.getActionIndex())) pointer = -1;
        return true;
    }
}
