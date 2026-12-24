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

// Own the touch stream above both the workspace and hosted app widgets.
// A panel remains a child of Home from the first captured move through
// settlement, so an unfinished transition can be pulled back at any point.
final class PanelHost extends FrameLayout {
    static final int LIBRARY = 1, SEARCH = 2, ZERO = 3;
    private final Home h;
    private final int slop;
    private final float[] motion = new float[5];
    // Until the route wins, both axes are candidates. Replay recent MOVE
    // samples once into the selected native velocity filter at capture.
    private static final int HISTORY = 16;
    private final float[] pendingX = new float[HISTORY], pendingY = new float[HISTORY];
    private final long[] pendingTime = new long[HISTORY];
    private int samples;
    private float lastDx, lastDy;
    private long lastMove;
    private boolean fromPanel;
    private final Paint filter = new Paint(Paint.FILTER_BITMAP_FLAG);
    private final Paint dimmed = new Paint(Paint.FILTER_BITMAP_FLAG);
    private boolean obscured;
    private final Rect area = new Rect();
    private final android.view.animation.Interpolator tintIn = new PathInterpolator(.76f, .26f, .76f, .26f);
    private final android.view.animation.Interpolator tintOut = new PathInterpolator(.26f, .76f, .26f, .76f);
    private LinearLayout panel;
    private LibraryShelf shelf;
    private ZeroPage zero;
    boolean overlayVisible() {
        return panel != null;
    }
    private EditText search;
    private int kind, edgeMask, pointer = -1, ime;
    private float progress, origin, startX, startY, span;
    private boolean captured, blocked, closing, blur, restoreStatus;
    private ValueAnimator animation;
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
        slop = ViewConfiguration.get(home).getScaledTouchSlop();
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
            c.drawColor(0xff1c3460);
        else
            c.drawBitmap(background, null, area, filter);
    }
    private final View backdrop = new View(getContext()) {
        @Override
        protected void onDraw(Canvas c) {
            Bitmap soft = h.surface.softened;
            if (soft != null && blur) {
                area.set(0, 0, getWidth(), getHeight());
                c.drawBitmap(soft, null, area, dimmed);
            } else {
                c.drawColor(kind == SEARCH ? 0x80000000 : 0x66000000);
            }
        }
    };

    void backgroundChanged() {
        // Once the opaque panel backdrop covers Home, omit the full-size
        // wallpaper beneath it. Re-record both lists if a bake finishes.
        obscured = panel != null && blur && h.surface.softened != null && backdrop.getAlpha() == 1;
        if (shelf != null)
            shelf.backdrop(obscured && progress == 1, true);
        backdrop.invalidate();
        invalidate();
    }

    private void pad() {
        if (panel == null)
            return;
        Surface s = h.surface;
        // The grouped library scrolls under the navigation handle. Its
        // content has end padding so the last label still scrolls clear.
        panel.setPadding(s.left, s.top, s.right, kind == LIBRARY ? ime : Math.max(s.bottom, ime));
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
            kind == SEARCH ? 0x80000000 : 0x66000000, PorterDuff.Mode.SRC_ATOP));
        blur = h.prefs.getBoolean("blur", true);
        span = motion[1];
        panel = h.column();
        panel.setFocusableInTouchMode(true);
        panel.setClickable(true);
        if (Build.VERSION.SDK_INT >= 28)
            panel.setAccessibilityPaneTitle(type == LIBRARY ? "App Library"
                    : type == SEARCH                        ? "Search"
                                                            : "Widgets");
        pad();
        if (type == LIBRARY)
            shelf = h.populateLibrary(panel);
        else if (type == SEARCH)
            search = HomeSearch.populate(h, panel);
        else {
            ScrollView scroll = new ScrollView(h);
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
    private void display(float value) {
        progress = value;
        float x = kind == LIBRARY ? span : kind == ZERO ? -span : 0;
        float scale = 1;
        if (!h.reduced) {
            panel.setTranslationX((1 - value) * x);
            h.slots.setTranslationX(-x * value);
            if (kind == SEARCH) {
                panel.setTranslationY(-.5f * span * (1 - value));
                scale -= .05f * value;
            }
        }
        h.slots.setScaleX(scale);
        h.slots.setScaleY(scale);
        if (h.slots.getAlpha() == 0 && value < 1)
            h.surface.invalidate();
        h.slots.setAlpha(1 - value);
        backdrop.setAlpha(closing ? 1 - tintOut.getInterpolation(1 - value) : tintIn.getInterpolation(value));
        boolean covered = blur && h.surface.softened != null && backdrop.getAlpha() == 1;
        if (shelf != null)
            shelf.backdrop(covered && value == 1, false);
        if (covered != obscured) {
            obscured = covered;
            invalidate();
        }
        panel.setAlpha(value);
    }
    private void stop() {
        if (animation != null) {
            animation.removeAllListeners();
            animation.cancel();
            animation = null;
        }
    }
    private void hideKeyboard() {
        if (panel != null)
            h.getSystemService(InputMethodManager.class).hideSoftInputFromWindow(panel.getWindowToken(), 0);
    }
    private void finish(boolean open) {
        animation = null;
        if (!open) {
            reset();
            return;
        }
        display(1);
        // Re-sample at the resting position after the parent translation.
        GlassPane.reposition(panel);
        if (search != null) {
            EditText field = search;
            field.requestFocus();
            field.post(() -> {
                if (field == search && !closing && !captured && field.isAttachedToWindow() && field.hasFocus())
                    h.getSystemService(InputMethodManager.class).showSoftInput(field, 0);
            });
        }
    }
    private void direct(boolean open) {
        if (animation != null && closing == !open)
            return;
        pointer = -1;
        captured = false;
        fromPanel = !open;
        settle(open, 320, false, false);
    }
    private void settle(boolean open, int ms, boolean fast, boolean interactive) {
        stop();
        closing = !open;
        if (closing)
            hideKeyboard();
        if (h.reduced || ms <= 0 || progress == (open ? 1 : 0)) {
            finish(open);
            return;
        }
        animation = ValueAnimator.ofFloat(progress, open ? 1 : 0);
        animation.setDuration(ms);
        // Direct state changes run the linear property clocks. A released
        // swipe instead drives those clocks with cubic or quintic ease-out.
        if (interactive)
            animation.setInterpolator(new DecelerateInterpolator(fast ? 2.5f : 1.5f));
        else
            animation.setInterpolator(new LinearInterpolator());
        animation.addUpdateListener(a -> {
            float raw = (Float) a.getAnimatedValue();
            if (interactive) {
                int ticks = Math.max(1, (int) (2 * span));
                float elapsed = fromPanel ? 1 - raw : raw;
                float frame = (int) (elapsed * ticks) / (float) ticks;
                display(fromPanel ? 1 - frame : frame);
                // A new DOWN resumes the playhead, not the truncated child clock.
                progress = raw;
            } else
                display(raw);
        });
        animation.addListener(new AnimatorListenerAdapter() {
            @Override
            public void onAnimationEnd(Animator a) {
                finish(open);
            }
        });
        animation.start();
    }
    void open(int type) {
        if (kind == type && panel != null) {
            if (closing || captured)
                direct(true);
            return;
        }
        h.close();
        if (Home.panelMotion(h.ptr, 3, 0, type, 0, slop, 0, 0, 0, motion) == 0)
            return;
        mount(type);
        display(0);
        direct(true);
    }
    boolean back() {
        if (editBar != null) {
            edit(false);
            return true;
        }
        if (panel == null)
            return false;
        if (zero != null && zero.back())
            return true;
        if (shelf != null && (shelf.closeCategory() || shelf.backToGroups()))
            return true;
        if (search != null && search.length() > 0) {
            search.setText("");
            search.clearFocus();
            hideKeyboard();
            return true;
        }
        direct(false);
        return true;
    }
    boolean reset() {
        boolean changed = panel != null || editBar != null;
        stop();
        edit(false);
        pointer = -1;
        captured = false;
        if (panel != null) {
            hideKeyboard();
            display(0);
            if (zero != null) {
                zero.reset();
                zero = null;
            }
            removeView(panel);
            removeView(backdrop);
            panel = null;
            shelf = null;
            search = null;
            h.slots.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_AUTO);
            h.surface.requestFocus();
            h.surface.invalidate();
            invalidate();
        }
        kind = 0;
        progress = 0;
        closing = false;
        return changed;
    }
    void edit(boolean enabled) {
        if (enabled == (editBar != null))
            return;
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
                editBar.animate().alpha(1).setDuration(100).start();
            }
            postDelayed(exitEdit, 30000);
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
        h.surface.event(enabled ? 8 : 9, 0, 0, 0);
    }
    private void cancelChildren(MotionEvent e) {
        MotionEvent cancel = MotionEvent.obtain(e);
        cancel.setAction(MotionEvent.ACTION_CANCEL);
        super.dispatchTouchEvent(cancel);
        cancel.recycle();
    }
    private void resumeDrag() {
        stop();
        captured = true;
        // Retain the original pair of states even if release reversed the
        // direction. Seed displacement without imparting a fling velocity.
        origin = fromPanel ? 1 : 0;
        Home.panelMotion(h.ptr, 3, 0, kind, origin, 0, 0, 0, 0, motion);
        float offset = (progress - origin) * motion[1];
        lastDx = kind == LIBRARY ? -offset : kind == ZERO ? offset : 0;
        lastDy = kind == SEARCH ? offset : 0;
        startX -= lastDx;
        startY -= lastDy;
        Home.panelMotion(h.ptr, 1, 0, kind, origin, 0, lastDx, lastDy, 0, motion);
        if (lastMove > 0)
            Home.panelMotion(h.ptr, 1, 0, kind, origin, 0, lastDx, lastDy, lastMove, motion);
    }
    private void rememberMove(float dx, float dy, long time) {
        int index = samples++ % HISTORY;
        pendingX[index] = dx;
        pendingY[index] = dy;
        pendingTime[index] = time;
    }
    private void replay(int route, float dx, float dy, long time) {
        if (samples == 0)
            return;
        Home.panelMotion(h.ptr, 3, edgeMask, route, origin, slop, dx, dy, 0, motion);
        for (int n = Math.max(0, samples - HISTORY); n < samples; ++n) {
            int i = n % HISTORY;
            Home.panelMotion(h.ptr, 1, edgeMask, route, origin, slop, pendingX[i], pendingY[i], pendingTime[i],
                             motion);
        }
        Home.panelMotion(h.ptr, 1, edgeMask, route, origin, slop, dx, dy, time, motion);
    }
    @Override
    public boolean dispatchTouchEvent(MotionEvent e) {
        int action = e.getActionMasked();
        if (action == MotionEvent.ACTION_DOWN) {
            if (editBar != null) {
                removeCallbacks(exitEdit);
            }
            startX = e.getX();
            startY = e.getY();
            captured = false;
            lastDx = lastDy = 0;
            samples = 0;
            if (lastMove > 0)
                rememberMove(0, 0, lastMove);
            pointer = e.getPointerId(0);
            edgeMask = Home.boundaries(h.ptr);
            // An active transition already owns the route. A scrollable
            // result list only vetoes a fresh dismissal from rest.
            blocked = edgeMask < 0 || (animation == null &&
                ((shelf != null && shelf.isCategoryOpen()) || (zero != null && !zero.canDismissLeft())
                 || (search != null && (search.length() > 0 || panel.getChildAt(0).canScrollVertically(1)))));
            if (animation != null && !blocked)
                resumeDrag();
        }
        if (editBar != null && (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL)) {
            removeCallbacks(exitEdit);
            postDelayed(exitEdit, 30000);
        }
        if (!blocked && pointer >= 0) {
            int i = e.findPointerIndex(pointer);
            if (action == MotionEvent.ACTION_POINTER_UP && e.getPointerId(e.getActionIndex()) == pointer
                && i >= 0) {
                int other = i == 0 ? 1 : 0;
                // POINTER_UP need not carry the coordinates of the last MOVE.
                startX = e.getX(other) - lastDx;
                startY = e.getY(other) - lastDy;
                pointer = e.getPointerId(other);
            } else if (action == MotionEvent.ACTION_MOVE && i >= 0) {
                float dx = e.getX(i) - startX, dy = e.getY(i) - startY;
                lastDx = dx;
                lastDy = dy;
                lastMove = e.getEventTime();
                if (!captured)
                    origin = progress;
                int route = Home.panelMotion(
                    h.ptr, captured ? 1 : 0, edgeMask, kind, origin, slop, dx, dy, lastMove, motion);
                if (route > 0) {
                    if (!captured) {
                        replay(route, dx, dy, lastMove);
                        cancelChildren(e);
                        captured = true;
                        fromPanel = closing = kind != 0;
                        mount(route);
                    }
                    display(motion[0]);
                } else if (Home.boundaries(h.ptr) < 0)
                    blocked = true;
                else
                    rememberMove(dx, dy, lastMove);
            } else if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
                pointer = -1;
                if (captured) {
                    captured = false;
                    Home.panelMotion(h.ptr, 2, edgeMask, kind, origin, slop, 0, 0, e.getEventTime(), motion);
                    display(motion[0]);
                    settle(motion[2] > 0, (int) motion[3], motion[4] > 0, true);
                    return true;
                }
            }
        }
        return captured || super.dispatchTouchEvent(e);
    }
}
