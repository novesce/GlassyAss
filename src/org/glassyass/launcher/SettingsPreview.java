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
    private final SettingsHub.Drawing drawing;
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
    private static native int editGrid(int[] profile, float density, float[] rects, int w, int height,
        int[] tabs, int action, int rows, int initial);

    final class Grid {
        private static final int OPEN = 0, COLUMN = 1, ADJUST = 2;
        // Stored rows, columns, first/last/selected row, four column choices, row values.
        final int[] tabs = new int[19];
        int cols = h.columns;
        int rows = h.prefs.getInt("gridRows", 0);
        int offset = h.prefs.getInt("gridOffset", 0);
        private final int initial;

        Grid() {
            tiles = new float[GRID_WORDS];
            View page = getChildAt(0);
            previewBounds = new android.graphics.Rect(0, 0, page.getWidth(), page.getHeight());
            profile = new int[h.surface.screenProfile.length];
            GradientDrawable backdrop = new GradientDrawable(GradientDrawable.Orientation.TL_BR,
                new int[]{drawing.px[SettingsHub.GRID_START], drawing.px[SettingsHub.GRID_END]});
            backdrop.setCornerRadius(drawing.px[SettingsHub.PREVIEW_RADIUS]);
            setBackground(backdrop);
            paint.setColor(drawing.px[SettingsHub.GRID_INK]);
            initial = update(OPEN) >>> 16;
        }
        void adjust() { update(ADJUST); }
        boolean needsConfirmation() { return update(ADJUST) < 0; }
        void selectColumn(int count) {
            cols = count;
            update(COLUMN);
        }
        private int update(int action) {
            int[] screen = h.surface.screenProfile;
            if (screen == null) return initial == 0 ? 0 : Integer.MIN_VALUE;
            System.arraycopy(screen, 0, profile, 0, 14);
            WidgetEditor.requests(h.prefs, null, profile);
            profile[6] = cols;
            profile[29] = offset;
            View page = getChildAt(0);
            int result = editGrid(profile, h.density, tiles, page.getWidth(), page.getHeight(),
                tabs, action, rows, initial);
            if (action != ADJUST) rows = tabs[0];
            length = result & 0xffff;
            page.invalidate();
            return result;
        }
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
    static final int TILE_WORDS = (6 * 10 + 2) * 5;
    private float[] transforms;
    static native void metrics(int[] sizes, int edge, int pitch, float density,
        boolean compact, int percent, boolean fixed, boolean hidden);
    // Icon pixels, label pixel float bits, icon percent, label percent.
    static native boolean sizeChange(int[] sizes, int edge, int pitch, float density, boolean compact,
        int progress, int font, boolean fixed, boolean hidden, int saved, int savedFont,
        boolean live, boolean user, boolean tracking, boolean release);
    static native int layoutTiles(float[] out, int w, int h, int columns, int mask);
    private static native void frame(float[] out, int w, int h, int effect, float progress);
    private static native long advanceFrame(float[] out, int w, int h, int effect, float progress);

    SettingsPreview(Home home, int color, int background, boolean transitions) {
        super(home);
        h = home;
        drawing = SettingsHub.drawing(h.density);
        if (transitions) {
            tiles = new float[TILE_WORDS];
            transforms = new float[14];
        } else columns = h.surface.gridColumns;
        if (background != 0) {
            GradientDrawable panel = new GradientDrawable();
            panel.setColor(background);
            panel.setCornerRadius(drawing.px[SettingsHub.PREVIEW_RADIUS]);
            setBackground(panel);
        }
        setClipToOutline(true);
        paint.setColor(color);
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
        for (int i = 0; i < (transitions ? 2 : 1); i++) {
            addView(new View(home) {
                @Override protected void onSizeChanged(int w, int height, int oldW, int oldH) {
                    if (profile != null) {
                        previewBounds.set(0, 0, w, height);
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
                            canvas.drawBitmap(wall, null, previewBounds, null);
                            canvas.drawColor(drawing.px[SettingsHub.WALL_SHADE]);
                        }
                    } else if (!card && !transitions) {
                        int mask = h.widgets ? h.slots.mask() : -1;
                        if (tileMask != mask) {
                            tileMask = mask;
                            length = layoutTiles(tiles, getWidth(), getHeight(), columns, mask);
                        }
                    }
                    drawTiles(canvas, tiles, length, 2);
                    if (style) {
                        float unit = tiles[length];
                        canvas.translate(0, tiles[length + 1]);
                        canvas.scale(unit, unit);
                        paint.setColor(palette[0]);
                        drawDock(canvas, paint);
                        if (dockStroke != null) drawDock(canvas, dockStroke);
                        drawTiles(canvas, dock, dock.length, 4);
                    }
                }
            }, new LayoutParams(-1, -1, Gravity.CENTER));
        }
        if (transitions)
            getChildAt(1).setVisibility(INVISIBLE);
    }

    private Paint dockStroke;
    private void drawDock(Canvas canvas, Paint brush) {
        float[] a = drawing.art;
        int k = SettingsHub.DOCK_ART;
        canvas.drawRoundRect(a[k], a[k+1], a[k+2], a[k+3], a[k+4], a[k+4], brush);
    }

    private void drawTiles(Canvas canvas, float[] rects, int end, int color) {
        for (int j = 0; j < end;) {
            if (style) paint.setColor(palette[color++]);
            float x = rects[j++], y = rects[j++], right = rects[j++], bottom = rects[j++], r = rects[j++];
            canvas.drawRoundRect(x, y, right, bottom, r, r, paint);
        }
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
        sky.setCornerRadius(drawing.px[SettingsHub.CARD_RADIUS]);
        dockStroke = null;
        if (style && palette[1] != 0) {
            dockStroke = new Paint(Paint.ANTI_ALIAS_FLAG);
            dockStroke.setStyle(Paint.Style.STROKE);
            dockStroke.setStrokeWidth(drawing.art[SettingsHub.DOCK_ART + 5]);
            dockStroke.setColor(palette[1]);
        }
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
        View first = getChildAt(0), second = getChildAt(1);
        second.setVisibility(VISIBLE);
        motion = ValueAnimator.ofFloat(0, 1);
        motion.setDuration(2000);
        // NaN differs from every pose, forcing native change detection to
        // reset all properties, including the previous effect's pivots.
        java.util.Arrays.fill(transforms, Float.NaN);
        motion.addUpdateListener(a -> {
            long updates = advanceFrame(transforms, getWidth(), getHeight(), effect, (float) a.getAnimatedValue());
            apply(first, 0, (int) updates);
            apply(second, 7, (int) (updates >>> 32));
        });
        motion.start();
    }

    private void apply(View page, int base, int actions) {
        for (; actions != 0; actions >>>= 4) {
            int property = (actions & 15) - 1;
            float value = transforms[base + property];
            switch (property) {
            case 0: page.setTranslationX(value); break;
            case 1: page.setPivotX(value); break;
            case 2: page.setPivotY(value); break;
            case 3: page.setRotation(value); break;
            case 4: page.setRotationY(value); break;
            case 5: page.setScaleX(value); page.setScaleY(value); break;
            case 6: page.setAlpha(value); break;
            }
        }
    }

    @Override protected void onDetachedFromWindow() {
        if (motion != null)
            motion.cancel();
        super.onDetachedFromWindow();
    }
}
