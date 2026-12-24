// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;
import android.graphics.*;
import android.graphics.drawable.GradientDrawable;
import android.view.*;
import java.util.concurrent.RejectedExecutionException;

// A small cached wallpaper sample per visible surface. The movable background
// and the static rim are composited below text, icons and touch feedback.
final class GlassPane extends GradientDrawable
    implements View.OnAttachStateChangeListener, ViewTreeObserver.OnScrollChangedListener, Runnable {
    private final Home h;
    private final View owner, source;
    private final float radius, depth;
    private final int[] position = new int[2], base = new int[2];
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final Rect clip = new Rect();
    private final Matrix shaderMatrix = new Matrix();
    private final int fill;
    private Rect homeCell;
    private LauncherRim rim;
    private final RectF face = new RectF();
    static GlassPane folder(Surface screen, int x, int y, int size) {
        GlassPane cell = new GlassPane(screen.host, screen, null, 0xa4323239, .25f * size, .2f);
        cell.homeCell = new Rect(x, y, x + size, y + size);
        cell.setBounds(0, 0, size, size);
        cell.setStroke(Math.max(1, screen.host.dp(.5f)), 0x38ffffff);
        cell.schedule(0);
        return cell;
    }
    private int sampledX = Integer.MIN_VALUE, sampledY, sw, sh, revision;
    private volatile int request;
    private float round;
    private boolean queued, recording, blurContainer;
    private int panelScrim;
    private final LibraryGlass shelf;
    private boolean live, visible;
    private int screenX, screenY;

    static GlassPane shelf(Home h, View view, int color, float radius, LibraryGlass shelf) {
        GlassPane pane = new GlassPane(h, view, null, color, radius, .2f, shelf);
        pane.panelScrim = 0x66000000;
        if (h.glass.enabled && h.glass.values[1] > 0 && pane.rim == null)
            pane.setColor((color & 0xffffff) | (Math.min(245, Color.alpha(color) * h.glass.values[13] / 45) << 24));
        return pane;
    }

    boolean tracking() { return live && visible; }
    int leftInStack() { return clip.left; }
    int topInStack() { return clip.top; }

    void layoutInStack() {
        owner.getDrawingRect(clip);
        shelf.offsetDescendantRectToMyCoords(owner, clip);
    }

    boolean place(int left, int top, int width, int height, boolean changed) {
        int x = left + clip.left, y = top + clip.top;
        boolean inView = x < width && x + owner.getWidth() > 0 && y < height && y + owner.getHeight() > 0;
        if (!inView) {
            boolean wasLive = live;
            if (visible)
                cancelSample();
            return wasLive;
        }
        if (!changed && visible && screenX == x && screenY == y)
            return false;
        visible = true;
        screenX = x;
        screenY = y;
        if (!live || changed) {
            if (rim == null) {
                int a = Math.min(245, Color.alpha(fill) * h.glass.values[13] / 45);
                setColor(shelf.fused() ? Color.TRANSPARENT : (fill & 0xffffff) | (a << 24));
            }
            owner.invalidate();
        }
        live = true;
        request++;
        sampledX = Integer.MIN_VALUE;
        return true;
    }

    void finishSample() {
        if (visible && live)
            run();
    }

    void cancelSample() {
        request++;
        visible = live = false;
        sampledX = Integer.MIN_VALUE;
        paint.setShader(null);
    }

    static GradientDrawable abovePanel(Home h, View view, int color, float r, float depth, int scrim) {
        GlassPane pane = new GlassPane(h, view, null, color, r, depth);
        pane.panelScrim = scrim;
        return pane;
    }

    static GradientDrawable folderPanel(Home h, View panel, int color, float radius, float depth) {
        GlassPane pane = new GlassPane(h, panel, null, color, radius, depth);
        pane.blurContainer = true;
        if (pane.rim != null)
            pane.rim = new LauncherRim(true);
        return pane;
    }

    static GradientDrawable wallpaper(Home h, View view, int color, float r, float depth) {
        return new GlassPane(h, view, null, color, r, depth);
    }
    static GradientDrawable frost(Home h, View view, int color, float r) {
        return new GlassPane(h, view, null, color, r, 0);
    }
    static GradientDrawable overContent(Home h, View view, View behind, int color, float r) {
        return new GlassPane(h, view, behind, color, r, .2f);
    }
    private GlassPane(Home h, View v, View source, int color, float r, float depth) {
        this(h, v, source, color, r, depth, null);
    }
    private GlassPane(Home h, View v, View source, int color, float r, float depth, LibraryGlass shelf) {
        this.h = h;
        this.shelf = shelf;
        owner = v;
        this.source = source;
        rim = h.glass.launcher() ? new LauncherRim() : null;
        fill = rim == null || source != null || depth <= .1f || depth >= .3f || Color.alpha(color) >= 190
            ? color : LauncherRim.wallpaper(h);
        radius = r;
        this.depth = depth;
        setColor(fill);
        setCornerRadius(radius);
        if (v == h.surface || shelf != null)
            return;
        v.addOnAttachStateChangeListener(this);
        v.addOnLayoutChangeListener((view, a, b, c, d, e, f, g, i) -> schedule(48));
        if (v.isAttachedToWindow())
            onViewAttachedToWindow(v);
    }
    @Override
    public void setCornerRadius(float r) {
        super.setCornerRadius(r);
        round = r;
    }
    @Override
    public void onViewAttachedToWindow(View v) {
        v.getViewTreeObserver().addOnScrollChangedListener(this);
        schedule(0);
    }
    @Override
    public void onViewDetachedFromWindow(View v) {
        if (v.getViewTreeObserver().isAlive())
            v.getViewTreeObserver().removeOnScrollChangedListener(this);
        v.removeCallbacks(this);
        queued = false;
        cancelSample();
    }
    static void reposition(View v) {
        if (v.getBackground() instanceof GlassPane)
            ((GlassPane) v.getBackground()).schedule(0);
        if (v instanceof ViewGroup) {
            ViewGroup g = (ViewGroup) v;
            for (int i = 0; i < g.getChildCount(); i++) reposition(g.getChildAt(i));
        }
    }
    @Override
    public void onScrollChanged() {
        if (source != null)
            sampledX = Integer.MIN_VALUE;
        else if (sampledX != Integer.MIN_VALUE) {
            // Fixed search bars share the tree observer with the scrolling list.
            owner.getLocationOnScreen(position);
            h.panels.getLocationOnScreen(base);
            if (sampledX == position[0] - base[0] && sampledY == position[1] - base[1]
                && revision == h.surface.generation)
                return;
        }
        schedule(64);
    }
    private void schedule(int delay) {
        if (shelf == null && !queued && owner.isAttachedToWindow()) {
            queued = true;
            owner.postDelayed(this, delay);
        }
    }
    @Override
    public void draw(Canvas c) {
        if (recording)
            return;
        if (!live && paint.getShader() != null && revision == h.surface.generation) {
            Rect b = getBounds();
            c.drawRoundRect(b.left, b.top, b.right, b.bottom, round, round, paint);
        } else if (revision != h.surface.generation)
            schedule(0);
        if (rim == null)
            super.draw(c);
        else {
            face.set(getBounds());
            rim.draw(c, face, round, h.density, fill);
        }
    }
    @Override
    public void run() {
        queued = false;
        Surface screen = h.surface;
        int w = homeCell == null ? owner.getWidth() : homeCell.width(),
            height = homeCell == null ? owner.getHeight() : homeCell.height();
        if (w < 2 || height < 2 || h.ptr == 0 || !owner.isAttachedToWindow() || !owner.isShown())
            return;
        if (!h.glass.enabled || (!h.glass.launcher() && h.glass.values[1] == 0) || (depth == 0 && !h.prefs.getBoolean("blur", true))) {
            paint.setShader(null);
            setColor(fill);
            revision = screen.generation;
            return;
        }
        if (source == null && screen.wallpaper == null) {
            if (homeCell == null)
                schedule(120);
            return;
        }
        if (shelf == null && !owner.getGlobalVisibleRect(clip))
            return;
        owner.getLocationOnScreen(position);
        View origin = source == null ? h.panels : source;
        origin.getLocationOnScreen(base);
        int x = homeCell == null ? position[0] - base[0] : homeCell.left;
        int y = homeCell == null ? position[1] - base[1] : homeCell.top;
        if (sampledX == x && sampledY == y && sw == w && sh == height && revision == screen.generation)
            return;
        int fullW = origin.getWidth(), fullH = origin.getHeight();
        if (fullW <= 0 || fullH <= 0 || h.optics.isShutdown())
            return;
        if (shelf != null && (screenX != x || screenY != y))
            return;
        int[] style = h.glass.snapshot();
        if (homeCell != null)
            style[2] = -1;
        else if (style[18] != 0 && height <= h.dp(70)) {
            revision = screen.generation;
            paint.setShader(null);
            return;
        }
        boolean frost = depth == 0;
        // A library card sits over the already softened and dimmed panel.
        // Refracting a sharp wallpaper here would reintroduce bright streaks.
        boolean panel = panelScrim != 0 && rim != null;
        Bitmap wallpaper = frost || (panel && h.prefs.getBoolean("blur", true))
            ? screen.softened : screen.wallpaper;
        int serial = ++request, gen = screen.generation;
        sampledX = x;
        sampledY = y;
        sw = w;
        sh = height;
        revision = gen;
        float k = Math.min(.65f, (float) Math.sqrt(82000.0 / w / height));
        if (style[0] == GlassOptions.LAUNCHER && style[2] > 0)
            style[2] = source == null && !blurContainer
                ? 0 : Math.max(1, Math.round(15 * k));
        int ww = Math.max(3, Math.round(k * w)), hh = Math.max(3, Math.round(k * height));
        int pad = Math.max(3, Math.round(9 * h.density * k));
        int bw = ww + 2 * pad, bh = hh + 2 * pad;
        float density = k * h.density;
        // Same optical material and wallpaper at the same screen position
        // give exactly the same result, even for a different library category.
        String cacheKey = shelf == null || wallpaper == null ? null
            : gen + "/" + wallpaper.getGenerationId() + "/" + fullW + "/" + fullH + "/"
                + x + "/" + y + "/" + w + "/" + height + "/" + radius + "/" + style[2];
        if (cacheKey != null) {
            Bitmap hit = screen.samples.get(cacheKey);
            if (hit != null) {
                apply(hit, origin, x, y, pad, ww, hh, style[13]);
                return;
            }
        }
        Bitmap content = null;
        if (source != null) {
            // Only our own list behind the dock. No screen capture, file or credential window.
            try {
                recording = true;
                content = Bitmap.createBitmap(bw, bh, Bitmap.Config.ARGB_8888);
                Canvas canvas = new Canvas(content);
                canvas.drawColor((fill & 0xffffff) | 0xff000000);
                canvas.translate(pad - k * x, pad - k * y);
                canvas.scale(k, k);
                source.draw(canvas);
            } catch (OutOfMemoryError | IllegalArgumentException ex) {
                return;
            } finally {
                recording = false;
            }
        }
        Bitmap sampled = content;
        try {
            h.optics.execute(() -> {
                if (serial != request || gen != screen.generation)
                    return;
                try {
                    Bitmap bg = sampled;
                    if (bg == null) {
                        if (wallpaper == null)
                            return;
                        bg = Bitmap.createBitmap(bw, bh, Bitmap.Config.ARGB_8888);
                        Canvas c = new Canvas(bg);
                        Paint p = new Paint(Paint.FILTER_BITMAP_FLAG);
                        BitmapShader image =
                            new BitmapShader(wallpaper, Shader.TileMode.CLAMP, Shader.TileMode.CLAMP);
                        Matrix matrix = new Matrix();
                        matrix.setScale(k * fullW / wallpaper.getWidth(), k * fullH / wallpaper.getHeight());
                        matrix.postTranslate(pad - k * x, pad - k * y);
                        image.setLocalMatrix(matrix);
                        p.setShader(image);
                        c.drawPaint(p);
                        if (panel)
                            c.drawColor(panelScrim);
                    }
                    Bitmap done = frost ? bg : Bitmap.createBitmap(bw, bh, Bitmap.Config.ARGB_8888);
                    if (serial != request || gen != screen.generation)
                        return;
                    if (!frost && !Home.lens(bg, done, pad, k * radius, depth, density, style))
                        return;
                    if (source != null && style[0] != GlassOptions.LAUNCHER)
                        Home.blurPanel(done);
                    if (serial != request || gen != screen.generation)
                        return;
                    done.prepareToDraw();
                    h.ui.post(() -> {
                        if (h.ptr == 0 || serial != request || gen != screen.generation
                            || !owner.isAttachedToWindow())
                            return;
                        if (cacheKey != null && h.panels.isShown())
                            screen.samples.put(cacheKey, done);
                        apply(done, origin, x, y, pad, ww, hh, style[13]);
                    });
                } catch (OutOfMemoryError ignored) { /* Rounded tint remains usable. */
                }
            });
        } catch (RejectedExecutionException ignored) { /* Home was destroyed. */
        }
    }

    private void apply(Bitmap done, View origin, int x, int y, int pad, int ww, int hh, int tint) {
        int w = sw, height = sh;
        if (shelf != null) {
            owner.getLocationOnScreen(position);
            origin.getLocationOnScreen(base);
            if (position[0] - base[0] != x || position[1] - base[1] != y)
                return;
            live = false;
            shelf.invalidate();
        }
        BitmapShader shader =
            new BitmapShader(done, Shader.TileMode.CLAMP, Shader.TileMode.CLAMP);
        shaderMatrix.setTranslate(-pad, -pad);
        shaderMatrix.postScale((float) w / ww, (float) height / hh);
        shader.setLocalMatrix(shaderMatrix);
        paint.setShader(shader);
        paint.setAlpha(source == null && rim == null ? 200 : 255);
        int alpha = Math.min(245, Color.alpha(fill) * tint / 45);
        setColor((fill & 0xffffff) | (alpha << 24));
        if (homeCell != null) {
            h.surface.releasePages();
            h.surface.invalidate();
        } else
            invalidateSelf();
    }
}
