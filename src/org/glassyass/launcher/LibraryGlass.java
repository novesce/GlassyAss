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
    private static final int DIVISIONS = 12;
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
    private static native int frameBytes();
    private static native void columns(ByteBuffer frame, IntBuffer positions, int side);
    private static native int layoutBatch(ByteBuffer frame, IntBuffer positions, int side, int height,
        ByteBuffer mesh, int capacity);
    private static native boolean viewportFrame(ByteBuffer frame, int width, int height,
        int bitmapWidth, int bitmapHeight, int left, int top, int x, int y, int clipTop, int clipBottom,
        float zoom, float subpixel, float shift, int minDy, int maxDy, boolean flat, long retained);
    private final ByteBuffer state, frame;
    private final int[] origin, location;
    private float[] vertices, coords;
    private short[] faces;
    private int capacity, plannedHeight, batchLeft;
    private boolean scrollOnly, batchFlat;
    private float sx, sy, tx;
    private int shelfX, shelfY, clipTop, clipBottom;
    private float subpixelX, shiftY, scale = 1;
    private final Matrix matrix;
    private final Paint image;
    private final Home home;
    private final LibraryShelf shelf;
    private final int side;
    private final float radius;
    private final ArrayList<View> cards;
    private final Rect rect;
    private IntBuffer positions;
    private int minDy, maxDy;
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
        ByteBuffer meshState = style[0] <= 0 || style[1] <= 0 || (finish != null && finish.replaces())
            ? null : ByteBuffer.allocateDirect(meshBytes());
        float mix = meshState == null ? -1 : mesh(meshState, size, radius, h.density, style);
        opacity = mix < 0 ? 0 : launcher ? 255 : 200;
        state = opacity == 0 ? null : meshState;
        frame = opacity == 0 ? null : ByteBuffer.allocateDirect(frameBytes()).order(ByteOrder.nativeOrder());
        if (opacity == 0) {
            setWillNotDraw(true);
            origin = location = null;
            matrix = null;
            image = null;
            cards = null;
            rect = null;
            return;
        }
        origin = new int[2];
        location = new int[2];
        matrix = new Matrix();
        image = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
        cards = new ArrayList<>();
        rect = new Rect();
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
        int words = cards.size() * 2 + 2;
        if (positions == null || positions.capacity() != words)
            positions = ByteBuffer.allocateDirect(words * Integer.BYTES)
                .order(ByteOrder.nativeOrder()).asIntBuffer();
        for (int i = 0; i < cards.size(); i++) {
            View card = cards.get(i);
            card.getDrawingRect(rect);
            offsetDescendantRectToMyCoords(card, rect);
            positions.put(2 * i, rect.left);
            positions.put(2 * i + 1, rect.top);
        }
        planBatch(shelf.getHeight());
    }

    private void planBatch(int height) {
        retained = 0;
        scrollOnly = false;
        plannedHeight = height;
        int needed = layoutBatch(frame, positions, side, height, state, capacity);
        if (needed > capacity) {
            capacity = needed;
            vertices = new float[(legacy ? 2 : FLOATS) * capacity];
            if (!legacy) {
                coords = new float[vertices.length];
                faces = new short[INDICES * capacity];
            }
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
        if (opacity == 0) return;
        float rest = x - Math.round(x);
        if (rest == subpixelX) return;
        scrollOnly = false;
        subpixelX = rest;
        scrolled();
    }

    void attach() {
        if (opacity > 0)
            shelf.getViewTreeObserver().addOnPreDrawListener(this);
    }

    void detach() {
        if (opacity == 0) return;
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
        // Parent-only resizes need not re-layout the full-height stack.
        if (bottom > plannedHeight && positions != null) planBatch(bottom);
        if (changed || shelfX != x || shelfY != y || scale != zoom || shiftY != shift
                || clipTop != top || clipBottom != bottom) {
            scrollOnly = false;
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
        if (source == null || vertices == null || clipBottom <= clipTop || scale <= 0)
            return;
        // A fling can advance after pre-draw. Cull in the actual scroll
        // viewport, while the shader stays registered to the full backdrop.
        int left = getLeft() - shelf.getScrollX(), top = getTop() - shelf.getScrollY();
        boolean flat = legacy || (Build.VERSION.SDK_INT < 29 && canvas.isHardwareAccelerated());
        // A normal fling changes only the integer top. Within the native
        // batch interval the shader keeps its scale and horizontal origin.
        int dy;
        boolean reuse;
        float ty;
        if (scrollOnly && left == batchLeft && flat == batchFlat) {
            // Exact unit-zoom, zero-shift specialization of library_frame.
            dy = top - clipTop;
            reuse = retained != 0 && dy >= minDy && dy <= maxDy;
            ty = -(float)top - shelfY;
        } else {
            reuse = viewportFrame(frame, width, height, source.getWidth(), source.getHeight(),
                left, top, shelfX, shelfY, clipTop, clipBottom, scale, subpixelX, shiftY,
                minDy, maxDy, flat, retained);
            sx = frame.getFloat(0);
            sy = frame.getFloat(4);
            tx = frame.getFloat(8);
            ty = frame.getFloat(12);
            dy = frame.getInt(20);
            batchLeft = left;
            batchFlat = flat;
            scrollOnly = scale == 1 && shiftY == 0;
        }
        matrix.setScale(sx, sy);
        matrix.postTranslate(tx, ty);
        image.getShader().setLocalMatrix(matrix);
        int first = 0;
        do {
            long result = retained;
            if (!reuse) {
                result = batch(state, positions, first, frame.getInt(16), dy,
                    frame.getInt(24), frame.getInt(28),
                    vertices, flat ? null : coords, faces);
                // Later batches overwrite the arrays. Never keep their tail.
                retained = 0;
                if (first == 0 && result != 0 && result >>> 32 == 0) {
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
