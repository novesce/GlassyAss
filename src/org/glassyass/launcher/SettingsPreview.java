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
    private android.graphics.Rect previewBounds;
    private int columns = 4, tileMask;
    // One page at rest: portrait is at most 6×10, wide layouts 14×4.
    // Allow both widgets, all six dock icons and the search pill as well.
    private static final int GRID_WORDS = (6 * 10 + 2 + 6 + 1) * 5;
    private float[] tiles;
    private int[] profile;
    private int length;
    private static native int grid(int[] layout, float density, float[] rects);
    private static native void projectGrid(float[] rects, int length, int width, int height);
    private static native boolean gridChoices(int[] out, int shape, int rows, boolean changedColumn, int offset);
    private static native boolean shrinks(int initial, int next);

    // Only column changes need new row choices. Keep edits local until
    // Done is confirmed.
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
            boolean useNatural = gridChoices(tabs, natural, rows, changed, offset);
            rows = tabs[0];
            return useNatural ? natural : adjust();
        }
    }

    int layoutGrid(int cols, int rows, int offset) {
        int[] screen = h.surface.screenProfile;
        if (screen == null) return 0;
        if (profile == null) {
            tiles = new float[GRID_WORDS];
            previewBounds = new android.graphics.Rect();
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
        View page = getChildAt(0);
        int shape = grid(profile, h.density, tiles);
        length = shape & 0xffff;
        if (page.getWidth() > 0 && page.getHeight() > 0)
            projectGrid(tiles, length, page.getWidth(), page.getHeight());
        page.invalidate();
        return shape >>> 16;
    }
    private boolean card, style;
    private int cardWidth = -1, cardHeight;
    private boolean naturalCard;
    private static native long layoutCard(float[] tiles, int width, int height, int[] palette);

    // Cards always use four columns and both widgets. Measure once and keep
    // the two dock transform values immediately after the tile rectangles.
    private void measureCard(int width, int height) {
        naturalCard = height < 0;
        // A parent may force a taller size in onLayout.
        if (height > 2L * width && tiles.length < TILE_WORDS + 2) {
            tiles = new float[TILE_WORDS + 2];
            if (style) palette = java.util.Arrays.copyOf(palette, 2 + TILE_WORDS / 5);
        }
        long result = layoutCard(tiles, width, height, style ? palette : null);
        cardWidth = width;
        cardHeight = (int) (result >> 32);
        length = (int) result;
    }

    private int[] palette;
    private float[] dock;
    private static native void planCard(boolean style, boolean first, int[] sky, int[] colors, float[] dock);
    private ValueAnimator motion;
    // At most five four-icon rows below two widgets for h <= 2w.
    private static final int CARD_TILES = 2 + 5 * 4;
    private static final int TILE_WORDS = (6 * 10 + 2) * 5;
    private float[] transforms;
    static native void metrics(int[] sizes, int edge, int pitch, float density,
        boolean compact, int percent, boolean fixed, boolean hidden);
    static native int sizeChange(int[] sizes, int edge, int pitch, float density, boolean compact,
        int progress, boolean fixed, boolean hidden, int saved, boolean live, boolean user, boolean tracking);
    private static native int layoutTiles(float[] out, int w, int h, int columns, int mask);
    private static native void frame(float[] out, int w, int h, int effect, float progress);
    private static native long advanceFrame(float[] out, int w, int h, int effect, float progress);

    SettingsPreview(Home home, int color, int background, boolean transitions) {
        super(home);
        h = home;
        if (transitions) {
            tiles = new float[TILE_WORDS];
            transforms = new float[14];
        } else columns = h.surface.gridColumns;
        if (background != 0) setBackground(h.rounded(background, 16));
        setClipToOutline(true);
        paint.setColor(color);
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
        for (int i = 0; i < (transitions ? 2 : 1); i++) {
            addView(new View(home) {
                @Override protected void onSizeChanged(int w, int height, int oldW, int oldH) {
                    if (profile != null) {
                        // Always scale freshly normalized coordinates, never rounded pixels.
                        if (oldW > 0 && oldH > 0)
                            length = grid(profile, h.density, tiles) & 0xffff;
                        if (w > 0 && height > 0) projectGrid(tiles, length, w, height);
                    } else if (!card && this == getChildAt(0)) {
                        // Both match-parent transition pages use identical geometry.
                        if (tiles == null) tiles = new float[TILE_WORDS];
                        tileMask = transitions ? 3 : h.widgets ? h.slots.mask() : -1;
                        length = layoutTiles(tiles, w, height, columns, tileMask);
                    }
                }
                @Override protected void onDraw(Canvas canvas) {
                    if (profile != null) {
                        android.graphics.Bitmap wall = h.surface.wallpaper;
                        if (wall != null && !wall.isRecycled()) {
                            previewBounds.set(0, 0, getWidth(), getHeight());
                            canvas.drawBitmap(wall, null, previewBounds, null);
                            canvas.drawColor(0x49000000);
                        }
                    } else if (!card && !transitions) {
                        int mask = h.widgets ? h.slots.mask() : -1;
                        if (tileMask != mask) {
                            tileMask = mask;
                            length = layoutTiles(tiles, getWidth(), getHeight(), columns, mask);
                        }
                    }
                    for (int j = 0; j < length; j += 5) {
                        if (style)
                            paint.setColor(palette[2 + j / 5]);
                        canvas.drawRoundRect(tiles[j], tiles[j+1], tiles[j+2], tiles[j+3],
                            tiles[j+4], tiles[j+4], paint);
                    }
                    if (style) {
                        float unit = tiles[length];
                        canvas.translate(0, tiles[length + 1]);
                        canvas.scale(unit, unit);
                        paint.setColor(palette[0]);
                        canvas.drawRoundRect(1, 0, 23, 5, 2, 2, paint);
                        if (palette[1] != 0) {
                            paint.setStyle(Paint.Style.STROKE);
                            paint.setStrokeWidth(.2f);
                            paint.setColor(palette[1]);
                            canvas.drawRoundRect(1, 0, 23, 5, 2, 2, paint);
                            paint.setStyle(Paint.Style.FILL);
                        }
                        for (int i = 0; i < dock.length; i += 5) {
                            paint.setColor(palette[4 + i/5]);
                            canvas.drawRoundRect(dock[i], dock[i+1], dock[i+2], dock[i+3],
                                dock[i+4], dock[i+4], paint);
                        }
                    }
                }
            }, new LayoutParams(-1, -1, Gravity.CENTER));
        }
        if (transitions)
            getChildAt(1).setVisibility(INVISIBLE);
    }

    void card(boolean homeStyle, boolean first) {
        card = true;
        style = homeStyle;
        cardWidth = -1;
        int[] colors = new int[homeStyle ? 3 : 2];
        tiles = new float[CARD_TILES * 5 + 2];
        palette = homeStyle ? new int[2 + CARD_TILES] : null;
        dock = homeStyle ? new float[4 * 5] : null;
        planCard(homeStyle, first, colors, palette, dock);
        GradientDrawable sky = new GradientDrawable(GradientDrawable.Orientation.TL_BR, colors);
        sky.setCornerRadius(h.dp(12));
        setBackground(sky);
    }

    @Override protected void onMeasure(int widthSpec, int heightSpec) {
        if (card) {
            int width = MeasureSpec.getSize(widthSpec);
            if (!naturalCard || width != cardWidth) measureCard(width, -1);
            heightSpec = MeasureSpec.makeMeasureSpec(cardHeight, MeasureSpec.EXACTLY);
        }
        super.onMeasure(widthSpec, heightSpec);
    }

    @Override protected void onLayout(boolean changed, int left, int top, int right, int bottom) {
        super.onLayout(changed, left, top, right, bottom);
        if (card) {
            View page = getChildAt(0);
            if (cardWidth != page.getWidth() || cardHeight != page.getHeight())
                measureCard(page.getWidth(), page.getHeight());
        }
    }

    void play(int effect) {
        if (motion != null)
            motion.cancel();
        if (h.reduced || !isAttachedToWindow() || getWidth() == 0)
            return;
        getChildAt(1).setVisibility(VISIBLE);
        motion = ValueAnimator.ofFloat(0, 1);
        motion.setDuration(2000);
        // NaN differs from every pose, forcing native change detection to
        // reset all properties, including the previous effect's pivots.
        java.util.Arrays.fill(transforms, Float.NaN);
        motion.addUpdateListener(a -> {
            long updates = advanceFrame(transforms, getWidth(), getHeight(), effect, (float) a.getAnimatedValue());
            int child = -1;
            View page = null;
            for (; updates != 0; updates >>>= 4) {
                int index = ((int) updates & 15) - 1;
                if (index / 7 != child) page = getChildAt(child = index / 7);
                float value = transforms[index];
                switch (index % 7) {
                case 0: page.setTranslationX(value); break;
                case 1: page.setPivotX(value); break;
                case 2: page.setPivotY(value); break;
                case 3: page.setRotation(value); break;
                case 4: page.setRotationY(value); break;
                case 5: page.setScaleX(value); page.setScaleY(value); break;
                case 6: page.setAlpha(value); break;
                }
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
