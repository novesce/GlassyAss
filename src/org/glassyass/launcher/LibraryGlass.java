// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.graphics.*;
import android.os.Build;
import android.os.SystemClock;
import android.view.*;
import java.util.ArrayList;

// One position sample for the entire shelf just before Android records this
// frame. The shelf can move by scrolling, translation or a panel animation.
// The cards share both the CPU-generated optics mesh and the source textures.
final class LibraryGlass implements ViewTreeObserver.OnPreDrawListener, Runnable {
    private static final int DIVISIONS = 16;
    static native float softness(int[] settings);
    private static native float mesh(int side, float radius, float density, int[] settings,
        int divisions, float[] xy, float[] uv, short[] indices);
    private final float[] xy = new float[2 * (DIVISIONS + 1) * (DIVISIONS + 1)];
    private final float[] uv = new float[xy.length];
    private final short[] indices = new short[6 * DIVISIONS * DIVISIONS];
    private final int[] origin = new int[2];
    private final Matrix matrix = new Matrix();
    private final Paint image = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Home home;
    private final View shelf;
    private final int side;
    private final float radius;
    private final ArrayList<GlassPane> cards = new ArrayList<>();
    private final boolean launcher, blurred;
    private final int opacity;
    private int width, height, generation = -1;
    private Bitmap source;
    private boolean scheduled;
    private long quietAt;

    LibraryGlass(Home h, View v, int size) {
        home = h;
        shelf = v;
        side = size;
        radius = h.surface.iconSize * .474f;
        launcher = h.glass.launcher();
        int[] style = h.glass.snapshot();
        blurred = style[2] > 0;
        float mix = mesh(size, radius, h.density, style, DIVISIONS, xy, uv, indices);
        opacity = mix < 0 ? 0 : launcher ? 255 : 200;
        image.setAlpha(opacity);
        if (launcher)
            image.setColorFilter(new PorterDuffColorFilter(0x66000000, PorterDuff.Mode.SRC_ATOP));
    }

    void add(View card, int color) {
        GlassPane pane = GlassPane.shelf(home, card, color, radius, this);
        pane.setStroke(Math.max(1, home.dp(.5f)), 0x55ffffff);
        card.setBackground(pane);
        cards.add(pane);
    }

    void attach() {
        if (opacity > 0)
            shelf.getViewTreeObserver().addOnPreDrawListener(this);
    }

    void detach() {
        if (shelf.getViewTreeObserver().isAlive())
            shelf.getViewTreeObserver().removeOnPreDrawListener(this);
        shelf.removeCallbacks(this);
        scheduled = false;
        generation = -1;
        for (int i = 0; i < cards.size(); i++)
            cards.get(i).cancelSample();
    }

    @Override public boolean onPreDraw() {
        if (!shelf.isShown() || shelf.getAlpha() == 0)
            return true;
        Surface s = home.surface;
        Bitmap next = launcher ? (blurred ? s.softened : s.wallpaper) : s.libraryBackdrop;
        if (next == null)
            next = s.wallpaper;
        int w = home.panels.getWidth(), h = home.panels.getHeight();
        if (next == null || w < 1 || h < 1)
            return true;
        boolean changed = generation != s.generation || source != next
            || w != width || h != height;
        if (changed) {
            width = w;
            height = h;
            generation = s.generation;
            source = next;
            image.setShader(new BitmapShader(source, Shader.TileMode.CLAMP, Shader.TileMode.CLAMP));
        }
        home.panels.getLocationOnScreen(origin);
        boolean moved = false;
        for (int i = 0; i < cards.size(); i++)
            moved |= cards.get(i).place(origin[0], origin[1], width, height, changed);
        if (moved) {
            // Only the full per-pixel spectral pass waits for idle. A single
            // pending callback covers all visible cards, even on a long fling.
            quietAt = SystemClock.uptimeMillis() + 90;
            if (!scheduled)
                scheduled = shelf.postDelayed(this, 90);
        }
        return true;
    }

    @Override public void run() {
        scheduled = false;
        if (!shelf.isShown() || shelf.getAlpha() == 0)
            return;
        long remaining = quietAt - SystemClock.uptimeMillis();
        if (remaining > 0) {
            scheduled = shelf.postDelayed(this, remaining);
            return;
        }
        for (int i = 0; i < cards.size(); i++)
            cards.get(i).finishSample();
    }

    private void anchor(Paint paint, Bitmap bitmap, int x, int y) {
        matrix.setScale((float) width / bitmap.getWidth(), (float) height / bitmap.getHeight());
        matrix.postTranslate(-x, -y);
        paint.getShader().setLocalMatrix(matrix);
    }

    void draw(Canvas canvas, int x, int y) {
        if (source == null)
            return;
        anchor(image, source, x, y);
        if (Build.VERSION.SDK_INT >= 29 || !canvas.isHardwareAccelerated()) {
            canvas.drawVertices(Canvas.VertexMode.TRIANGLES, xy.length, xy, 0, uv, 0, null, 0,
                indices, 0, indices.length, image);
        } else {
            // Hardware canvases on Android 8 and 9 cannot draw a textured mesh.
            canvas.drawRoundRect(0, 0, side, side, radius, radius, image);
        }
    }
}
