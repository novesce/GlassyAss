// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;
import android.animation.*;
import android.graphics.*;
import android.os.Build;
import android.os.SystemClock;
import android.view.*;
import android.view.animation.*;
import android.view.inputmethod.InputMethodManager;
import android.widget.*;
import java.nio.ByteBuffer;

// Own the touch stream above both the workspace and hosted app widgets.
// A panel remains a child of Home from the first captured move through
// settlement, so an unfinished transition can be pulled back at any point.
final class PanelHost extends FrameLayout {
    static final int LIBRARY = 1, SEARCH = 2, ZERO = 3;
    private final Home h;
    private final int slop;
    // Event and action codes match panels.h. One call updates the active
    // detectors and returns the complete transform when a frame is due.
    private static final int DOWN = 0, SWITCH = 1, MOVE = 2, UP = 3, DIRECT = 4, FRAME = 5, REST = 6,
        RESET = 7, CANCEL = 8;
    private static final int BLOCK = 1, RESUME = 2, CAPTURE = 3, DRAW = 4, SETTLE = 5, CONTROL = 6, WIDGET = 9;
    static final int SEARCH_TINT = 0x99000000;
    private static final int KIND = 0, PROGRESS = 1, PANEL_X = 2, PANEL_Y = 3,
        HOME_X = 4, SCALE = 5;
    // Byte offsets in route_display after the six Canvas transform values.
    private static final int DURATION = 24, CLOSING = 28, IMMEDIATE = 29, VERTICAL = 30, TITLE = 31,
        SCRIM = 32, SAMPLED = 40, TINT_BYTES = 48;
    private static final int REVEAL = 4, COVER = 5, SLIDING = 6;
    private static final String[] TITLES = {"App Library", "Search", "Widgets"};
    private static native int stateBytes();
    private static native int panelStep(ByteBuffer state, long home, int event, int slop,
        int target, boolean veto, float x, float y, long ms, boolean reduced, boolean editing, int up, int down,
        float widgetDx, float widgetDy);
    private static native int bottomInset(int kind, int navigation, int ime);
    private static native int backAction(boolean editing, int kind, boolean text);
    private static final int BACK_PASS = 0, BACK_EDIT = 1, BACK_CLEAR = 2;
    private final ByteBuffer state = ByteBuffer.allocateDirect(stateBytes()).order(java.nio.ByteOrder.nativeOrder());
    private float frame(int index) { return state.getFloat(index * Float.BYTES); }
    private final ControlPosition edge;
    private final Paint filter = new Paint(Paint.FILTER_BITMAP_FLAG);
    private final Paint dimmed = new Paint(Paint.FILTER_BITMAP_FLAG);
    private boolean obscured, copying;
    private Paint copyPaint;

    // A settled full-opacity software layer over an opaque wallpaper can
    // replace the destination. Keep SRC_OVER for every slide and fallback.
    private void updateCopy() {
        Bitmap source = h.surface.softened;
        boolean copy = obscured && shelf != null && !h.lite() && blur
            && source != null && !source.hasAlpha() && backdrop.getAlpha() == 1;
        if (copy == copying) return;
        if (copy && copyPaint == null) {
            copyPaint = new Paint();
            copyPaint.setXfermode(new PorterDuffXfermode(PorterDuff.Mode.SRC));
        }
        backdrop.setLayerPaint(copy ? copyPaint : null);
        copying = copy;
    }
    private final Rect area = new Rect();
    private LinearLayout panel;
    private LibraryShelf shelf;
    private ZeroPage zero;
    boolean inLibrary() { return shelf != null && !closing; }
    boolean overlayVisible() {
        return panel != null;
    }
    boolean cachedBackdrop() {
        return backdrop.getLayerType() == LAYER_TYPE_SOFTWARE;
    }
    private HomeSearch search;
    private int kind, pointer = -1, ime;
    private boolean captured, closing, blur, restoreStatus, searchShown;
    private final ValueAnimator animation = ValueAnimator.ofFloat(0, 1);
    private boolean animating;
    private View editBar;
    private long editStart;
    boolean editing() {
        return editBar != null;
    }
    long editElapsed() {
        return editBar == null || h.reduced ? -1 : SystemClock.uptimeMillis() - editStart;
    }
    private final Runnable exitEdit = () -> edit(false);

    PanelHost(Home home) {
        super(home);
        h = home;
        edge = new ControlPosition(home);
        slop = ViewConfiguration.get(home).getScaledTouchSlop();
        // One Android clock per host. Native code owns the curve and
        // position. cancel() also calls onAnimationEnd synchronously.
        animation.setInterpolator(new LinearInterpolator());
        animation.addUpdateListener(a -> {
            if (!animating || a.getAnimatedFraction() >= 1) return;
            if (h.reduced) {
                a.end();
                return;
            }
            if (step(FRAME, a.getAnimatedFraction(), 0, 0, 0, false) == DRAW)
                display();
        });
        animation.addListener(new AnimatorListenerAdapter() {
            @Override public void onAnimationEnd(Animator a) {
                if (animating)
                    finish(!closing);
            }
        });
        addView(h.slots);
        setWillNotDraw(false);
    }
    @Override
    protected void onDraw(Canvas c) {
        super.onDraw(c);
        if (panel == null || obscured)
            return;
        area.set(0, 0, getWidth(), getHeight());
        Bitmap background = h.surface.wallpaper;
        if (background == null)
            c.drawColor(h.fast() ? Surface.FAST_BG : 0xff1c3460);
        else
            c.drawBitmap(background, null, area, filter);
    }
    private final View backdrop = new View(getContext()) {
        // One bitmap or one fill. Alpha can be applied to that draw directly,
        // avoiding a temporary full-screen layer on each slide.
        @Override public boolean hasOverlappingRendering() { return false; }
        @Override
        protected void onDraw(Canvas c) {
            Bitmap soft = h.aero() ? h.surface.wallpaper : h.surface.softened;
            if (soft != null && blur) {
                area.set(0, 0, getWidth(), getHeight());
                c.drawBitmap(soft, null, area, dimmed);
            } else {
                c.drawColor(h.fast() ? Surface.FAST_BG : 0xbe000000);
            }
        }
    };

    @Override protected boolean drawChild(Canvas c, View child, long time) {
        // A software ViewGroup can rasterize the entire workspace into a
        // temporary alpha layer even when the opaque panel covers it.
        if (child == h.slots && obscured && !c.isHardwareAccelerated()) return false;
        return super.drawChild(c, child, time);
    }

    @Override protected void dispatchDraw(Canvas c) {
        ShelfWork work = obscured && shelf != null && !c.isHardwareAccelerated() ? shelf.work : null;
        long start = work == null ? 0 : work.begin();
        super.dispatchDraw(c);
        if (work != null) work.finish(start);
        if (panel == null && editBar == null)
            edge.draw(c);
    }
    void updateControlEdge() {
        edge.update();
        invalidate();
    }

    void backgroundChanged() {
        if (panel != null) {
            updateBackdrop(true);
            GlassPane.reposition(panel);
        }
        backdrop.invalidate();
        invalidate();
    }

    // On a direct CPU canvas, drawing a software layer is a bitmap blit.
    // Keep one scaled, tinted wallpaper until its source or bounds change.
    void cacheCanvas() {
        if (panel == null || isHardwareAccelerated()) return;
        int plan = h.powerBudget.layersForCanvas(getWidth(), getHeight(),
            shelf == null ? 0 : shelf.span, shelf == null ? 0 : shelf.rowPitch(), false);
        if (blur && (plan & PowerBudget.BACKDROP) != 0)
            backdrop.setLayerType(LAYER_TYPE_SOFTWARE, null);
        if (cachedBackdrop()) updateCopy();
        if (shelf != null) shelf.cacheRows(plan & 0xffff);
    }
    void trimCanvas(boolean running) {
        if (shelf != null) {
            int limit = running && h.fast() && backdrop.isShown() && !isHardwareAccelerated()
                ? h.powerBudget.layersForCanvas(getWidth(), getHeight(), shelf.span, shelf.rowPitch(), true)
                : 0;
            shelf.trimRows(limit);
        }
        if (shelf == null && h.surface.libraryBackdrop != null) h.surface.libraryBackdrop.trim();
        if (!cachedBackdrop()) return;
        // A running trim can arrive during the opening slide, before the
        // shelf covers Home. Only keep an existing, visible layer.
        if (running && shelf != null && backdrop.isShown() && !isHardwareAccelerated()
                && h.powerBudget.layersForCanvas(getWidth(), getHeight(), 0, 0, true) != 0)
            return;
        copying = false;
        backdrop.setLayerType(LAYER_TYPE_NONE, null);
    }
    @Override protected void onSizeChanged(int w, int h, int oldWidth, int oldHeight) {
        super.onSizeChanged(w, h, oldWidth, oldHeight);
        if (panel != null && !isHardwareAccelerated()) {
            trimCanvas(false);
            cacheCanvas();
        }
    }

    private void pad() {
        if (panel == null)
            return;
        Surface s = h.surface;
        // The grouped library scrolls under the navigation handle. Its
        // content has end padding so the last label still scrolls clear.
        int bottom = bottomInset(kind, s.bottom, ime);
        panel.setPadding(s.left, s.top, s.right, bottom);
    }
    @Override
    public WindowInsets onApplyWindowInsets(WindowInsets in) {
        if (Build.VERSION.SDK_INT >= 30)
            ime = in.getInsets(WindowInsets.Type.ime()).bottom;
        pad();
        return super.onApplyWindowInsets(in);
    }
    private void mount(int type) {
        if (panel != null)
            return;
        long start = android.os.SystemClock.elapsedRealtimeNanos();
        kind = type;
        obscured = false;
        dimmed.setColorFilter(new PorterDuffColorFilter(
            state.getInt(TINT_BYTES), PorterDuff.Mode.SRC_ATOP));
        blur = h.blur() || h.lite();
        panel = h.column();
        panel.setFocusableInTouchMode(true);
        panel.setClickable(true);
        if (Build.VERSION.SDK_INT >= 28)
            panel.setAccessibilityPaneTitle(TITLES[state.get(TITLE)]);
        pad();
        if (type == LIBRARY)
            shelf = h.populateLibrary(panel);
        else if (type == SEARCH)
            search = new HomeSearch(h, panel);
        else {
            ScrollView scroll = new SpringScroll(h);
            scroll.setFillViewport(true);
            scroll.setVerticalScrollBarEnabled(false);
            LinearLayout content = h.column();
            scroll.addView(content, -1, -2);
            panel.addView(scroll, -1, -1);
            zero = ZeroPage.attach(h, content);
        }
        h.slots.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
        addView(backdrop, -1, -1);
        addView(panel, -1, -1);
        cacheCanvas();
        h.surface.invalidate();
        panel.requestFocus();
        if (h.traceLoad) {
            h.loaded("panel-mount", start);
            panel.getViewTreeObserver().addOnPreDrawListener(new ViewTreeObserver.OnPreDrawListener() {
                @Override public boolean onPreDraw() {
                    getViewTreeObserver().removeOnPreDrawListener(this);
                    h.loaded("panel-predraw", start);
                    return true;
                }
            });
        }
        requestApplyInsets();
        invalidate();
    }
    private int step(int event, float x, float y, long ms, int target, boolean veto) {
        return panelStep(state, h.ptr, event, slop, target, veto, x, y, ms, h.reduced,
            editBar != null, h.look.v[Look.UP], h.look.v[Look.DOWN], 0, 0);
    }
    private void step(int event) {
        step(event, 0, 0, 0, 0, false);
    }
    private void display() {
        panel.setTranslationX(frame(PANEL_X));
        h.slots.setTranslationX(frame(HOME_X));
        if (state.get(VERTICAL) != 0)
            panel.setTranslationY(frame(PANEL_Y));
        h.slots.setScaleX(frame(SCALE));
        h.slots.setScaleY(frame(SCALE));
        panel.setAlpha(frame(PROGRESS));
        updateBackdrop(false);
    }
    private void updateBackdrop(boolean changed) {
        float value = frame(PROGRESS);
        // A wallpaper can arrive or be trimmed while the panel is stationary.
        boolean sampled = h.fast() || (blur && (h.aero() ? h.surface.wallpaper : h.surface.softened) != null);
        int base = sampled ? SAMPLED : SCRIM;
        if (h.slots.getAlpha() == 0 && state.get(base + REVEAL) != 0)
            h.surface.invalidate();
        // The full-screen scrim follows the playhead. With a wallpaper
        // sample it covers Home by itself, so avoid fading the icons twice.
        backdrop.setAlpha(value);
        boolean covered = state.get(base + COVER) != 0;
        h.slots.setAlpha(state.getFloat(base));
        if (shelf != null) {
            shelf.sliding(state.get(base + SLIDING) != 0, panel.getTranslationX());
            shelf.backdrop(covered, changed);
        }
        if (covered != obscured) {
            obscured = covered;
            invalidate();
        }
        if (cachedBackdrop()) updateCopy();
    }
    private void stop() {
        if (animating) {
            animating = false;
            animation.cancel();
        }
    }
    private void hideKeyboard() {
        if (panel != null)
            h.getSystemService(InputMethodManager.class).hideSoftInputFromWindow(panel.getWindowToken(), 0);
    }
    private static native void releaseLayers();
    private final Runnable reclaimLayers = this::releaseIdleLayers;
    private void releaseIdleLayers() {
        if (!h.optics.isShutdown() && !animating && !captured)
            h.optics.execute(PanelHost::releaseLayers);
    }

    private void finish(boolean open) {
        animating = false;
        if (!open) {
            reset();
            return;
        }
        step(REST);
        display();
        if (shelf != null && h.powerBudget.direct && !h.fast()) {
            removeCallbacks(reclaimLayers);
            postDelayed(reclaimLayers, 250);
        }
        // Recheck layout after settling. Fixed headers use the same layout
        // coordinates throughout the slide and reuse their existing sample.
        GlassPane.reposition(panel);
        if (search != null && !searchShown) {
            searchShown = true;
            EditText field = search.input;
            field.requestFocus();
            field.post(() -> {
                if (search != null && field == search.input && !closing && !captured && !animating
                    && field.isAttachedToWindow() && field.hasFocus())
                    h.getSystemService(InputMethodManager.class).showSoftInput(field, 0);
            });
        }
    }
    private void direct(int target) {
        if (step(DIRECT, 0, 0, 0, target, false) != SETTLE)
            return;
        pointer = -1;
        captured = false;
        if (panel == null) {
            mount(target);
            display();
        }
        settle();
    }
    private void settle() {
        stop();
        closing = state.get(CLOSING) != 0;
        if (closing) {
            searchShown = false;
            hideKeyboard();
        }
        if (h.reduced || state.get(IMMEDIATE) != 0) {
            finish(!closing);
            return;
        }
        animating = true;
        animation.setDuration(state.getInt(DURATION));
        animation.start();
    }
    // Show the real shelf or search page behind the guide. Keep the
    // keyboard closed and never change the saved page or Home order.
    void preview(int type) {
        reset();
        if (type == 0) return;
        if (step(DIRECT, 0, 0, 0, type, false) != SETTLE) return;
        mount(type);
        searchShown = true;
        finish(true);
    }
    void open(int type) {
        if (kind == type && panel != null) {
            if (closing || captured)
                direct(type);
            return;
        }
        h.close();
        direct(type);
    }
    boolean back() {
        int action = backAction(editBar != null, panel == null ? 0 : kind,
            search != null && search.input.length() > 0);
        if (action == BACK_EDIT) {
            edit(false);
            return true;
        }
        if (action == BACK_PASS)
            return false;
        if (zero != null && zero.back())
            return true;
        if (shelf != null && (shelf.closeCategory() || shelf.backToGroups()))
            return true;
        if (action == BACK_CLEAR) {
            search.input.setText("");
            search.input.clearFocus();
            hideKeyboard();
            return true;
        }
        if (search != null)
            search.input.clearFocus();
        direct(0);
        return true;
    }
    boolean reset() {
        boolean changed = panel != null || editBar != null;
        stop();
        edit(false);
        pointer = -1;
        captured = false;
        step(RESET);
        if (panel != null) {
            removeCallbacks(reclaimLayers);
            hideKeyboard();
            display();
            if (zero != null) {
                zero.reset();
                zero = null;
            }
            trimCanvas(false);
            removeView(panel);
            removeView(backdrop);
            panel = null;
            shelf = null;
            search = null;
            searchShown = false;
            h.slots.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_AUTO);
            h.surface.requestFocus();
            h.surface.invalidate();
            invalidate();
        }
        kind = 0;
        closing = false;
        return changed;
    }
    void edit(boolean enabled) {
        if (enabled == (editBar != null))
            return;
        int[] plan = enabled ? EditMotion.Controls.OPEN : EditMotion.Controls.CLOSE;
        if (enabled) {
            if (panel != null)
                reset();
            editStart = SystemClock.uptimeMillis();
            editBar = EditBar.build(h);
            LayoutParams params = new LayoutParams(-1, -2);
            Window window = h.getWindow();
            if (Build.VERSION.SDK_INT >= 30) {
                WindowInsets in = getRootWindowInsets();
                restoreStatus = in != null && in.isVisible(WindowInsets.Type.statusBars());
                if (restoreStatus && window.getInsetsController() != null)
                    window.getInsetsController().hide(WindowInsets.Type.statusBars());
            } else {
                restoreStatus =
                    (window.getAttributes().flags & WindowManager.LayoutParams.FLAG_FULLSCREEN) == 0;
                if (restoreStatus)
                    window.addFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN);
            }
            addView(editBar, params);
            if (!h.reduced) {
                editBar.setAlpha(0);
                SpringMotion.fade(editBar, 1, plan[EditMotion.DURATION], null);
            }
            postDelayed(exitEdit, plan[EditMotion.IDLE]);
        } else {
            removeCallbacks(exitEdit);
            if (restoreStatus) {
                if (Build.VERSION.SDK_INT >= 30) {
                    WindowInsetsController controller = h.getWindow().getInsetsController();
                    if (controller != null)
                        controller.show(WindowInsets.Type.statusBars());
                } else
                    h.getWindow().clearFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN);
                restoreStatus = false;
            }
            removeView(editBar);
            editBar = null;
        }
        h.surface.event(plan[EditMotion.EVENT], 0, 0, 0);
    }
    private void cancelChildren(MotionEvent e) {
        MotionEvent cancel = MotionEvent.obtain(e);
        cancel.setAction(MotionEvent.ACTION_CANCEL);
        super.dispatchTouchEvent(cancel);
        cancel.recycle();
    }
    @Override
    public boolean dispatchTouchEvent(MotionEvent e) {
        int action = e.getActionMasked();
        if (h.shortcuts != null) {
            // Keep the existing pointer stream with Surface through release.
            // A new tap belongs exclusively to the shortcut layer.
            pointer = -1;
            return super.dispatchTouchEvent(e);
        }
        if (action == MotionEvent.ACTION_DOWN) {
            if (editBar != null)
                removeCallbacks(exitEdit);
            if (zero != null)
                zero.stopScroll();
            // Ask children about scrollability only for a fresh dismissal.
            boolean veto = !animating &&
                ((shelf != null && shelf.isCategoryOpen()) || (zero != null && !zero.canDismissLeft())
                 || (search != null && !search.canDismiss()));
            int side = panel == null && editBar == null ? edge.hit(e.getX(), e.getY()) : 0;
            int result = step(DOWN, e.getX(), e.getY(), e.getEventTime(), side, veto);
            pointer = result == BLOCK ? -1 : e.getPointerId(0);
            captured = result == RESUME;
            if (captured)
                stop();
        }
        if (editBar != null && (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL)) {
            removeCallbacks(exitEdit);
            postDelayed(exitEdit, EditMotion.Controls.OPEN[EditMotion.IDLE]);
        }
        if (pointer >= 0) {
            int i = e.findPointerIndex(pointer);
            if (action == MotionEvent.ACTION_POINTER_UP && e.getPointerId(e.getActionIndex()) == pointer
                && i >= 0) {
                int other = i == 0 ? 1 : 0;
                step(SWITCH, e.getX(other), e.getY(other), e.getEventTime(), 0, false);
                pointer = e.getPointerId(other);
            } else if (action == MotionEvent.ACTION_MOVE && i >= 0) {
                // Search runs before child dispatch. Yield the entire stream
                // once a vertical drag starts inside an actual widget view.
                MotionEvent down = captured || panel != null ? null : h.slots.pendingDown();
                int result = panelStep(state, h.ptr, MOVE, slop, down == null ? 0 : 1, false,
                    e.getX(i), e.getY(i), e.getEventTime(), h.reduced, editBar != null,
                    h.look.v[Look.UP], h.look.v[Look.DOWN],
                    down == null ? 0 : e.getX() - down.getX(), down == null ? 0 : e.getY() - down.getY());
                if (result == WIDGET) {
                    h.slots.clearDown();
                    pointer = -1;
                    return super.dispatchTouchEvent(e);
                }
                if (result < 0) {
                    pointer = -1;
                    if (result == -SETTLE) {
                        captured = false;
                        settle();
                        return true;
                    }
                    cancelChildren(e);
                    switch (result == -CONTROL ? 3 : h.look.v[-result]) {
                    case 1: open(LIBRARY); break;
                    case 2: open(SEARCH); break;
                    case 3: h.controls(); break;
                    case 4: new Customize(h).show(); break;
                    case 5: h.settings(); break;
                    case 6: open(ZERO); break;
                    }
                    return true;
                }
                switch (result) {
                    case BLOCK: pointer = -1; break;
                    case CAPTURE:
                        cancelChildren(e);
                        captured = true;
                        closing = kind != 0;
                        mount((int) frame(KIND));
                        // Fall through to draw the first captured position.
                    case DRAW: display(); break;
                }
            } else if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL || i < 0) {
                pointer = -1;
                if (captured) {
                    captured = false;
                    int event = action == MotionEvent.ACTION_UP && i >= 0 ? UP : CANCEL;
                    if (step(event, 0, 0, e.getEventTime(), 0, false) == SETTLE)
                        settle();
                    return true;
                }
            }
        }
        return captured || super.dispatchTouchEvent(e);
    }
}
