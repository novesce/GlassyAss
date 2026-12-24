// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.graphics.*;
import android.graphics.drawable.GradientDrawable;
import android.os.Build;
import android.view.*;
import android.widget.LinearLayout;
import java.util.ArrayList;

// One position sample for the entire shelf just before Android records this
// frame. The shelf can move by scrolling, translation or a panel animation.
// The cards share both the CPU-generated optics mesh and the source textures.
final class LibraryGlass extends LinearLayout implements ViewTreeObserver.OnPreDrawListener {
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
    private int shelfX, shelfY;
    private final Matrix matrix = new Matrix();
    private final Paint image = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Home home;
    private final View shelf;
    private final int side;
    private final float radius;
    private final ArrayList<View> cards = new ArrayList<>();
    private final Rect rect = new Rect();
    private int[] positions = new int[0];
    private final boolean launcher, blurred;
    private final int opacity;
    private int width, height, generation = -1;
    private Bitmap source;
    private boolean fused;
    private int fallbackFill;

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

    // The mesh and coating stay in place even at rest. Swapping each card
    // to an asynchronous bitmap after a fling changed its tone independently.
    void add(View card, int color) {
        GradientDrawable pane = launcher ? new GradientDrawable() {
            private final LauncherRim rim = new LauncherRim();
            private final RectF face = new RectF();
            private final int tint = LauncherRim.wallpaper(home);
            @Override public void draw(Canvas canvas) {
                face.set(getBounds());
                rim.draw(canvas, face, radius, home.density, tint);
            }
        } : new GradientDrawable();
        int a = Math.min(245, Color.alpha(color) * home.glass.values[13] / 45);
        fallbackFill = opacity == 0 ? color : (color & 0xffffff) | (a << 24);
        pane.setColor(fallbackFill);
        pane.setCornerRadius(radius);
        pane.setStroke(Math.max(1, home.dp(.5f)), 0x55ffffff);
        card.setBackground(pane);
        cards.add(card);
    }

    @Override protected void onLayout(boolean changed, int l, int t, int r, int b) {
        super.onLayout(changed, l, t, r, b);
        if (opacity == 0)
            return;
        if (positions.length != cards.size() * 2)
            positions = new int[cards.size() * 2];
        for (int i = 0; i < cards.size(); i++) {
            View card = cards.get(i);
            card.getDrawingRect(rect);
            offsetDescendantRectToMyCoords(card, rect);
            positions[2*i] = rect.left;
            positions[2*i+1] = rect.top;
        }
        invalidate();
    }

    void scrolled() {
        if (opacity > 0)
            invalidate();
    }

    void attach() {
        if (opacity > 0)
            shelf.getViewTreeObserver().addOnPreDrawListener(this);
    }

    void detach() {
        if (shelf.getViewTreeObserver().isAlive())
            shelf.getViewTreeObserver().removeOnPreDrawListener(this);
        generation = -1;
        source = null;
        image.setShader(null);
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
            boolean combined = !launcher && source != s.wallpaper;
            if (combined != fused) {
                fused = combined;
                for (int i = 0; i < cards.size(); i++)
                    ((GradientDrawable) cards.get(i).getBackground())
                        .setColor(fused ? Color.TRANSPARENT : fallbackFill);
            }
            image.setAlpha(fused ? s.libraryAlpha : opacity);
            image.setShader(new BitmapShader(source, Shader.TileMode.CLAMP, Shader.TileMode.CLAMP));
        }
        home.panels.getLocationOnScreen(origin);
        getLocationOnScreen(location);
        // Separate ancestor motion from ScrollView's own offset. A fling
        // can advance between pre-draw and recording this display list.
        int x = location[0] - origin[0] + shelf.getScrollX();
        int y = location[1] - origin[1] + shelf.getScrollY();
        if (changed || shelfX != x || shelfY != y) {
            shelfX = x;
            shelfY = y;
            invalidate();
        }
        return true;
    }

    // Retain the children while scrolling. Only this one display list
    // changes. Coordinates stay in stack space, so the moving shader matrix
    // updates once and a new batch is needed only when a row enters/leaves.
    @Override protected void onDraw(Canvas canvas) {
        if (source == null)
            return;
        int offsetX = shelfX - shelf.getScrollX(), offsetY = shelfY - shelf.getScrollY();
        matrix.setScale((float) width / source.getWidth(), (float) height / source.getHeight());
        matrix.postTranslate(-offsetX, -offsetY);
        image.getShader().setLocalMatrix(matrix);
        int used = 0;
        for (int i = 0; i < positions.length; i += 2) {
            int x = positions[i], y = positions[i+1];
            // Rows are laid out top to bottom. Skip off-screen rows without
            // touching any of their views, drawables or icon display lists.
            if (y + offsetY >= height)
                break;
            if (y + offsetY + side <= 0 || x + offsetX >= width || x + offsetX + side <= 0)
                continue;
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
