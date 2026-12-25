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
    private static native float[] plan(int width, int height, float density,
        int x, int y, int tileWidth, int tileHeight);
    private static final int STRIDE = 8; // ZOOM_FIELDS in launch.h
    private static final int HANDOFF_LIMIT_MS = 300;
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
    private int pos;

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
        float[] rows = plan(root.getWidth(), root.getHeight(), home.density,
            source.left - screen[0], source.top - screen[1], source.width(), source.height());
        if (rows == null) return false;
        LaunchZoom zoom = new LaunchZoom(home, (ViewGroup)root, image, rows, open);
        home.zoom = zoom;
        zoom.layout(0, 0, root.getWidth(), root.getHeight());
        zoom.host.getOverlay().add(zoom);
        root.addOnAttachStateChangeListener(zoom);
        zoom.observer.addOnWindowFocusChangeListener(zoom.focusListener);
        // Home blocks touch while this overlay owns the launch. Don't let
        // a stalled frame clock or a slow animator scale block dispatch.
        home.ui.postDelayed(zoom.deadline, HANDOFF_LIMIT_MS);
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
        int mode = getResources().getConfiguration().uiMode & Configuration.UI_MODE_NIGHT_MASK;
        fill = mode == Configuration.UI_MODE_NIGHT_YES ? 0xff18181b : 0xfff9f9fb;
        int duration = frames.length / STRIDE - 1;
        clock.setDuration(duration);
        clock.setInterpolator(null); // The GNU23 table already includes easing.
        clock.addUpdateListener(a -> {
            if (home.zoom != this) return;
            float t = a.getAnimatedFraction();
            int next = Math.round(t * duration) * STRIDE;
            if (pos != next) {
                pos = next;
                invalidate();
            }
            if (pending != null && t >= 2f / 3) handoff();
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
        home.ui.postDelayed(cleanup, 900);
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
        float radius = frames[i+4], half = frames[i+5] * .5f;
        float cx = (l+r) * .5f, cy = (t+b) * .5f;
        if (i == frames.length - STRIDE) {
            canvas.drawColor(fill);
        } else if (i != 0) {
            canvas.drawColor((int)frames[i+6] << 24);
            paint.setColor(fill);
            paint.setAlpha((int)frames[i+7]);
            canvas.drawRoundRect(l, t, r, b, radius, radius, paint);
        }
        if (image.isRecycled()) return;
        paint.setAlpha(255);
        icon.set(cx-half, cy-half, cx+half, cy+half);
        canvas.drawBitmap(image, null, icon, paint);
    }
}
