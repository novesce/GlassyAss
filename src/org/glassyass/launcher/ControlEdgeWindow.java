// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.AppOpsManager;
import android.app.KeyguardManager;
import android.content.*;
import android.content.res.Configuration;
import android.graphics.*;
import android.os.Build;
import android.os.PowerManager;
import android.provider.Settings;
import android.view.*;
import android.view.WindowManager.LayoutParams;

// Owned by the stopped Home. Only the native hit rectangle gets a window.
final class ControlEdgeWindow extends BroadcastReceiver implements AppOpsManager.OnOpChangedListener,
        SharedPreferences.OnSharedPreferenceChangeListener {
    private static native int drag(int side, float x, float y, float downX, float downY, int slop);
    private final Home h;
    private Edge edge;
    private boolean watching;

    ControlEdgeWindow(Home home) { h = home; }

    private boolean enabled() {
        return !h.isFinishing() && !h.isDestroyed() && !h.isChangingConfigurations()
            && ControlPosition.enabled(h) && h.prefs.getBoolean("cc_overlay", false)
            && Settings.canDrawOverlays(h);
    }
    private boolean unlocked() {
        return h.getSystemService(PowerManager.class).isInteractive()
            && !h.getSystemService(KeyguardManager.class).isKeyguardLocked();
    }

    void show() {
        try {
            if (!enabled()) {
                hide();
                return;
            }
            if (!watching) {
                IntentFilter events = new IntentFilter(Intent.ACTION_SCREEN_OFF);
                events.addAction(Intent.ACTION_SCREEN_ON);
                events.addAction(Intent.ACTION_USER_PRESENT);
                if (Build.VERSION.SDK_INT >= 33)
                    h.registerReceiver(this, events, Context.RECEIVER_NOT_EXPORTED);
                else
                    h.registerReceiver(this, events);
                watching = true;
                h.prefs.registerOnSharedPreferenceChangeListener(this);
                h.getSystemService(AppOpsManager.class).startWatchingMode(
                    AppOpsManager.OPSTR_SYSTEM_ALERT_WINDOW, h.getPackageName(), this);
            }
            if (!unlocked()) {
                detach();
                return;
            }
            if (edge == null) {
                Context context = Build.VERSION.SDK_INT >= 30
                    ? h.createWindowContext(LayoutParams.TYPE_APPLICATION_OVERLAY, null)
                    : h.createDisplayContext(h.getWindowManager().getDefaultDisplay());
                edge = new Edge(context);
            }
            edge.place();
        } catch (RuntimeException denied) {
            // Display removal and permission changes can race add/update.
            hide();
        }
    }

    private void detach() {
        Edge old = edge;
        edge = null;
        if (old != null) {
            try { old.wm.removeViewImmediate(old); }
            catch (RuntimeException gone) {}
        }
    }
    void hide() {
        detach();
        if (!watching) return;
        watching = false;
        h.prefs.unregisterOnSharedPreferenceChangeListener(this);
        try { h.unregisterReceiver(this); } catch (IllegalArgumentException gone) {}
        try { h.getSystemService(AppOpsManager.class).stopWatchingMode(this); }
        catch (RuntimeException gone) {}
    }

    private void refresh() {
        if (watching) show();
    }
    @Override public void onReceive(Context context, Intent intent) {
        if (Intent.ACTION_SCREEN_OFF.equals(intent.getAction())) detach();
        else refresh();
    }
    @Override public void onOpChanged(String op, String pkg) {
        h.ui.post(this::refresh);
    }
    @Override public void onSharedPreferenceChanged(SharedPreferences prefs, String key) {
        if (key == null || key.startsWith("cc_")) refresh();
    }

    private final class Edge extends View {
        final WindowManager wm;
        final ControlPosition position = new ControlPosition(h);
        final int slop = ViewConfiguration.get(h).getScaledTouchSlop();
        private Rect area;
        private int side;
        private float x, y;

        Edge(Context context) {
            super(context);
            wm = context.getSystemService(WindowManager.class);
        }

        void place() {
            Rect safe = new Rect();
            LayoutParams p = new LayoutParams(LayoutParams.TYPE_APPLICATION_OVERLAY,
                LayoutParams.FLAG_NOT_FOCUSABLE | LayoutParams.FLAG_NOT_TOUCH_MODAL, PixelFormat.TRANSLUCENT);
            p.gravity = Gravity.TOP | Gravity.LEFT;
            p.softInputMode = LayoutParams.SOFT_INPUT_ADJUST_NOTHING;
            if (Build.VERSION.SDK_INT >= 30) {
                // WindowManager already offsets TOP|LEFT into this same stable frame.
                int types = WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout();
                p.setFitInsetsTypes(types);
                p.setFitInsetsIgnoringVisibility(true);
                WindowMetrics metrics = wm.getCurrentWindowMetrics();
                Rect bounds = metrics.getBounds();
                Insets bars = metrics.getWindowInsets().getInsetsIgnoringVisibility(types);
                safe.set(bars.left, bars.top, bounds.width() - bars.right, bounds.height() - bars.bottom);
            } else if (isAttachedToWindow()) {
                getWindowVisibleDisplayFrame(safe);
            } else {
                Surface s = h.surface;
                safe.set(s.left, s.top, s.getWidth() - s.right, s.getHeight() - s.bottom);
            }
            area = position.update(0, 0, safe.width(), safe.height(), h.dp(14));
            if (area.isEmpty() || area.width() >= safe.width() || area.height() >= safe.height()) {
                hide();
                return;
            }
            p.x = area.left;
            p.y = area.top;
            p.width = area.width();
            p.height = area.height();
            side = 0;
            if (getParent() == null) wm.addView(this, p);
            else {
                LayoutParams old = (LayoutParams)getLayoutParams();
                if (old.x != p.x || old.y != p.y || old.width != p.width || old.height != p.height)
                    wm.updateViewLayout(this, p);
                invalidate();
            }
        }
        @Override protected void onConfigurationChanged(Configuration config) {
            super.onConfigurationChanged(config);
            side = 0;
            h.ui.post(ControlEdgeWindow.this::refresh);
        }
        @Override public WindowInsets onApplyWindowInsets(WindowInsets insets) {
            h.ui.post(ControlEdgeWindow.this::refresh);
            return insets;
        }
        @Override protected void onDraw(Canvas c) {
            if (!allowed()) return;
            c.translate(-area.left, -area.top);
            position.draw(c);
        }

        private boolean allowed() {
            if (this != edge) return false;
            try {
                if (enabled() && unlocked()) return true;
            } catch (RuntimeException denied) {}
            // Window removal must run outside the current draw/input dispatch.
            side = 0;
            h.ui.post(ControlEdgeWindow.this::refresh);
            return false;
        }
        @Override public boolean onTouchEvent(MotionEvent e) {
            int action = e.getActionMasked();
            if (action == MotionEvent.ACTION_DOWN && e.getPointerCount() == 1) {
                if (!allowed()) return false;
                x = e.getX();
                y = e.getY();
                side = position.hit(area.left + x, area.top + y);
                return side != 0;
            }
            if (action != MotionEvent.ACTION_MOVE || e.getPointerCount() != 1) {
                side = 0;
            } else if (side != 0) {
                side = drag(side, e.getX(), e.getY(), x, y, slop);
                if (side == -1) {
                    side = 0;
                    if (allowed()) h.openEdgeControls();
                }
            }
            return true;
        }
    }
}
