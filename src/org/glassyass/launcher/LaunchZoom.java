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
final class LaunchZoom extends View implements View.OnAttachStateChangeListener,
        ValueAnimator.AnimatorUpdateListener, Runnable {
    // Keep the compact launch.h binding for existing JNI clients.
    private static native float[] plan(int width, int height, float density,
        int x, int y, int tileWidth, int tileHeight);
    private static native float[] startFrame(int width, int height, float density, boolean night, boolean mini,
        int screenX, int screenY, int x, int y, int tileWidth, int tileHeight);
    private static native int sampleFrame(float[] frame, int pos, float fraction);
    private static native long paintFrame(float[] frame, long previous, float fraction, int fill);
    // routes.h supplies the clock settings and one reusable Canvas record.
    private static final int DURATION = 0, HANDOFF = 1, DEADLINE = 2, CLEANUP = 3, FILL = 4,
        HEADER = 5, BACKDROP = 10, ICON_ALPHA = 11, INITIAL_ALPHA = 16;
    private final Home home;
    private final ViewGroup host;
    private final ViewTreeObserver observer;
    private final Bitmap image;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final RectF icon = new RectF();
    private final float[] frame;
    private final ValueAnimator clock = ValueAnimator.ofFloat(0, 1);
    private final ViewTreeObserver.OnWindowFocusChangeListener focusListener = focused -> {
        if (!focused && waiting()) remove();
    };
    private Runnable pending;
    // High word is the last route offset, low word is the rounded surface ARGB.
    private long layers = (long) HEADER << 32;

    static boolean start(Home home, Rect source, Bitmap image, boolean mini, Runnable open) {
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
        float[] rows = startFrame(root.getWidth(), root.getHeight(), home.density,
            mini || mode == Configuration.UI_MODE_NIGHT_YES, mini, screen[0], screen[1],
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
        home.ui.postDelayed(zoom, (int) rows[DEADLINE]);
        zoom.clock.start();
        return true;
    }

    private LaunchZoom(Home h, ViewGroup root, Bitmap bitmap, float[] rows, Runnable open) {
        super(h);
        home = h;
        host = root;
        observer = root.getViewTreeObserver();
        image = bitmap;
        frame = rows;
        // startFrame still supplies the original icon-only route record.
        frame[ICON_ALPHA] = frame[INITIAL_ALPHA];
        pending = open;
        clock.setDuration((int) frame[DURATION]);
        clock.setInterpolator(null); // The GNU23 curve already includes easing.
        clock.addUpdateListener(this);
    }

    @Override public void onAnimationUpdate(ValueAnimator animator) {
        if (home.zoom != this) return;
        float t = animator.getAnimatedFraction();
        updateFrame(t);
        if (pending != null && t >= frame[HANDOFF]) handoff();
    }

    private void updateFrame(float fraction) {
        long next = paintFrame(frame, layers, fraction, (int) frame[FILL]);
        if (next < 0) return;
        layers = next;
        invalidate();
    }

    boolean waiting() { return pending != null; }

    // Only one timeout is armed. Handoff replaces the launch deadline with
    // cleanup after clearing pending, on the same UI thread.
    @Override public void run() {
        if (home.zoom != this) return;
        if (pending == null) {
            // A declined launch can leave Home focused without a pause/resume.
            if (host.hasWindowFocus()) home.leavingPanel = false;
            remove();
            return;
        }
        // Don't replay stale frames over a task that's already opening.
        clock.cancel();
        updateFrame(1);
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
        home.ui.removeCallbacks(this);
        home.ui.postDelayed(this, (int) frame[CLEANUP]);
        send.run();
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
        home.ui.removeCallbacks(this);
        clock.cancel();
        host.getOverlay().remove(this);
    }

    @Override protected void onDraw(Canvas canvas) {
        int backdrop = (int) frame[BACKDROP], surface = (int) layers;
        if (backdrop != 0) canvas.drawColor(backdrop);
        if (surface != 0) {
            paint.setColor(surface);
            canvas.drawRoundRect(frame[5], frame[6], frame[7], frame[8], frame[9], frame[9], paint);
        }
        int opacity = (int) frame[ICON_ALPHA];
        if (opacity == 0 || image.isRecycled()) return;
        paint.setAlpha(opacity);
        icon.set(frame[12], frame[13], frame[14], frame[15]);
        canvas.drawBitmap(image, null, icon, paint);
    }
}
