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
    private Coating finish;
    private final View owner, source;
    private final float radius, depth;
    private Paint paint; // Allocated only on first sample publication.
    private final int fill;
    private Rect homeCell;
    private final LauncherRim rim;
    private final RectF face;
    static GlassPane folder(Surface screen, int x, int y, int size) {
        GlassPane cell = new GlassPane(screen.host, screen, null,
            screen.homeColors[screen.host.glass.hasLens() ? Surface.CELL_TINT : Surface.FLAT_TINT],
            0, .2f, -1, 0, false, x, y, size);
        cell.setBounds(0, 0, size, size);
        cell.setStroke(Math.max(1, screen.host.dp(.5f)), 0x38ffffff);
        cell.schedule(0);
        return cell;
    }
    private int sampledX = Integer.MIN_VALUE, sampledY, sw, sh, revision;
    private int textureId, originWidth, originHeight;
    private volatile int request;
    private float round;
    private boolean queued, recording, blurContainer;
    private Bitmap folderBackdrop;
    private boolean preparingFolder;
    private boolean navigation, inFlight, pending;
    // Only navigation serializes capture, native sampling and publication.
    // This backing never becomes a shader or enters a RenderNode.
    // native/pane.h. Live navigation has one worker at a time. Its packet
    // can be reused once finished() has acknowledged the previous frame.
    private static final int FIXED = 32, PANEL = 64, SHADED = 128, FROST = 256;
    private static final int AERO_LIGHT=1, FIRST_FRAME=2, CACHEABLE=4, HOME_RIM=8, TINT_SHIFT=4;
    private final int flags, painter;
    private static native int planStyle(int[] out, int color, int wallpaper, float radius, float depth,
        boolean rim, boolean source, boolean folder, boolean nav, int scrim, boolean cell, int x, int y, int size);
    private static final int PAD = 21, DENSITY = 23, BACKING = 24, POST_BLUR = 25,
        ALPHA = 26, TINT = 27, BITMAP_W = 28, BITMAP_H = 29, CAPTURE_FILL = 30,
        TX = 31, TY = 32, SX = 33, SY = 34, LENS_RADIUS = 35, OUTPUT_X = 36, OUTPUT_Y = 37, WORDS = 38;
    private int[] livePacket;
    private Bitmap viewport;
    private Canvas capture;
    private int panelScrim, minimumTint;
    private boolean inPanel;

    // Cache only immutable wallpaper results. Never retain a view, a folder
    // screenshot, a capture of another control, or a live navigation buffer.
    // Each entry carries the complete native sample plan, including the crop.
    static final class Cache {
        // Only Home's single optics executor uses these. Detach both bitmaps
        // after the synchronous software draw, including exceptional exits.
        private Canvas canvas;
        private Paint paint;
        private Matrix matrix;
        private void drawWallpaper(Bitmap target, Bitmap wallpaper, int[] style, int flags, int scrim) {
            if (canvas == null) {
                paint = new Paint(Paint.FILTER_BITMAP_FLAG);
                matrix = new Matrix();
                canvas = new Canvas();
            }
            BitmapShader image = new BitmapShader(wallpaper, Shader.TileMode.CLAMP, Shader.TileMode.CLAMP);
            matrix.setScale(Float.intBitsToFloat(style[SX]), Float.intBitsToFloat(style[SY]));
            matrix.postTranslate(Float.intBitsToFloat(style[TX]), Float.intBitsToFloat(style[TY]));
            image.setLocalMatrix(matrix);
            canvas.setBitmap(target);
            try {
                paint.setShader(image);
                canvas.drawPaint(paint);
                if ((flags & SHADED) != 0) canvas.drawColor(scrim);
            } finally {
                paint.setShader(null);
                canvas.setBitmap(null);
            }
        }

        private static final int LIMIT = 768 << 10;
        private static final class Entry {
            final int texture,flags,scrim,size;
            final float depth;
            final int[] plan;
            final Bitmap bitmap;
            final boolean suggestions;
            Entry(int size,boolean suggestions,int texture,int flags,int scrim,float depth,int[] plan,Bitmap bitmap) {
                this.size=size;
                this.suggestions=suggestions;
                this.texture=texture; this.flags=flags; this.scrim=scrim;
                this.depth=depth; this.plan=plan; this.bitmap=bitmap;
            }
        }
        private final Entry[] entries=new Entry[4];
        private int bytes,count;
        private volatile int epoch;
        synchronized void clear() {
            ++epoch;
            java.util.Arrays.fill(entries,null);
            bytes=count=0;
        }
        // Switching to another task is common for a launcher. Preserve just
        // the newest Today lens on UI_HIDDEN. Pressure and wallpaper changes
        // always call clear(), including while the launcher is in the back.
        synchronized void hidden() {
            Entry today=null;
            for (int i=0;i<count;++i) {
                if (entries[i].suggestions) {
                    today=entries[i];
                    break;
                }
            }
            clear();
            if (today!=null && today.size<=(512<<10)) {
                entries[0]=today;
                bytes=today.size;
                count=1;
            }
        }
        synchronized Bitmap find(int texture,int flags,int scrim,float depth,int[] plan) {
            for (int i=0;i<count;++i) {
                Entry e=entries[i];
                if (e.texture==texture && e.flags==flags && e.scrim==scrim && e.depth==depth &&
                        java.util.Arrays.equals(plan,e.plan)) return e.bitmap;
            }
            return null;
        }
        synchronized void keep(int token,boolean suggestions,int texture,int flags,int scrim,
                               float depth,int[] plan,Bitmap bitmap) {
            int size=bitmap.getAllocationByteCount();
            if (token!=epoch || size>LIMIT) return;
            while (count==entries.length || bytes+size>LIMIT) {
                bytes-=entries[--count].size;
                entries[count]=null; // Android may still replay a display list with this image.
            }
            System.arraycopy(entries,0,entries,1,count);
            entries[0]=new Entry(size,suggestions,texture,flags,scrim,depth,plan,bitmap);
            ++count;
            bytes+=size;
        }
    }
    static GlassPane suggestions(Home h,View owner,int fill,float radius) {
        GlassPane pane=new GlassPane(h,owner,null,fill,radius,.2f);
        pane.inPanel=true;
        return pane;
    }
    static void warmSuggestions(Home h,int x,int y,int w,int height,float radius,int fill) {
        // Surface ownership skips listeners. Only a matching view can publish
        // this render, so a prediction never changes the geometry on screen.
        if (w<2 || height<2 || h.optics.isShutdown()) return;
        GlassPane pane=suggestions(h,h.surface,fill,radius);
        pane.submit(h.surface,w,height,x,y,h.panels.getWidth(),h.panels.getHeight(),true);
    }
    private void cancelSample() {
        request++;
        sampledX = Integer.MIN_VALUE;
        if (paint != null) paint.setShader(null);
    }

    static GradientDrawable abovePanel(Home h, View view, int color, float r, float depth, int scrim) {
        return new GlassPane(h, view, null, color, r, depth, Look.SEARCH, scrim, false, 0, 0, 0);
    }

    static GlassPane folderPanel(Home h, View panel, int color, float radius, float depth) {
        GlassPane pane = new GlassPane(h, panel, null, color, radius, depth, Look.FOLDERS, 0, false, 0, 0, 0);
        // Only the static fallback needs a solid backing. Both glass engines
        // sample the same undimmed Home scene and keep their own edge optics.
        if (h.glass.hasLens()) pane.setColor(h.surface.homeColors[Surface.FOLDER_TINT]);
        pane.preparingFolder = h.blur();
        return pane;
    }
    void folderReady(Bitmap image) {
        preparingFolder = false;
        folderBackdrop = image;
        schedule(0);
    }

    static GradientDrawable confirmation(Home h, View view, int fill) {
        GlassPane pane=new GlassPane(h,view,null,fill,h.dp(36),.2f);
        if(!h.night) pane.minimumTint=194;
        return pane;
    }
    // Popovers sit directly over sharp icons, often at the user's lowest
    // tint strength. Keep the sampled wallpaper, never a second set of labels.
    static GradientDrawable menu(Home h, View view, int fill, float radius) {
        GlassPane pane = new GlassPane(h, view, null, fill, radius, .2f);
        pane.minimumTint = 168;
        // No wallpaper shader on first draw or in the low-memory fallback.
        pane.setColor(pane.fill | 0xff000000);
        if (h.glass.active() && !h.aero())
            pane.setStroke(Math.max(1, h.dp(.5f)), 0x48ffffff);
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
    static GlassPane navigation(Home h, View view, View behind, int color, float r) {
        return new GlassPane(h, view, behind, color, r, .2f, Look.MENU, 0, true, 0, 0, 0);
    }
    private GlassPane(Home h, View v, View source, int color, float r, float depth) {
        this(h,v,source,color,r,depth,Look.MENU,0,false,0,0,0);
    }
    private GlassPane(Home h, View v, View source, int color, float r, float depth,
                      int area, int scrim, boolean nav, int x, int y, int size) {
        this.h = h;
        owner = v;
        this.source = source;
        this.depth = depth;
        boolean launcher = h.glass.launcher(), folder = area == Look.FOLDERS;
        int[] style = h.glass.paneStyle;
        painter = planStyle(style,color,LauncherRim.wallpaper(h),r,depth,launcher,source!=null,folder,nav,scrim,area<0,x,y,size);
        flags = style[0];
        fill = style[1];
        radius = Float.intBitsToFloat(style[2]);
        if (area < 0) homeCell = new Rect(x,y,style[3],style[4]);
        rim = launcher ? new LauncherRim(folder) : null;
        face = launcher ? new RectF() : null;
        setColor(fill);
        if (h.aero()) LiteFinish.coat(this, (painter & AERO_LIGHT) != 0, h.density);
        setCornerRadius(radius);
        boolean listen = !h.lite() && v != h.surface;
        boolean attached = listen && v.isAttachedToWindow();
        // An already attached owner historically schedules as a plain menu
        // before the factory installs its panel, folder or navigation role.
        if (area == Look.MENU || attached) finish = Coating.forArea(h,Look.MENU);
        if (listen) {
            v.addOnAttachStateChangeListener(this);
            v.addOnLayoutChangeListener((view, a, b, c, d, e, f, g, i) -> schedule(0));
            if (attached) {
                v.getViewTreeObserver().addOnScrollChangedListener(this);
                schedule(0);
            }
        }
        panelScrim = scrim;
        blurContainer = folder;
        navigation = nav;
        if (area >= 0 && area != Look.MENU) finish = Coating.forArea(h,area);
    }
    @Override
    public void setCornerRadius(float r) {
        super.setCornerRadius(r);
        round = r;
    }
    @Override
    public void onViewAttachedToWindow(View v) {
        if ((flags & FIXED) == 0)
            v.getViewTreeObserver().addOnScrollChangedListener(this);
        schedule(0);
    }
    @Override
    public void onViewDetachedFromWindow(View v) {
        if (v.getViewTreeObserver().isAlive())
            v.getViewTreeObserver().removeOnScrollChangedListener(this);
        v.removeCallbacks(this);
        queued = false;
        pending = false;
        viewport = null;
        folderBackdrop = null;
        capture = null;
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
        // Panel headers are outside the scrolling content. A list movement
        // must not enqueue a second lens at an intermediate slide offset.
        if ((flags & PANEL) != 0) return;
        if (source != null)
            sampledX = Integer.MIN_VALUE;
        else if (sampledX != Integer.MIN_VALUE) {
            int[] position = h.glass.position, base = h.glass.base;
            // Fixed search bars share the tree observer with the scrolling list.
            owner.getLocationOnScreen(position);
            h.panels.getLocationOnScreen(base);
            if (sampledX == position[0] - base[0] && sampledY == position[1] - base[1]
                && revision == h.surface.generation)
                return;
        }
        schedule(0);
    }
    private void schedule(int delay) {
        if (h.lite() || (finish != null && finish.replaces())) return;
        if (navigation && inFlight) {
            pending = true;
            return;
        }
        if (!queued && owner.isAttachedToWindow()) {
            queued = true;
            if (navigation || delay==0) owner.postOnAnimation(this);
            else owner.postDelayed(this, delay);
        }
    }
    // Only one live sample at a time. Publish it before taking the newest
    // viewport so a continuous fling cannot starve the glass renderer.
    private void finished() {
        inFlight = false;
        if (pending) {
            pending = false;
            schedule(0);
        }
    }
    private Bitmap captureSource(int[] style) {
        int w = style[BITMAP_W], height = style[BITMAP_H];
        // The worker may blur the input in place. Navigation does not
        // schedule another capture until finished() returns it to the UI.
        // Other panes can overlap, so keep their inputs independent.
        Bitmap image = navigation ? viewport : null;
        Canvas canvas = capture;
        if (image == null || image.getWidth() != w || image.getHeight() != height) {
            image = Bitmap.createBitmap(w, height, Bitmap.Config.ARGB_8888);
            canvas = new Canvas(image);
            if (navigation) {
                viewport = image;
                capture = canvas;
            }
        }
        int saved = canvas.save();
        try {
            canvas.drawColor(style[CAPTURE_FILL]);
            canvas.translate(Float.intBitsToFloat(style[TX]), Float.intBitsToFloat(style[TY]));
            canvas.scale(Float.intBitsToFloat(style[SX]), Float.intBitsToFloat(style[SY]));
            source.draw(canvas);
        } finally {
            canvas.restoreToCount(saved);
        }
        return image;
    }
    private Bitmap backdrop(Surface screen) {
        if (folderBackdrop != null) return folderBackdrop;
        boolean soft = (flags & FROST) != 0 || ((flags & SHADED) != 0 && h.blur());
        return soft ? screen.softened : screen.wallpaper;
    }
    @Override
    public void draw(Canvas c) {
        if (recording) return;
        if (finish == null || !finish.replaces()) drawBase(c);
        if (finish != null) {
            Rect b=getBounds();
            finish.draw(c,b.left,b.top,b.width(),b.height(),round);
        }
    }
    private void drawBase(Canvas c) {
        if (h.lite()) {
            super.draw(c);
            return;
        }
        // The first frame can arrive before the next Choreographer callback.
        // A cache lookup only binds a shader. All sampling stays on the worker.
        if (queued && (painter & FIRST_FRAME)!=0 && sw==0 &&
                h.surface.wallpaper!=null && owner.isShown()) {
            owner.removeCallbacks(this);
            run();
        }
        if (paint != null && paint.getShader() != null && revision == h.surface.generation) {
            Rect b = getBounds();
            c.drawRoundRect(b.left, b.top, b.right, b.bottom, round, round, paint);
        } else if (revision != h.surface.generation)
            schedule(0);
        if (rim == null)
            super.draw(c);
        else {
            face.set(getBounds());
            rim.draw(c, face, round, h.density, (painter & HOME_RIM) != 0
                ? h.surface.homeColors[Surface.RIM_TINT] : fill);
        }
    }
    @Override
    public void run() {
        queued = false;
        if (finish != null && finish.replaces()) return;
        Surface screen = h.surface;
        int w = homeCell == null ? owner.getWidth() : homeCell.width(),
            height = homeCell == null ? owner.getHeight() : homeCell.height();
        if (preparingFolder || w < 2 || height < 2 || h.ptr == 0 || !owner.isAttachedToWindow() || !owner.isShown())
            return;
        if (!h.glass.enabled || (!h.glass.launcher() && h.glass.values[1] == 0) || ((flags & FROST) != 0 && !h.blur())) {
            cancelSample();
            setColor(fill);
            revision = screen.generation;
            return;
        }
        if (source == null && folderBackdrop == null && screen.wallpaper == null) {
            if (homeCell == null)
                schedule(120);
            return;
        }
        View origin = source == null ? h.panels : source;
        int[] position = h.glass.position, base = h.glass.base;
        Rect clip = h.glass.clip;
        int x, y;
        // App Picks can also own an independent task. In that window the
        // header is not a child of PanelHost and uses screen coordinates.
        if (blurContainer && owner.getParent() instanceof View) {
            // The panel expands from the miniature in a separate window.
            // Its transformed screen position is not the lens's final crop.
            View parent = (View)owner.getParent();
            parent.getLocationOnScreen(position);
            origin.getLocationOnScreen(base);
            x = position[0] - base[0] + owner.getLeft() - parent.getScrollX();
            y = position[1] - base[1] + owner.getTop() - parent.getScrollY();
        } else if ((inPanel || (flags & PANEL) != 0) && owner.getWindowToken()==h.panels.getWindowToken()) {
            // The fixed header and its shaded wallpaper move as one. Use
            // layout coordinates even while the panel is still off screen.
            // Screen coordinates clamp the first sample to a wallpaper edge
            // and swap in a different shade as soon as the animation ends.
            owner.getDrawingRect(clip);
            h.panels.offsetDescendantRectToMyCoords(owner, clip);
            x = clip.left;
            y = clip.top;
        } else {
            if (!owner.getGlobalVisibleRect(clip)) return;
            owner.getLocationOnScreen(position);
            origin.getLocationOnScreen(base);
            x = homeCell == null ? position[0] - base[0] : homeCell.left;
            y = homeCell == null ? position[1] - base[1] : homeCell.top;
        }
        submit(screen,w,height,x,y,origin.getWidth(),origin.getHeight(),false);
    }
    private void submit(Surface screen,int w,int height,int x,int y,int fullW,int fullH,boolean warm) {
        if (fullW <= 0 || fullH <= 0 || h.optics.isShutdown())
            return;
        // Surface advances its generation before publishing the new textures.
        // A header opened during that interval can have the right generation
        // but still be sampling the previous wallpaper at the old scale.
        Bitmap wallpaper = source == null ? backdrop(screen) : null;
        if (source == null && wallpaper == null) return;
        int texture = wallpaper == null ? 0 : wallpaper.getGenerationId();
        if (sampledX == x && sampledY == y && sw == w && sh == height && revision == screen.generation
                && textureId == texture && originWidth == fullW && originHeight == fullH)
            return;
        if (navigation && livePacket == null) livePacket = new int[WORDS];
        int[] style = navigation ? livePacket : new int[WORDS];
        if (!h.glass.sample(style, w, height, flags, blurContainer && folderBackdrop != null, fill,
                minimumTint, x, y, fullW, fullH, wallpaper, radius)) {
            revision = screen.generation;
            cancelSample();
            return;
        }
        int serial = ++request, gen = screen.generation;
        sampledX = x;
        sampledY = y;
        sw = w;
        sh = height;
        revision = gen;
        textureId = texture;
        originWidth = fullW;
        originHeight = fullH;
        Cache cache=(painter & CACHEABLE)!=0 && !h.powerBudget.tiny
            ? h.glass.paneCache : null;
        int token=cache==null ? 0 : cache.epoch;
        if (cache!=null) {
            Bitmap ready=cache.find(texture,flags,panelScrim,depth,style);
            if (ready!=null) {
                if (!warm) apply(ready,style);
                if (h.traceLoad && inPanel) android.util.Log.d("GlassyLoad","suggestions-lens hit");
                return;
            }
        }
        if (h.traceLoad && inPanel) android.util.Log.d("GlassyLoad",
            "suggestions-lens "+(warm?"warm":"miss")+" "+x+","+y+" "+w+"x"+height);
        int bw = style[BITMAP_W], bh = style[BITMAP_H];
        if (warm && (cache==null || (long)bw*bh > Cache.LIMIT/4)) return;
        Bitmap content = null;
        if (source != null) {
            // Only our own list behind the dock. No screen capture, file or credential window.
            try {
                recording = true;
                content = captureSource(style);
            } catch (OutOfMemoryError | IllegalArgumentException ex) {
                sampledX = Integer.MIN_VALUE;
                return;
            } finally {
                recording = false;
            }
        }
        Bitmap sampled = content;
        inFlight = navigation;
        try {
            h.optics.execute(() -> {
                boolean posted = false;
                Bitmap bg = sampled, result = null;
                try {
                    if (serial != request || gen != screen.generation)
                        return;
                    if (cache!=null) {
                        if (warm && token!=cache.epoch) return;
                        // The single optics worker might just have completed a
                        // matching prefetch while this request was queued.
                        Bitmap ready=cache.find(texture,flags,panelScrim,depth,style);
                        if (ready!=null) {
                            posted=warm || h.ui.post(() -> {
                                if (serial==request && gen==screen.generation && h.ptr!=0 &&
                                        owner.isAttachedToWindow() && wallpaper==backdrop(screen))
                                    apply(ready,style);
                            });
                            return;
                        }
                    }
                    if (bg == null) {
                        if (wallpaper == null)
                            return;
                        bg = Bitmap.createBitmap(bw, bh, Bitmap.Config.ARGB_8888);
                        h.glass.paneCache.drawWallpaper(bg, wallpaper, style, flags, panelScrim);
                    }
                    if (serial != request || gen != screen.generation) return;
                    boolean frost = (flags & FROST) != 0;
                    result = frost ? bg : Bitmap.createBitmap(bw, bh, Bitmap.Config.ARGB_8888);
                    Bitmap done = result;
                    if (serial != request || gen != screen.generation)
                        return;
                    if (!frost && !Home.lens(bg, done, style[PAD], Float.intBitsToFloat(style[LENS_RADIUS]), depth,
                            Float.intBitsToFloat(style[DENSITY]), style, Float.intBitsToFloat(style[BACKING])))
                        return;
                    // The navigation lens already diffuses the backdrop in
                    // native code. Preserve its refraction and specular edge.
                    if (style[POST_BLUR] != 0)
                        Home.blurPanel(done);
                    if (serial != request || gen != screen.generation)
                        return;
                    if (!h.powerBudget.direct) done.prepareToDraw();
                    if (cache!=null) {
                        cache.keep(token,inPanel,texture,flags,panelScrim,depth,style,done);
                        // Once handed to the cache a bitmap can already be
                        // bound to the UI. Never recycle it on a failed post.
                        if (bg==result) bg=null;
                        result=null;
                        if (warm) { posted=true; return; }
                    }
                    posted = h.ui.post(() -> {
                        try {
                            if (h.ptr == 0 || serial != request || gen != screen.generation
                                || !owner.isAttachedToWindow())
                                return;
                            if (source == null && wallpaper != backdrop(screen)) {
                                sampledX = Integer.MIN_VALUE;
                                schedule(0);
                                return;
                            }
                            apply(done, style);
                        } finally {
                            if (navigation) finished();
                        }
                    });
                } catch (OutOfMemoryError ignored) { /* Rounded tint remains usable. */
                } finally {
                    // Navigation owns a persistent capture. Frost can hand the
                    // input itself to the UI. Release only unpublished pixels.
                    if (bg != null && (!navigation || sampled == null) && (bg != result || !posted))
                        bg.recycle();
                    if (!posted && result != null && result != bg) result.recycle();
                    // End of the folder batch, on the thread owning the mapping.
                    if (blurContainer) Surface.sceneIdle();
                    // A failed lens is not a cache hit. Allow the next layout
                    // or reposition to retry, without looping under memory pressure.
                    if (!posted && !warm && (navigation || serial == request))
                        h.ui.post(() -> {
                            if (serial == request) sampledX = Integer.MIN_VALUE;
                            if (navigation) finished();
                        });
                }
            });
        } catch (RejectedExecutionException ignored) {
            inFlight = false;
            sampledX = Integer.MIN_VALUE;
        }
    }

    private void apply(Bitmap done, int[] style) {
        int pad = style[PAD];
        BitmapShader shader =
            new BitmapShader(done, Shader.TileMode.CLAMP, Shader.TileMode.CLAMP);
        // Shader.setLocalMatrix copies the matrix before publication.
        Matrix shaderMatrix = h.glass.shaderMatrix;
        shaderMatrix.setTranslate(-pad, -pad);
        shaderMatrix.postScale(Float.intBitsToFloat(style[OUTPUT_X]), Float.intBitsToFloat(style[OUTPUT_Y]));
        shader.setLocalMatrix(shaderMatrix);
        if (paint == null) paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
        paint.setShader(shader);
        // The opened folder already contains the refracted scene. A second
        // unfiltered copy below it would put a sharp ghost over the lens.
        paint.setAlpha(style[ALPHA]);
        int tint = painter >>> TINT_SHIFT;
        setColor(tint == 0 ? style[TINT] : h.surface.homeColors[tint]);
        if (homeCell != null) {
            h.surface.releasePages();
            h.surface.invalidate();
        } else
            invalidateSelf();
    }
}
