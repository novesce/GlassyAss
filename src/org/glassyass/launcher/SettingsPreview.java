// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.animation.ValueAnimator;
import android.content.res.Configuration;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.view.Gravity;
import android.view.View;
import android.widget.FrameLayout;

// A two-page miniature. No app contents or wallpaper capture is needed.
final class SettingsPreview extends FrameLayout {
    private final Home h;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private int columns = 4;
    private ValueAnimator motion;

    SettingsPreview(Home home, boolean dark, boolean transitions) {
        super(home);
        h = home;
        if (!transitions)
            columns = h.surface.gridColumns;
        setBackground(h.rounded(dark ? 0xff434343 : 0xffe8e8e8, 16));
        setClipToOutline(true);
        paint.setColor(dark ? 0xff202020 : 0xffffffff);
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
        for (int i = 0; i < (transitions ? 2 : 1); i++) {
            addView(new View(home) {
                @Override protected void onDraw(Canvas canvas) {
                    float step = getWidth() / (columns + 2f / 3);
                    float side = step * 2 / 3, pad = step * .5f;
                    float top = step * 2 / 3;
                    if (transitions || h.widgets) {
                        float widget = step + side;
                        for (int k = 0; k < 2; k++) {
                            if (!transitions && (h.slots.mask() & (1 << k)) == 0)
                                continue;
                            float x = k == 0 ? pad : getWidth() - pad - widget;
                            canvas.drawRoundRect(x, top, x + widget, top + widget, side * .44f, side * .44f, paint);
                        }
                        top += step * 13 / 6;
                    }
                    float radius = side * .21f;
                    for (float y = top; y + side < getHeight() - step / 3; y += step * 7 / 6) {
                        for (int col = 0; col < columns; col++) {
                            float x = pad + col * step;
                            canvas.drawRoundRect(x, y, x + side, y + side, radius, radius, paint);
                        }
                    }
                }
            }, new LayoutParams(-1, -1, Gravity.CENTER));
        }
        if (transitions)
            getChildAt(1).setVisibility(INVISIBLE);
    }

    void columns(int count) {
        Configuration config = getResources().getConfiguration();
        boolean tablet = config.smallestScreenWidthDp >= 500 || config.screenWidthDp >= 600;
        columns = count == 0 ? (tablet ? 5 : 4) : count;
        getChildAt(0).invalidate();
    }

    void play(int effect) {
        if (motion != null)
            motion.cancel();
        if (h.reduced || !isAttachedToWindow() || getWidth() == 0)
            return;
        getChildAt(1).setVisibility(VISIBLE);
        motion = ValueAnimator.ofFloat(0, 1);
        motion.setDuration(2000);
        motion.addUpdateListener(a -> {
            float progress = (float) a.getAnimatedValue();
            for (int i = 0; i < 2; i++) {
                View page = getChildAt(i);
                float phase = progress - i, distance = Math.abs(phase);
                boolean zoom = effect == 4 && distance > 0 && distance < 1;
                float size = zoom ? 1 - distance / 2 : 1;
                page.setTranslationX(-phase * getWidth());
                page.setPivotX(zoom ? getWidth() / 2f : 0);
                page.setPivotY(zoom ? getHeight() / 2f : 0);
                page.setRotation(effect == 2 ? 20 * phase : 0);
                page.setRotationY(effect == 3 ? 40 * phase : 0);
                page.setScaleX(size);
                page.setScaleY(size);
                page.setAlpha(effect == 5 ? 1 - distance : size);
            }
        });
        motion.start();
    }

    @Override protected void onDetachedFromWindow() {
        if (motion != null)
            motion.cancel();
        super.onDetachedFromWindow();
    }
}
