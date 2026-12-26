// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.animation.ValueAnimator;
import android.content.res.Configuration;
import android.graphics.*;
import android.view.View;
import android.view.ViewGroup;
import android.view.ViewTreeObserver;

// A launcher-owned surface, drawn only in the window the icon came from.
// Android can ignore cross-task scale requests. Never draw over the target
// app or use a screenshot of it to simulate a running window.
final class LaunchZoom extends View implements View.OnAttachStateChangeListener {
    // Keep the compact launch.h binding for existing JNI clients.
    private static native float[] plan(int width, int height, float density,
        int x, int y, int tileWidth, int tileHeight);
    private static native float[] timeline(int width, int height, float density, boolean night,
        int screenX, int screenY, int x, int y, int tileWidth, int tileHeight);
    // routes.h supplies the clock settings and complete Canvas records.
    private static final int DURATION = 0, HANDOFF = 1, DEADLINE = 2, CLEANUP = 3, FILL = 4,
        HEADER = 5, STRIDE = 11;
    private final Home home;
    private final ViewGroup host;
    private final ViewTreeObserver observer;
    private final Bitmap image;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final RectF icon = new RectF();
    private final float[] frames;
    private final int fill;
    private final ValueAnimator clock = ValueAnimator.ofFloat(0, 1);
    private final Runnable deadline = this::finishLate;
    private final Runnable cleanup = this::expire;
    private final ViewTreeObserver.OnWindowFocusChangeListener focusListener = focused -> {
        if (!focused && waiting()) remove();
    };
    private Runnable pending;
    private int pos = HEADER;

    static boolean start(Home home, Rect source, Bitmap image, Runnable open) {
        // Returning false asks Home to launch immediately. Consume a
        // duplicate request without replacing the active overlay.
        if (home.zoom != null) return true;
        if (source == null || home.reduced) return false;
        View root = home.popup != null && home.popup.isShowing()
            ? home.popup.getWindow().getDecorView() : home.getWindow().getDecorView();
        if (!(root instanceof ViewGroup) || !root.isAttachedToWindow() || !root.hasWindowFocus()
                || image == null || image.isRecycled() || !ValueAnimator.areAnimatorsEnabled()) return false;
        int[] screen = new int[2];
        root.getLocationOnScreen(screen);
        int mode = home.getResources().getConfiguration().uiMode & Configuration.UI_MODE_NIGHT_MASK;
        float[] rows = timeline(root.getWidth(), root.getHeight(), home.density,
            mode == Configuration.UI_MODE_NIGHT_YES, screen[0], screen[1],
            source.left, source.top, source.width(), source.height());
        if (rows == null) return false;
        LaunchZoom zoom = new LaunchZoom(home, (ViewGroup)root, image, rows, open);
        home.zoom = zoom;
        zoom.layout(0, 0, root.getWidth(), root.getHeight());
        zoom.host.getOverlay().add(zoom);
        root.addOnAttachStateChangeListener(zoom);
        zoom.observer.addOnWindowFocusChangeListener(zoom.focusListener);
        // Home blocks touch while this overlay owns the launch. Don't let
        // a stalled frame clock or a slow animator scale block dispatch.
        home.ui.postDelayed(zoom.deadline, (int) rows[DEADLINE]);
        zoom.clock.start();
        return true;
    }

    private LaunchZoom(Home h, ViewGroup root, Bitmap bitmap, float[] rows, Runnable open) {
        super(h);
        home = h;
        host = root;
        observer = root.getViewTreeObserver();
        image = bitmap;
        frames = rows;
        pending = open;
        fill = (int) frames[FILL];
        int duration = (int) frames[DURATION];
        clock.setDuration(duration);
        clock.setInterpolator(null); // The GNU23 table already includes easing.
        clock.addUpdateListener(a -> {
            if (home.zoom != this) return;
            float t = a.getAnimatedFraction();
            int next = HEADER + Math.round(t * duration) * STRIDE;
            if (pos != next) {
                pos = next;
                invalidate();
            }
            if (pending != null && t >= frames[HANDOFF]) handoff();
        });
    }

    boolean waiting() { return pending != null; }

    private void finishLate() {
        if (home.zoom != this || pending == null) return;
        // Don't replay stale frames over a task that's already opening.
        clock.cancel();
        pos = frames.length - STRIDE;
        invalidate();
        handoff();
    }

    private void handoff() {
        if (home.zoom != this || pending == null) return;
        if (!host.isAttachedToWindow() || !host.hasWindowFocus() || home.isFinishing() || home.isDestroyed()) {
            remove();
            return;
        }
        // Disarm both paths before invoking Home. A failed intent can
        // synchronously remove this overlay from inside the callback.
        Runnable send = pending;
        pending = null;
        home.ui.removeCallbacks(deadline);
        home.ui.postDelayed(cleanup, (int) frames[CLEANUP]);
        send.run();
    }

    private void expire() {
        if (home.zoom != this) return;
        // A declined launch may leave Home focused without a pause/resume.
        if (host.hasWindowFocus()) home.leavingPanel = false;
        remove();
    }

    @Override public void onViewAttachedToWindow(View view) {}
    @Override public void onViewDetachedFromWindow(View view) { remove(); }

    void remove() {
        if (home.zoom != this) return;
        home.zoom = null;
        if (pending != null) home.leavingPanel = false;
        pending = null;
        host.removeOnAttachStateChangeListener(this);
        if (observer.isAlive()) observer.removeOnWindowFocusChangeListener(focusListener);
        home.ui.removeCallbacks(deadline);
        home.ui.removeCallbacks(cleanup);
        clock.cancel();
        host.getOverlay().remove(this);
    }

    @Override protected void onDraw(Canvas canvas) {
        int i = pos;
        float l = frames[i], t = frames[i+1], r = frames[i+2], b = frames[i+3];
        float radius = frames[i+4];
        if (i == frames.length - STRIDE) {
            canvas.drawColor(fill);
        } else if (i != HEADER) {
            canvas.drawColor((int)frames[i+5] << 24);
            paint.setColor(fill);
            paint.setAlpha((int)frames[i+6]);
            canvas.drawRoundRect(l, t, r, b, radius, radius, paint);
        }
        if (image.isRecycled()) return;
        paint.setAlpha(255);
        icon.set(frames[i+7], frames[i+8], frames[i+9], frames[i+10]);
        canvas.drawBitmap(image, null, icon, paint);
    }
}
