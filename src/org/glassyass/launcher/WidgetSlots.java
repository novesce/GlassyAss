// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.*;
import android.appwidget.*;
import android.content.*;
import android.graphics.Canvas;
import android.graphics.Outline;
import android.os.*;
import android.view.*;
import android.widget.*;

// Two optional 2x2 slots. Widgets are always bound with Android approval.
// Only the C grid knows which page is visible and where the slots should be.
final class WidgetSlots extends FrameLayout {
    private final Home home;
    private final AppWidgetManager manager;
    private final AppWidgetHost host;
    private final FrameLayout[] children = new FrameLayout[2];
    private final int[] ids = new int[2];
    private final String[] labels = {"Clock", "Calendar"};
    private int picking = -1, allocated = -1;
    private static final int PICK = 271, CONFIGURE = 272;
    WidgetSlots(Home h, Bundle state) {
        super(h);
        home = h;
        manager = AppWidgetManager.getInstance(h);
        host = new AppWidgetHost(h, 6145);
        addView(h.surface, new LayoutParams(-1, -1));
        if (state != null) {
            picking = state.getInt("slot", -1);
            allocated = state.getInt("allocated", -1);
        }
        for (int i = 0; i < 2; i++) {
            ids[i] = h.prefs.getInt("slot" + i, -1);
            if (ids[i] != -1)
                bind(i);
        }
    }
    void save(Bundle b) {
        b.putInt("slot", picking);
        b.putInt("allocated", allocated);
    }
    void start() {
        // Reclaim an unfinished selection after the picker process was killed.
        for (int id : host.getAppWidgetIds()) {
            if (id != ids[0] && id != ids[1] && id != allocated)
                host.deleteAppWidgetId(id);
        }
        try {
            host.startListening();
        } catch (RuntimeException e) {
            message("Widget updates are unavailable");
        }
    }
    void stop() {
        try {
            host.stopListening();
        } catch (RuntimeException ignored) {
        }
    }
    void message(String s) {
        Toast.makeText(home, s, Toast.LENGTH_SHORT).show();
    }
    int mask() {
        return home.widgets ? home.prefs.getInt("widgetMask", 3) & 3 : 0;
    }
    void confirmRemoval(int index) {
        int bit = 1 << index;
        if ((mask() & bit) == 0)
            return;
        home.catalog.confirm("Remove “" + label(index) + "”?",
            "This widget will be removed from your Home Screen.", "Remove", () -> {
                int remaining = mask() & ~bit;
                home.widgets = remaining != 0;
                home.prefs.edit().putInt("widgetMask", remaining).putBoolean("widgets", home.widgets).apply();
                replace(index, -1);
                home.edit(true);
            });
    }
    @Override
    public boolean dispatchTouchEvent(MotionEvent e) {
        // A widget provider must never receive a tap on its edit badge.
        return home.panels.editing() ? home.surface.dispatchTouchEvent(e) : super.dispatchTouchEvent(e);
    }
    @Override
    protected void dispatchDraw(Canvas canvas) {
        super.dispatchDraw(canvas);
        home.surface.drawSpotlight(canvas);
        if (home.panels.editing()) {
            for (int i = 0; i < children.length; i++) {
                FrameLayout frame = children[i];
                if (frame == null || frame.getVisibility() != VISIBLE)
                    continue;
                canvas.save();
                canvas.concat(frame.getMatrix());
                canvas.concat(frame.getChildAt(0).getMatrix());
                home.surface.removeBadge(canvas, 0, 0, home.surface.iconSize, home.panels.editElapsed());
                canvas.restore();
            }
        }
    }
    void change(int index) {
        int bit = 1 << index;
        if ((home.prefs.getInt("widgetMask", 3) & bit) == 0) {
            int next = mask() | bit;
            home.widgets = true;
            home.prefs.edit().putBoolean("widgets", true).putInt("widgetMask", next).apply();
            home.close();
            home.surface.layoutScene(false);
            return;
        }
        if (ids[index] != -1) {
            LinearLayout box = home.column();
            home.header(box, "Widget", null, null);
            home.row(box, "Choose another widget", () -> pick(index));
            home.row(box, index == 0 ? "Restore clock" : "Restore calendar", () -> {
                home.close();
                replace(index, -1);
            });
            home.sheet(box, false, null);
        } else
            pick(index);
    }
    private void pick(int index) {
        LinearLayout outer = home.column(), rows = home.column();
        home.header(outer, "Widgets", null, null);
        ScrollView scroll = new ScrollView(home);
        scroll.addView(rows);
        outer.addView(scroll, new LinearLayout.LayoutParams(-1, 0, 1));
        for (AppWidgetProviderInfo provider : manager.getInstalledProviders()) {
            if ((provider.widgetCategory & AppWidgetProviderInfo.WIDGET_CATEGORY_HOME_SCREEN) == 0)
                continue;
            String title;
            try {
                title = provider.loadLabel(home.getPackageManager());
            } catch (RuntimeException e) {
                title = provider.provider.getShortClassName();
            }
            home.row(rows, title, () -> request(index, provider));
        }
        if (rows.getChildCount() == 0)
            rows.addView(home.title("No widgets available", 16));
        home.sheet(outer, true, null);
        outer.setBackground(GlassPane.wallpaper(home, outer, 0xce202027, home.dp(30), .1f));
    }
    private void request(int index, AppWidgetProviderInfo provider) {
        home.close();
        picking = index;
        try {
            allocated = host.allocateAppWidgetId();
            if (manager.bindAppWidgetIdIfAllowed(allocated, provider.provider))
                result(PICK, Activity.RESULT_OK, null);
            else
                home.startActivityForResult(
                    new Intent(AppWidgetManager.ACTION_APPWIDGET_BIND)
                        .putExtra(AppWidgetManager.EXTRA_APPWIDGET_PROVIDER, provider.provider)
                        .putExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, allocated),
                    PICK);
        } catch (RuntimeException e) {
            abandon();
            message("Widget could not be added");
        }
    }
    private void abandon() {
        if (allocated != -1)
            host.deleteAppWidgetId(allocated);
        allocated = picking = -1;
    }
    boolean result(int code, int result, Intent value) {
        if (code != PICK && code != CONFIGURE)
            return false;
        if (picking < 0 || allocated < 0)
            return true;
        if (result != Activity.RESULT_OK
            || (value != null
                && value.getIntExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, allocated) != allocated)) {
            abandon();
            return true;
        }
        AppWidgetProviderInfo info = manager.getAppWidgetInfo(allocated);
        if (info == null) {
            abandon();
            return true;
        }
        if (code == PICK && info.configure != null) {
            try {
                host.startAppWidgetConfigureActivityForResult(home, allocated, 0, CONFIGURE, null);
            } catch (RuntimeException e) {
                abandon();
                message("Cannot configure that widget");
            }
            return true;
        }
        replace(picking, allocated);
        picking = allocated = -1;
        return true;
    }
    private void replace(int index, int id) {
        if (children[index] != null)
            removeView(children[index]);
        if (ids[index] != -1)
            host.deleteAppWidgetId(ids[index]);
        children[index] = null;
        ids[index] = id;
        labels[index] = index == 0 ? "Clock" : "Calendar";
        home.prefs.edit().putInt("slot" + index, id).apply();
        if (id != -1)
            bind(index);
        home.surface.layoutScene(false);
    }
    void bind(int index) {
        AppWidgetProviderInfo info = manager.getAppWidgetInfo(ids[index]);
        if (info == null)
            return;
        AppWidgetHostView v = host.createView(home, ids[index], info);
        // Keep the page pivot on the outer view. The hosted view can then
        // rotate about its own center beneath any page scale or 3D turn.
        FrameLayout page = new FrameLayout(home);
        children[index] = page;
        page.setClipChildren(false);
        page.addView(v, new LayoutParams(-1, -1));
        labels[index] = info.loadLabel(home.getPackageManager());
        v.setPadding(0, 0, 0, 0);
        v.setOutlineProvider(new ViewOutlineProvider() {
            public void getOutline(View view, Outline outline) {
                outline.setRoundRect(0, 0, view.getWidth(), view.getHeight(), view.getHeight() * .19f);
            }
        });
        v.setClipToOutline(true);
        page.setVisibility(INVISIBLE);
        addView(page, new LayoutParams(1, 1));
    }
    boolean active(int index) {
        return children[index] != null;
    }
    String label(int index) {
        return labels[index];
    }
    private int shown, effect;
    private float px, py, scale = 1, angle, alpha = 1;
    void transform(int type, float x, float y, float s, float deg, float opacity) {
        effect = type;
        px = x;
        py = y;
        scale = s;
        angle = deg;
        alpha = opacity;
    }
    void begin() {
        shown = 0;
    }
    void place(int index, float x, float y, float width, float height) {
        place(index, x, y, width, height, -1L);
    }
    void place(int index, float x, float y, float width, float height, long elapsedMs) {
        FrameLayout v = children[index];
        if (v == null)
            return;
        AppWidgetHostView widget = (AppWidgetHostView) v.getChildAt(0);
        shown |= 1 << index;
        int w = Math.round(width), h = Math.round(height);
        LayoutParams lp = (LayoutParams) v.getLayoutParams();
        if (lp.width != w || lp.height != h) {
            lp.width = w;
            lp.height = h;
            v.setLayoutParams(lp);
            int dw = Math.round(w / home.density), dh = Math.round(h / home.density);
            widget.updateAppWidgetSize(null, dw, dh, dw, dh);
        }
        EditMotion.place(widget, -2 - index, home.reduced ? -1L : elapsedMs);
        v.setTranslationX(x);
        v.setTranslationY(y);
        v.setPivotX(px - x);
        v.setPivotY(py - y);
        v.setRotation(effect == 2 ? angle : 0);
        v.setRotationY(effect == 3 ? angle : 0);
        v.setScaleX(scale);
        v.setScaleY(scale);
        v.setAlpha(alpha);
        v.setVisibility(VISIBLE);
    }
    void finish() {
        for (int i = 0; i < 2; i++)
            if (children[i] != null && (shown & (1 << i)) == 0)
                children[i].setVisibility(INVISIBLE);
    }
}
