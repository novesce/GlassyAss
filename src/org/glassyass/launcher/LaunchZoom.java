// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.animation.ValueAnimator;
import android.content.res.Configuration;
import android.graphics.*;
import android.view.View;
import android.view.ViewGroup;

// A launcher-owned surface, drawn only in the window the icon came from.
// Android can ignore cross-task scale requests. Never draw over the target
// app or use a screenshot of it to simulate a running window.
final class LaunchZoom extends View {
    private static native float[] plan(int width, int height, float density,
        int x, int y, int tileWidth, int tileHeight);
    private static final int STRIDE = 8; // ZOOM_FIELDS in launch.h
    private final Home home;
    private final ViewGroup host;
    private final Bitmap image;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final RectF icon = new RectF();
    private final float[] frames;
    private final int fill;
    private final ValueAnimator clock = ValueAnimator.ofFloat(0, 1);
    private final Runnable cleanup = this::remove;
    private Runnable pending;
    private int pos;

    static boolean start(Home home, Rect source, Bitmap image, Runnable open) {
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
        zoom.clock.start();
        return true;
    }

    private LaunchZoom(Home h, ViewGroup root, Bitmap bitmap, float[] rows, Runnable open) {
        super(h);
        home = h;
        host = root;
        image = bitmap;
        frames = rows;
        pending = open;
        int mode = getResources().getConfiguration().uiMode & Configuration.UI_MODE_NIGHT_MASK;
        fill = mode == Configuration.UI_MODE_NIGHT_YES ? 0xff18181b : 0xfff9f9fb;
        int duration = frames.length / STRIDE - 1;
        clock.setDuration(duration);
        clock.setInterpolator(null); // The C11 table already includes easing.
        clock.addUpdateListener(a -> {
            float t = a.getAnimatedFraction();
            pos = Math.round(t * duration) * STRIDE;
            invalidate();
            // At 2/3 time the surface has covered 96% of the distance.
            // Let Android start the task while the remaining frames finish.
            if (pending != null && t >= 2f / 3) {
                if (!host.isAttachedToWindow() || !host.hasWindowFocus() || h.isFinishing()) {
                    remove();
                    return;
                }
                Runnable send = pending;
                pending = null;
                // An app may decline the intent without ever hiding Home.
                h.ui.postDelayed(cleanup, 900);
                send.run();
            }
        });
    }

    boolean waiting() { return pending != null; }

    void remove() {
        if (home.zoom != this) return;
        home.zoom = null;
        if (pending != null) home.leavingPanel = false;
        pending = null;
        home.ui.removeCallbacks(cleanup);
        clock.cancel();
        host.getOverlay().remove(this);
    }

    @Override protected void onDraw(Canvas canvas) {
        int i = pos;
        float l = frames[i], t = frames[i+1], r = frames[i+2], b = frames[i+3];
        float radius = frames[i+4], half = frames[i+5] * .5f;
        float cx = (l+r) * .5f, cy = (t+b) * .5f;
        canvas.drawColor((int)frames[i+6] << 24);
        paint.setColor(fill);
        paint.setAlpha((int)frames[i+7]);
        canvas.drawRoundRect(l, t, r, b, radius, radius, paint);
        paint.setAlpha(255);
        icon.set(cx-half, cy-half, cx+half, cy+half);
        canvas.drawBitmap(image, null, icon, paint);
    }
}
