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
    private Paint paint, movingPaint;
    private static native int configure(int[] light, int[] dark);
    private static native int sample(double[] frame, float start, double velocity, boolean on, float fraction);
    private static native int drawSample(double[] frame, float start, double velocity, boolean on, float fraction);
    private static final int[] LIGHT = new int[256], DARK = new int[256];
    private static final int DURATION_MS = configure(LIGHT, DARK);
    private final int[] track;
    // Position, velocity and LTR/RTL knob bounds. Resting rows never
    // sample the spring individually or allocate a private animation frame.
    private static final double[] OFF = new double[9], ON = new double[9];
    // Rest frames append track index, selection color and radius.
    private static native void restPlan(double[] off, double[] on);
    static { restPlan(OFF, ON); }
    private double[] frame = OFF, moving;
    // Share immutable endpoint paints across the entire list. An animated
    // switch gets its own mutable track paint alongside the spring sample.
    private static final Paint[] CHECK = {
        LockPanel.markPaint((int)OFF[7], Paint.Style.STROKE),
        LockPanel.markPaint((int)ON[7], Paint.Style.FILL)
    };
    private static Paint[] resting(int[] colors) {
        return new Paint[]{LockPanel.fillPaint(colors[(int)OFF[6]]), LockPanel.fillPaint(colors[(int)ON[6]])};
    }
    private static final Paint[] LIGHT_REST = resting(LIGHT), DARK_REST = resting(DARK);
    private final Paint[] rest;
    // Program indices in lock_indicator_art, independent of track colors.
    private static final int UNCHECKED = 0, CHECKED = 1, SWITCH = 2;
    private int program = SWITCH;
    private float cx, cy;
    private boolean on;
    private float start;
    private double startVelocity;
    private ValueAnimator motion;

    LockIndicator(Home home, boolean dark) {
        super(home);
        h = home;
        track = dark ? DARK : LIGHT;
        rest = dark ? DARK_REST : LIGHT_REST;
        paint = rest[0];
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
    }

    void bind(boolean select, boolean on, boolean animate) {
        program = select ? (on ? CHECKED : UNCHECKED) : SWITCH;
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
            paint = program == SWITCH ? rest[on ? 1 : 0] : CHECK[program];
        } else {
            if (moving == null) {
                moving = new double[6];
                movingPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
            }
            frame = moving;
            paint = movingPaint;
            paint.setColor(track[drawSample(frame, start, startVelocity, on, fraction)]);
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
    protected void onSizeChanged(int w, int height, int oldW, int oldH) {
        cx = w * .5f;
        cy = height * .5f;
    }

    @Override
    protected void onDraw(Canvas canvas) {
        canvas.translate(cx, cy);
        canvas.scale(h.density, h.density);
        int side = program == SWITCH && getLayoutDirection() == LAYOUT_DIRECTION_RTL ? 4 : 2;
        LockPanel.drawIndicator(canvas, program, paint, (float)frame[side], (float)frame[side + 1]);
    }
}
