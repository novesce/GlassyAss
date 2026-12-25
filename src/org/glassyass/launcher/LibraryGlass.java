// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.graphics.*;
import android.graphics.drawable.GradientDrawable;
import android.os.Build;
import android.view.*;
import android.widget.LinearLayout;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.IntBuffer;
import java.util.ArrayList;

// One position sample for the entire shelf just before Android records this
// frame. The shelf can move by scrolling, translation or a panel animation.
// The cards share both the CPU-generated optics mesh and the source textures.
final class LibraryGlass extends LinearLayout implements ViewTreeObserver.OnPreDrawListener {
    private static final int DIVISIONS = 12, BATCH = 16;
    static int fill(boolean night) { return night ? 0xab333333 : 0x6dfafafa; }
    static native int[] material(int[] settings, int fill);
    private static final int FLOATS = 2 * (DIVISIONS + 1) * (DIVISIONS + 1);
    private static final int INDICES = 6 * DIVISIONS * DIVISIONS;
    static native int slideLayers(int w, int h, int span, int pitch);
    private static native int meshBytes();
    private static native float mesh(ByteBuffer state, int side, float radius, float density,
        int[] settings);
    private static native long batch(ByteBuffer state, IntBuffer positions, int first,
        int dx, int dy, int width, int height, float[] vertices, float[] coords, short[] faces);
    private final ByteBuffer state;
    private final int[] origin = new int[2], location = new int[2];
    private final float[] vertices, coords;
    private final short[] faces;
    private int shelfX, shelfY, clipTop, clipBottom;
    private float subpixelX, shiftY, scale = 1;
    private final Matrix matrix = new Matrix();
    private final Paint image = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Home home;
    private final LibraryShelf shelf;
    private final int side;
    private final float radius;
    private final ArrayList<View> cards = new ArrayList<>();
    private final Rect rect = new Rect();
    private IntBuffer positions;
    private int minDy, maxDy, cachedWidth, cachedHeight;
    private long minDx, maxDx, cachedX;
    private long retained;
    private final boolean launcher, blurred, legacy;
    private final int opacity;
    private int width, height, generation = -1;
    private Bitmap source;
    private boolean fused;
    private int fallbackFill;
    private final Coating finish;

    LibraryGlass(Home h, LibraryShelf v, int size) {
        super(h);
        setOrientation(VERTICAL);
        setWillNotDraw(false);
        home = h;
        shelf = v;
        side = size;
        radius = h.surface.iconSize * .474f;
        launcher = h.glass.launcher();
        finish = Coating.forArea(h, Look.SHELF);
        // Keep the original Android 8/9 card material on software GLES
        // drivers when Home draws into the window directly.
        legacy = Build.VERSION.SDK_INT < 29 && (h.powerBudget.direct || h.surface.isHardwareAccelerated());
        int[] style = h.glass.snapshot();
        blurred = style[2] > 0;
        state = style[0] <= 0 || style[1] <= 0 || (finish != null && finish.replaces())
            ? null : ByteBuffer.allocateDirect(meshBytes());
        float mix = state == null ? -1 : mesh(state, size, radius, h.density, style);
        opacity = mix < 0 ? 0 : launcher ? 255 : 200;
        // Neither lightweight renderer needs mesh storage, even during a fling.
        if (opacity == 0) {
            vertices = coords = null;
            faces = null;
            setWillNotDraw(true);
        } else if (legacy) {
            vertices = new float[2 * BATCH];
            coords = null;
            faces = null;
        } else {
            vertices = new float[FLOATS * BATCH];
            coords = new float[vertices.length];
            faces = new short[INDICES * BATCH];
        }
        image.setAlpha(opacity);
        if (launcher)
            image.setColorFilter(new PorterDuffColorFilter(0x66000000, PorterDuff.Mode.SRC_ATOP));
    }

    // The mesh and coating stay in place even at rest. Swapping each card
    // to an asynchronous bitmap after a fling changed its tone independently.
    void add(View card, int color) {
        if (home.fast() && finish == null) {
            card.setBackground(home.rounded(Surface.FAST_CARD, 14));
            return;
        }
        GradientDrawable pane = launcher || finish!=null ? new GradientDrawable() {
            private final LauncherRim rim = launcher ? new LauncherRim() : null;
            private final RectF face = new RectF();
            private final int tint = launcher ? LauncherRim.wallpaper(home) : 0;
            @Override public void draw(Canvas canvas) {
                face.set(getBounds());
                if (finish==null || !finish.replaces()) {
                    if (launcher) rim.draw(canvas, face, radius, home.density, tint);
                    else super.draw(canvas);
                }
                if (finish!=null) finish.draw(canvas,face.left,face.top,face.width(),face.height(),radius);
            }
        } : new GradientDrawable();
        int a = Math.min(245, Color.alpha(color) * home.glass.values[13] / 45);
        fallbackFill = opacity == 0 ? color : (color & 0xffffff) | (a << 24);
        pane.setColor(fallbackFill);
        if (home.fast()) pane.setColor(Surface.FAST_CARD);
        pane.setCornerRadius(radius);
        pane.setStroke(Math.max(1, home.dp(.5f)), 0x55ffffff);
        if (home.aero()) LiteFinish.coat(pane, false, home.density);
        if (home.frost()) pane.setColor(home.night ? 0x783d4150 : 0x59f5f8ff);
        card.setBackground(pane);
        if (opacity != 0) cards.add(card);
    }

    @Override protected void onLayout(boolean changed, int l, int t, int r, int b) {
        super.onLayout(changed, l, t, r, b);
        if (opacity == 0)
            return;
        retained = 0;
        int words = cards.size() * 2 + 2;
        if (positions == null || positions.capacity() != words)
            positions = ByteBuffer.allocateDirect(words * Integer.BYTES)
                .order(ByteOrder.nativeOrder()).asIntBuffer();
        minDx = Long.MIN_VALUE;
        maxDx = Long.MAX_VALUE;
        for (int i = 0; i < cards.size(); i++) {
            View card = cards.get(i);
            card.getDrawingRect(rect);
            offsetDescendantRectToMyCoords(card, rect);
            minDx = Math.max(minDx, 1L - side - rect.left);
            maxDx = Math.min(maxDx, -1L - rect.left);
            positions.put(2 * i, rect.left);
            positions.put(2 * i + 1, rect.top);
        }
        invalidate();
    }

    void scrolled() {
        if (opacity > 0)
            invalidate();
    }

    void translation(float x) {
        // Android rounds window positions, but the panel's render node
        // retains the fractional slide. Keep the wallpaper fixed beneath it.
        float rest = x - Math.round(x);
        if (rest == subpixelX) return;
        subpixelX = rest;
        scrolled();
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
            if (source != next) {
                source = next;
                image.setShader(new BitmapShader(source, Shader.TileMode.CLAMP, Shader.TileMode.CLAMP));
            }
            boolean combined = !launcher && source != s.wallpaper;
            if (combined != fused) {
                fused = combined;
                for (int i = 0; i < cards.size(); i++)
                    ((GradientDrawable) cards.get(i).getBackground())
                        .setColor(fused ? Color.TRANSPARENT : fallbackFill);
            }
            image.setAlpha(fused ? s.libraryAlpha : opacity);
        }
        home.panels.getLocationOnScreen(origin);
        shelf.getLocationOnScreen(location);
        // Sample the viewport origin, independent of scroll position. The
        // category zoom scales the shelf uniformly around its screen pivot.
        int x = location[0] - origin[0], y = location[1] - origin[1];
        float zoom = shelf.getScaleY(), shift = getTranslationY();
        int top = zoom == 1 ? shelf.coveredTop() : 0, bottom = shelf.getHeight();
        if (changed || shelfX != x || shelfY != y || scale != zoom || shiftY != shift
                || clipTop != top || clipBottom != bottom) {
            shelfX = x;
            shelfY = y;
            scale = zoom;
            shiftY = shift;
            clipTop = top;
            clipBottom = bottom;
            invalidate();
        }
        return true;
    }

    // Retain the children while scrolling. Only this one display list
    // changes. Coordinates stay in stack space, so the moving shader matrix
    // updates once and a new batch is needed only when a mesh band enters or leaves.
    @Override protected void onDraw(Canvas canvas) {
        if (source == null || clipBottom <= clipTop || scale <= 0)
            return;
        // A fling can advance after pre-draw. Cull in the actual scroll
        // viewport, while the shader stays registered to the full backdrop.
        int left = getLeft() - shelf.getScrollX(), top = getTop() - shelf.getScrollY();
        matrix.setScale(width / (scale * source.getWidth()), height / (scale * source.getHeight()));
        matrix.postTranslate(-left - (shelfX + subpixelX) / scale, -top - shiftY - shelfY / scale);
        image.getShader().setLocalMatrix(matrix);
        // Include fractional edge pixels during slides and spring returns.
        int dx = scale == 1 ? shelfX + left + (int) Math.ceil(subpixelX) : left;
        int dy = top + (int) Math.ceil(shiftY) - clipTop;
        int w = width + (subpixelX == 0 ? 0 : 1);
        int h = clipBottom - clipTop + (shiftY == (int) shiftY ? 0 : 1);
        boolean flat = legacy || (Build.VERSION.SDK_INT < 29 && canvas.isHardwareAccelerated());
        // C bounds the offsets that reuse these exact arrays. The shader
        // matrix above still tracks every subpixel, even on a cache hit.
        // Horizontal motion only culls whole cards in cards.c. Collapse
        // offsets into one cache key while every column still intersects.
        long key = dx >= minDx && dx <= maxDx + w ? Long.MIN_VALUE : dx;
        boolean reuse = retained != 0 && flat == ((retained >>> 16) == 0)
            && key == cachedX && w == cachedWidth
            && h == cachedHeight && dy >= minDy && dy <= maxDy;
        int first = 0;
        do {
            long result = retained;
            if (!reuse) {
                result = batch(state, positions, first, dx, dy, w, h,
                    vertices, flat ? null : coords, faces);
                // Later batches overwrite the arrays. Never keep their tail.
                retained = 0;
                if (first == 0 && result != 0 && result >>> 32 == 0) {
                    cachedX = key;
                    cachedWidth = w;
                    cachedHeight = h;
                    minDy = positions.get(positions.capacity() - 2);
                    maxDy = positions.get(positions.capacity() - 1);
                    retained = result;
                }
            }
            int floats = (int) result & 0xffff, indices = (int) (result >>> 16) & 0xffff;
            first = (int) (result >>> 32);
            if (flat) {
                for (int i = 0; i < floats; i += 2) {
                    float x = vertices[i], y = vertices[i + 1];
                    canvas.drawRoundRect(x, y, x + side, y + side, radius, radius, image);
                }
            } else if (indices > 0) {
                canvas.drawVertices(Canvas.VertexMode.TRIANGLES, floats, vertices, 0, coords, 0,
                    null, 0, faces, 0, indices, image);
            }
        } while (first != 0);
    }
}
