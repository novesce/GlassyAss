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
    private static final double OMEGA = Math.sqrt(1500);
    private static final int[] LIGHT = trackColors(false), DARK = trackColors(true);
    private final int[] track;
    private boolean selection;
    private float position, target;
    private double velocity, displacement, coefficient;
    private ValueAnimator motion;

    LockIndicator(Home home, boolean dark) {
        super(home);
        h = home;
        track = dark ? DARK : LIGHT;
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
    }

    // Oklab interpolation is linear in cube-root LMS. The three endpoints below
    // correspond to sRGB #787880, #34c759 and #30d158. Build once for all rows.
    private static int[] trackColors(boolean dark) {
        int[] colors = new int[256];
        for (int i = 0; i < colors.length; i++) {
            double t = i / 255.0;
            double l = cube(.57414573 * (1 - t) + (dark ? .71083047 : .68796278) * t);
            double m = cube(.57572778 * (1 - t) + (dark ? .76673815 : .74093986) * t);
            double s = cube(.59010168 * (1 - t) + (dark ? .62463312 : .60989426) * t);
            colors[i] = Color.argb((int)Math.round(41 + 214 * t),
                srgb(4.07674166 * l - 3.30771159 * m + .23096993 * s),
                srgb(-1.268438 * l + 2.6097574 * m - .3413194 * s),
                srgb(-.00419609 * l - .70341861 * m + 1.7076147 * s));
        }
        return colors;
    }

    private static double cube(double x) {
        return x * x * x;
    }
    private static int srgb(double x) {
        double c = x <= .0031308 ? 12.92 * x : 1.055 * Math.pow(x, 1 / 2.4) - .055;
        return (int)Math.round(255 * Math.max(0, Math.min(1, c)));
    }

    void bind(boolean select, boolean on, boolean animate) {
        selection = select;
        if (motion != null)
            motion.cancel();
        target = on ? 1 : 0;
        if (!animate || h.reduced || select || target == position) {
            settle();
            return;
        }
        // Critical damping with unit mass. Preserve velocity on an interrupted tap.
        displacement = position - target;
        coefficient = velocity + OMEGA * displacement;
        if (motion == null) {
            motion = ValueAnimator.ofFloat(0, 1);
            motion.setDuration(172);
            motion.setInterpolator(new LinearInterpolator());
            motion.addUpdateListener(a -> {
                double t = .172 * a.getAnimatedFraction();
                if (a.getAnimatedFraction() >= 1) {
                    settle();
                    return;
                }
                double decay = Math.exp(-OMEGA * t);
                double shift = (displacement + coefficient * t) * decay;
                position = (float)(target + shift);
                velocity = coefficient * decay - OMEGA * shift;
                invalidate();
            });
        }
        motion.start();
    }

    private void settle() {
        position = target;
        velocity = 0;
        invalidate();
    }

    @Override
    protected void onDetachedFromWindow() {
        if (motion != null && motion.isStarted()) {
            motion.cancel();
            settle();
        }
        super.onDetachedFromWindow();
    }

    @Override
    protected void onDraw(Canvas canvas) {
        canvas.translate(getWidth() * .5f, getHeight() * .5f);
        canvas.scale(h.density, h.density);
        if (selection) {
            boolean marked = position == 1;
            paint.setColor(marked ? BLUE : 0x808b8b8b);
            paint.setStyle(marked ? Paint.Style.FILL : Paint.Style.STROKE);
            paint.setStrokeWidth(2);
            canvas.drawCircle(0, 0, marked ? 10 : 9, paint);
            if (marked) {
                paint.setColor(Color.WHITE);
                paint.setStrokeCap(Paint.Cap.ROUND);
                canvas.drawLine(-4, 0, -1, 3, paint);
                canvas.drawLine(-1, 3, 5, -3, paint);
            }
            return;
        }
        paint.setStyle(Paint.Style.FILL);
        float progress = Math.max(0, Math.min(1, position));
        paint.setColor(track[Math.round(progress * 255)]);
        canvas.drawRoundRect(-30, -13, 30, 13, 13, 13, paint);
        // The 21 dp knob travel settles at 0.4 dp. Color continues to 1% error.
        if (Math.abs(progress - target) * 21 <= .4f && Math.abs(velocity) < 1)
            progress = target;
        float left = -28 + 21 * (getLayoutDirection() == LAYOUT_DIRECTION_RTL ? 1 - progress : progress);
        paint.setColor(0x18000000);
        canvas.drawRoundRect(left, -10, left + 35, 12, 11, 11, paint);
        paint.setColor(Color.WHITE);
        canvas.drawRoundRect(left, -11, left + 35, 11, 11, 11, paint);
    }
}
