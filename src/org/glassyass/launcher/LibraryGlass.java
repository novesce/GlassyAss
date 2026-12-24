// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.graphics.*;
import android.os.Build;
import android.os.SystemClock;
import android.view.*;
import android.widget.LinearLayout;
import java.util.ArrayList;

// One position sample for the entire shelf just before Android records this
// frame. The shelf can move by scrolling, translation or a panel animation.
// The cards share both the CPU-generated optics mesh and the source textures.
final class LibraryGlass extends LinearLayout implements ViewTreeObserver.OnPreDrawListener, Runnable {
    private static final int DIVISIONS = 12, BATCH = 16;
    static int fill(boolean night) { return night ? 0xab333333 : 0x6dfafafa; }
    static native int[] material(int[] settings, int fill);
    private static native float mesh(int side, float radius, float density, int[] settings,
        int divisions, float[] xy, float[] uv, short[] indices);
    private final float[] xy = new float[2 * (DIVISIONS + 1) * (DIVISIONS + 1)];
    private final float[] uv = new float[xy.length];
    private final short[] indices = new short[6 * DIVISIONS * DIVISIONS];
    private final int[] origin = new int[2], location = new int[2];
    private final float[] vertices = new float[xy.length * BATCH], coords = new float[vertices.length];
    private final short[] faces = new short[indices.length * BATCH];
    private final int[] local = new int[BATCH * 2];
    private int offsetX, offsetY;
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
    private boolean scheduled, fused, positionsDirty = true;
    private long quietAt;

    LibraryGlass(Home h, View v, int size) {
        super(h);
        setOrientation(VERTICAL);
        setWillNotDraw(false);
        home = h;
        shelf = v;
        side = size;
        radius = h.surface.iconSize * .474f;
        launcher = h.glass.launcher();
        int[] style = h.glass.snapshot();
        blurred = style[2] > 0;
        float mix = mesh(size, radius, h.density, style, DIVISIONS, xy, uv, indices);
        for (int i = 0; i < faces.length; i++)
            faces[i] = (short) (indices[i % indices.length] + i / indices.length * (xy.length / 2));
        java.util.Arrays.fill(local, Integer.MIN_VALUE);
        opacity = mix < 0 ? 0 : launcher ? 255 : 200;
        image.setAlpha(opacity);
        if (launcher)
            image.setColorFilter(new PorterDuffColorFilter(0x66000000, PorterDuff.Mode.SRC_ATOP));
    }

    boolean fused() { return fused; }

    void add(View card, int color) {
        GlassPane pane = GlassPane.shelf(home, card, color, radius, this);
        pane.setStroke(Math.max(1, home.dp(.5f)), 0x55ffffff);
        card.setBackground(pane);
        cards.add(pane);
    }

    @Override protected void onLayout(boolean changed, int l, int t, int r, int b) {
        super.onLayout(changed, l, t, r, b);
        positionsDirty = true;
        for (int i = 0; i < cards.size(); i++)
            cards.get(i).layoutInStack();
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
        if (!shelf.isShown() || shelf.getAlpha() == 0) {
            generation = -1;
            return true;
        }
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
            fused = !launcher && source != s.wallpaper;
            image.setAlpha(fused ? s.libraryAlpha : opacity);
            image.setShader(new BitmapShader(source, Shader.TileMode.CLAMP, Shader.TileMode.CLAMP));
        }
        home.panels.getLocationOnScreen(origin);
        getLocationOnScreen(location);
        int x = location[0] - origin[0], y = location[1] - origin[1];
        if (!changed && !positionsDirty && offsetX == x && offsetY == y)
            return true;
        positionsDirty = false;
        offsetX = x;
        offsetY = y;
        boolean moved = false;
        for (int i = 0; i < cards.size(); i++)
            moved |= cards.get(i).place(offsetX, offsetY, width, height, changed);
        if (moved) {
            invalidate();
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

    // Retain the children while scrolling. Only this one display list
    // changes. Coordinates stay in stack space, so the moving shader matrix
    // updates once and a new batch is needed only when a row enters/leaves.
    @Override protected void onDraw(Canvas canvas) {
        if (source == null)
            return;
        matrix.setScale((float) width / source.getWidth(), (float) height / source.getHeight());
        matrix.postTranslate(-offsetX, -offsetY);
        image.getShader().setLocalMatrix(matrix);
        int used = 0;
        for (int i = 0; i < cards.size(); i++) {
            GlassPane card = cards.get(i);
            if (!card.tracking())
                continue;
            int x = card.leftInStack(), y = card.topInStack();
            if (Build.VERSION.SDK_INT < 29 && canvas.isHardwareAccelerated()) {
                canvas.drawRoundRect(x, y, x + side, y + side, radius, radius, image);
                continue;
            }
            if (x != local[2*used] || y != local[2*used+1]) {
                local[2*used] = x;
                local[2*used+1] = y;
                int first = used * xy.length;
                for (int j = 0; j < xy.length; j += 2) {
                    vertices[first+j] = xy[j] + x;
                    vertices[first+j+1] = xy[j+1] + y;
                    coords[first+j] = uv[j] + x;
                    coords[first+j+1] = uv[j+1] + y;
                }
            }
            if (++used == BATCH) {
                drawBatch(canvas, used);
                used = 0;
            }
        }
        if (used > 0)
            drawBatch(canvas, used);
    }

    private void drawBatch(Canvas canvas, int count) {
        canvas.drawVertices(Canvas.VertexMode.TRIANGLES, count * xy.length, vertices, 0, coords, 0,
            null, 0, faces, 0, count * indices.length, image);
    }
}
