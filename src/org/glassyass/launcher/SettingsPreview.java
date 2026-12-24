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
    private final float[] tiles = new float[(6 * 10 + 2) * 5], transforms = new float[14];
    static native void metrics(int[] sizes, int edge, int pitch, float density,
        boolean compact, int percent, boolean fixed, boolean hidden);
    private static native int layoutTiles(float[] out, int w, int h, int columns, int mask);
    private static native void frame(float[] out, int w, int h, int effect, float progress);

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
                    int mask = transitions ? 3 : h.widgets ? h.slots.mask() : -1;
                    int length = layoutTiles(tiles, getWidth(), getHeight(), columns, mask);
                    for (int j = 0; j < length; j += 5)
                        canvas.drawRoundRect(tiles[j], tiles[j+1], tiles[j+2], tiles[j+3],
                            tiles[j+4], tiles[j+4], paint);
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
            frame(transforms, getWidth(), getHeight(), effect, (float) a.getAnimatedValue());
            for (int i = 0; i < 2; i++) {
                int k = i * 7;
                View page = getChildAt(i);
                page.setTranslationX(transforms[k]);
                page.setPivotX(transforms[k+1]);
                page.setPivotY(transforms[k+2]);
                page.setRotation(transforms[k+3]);
                page.setRotationY(transforms[k+4]);
                page.setScaleX(transforms[k+5]);
                page.setScaleY(transforms[k+5]);
                page.setAlpha(transforms[k+6]);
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
