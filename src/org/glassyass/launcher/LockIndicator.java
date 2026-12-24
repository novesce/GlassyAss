// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.animation.ValueAnimator;
import android.graphics.*;
import android.view.View;
import android.view.animation.LinearInterpolator;

// The switch owns its touch target. In multi-select the parent owns the check mark.
final class LockIndicator extends View {
    static final int BLUE = 0xff007aff;
    private final Home h;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private static native int configure(int[] light, int[] dark);
    private static native int sample(double[] frame, float start, double velocity, boolean on, float fraction);
    private static final int[] LIGHT = new int[256], DARK = new int[256];
    private static final int DURATION_MS = configure(LIGHT, DARK);
    private final int[] track;
    private final double[] frame = new double[3]; // Position, velocity, displayed knob progress.
    private int trackIndex;
    private boolean selection, on;
    private float start;
    private double startVelocity;
    private ValueAnimator motion;

    LockIndicator(Home home, boolean dark) {
        super(home);
        h = home;
        track = dark ? DARK : LIGHT;
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
    }

    void bind(boolean select, boolean on, boolean animate) {
        selection = select;
        if (motion != null)
            motion.cancel();
        this.on = on;
        if (!animate || h.reduced || select || frame[0] == (on ? 1 : 0)) {
            update(1);
            return;
        }
        // Capture the last physical sample, including velocity, before restarting.
        start = (float)frame[0];
        startVelocity = frame[1];
        if (motion == null) {
            motion = ValueAnimator.ofFloat(0, 1);
            motion.setDuration(DURATION_MS);
            motion.setInterpolator(new LinearInterpolator());
            motion.addUpdateListener(a -> update(a.getAnimatedFraction()));
        }
        motion.start();
    }

    private void update(float fraction) {
        trackIndex = sample(frame, start, startVelocity, on, fraction);
        invalidate();
    }

    @Override
    protected void onDetachedFromWindow() {
        if (motion != null && motion.isStarted()) {
            motion.cancel();
            update(1);
        }
        super.onDetachedFromWindow();
    }

    @Override
    protected void onDraw(Canvas canvas) {
        canvas.translate(getWidth() * .5f, getHeight() * .5f);
        canvas.scale(h.density, h.density);
        if (selection) {
            paint.setColor(on ? BLUE : 0x808b8b8b);
            paint.setStyle(on ? Paint.Style.FILL : Paint.Style.STROKE);
            paint.setStrokeWidth(2);
            canvas.drawCircle(0, 0, on ? 10 : 9, paint);
            if (on) {
                paint.setColor(Color.WHITE);
                paint.setStrokeCap(Paint.Cap.ROUND);
                canvas.drawLine(-4, 0, -1, 3, paint);
                canvas.drawLine(-1, 3, 5, -3, paint);
            }
            return;
        }
        paint.setStyle(Paint.Style.FILL);
        paint.setColor(track[trackIndex]);
        canvas.drawRoundRect(-30, -13, 30, 13, 13, 13, paint);
        float progress = (float)frame[2];
        float left = -28 + 21 * (getLayoutDirection() == LAYOUT_DIRECTION_RTL ? 1 - progress : progress);
        paint.setColor(0x18000000);
        canvas.drawRoundRect(left, -10, left + 35, 12, 11, 11, paint);
        paint.setColor(Color.WHITE);
        canvas.drawRoundRect(left, -11, left + 35, 11, 11, 11, paint);
    }
}
