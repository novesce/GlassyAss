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
    private static native int drawSample(double[] frame, float start, double velocity, boolean on, float fraction);
    private static final int[] LIGHT = new int[256], DARK = new int[256];
    private static final int DURATION_MS = configure(LIGHT, DARK);
    private final int[] track;
    // Position, velocity and LTR/RTL knob bounds. Resting rows never
    // sample the spring individually or allocate a private animation frame.
    private static final double[] OFF = new double[6], ON = new double[6];
    private static native int[] restPlan(double[] off, double[] on);
    // Track index, selection color and radius for off, then on.
    private static final int[] REST = restPlan(OFF, ON);
    private double[] frame = OFF, moving;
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
        if (!animate || h.reduced || select || frame[0] == (on ? ON : OFF)[0]) {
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
        if (fraction >= 1) {
            frame = on ? ON : OFF;
            trackIndex = REST[on ? 3 : 0];
        } else {
            if (moving == null) moving = new double[6];
            frame = moving;
            trackIndex = drawSample(frame, start, startVelocity, on, fraction);
        }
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
            int at = on ? 3 : 0;
            paint.setColor(REST[at + 1]);
            paint.setStyle(on ? Paint.Style.FILL : Paint.Style.STROKE);
            paint.setStrokeWidth(2);
            canvas.drawCircle(0, 0, REST[at + 2], paint);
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
        int side = getLayoutDirection() == LAYOUT_DIRECTION_RTL ? 4 : 2;
        float left = (float)frame[side], right = (float)frame[side + 1];
        paint.setColor(0x18000000);
        canvas.drawRoundRect(left, -10, right, 12, 11, 11, paint);
        paint.setColor(Color.WHITE);
        canvas.drawRoundRect(left, -11, right, 11, 11, 11, paint);
    }
}
