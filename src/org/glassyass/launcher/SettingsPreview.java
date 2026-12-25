// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.animation.ValueAnimator;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.drawable.GradientDrawable;
import android.view.Gravity;
import android.view.View;
import android.widget.FrameLayout;

// A two-page miniature. No app contents or wallpaper capture is needed.
final class SettingsPreview extends FrameLayout {
    private final Home h;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final android.graphics.Rect previewBounds = new android.graphics.Rect();
    private int columns = 4;
    private float[] workspace;
    private int[] profile;
    private int length;
    private static native int grid(int[] layout, float density, float[] rects);
    private static native void gridChoices(int[] out, int shape, int rows, boolean changedColumn);
    private static native boolean shrinks(int initial, int next);

    // One batch per column choice. Row and offset edits only need the existing
    // workspace preview call. Keep edits local until Done is confirmed.
    final class Grid {
        private static final int COLUMNS = 5, ROWS = COLUMNS + 4;
        private final int[] tabs = new int[ROWS + 10];
        int cols = h.columns;
        int rows = h.prefs.getInt("gridRows", 0);
        int offset = h.prefs.getInt("gridOffset", 0);
        private final int initial = populate(false);

        int columnCount() { return ROWS - COLUMNS; }
        int column(int index) { return tabs[COLUMNS + index]; }
        int effectiveColumns() { return tabs[1]; }
        int firstRow() { return tabs[2]; }
        int lastRow() { return tabs[3]; }
        int currentRow() { return tabs[4]; }
        int rowValue(int row) { return tabs[ROWS + row - firstRow()]; }
        int adjust() { return layoutGrid(cols, rows, offset); }
        boolean needsConfirmation() { return shrinks(initial, adjust()); }

        void selectColumn(int count) {
            cols = count;
            populate(true);
        }
        private int populate(boolean changed) {
            int natural = layoutGrid(cols, 0, 0);
            gridChoices(tabs, natural, rows, changed);
            rows = tabs[0];
            return rows == 0 && offset == 0 ? natural : adjust();
        }
    }

    int layoutGrid(int cols, int rows, int offset) {
        int[] screen = h.surface.screenProfile;
        if (screen == null) return 0;
        if (workspace == null) {
            workspace = new float[192 * 5];
            profile = new int[screen.length];
            GradientDrawable backdrop = new GradientDrawable(GradientDrawable.Orientation.TL_BR,
                new int[]{0xff282e4b, 0xff161927});
            backdrop.setCornerRadius(h.dp(16));
            setBackground(backdrop);
            paint.setColor(0xf2ffffff);
        }
        System.arraycopy(screen, 0, profile, 0, screen.length);
        WidgetEditor.requests(h.prefs, null, profile);
        profile[6] = cols;
        profile[28] = rows;
        profile[29] = offset;
        int shape = grid(profile, h.density, workspace);
        length = shape & 0xffff;
        getChildAt(0).invalidate();
        return shape >>> 16;
    }
    private boolean card, style, glass;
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
                    if (workspace != null) {
                        int w = getWidth(), height = getHeight();
                        android.graphics.Bitmap wall = h.surface.wallpaper;
                        if (wall != null && !wall.isRecycled()) {
                            previewBounds.set(0, 0, w, height);
                            canvas.drawBitmap(wall, null, previewBounds, null);
                            canvas.drawColor(0x49000000);
                        }
                        for (int i = 0; i < length; i += 5) {
                            float r = workspace[i+4]*w;
                            canvas.drawRoundRect(workspace[i]*w, workspace[i+1]*height,
                                workspace[i+2]*w, workspace[i+3]*height, r, r, paint);
                        }
                        return;
                    }
                    int mask = transitions || card ? 3 : h.widgets ? h.slots.mask() : -1;
                    int height = style ? getHeight() - getWidth() / 4 : getHeight();
                    int length = layoutTiles(tiles, getWidth(), height, columns, mask);
                    for (int j = 0; j < length; j += 5) {
                        if (style)
                            paint.setColor(SWATCHES[(j / 5) % SWATCHES.length]);
                        canvas.drawRoundRect(tiles[j], tiles[j+1], tiles[j+2], tiles[j+3],
                            tiles[j+4], tiles[j+4], paint);
                    }
                    if (style) {
                        float unit = getWidth() / 24f;
                        canvas.translate(0, getHeight() - 6 * unit);
                        canvas.scale(unit, unit);
                        paint.setColor(glass ? 0x55ffffff : 0xb0d8dbe4);
                        canvas.drawRoundRect(1, 0, 23, 5, 2, 2, paint);
                        if (glass) {
                            paint.setStyle(Paint.Style.STROKE);
                            paint.setStrokeWidth(.2f);
                            paint.setColor(0xb0ffffff);
                            canvas.drawRoundRect(1, 0, 23, 5, 2, 2, paint);
                            paint.setStyle(Paint.Style.FILL);
                        }
                        for (int i = 0; i < 4; i++) {
                            float x = 2.2f + i * 5.35f;
                            paint.setColor(SWATCHES[i + 2]);
                            canvas.drawRoundRect(x, .75f, x + 3.5f, 4.25f, .8f, .8f, paint);
                        }
                    }
                }
            }, new LayoutParams(-1, -1, Gravity.CENTER));
        }
        if (transitions)
            getChildAt(1).setVisibility(INVISIBLE);
    }

    private static final int[] SWATCHES = {0xfff8f9fe, 0xff263552, 0xff2bc75d, 0xff3683ff,
        0xfffe6a4c, 0xfff4bb3a, 0xff8b63ed, 0xfff8f9fe, 0xff51bad6};

    void card(boolean homeStyle, boolean first) {
        card = true;
        style = homeStyle;
        glass = first;
        columns = 4;
        int[] colors = homeStyle
            ? (first ? new int[]{0xff539ad6, 0xff15507d, 0xff83d2e1}
                     : new int[]{0xffffb853, 0xffe84b6d, 0xff5637b1})
            : (first ? new int[]{0xffbcdbff, 0xff90aafe} : new int[]{0xff354168, 0xff13152e});
        GradientDrawable sky = new GradientDrawable(GradientDrawable.Orientation.TL_BR, colors);
        sky.setCornerRadius(h.dp(12));
        setBackground(sky);
    }

    @Override protected void onMeasure(int widthSpec, int heightSpec) {
        if (card)
            heightSpec = MeasureSpec.makeMeasureSpec(MeasureSpec.getSize(widthSpec) * 200 / 112, MeasureSpec.EXACTLY);
        super.onMeasure(widthSpec, heightSpec);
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
