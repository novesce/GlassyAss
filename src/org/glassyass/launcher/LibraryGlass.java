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
import java.util.concurrent.atomic.AtomicBoolean;

// One position sample for the entire shelf just before Android records this
// frame. The shelf can move by scrolling, translation or a panel animation.
// The cards share both the CPU-generated optics mesh and the source textures.
final class LibraryGlass extends LinearLayout implements ViewTreeObserver.OnPreDrawListener {
    static native int[] material(int[] settings, boolean night);

    // One recipe per immutable wallpaper generation. The GNU23 material
    // plan and Android filtering/blending order stay identical to the
    // eager path. Only this recipe can publish its result, even after a
    // resize, a wallpaper change or a quick panel dismissal.
    static final class Texture implements Runnable {
        private final Bitmap bg, control;
        private final int w, h, blur, tint;
        private final boolean direct;
        private final AtomicBoolean claimed = new AtomicBoolean();
        private volatile Bitmap ready;

        Texture(Bitmap bg, Bitmap control, int w, int h, int[] mix, boolean direct) {
            this.bg = bg;
            this.control = mix[0] > 0 ? control : null;
            this.w = w;
            this.h = h;
            blur = mix[0];
            tint = mix[1];
            this.direct = direct;
        }

        @Override public void run() {
            if (!claimed.compareAndSet(false, true)) return;
            try {
                Bitmap layer = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888);
                Canvas canvas = new Canvas(layer);
                Paint sample = new Paint(Paint.FILTER_BITMAP_FLAG);
                Rect dest = new Rect(0, 0, w, h);
                canvas.drawBitmap(bg, null, dest, sample);
                if (blur > 0) {
                    sample.setAlpha(blur);
                    canvas.drawBitmap(control, null, dest, sample);
                }
                canvas.drawColor(tint);
                if (!direct) layer.prepareToDraw();
                ready = layer;
            } catch (OutOfMemoryError ignored) {
                ready = bg;
            }
        }

        // Only when detached. Android may still own display-list references.
        void trim() {
            if (ready == null) return;
            ready = null;
            claimed.set(false);
        }
    }

    // Layout-only byte offsets following the Canvas frame in library_viewport.
    private static final int FLOATS = 40, INDICES = 44, SLOTS = 48, BOX_BYTES = 52, MASK_BYTES = 56;
    private static final int EXPOSED = 60;
    static native long slideLayers(int w, int h, int span, int pitch, int count, int scroll,
        int padding, float shift, int covered, int height, boolean visible);
    private static native int meshBytes();
    private static native long mesh(ByteBuffer state, int side, float radius, float density,
        int[] settings, int color, int strength, boolean launcher, boolean legacy);
    private static native long batch(ByteBuffer state, IntBuffer positions, int first,
        int dx, int dy, int width, int height, float[] vertices, float[] coords, short[] faces);
    private static native int frameBytes();
    private static native void columns(ByteBuffer frame, IntBuffer positions, int side);
    private static native int layoutBatch(ByteBuffer frame, IntBuffer positions, int side, int height,
        ByteBuffer mesh, int capacity, boolean legacy);
    private static native long paintFrame(ByteBuffer frame, ByteBuffer mesh, IntBuffer positions,
        float[] vertices, float[] coords, short[] faces, int width, int height,
        int bitmapWidth, int bitmapHeight, int left, int top, int x, int y, int clipTop, int clipBottom,
        float zoom, float subpixel, float shift, ByteBuffer coverage, int previous);
    private final ByteBuffer state, frame;
    private final int[] origin, location;
    private float[] vertices, coords;
    private short[] faces;
    private static final int DIRTY = -2;
    private int exposedIndices = -1;
    private ByteBuffer masks;
    private IntBuffer boxes;
    private Bitmap[] icons;
    private boolean covered;

    static native boolean coverage(ByteBuffer mesh, Bitmap[] icons, IntBuffer boxes, ByteBuffer masks);
    static native int exposed(ByteBuffer mesh, ByteBuffer masks, short[] faces);

    void prepareCoverage() {
        covered = false;
        invalidateInterval();
        if (exposedIndices >= 0) exposedIndices = DIRTY;
        if (faces == null || !home.powerBudget.direct || home.surface.iconFilter != null) return;
        int slots = frame.getInt(SLOTS);
        if (slots == 0) return;
        if (icons == null || icons.length != slots) {
            icons = new Bitmap[slots];
            // Each four-icon record becomes a smaller visibility mask in place.
            ByteBuffer storage = ByteBuffer.allocateDirect(frame.getInt(BOX_BYTES)).order(ByteOrder.nativeOrder());
            boxes = storage.asIntBuffer();
            storage.limit(frame.getInt(MASK_BYTES));
            masks = storage.slice();
        } else java.util.Arrays.fill(icons, null);
        for (int i = 0, start = 0; i < cardCount; ++i, start += 4)
            shelf.collectIcons(cards[i], icons, boxes, start);
        covered = coverage(state, icons, boxes, masks);
    }

    private boolean stableIcons() {
        // The native batch reports only cards where a face was removed.
        // A recycled or animated tile restores the full mesh immediately.
        for (int i = 0; i < 16; ++i) {
            int slot = state.get(i) & 255;
            if (slot == 0) break;
            if (!shelf.stableIcons(cards[slot - 1], icons, 4 * (slot - 1))) return false;
        }
        return true;
    }

    // Native capacity tracks vertex lines and bands, or legacy rectangles.
    private int capacity, plannedHeight, batchLeft;
    private boolean batchFlat, batchCovered;
    private float sx, sy, tx, previousY = Float.NaN;
    private int shelfX, shelfY, clipTop, clipBottom;
    private float subpixelX, shiftY, scale = 1;
    private final Matrix matrix;
    private final Paint image;
    private final Home home;
    private final LibraryShelf shelf;
    private final int side;
    private final float radius;
    private final View[] cards;
    private int cardCount;
    private final Rect rect;
    private IntBuffer positions;
    private int minTop = 1, maxTop;
    private long retained;
    private final boolean launcher, blurred, legacy;
    private final int opacity;
    private int width, height, generation = -1;
    private Bitmap source;
    private boolean fused;
    private final int fallbackFill;
    private final Coating finish;
    private final Edge edge;

    // Direct-buffer prefix of card_mesh. Only the origins change after setup.
    // The border follows whole cards, independently of interior band/face culling.
    private static final class Edge {
        static final int COUNT = 16, ORIGINS = 20, SAMPLES = 152,
            INDICES = 156, CAPACITY = 160, POINTS = 164;
        final float[] xy, uv, vertices, coords;
        final int[] colors, origins;
        final short[] faces;
        final int indices;
        int valid;

        Edge(ByteBuffer state, int groups) {
            int slots = Math.min(groups, 16);
            int floats = 4 * state.getInt(SAMPLES);
            indices = state.getInt(INDICES);
            int stride = 4 * Float.BYTES * state.getInt(CAPACITY);
            xy = new float[floats];
            uv = new float[floats];
            state.position(POINTS).asFloatBuffer().get(xy);
            state.position(POINTS + stride).asFloatBuffer().get(uv);
            faces = new short[slots * indices];
            state.position(POINTS + 2 * stride).asShortBuffer().get(faces, 0, indices);
            state.rewind();
            for (int i = 1; i < slots; ++i)
                for (int j = 0; j < indices; ++j)
                    faces[i * indices + j] = (short)(faces[j] + i * (floats / 2));
            origins = new int[2 * slots];
            vertices = new float[slots * floats];
            coords = new float[vertices.length];
            // Some Canvas releases validate colors against the float count.
            colors = new int[vertices.length];
            for (int i = 0; i < vertices.length / 2; i += 2) {
                colors[i] = Color.WHITE;
                colors[i+1] = 0x00ffffff;
            }
        }

        void update(ByteBuffer state) {
            int count = state.getInt(COUNT);
            for (int i = 0; i < count; ++i) {
                int x = state.getInt(ORIGINS + 8*i), y = state.getInt(ORIGINS + 8*i + 4);
                if (i < valid && origins[2*i] == x && origins[2*i+1] == y) continue;
                origins[2*i] = x;
                origins[2*i+1] = y;
                for (int j = 0, k = i * xy.length; j < xy.length; j += 2, k += 2) {
                    vertices[k] = xy[j] + x;
                    vertices[k+1] = xy[j+1] + y;
                    coords[k] = uv[j] + x;
                    coords[k+1] = uv[j+1] + y;
                }
            }
            valid = count;
        }

        void draw(Canvas canvas, Paint image) {
            if (valid > 0)
                canvas.drawVertices(Canvas.VertexMode.TRIANGLES, valid * xy.length, vertices, 0,
                    coords, 0, colors, 0, faces, 0, valid * indices, image);
        }
    }

    LibraryGlass(Home h, LibraryShelf v, int size, int groups, int color) {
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
        ByteBuffer meshState = style[0] <= 0 || style[1] <= 0 || (finish != null && finish.replaces())
            ? null : ByteBuffer.allocateDirect(meshBytes()).order(ByteOrder.nativeOrder());
        long plan = meshState == null ? 0 : mesh(meshState, size, radius, h.density, style, color,
            h.glass.values[13], launcher, legacy);
        opacity = (int) plan & 255;
        blurred = (plan & 256) != 0;
        fallbackFill = plan == 0 ? color : (int) (plan >>> 32);
        edge = plan != 0 && groups > 0 && meshState.getInt(Edge.SAMPLES) > 0
            ? new Edge(meshState, groups) : null;
        if (plan == 0) {
            state = frame = null;
            setWillNotDraw(true);
            origin = location = null;
            matrix = null;
            image = null;
            cards = null;
            rect = null;
            return;
        }
        state = meshState;
        frame = ByteBuffer.allocateDirect(frameBytes()).order(ByteOrder.nativeOrder());
        Texture texture = h.surface.libraryBackdrop;
        if (!launcher && texture != null && texture.ready == null && !h.optics.isShutdown())
            h.optics.execute(texture);
        origin = new int[2];
        location = new int[2];
        matrix = new Matrix();
        image = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
        cards = new View[groups];
        rect = new Rect();
        image.setAlpha(opacity);
        if (launcher)
            image.setColorFilter(new PorterDuffColorFilter(0x38000000, PorterDuff.Mode.SRC_ATOP));
    }

    // The mesh and coating stay in place even at rest. Swapping each card
    // to an asynchronous bitmap after a fling changed its tone independently.
    void add(View card) {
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
        // Frost uses the same quiet tint as the normal untextured fallback.
        pane.setColor(home.fast() ? Surface.FAST_CARD : fallbackFill);
        pane.setCornerRadius(radius);
        pane.setStroke(Math.max(1, home.dp(.5f)), 0x28ffffff);
        if (home.aero()) LiteFinish.coat(pane, false, home.density);
        card.setBackground(pane);
        if (opacity != 0) cards[cardCount++] = card;
    }

    @Override protected void onLayout(boolean changed, int l, int t, int r, int b) {
        super.onLayout(changed, l, t, r, b);
        if (opacity == 0)
            return;
        int words = cardCount * 2 + 2;
        boolean moved = positions == null || positions.capacity() != words;
        if (moved)
            positions = ByteBuffer.allocateDirect(words * Integer.BYTES)
                .order(ByteOrder.nativeOrder()).asIntBuffer();
        for (int i = 0, at = 0; i < cardCount; i++, at += 2) {
            View card = cards[i];
            card.getDrawingRect(rect);
            offsetDescendantRectToMyCoords(card, rect);
            if (!moved && positions.get(at) == rect.left && positions.get(at + 1) == rect.top)
                continue;
            moved = true;
            positions.put(at, rect.left);
            positions.put(at + 1, rect.top);
        }
        // A parent relayout (such as changing the search field width) can
        // leave every measured card in place. Keep both arrays and interval.
        if (moved || shelf.getHeight() > plannedHeight) planBatch(shelf.getHeight());
    }

    private void invalidateInterval() {
        minTop = 1;
        maxTop = 0;
    }

    private void planBatch(int height) {
        invalidateInterval();
        plannedHeight = height;
        int needed = layoutBatch(frame, positions, side, height, state, capacity, legacy);
        if (needed > 0) {
            capacity = needed;
            vertices = new float[frame.getInt(FLOATS)];
            int indices = frame.getInt(INDICES);
            if (indices > 0) {
                coords = new float[vertices.length];
                faces = new short[indices];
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
        invalidateInterval();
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
        Texture texture = s.libraryBackdrop;
        Bitmap next = launcher && blurred ? s.softened : s.wallpaper;
        if (!launcher && texture != null) {
            next = texture.ready;
            if (next == null) {
                // Take over only if the worker is still queued. A busy
                // worker owns the pixels until publication. Never join it
                // or present a raw wallpaper frame between glass frames.
                texture.run();
                next = texture.ready;
                if (next == null) {
                    postInvalidateOnAnimation();
                    return false;
                }
            }
        }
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
                previousY = Float.NaN;
                image.setShader(new BitmapShader(source, Shader.TileMode.CLAMP, Shader.TileMode.CLAMP));
            }
            boolean combined = !launcher && source != s.wallpaper;
            if (combined != fused) {
                fused = combined;
                for (int i = 0; i < cardCount; i++)
                    ((GradientDrawable) cards[i].getBackground())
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
            invalidateInterval();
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
        if (source == null || vertices == null)
            return;
        // A fling can advance after pre-draw. Cull in the actual scroll
        // viewport, while the shader stays registered to the full backdrop.
        int left = getLeft() - shelf.getScrollX(), top = getTop() - shelf.getScrollY();
        boolean flat = legacy || (Build.VERSION.SDK_INT < 29 && canvas.isHardwareAccelerated());
        // The native plan includes the interval of integer stack tops
        // with identical geometry. Inside it only the shader origin moves.
        // Edge rebound translates this entire layout, including the icons.
        // Their coverage is in card coordinates and includes a filter guard.
        // Keep the same mask during vertical translation, even at subpixels.
        boolean eligible = covered && !flat && !canvas.isHardwareAccelerated() &&
            scale == 1 && shelf.steady() && home.surface.iconFilter == null;
        long result;
        float ty;
        boolean reuse = top >= minTop && top <= maxTop && left == batchLeft
            && flat == batchFlat && eligible == batchCovered;
        if (reuse) {
            result = retained;
            ty = -(float)top - shelfY;
        } else {
            result = paintFrame(frame, state, positions, vertices, flat ? null : coords, faces,
                width, height, source.getWidth(), source.getHeight(), left, top, shelfX, shelfY,
                clipTop, clipBottom, scale, subpixelX, shiftY, eligible ? masks : null, exposedIndices);
            if (result == 0) {
                invalidateInterval();
                return;
            }
            float scaleX = frame.getFloat(0), scaleY = frame.getFloat(4), offset = frame.getFloat(8);
            if (sx != scaleX || sy != scaleY || tx != offset) previousY = Float.NaN;
            sx = scaleX;
            sy = scaleY;
            tx = offset;
            ty = frame.getFloat(12);
            minTop = frame.getInt(32);
            maxTop = frame.getInt(36);
            batchLeft = left;
            batchFlat = flat;
            batchCovered = eligible;
            retained = result;
            exposedIndices = frame.getInt(EXPOSED);
        }
        if (previousY != ty) {
            matrix.setScale(sx, sy);
            matrix.postTranslate(tx, ty);
            image.getShader().setLocalMatrix(matrix);
            previousY = ty;
        }
        // Only the index order can change here. No vertex edits or Bitmap locks.
        // The native plan selects coverage only for a single, complete batch.
        // If a tile started animating, keep full indices until the next plan.
        if (exposedIndices >= 0 && !stableIcons()) {
            if (exposed(state, null, faces) < 0) {
                invalidateInterval();
                exposedIndices = DIRTY;
                return;
            }
            exposedIndices = -1;
        }
        for (;;) {
            int floats = (int) result & 0xffff, indices = (int) (result >>> 16) & 0xffff;
            if (flat) {
                for (int i = 0; i < floats; i += 2) {
                    float x = vertices[i], y = vertices[i + 1];
                    canvas.drawRoundRect(x, y, x + side, y + side, radius, radius, image);
                }
            } else if (indices > 0) {
                if (exposedIndices >= 0) indices = exposedIndices;
                if (indices > 0)
                    canvas.drawVertices(Canvas.VertexMode.TRIANGLES, floats, vertices, 0, coords, 0,
                        null, 0, faces, 0, indices, image);
                if (edge != null) {
                    if (!reuse) edge.update(state);
                    edge.draw(canvas, image);
                }
            }
            int first = (int) (result >>> 32);
            if (first == 0) break;
            result = batch(state, positions, first, frame.getInt(16), frame.getInt(20),
                frame.getInt(24), frame.getInt(28), vertices, flat ? null : coords, faces);
        }
    }
}
