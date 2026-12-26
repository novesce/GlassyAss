// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.graphics.*;
import android.os.*;
import android.text.TextUtils;
import android.view.*;
import java.io.File;
import java.nio.*;
import java.util.*;
import java.util.concurrent.atomic.AtomicReference;

// One Android rendering surface. C owns geometry, hit testing, motion and optics.
final class Surface extends View {
    static final int FAST_BG = 0xff0a142c, FAST_CARD = 0xff263958;
    private Bitmap fastSky;
    Bitmap previewSky() { return host.fast() ? fastSky : wallpaper; }
    ColorFilter iconFilter;
    private Coating dockFinish, searchFinish, folderFinish;
    private final Coating[] widgetFinish = new Coating[2];
    private final Paint digital = new Paint(Paint.ANTI_ALIAS_FLAG);
    private String timeText;
    private float digitalWidth, digitalBaseline;
    private final Paint iconPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    void changeLook(boolean resize) {
        calendarStamp = -1;
        syncTime();
        layoutScene(resize);
    }
    final Home host;
    final float d;
    int top, bottom, left, right, dockCount = 4, gridColumns = 4;
    int[] screenProfile;
    int[] widgetPreview;
    int selectedWidget = -1;
    private static final int SCENE_BYTES = 192 * 32, FRAME_BYTES = SCENE_BYTES + 192 * 128;
    static native int frameOffset(ByteBuffer owner);

    static ByteBuffer frameStorage() {
        ByteBuffer owner = ByteBuffer.allocateDirect(FRAME_BYTES + 63);
        int offset = frameOffset(owner);
        if (offset < 0 || offset > 63) throw new IllegalStateException("Invalid native frame layout");
        owner.position(offset);
        owner.limit(offset + FRAME_BYTES);
        return owner.slice().order(ByteOrder.nativeOrder());
    }

    // All slices keep the owning allocation alive. The touch API still
    // gets only its original bounded region, even during a launch animation.
    private static ByteBuffer window(ByteBuffer frame, int offset, int end) {
        ByteBuffer view = frame.duplicate();
        view.position(offset);
        view.limit(end);
        return view.slice().order(ByteOrder.nativeOrder());
    }
    private final ByteBuffer frame = frameStorage();
    final ByteBuffer bytes = window(frame, 0, SCENE_BYTES);
    final FloatBuffer list = bytes.asFloatBuffer();
    // Parallel to the touch scene. See struct dial_row in dialplan.h. The first
    // nine floats are common, followed by the geometry for this command kind.
    private static final int STRIDE = 32, OP = 0, POSE = 2, CX = 5, CY = 6,
        LABEL_X = 7, LABEL_Y = 8, DATA = 9;
    private final ByteBuffer planBytes = window(frame, SCENE_BYTES, FRAME_BYTES);
    private final FloatBuffer plan = planBytes.asFloatBuffer();
    private static native int framePlan(long ptr, long frameNs, ByteBuffer scene, ByteBuffer rows, int width,
        int height, int glassWidth, int glassHeight, float density, float baseline, float folderUnit,
        float searchWidth, float searchBaseline, int roundness, int seed, long elapsed, boolean retained,
        boolean launcher);
    // Direct-buffer contract with dialplan.h. Android supplies the live
    // references. The GNU23 plan chooses the operations and their order.
    private static final int KIND = 15, BADGE = 16, FOCUS = 32, HOSTED = 64, TITLE = 128,
        TICK = 256, FAST = 512, AERO = 1024, FROST = 2048, LENS = 4096, LAUNCHER = 8192,
        CLIP = 16384, FLAT = 32768, TINT = 65536, FIND = 131072, ROTATE = 262144,
        FLIP = 524288, SCALE = 1048576, GROUP = 4194304, MOVE = 8388608;
    private static final int COATING_ONLY = HOSTED, FOLDER_GLASS = LENS, DIMMED = FLAT,
        DIGITAL = FAST, FACE = AERO, BARE = FROST;
    private static native int canvasStyle(int[] look, boolean themed, boolean labels, boolean lite);
    private int styleBits;
    private int canvasInputs() {
        int controls = styleBits | (host.powerBudget.mode << 9);
        if (host.slots.active(0)) controls |= 1;
        if (host.slots.active(1)) controls |= 2;
        if (selectedWidget == 0) controls &= ~4;
        if (selectedWidget == 1) controls &= ~8;
        if (host.panels.editing()) controls |= 16;
        if (material[18] != 0) controls |= 32;
        if (ink[ACCENT] != 0) controls |= 64;
        if (host.movingWallpaper) controls |= 128;
        return controls;
    }
    private static native boolean lightPhoto(Bitmap image);
    private boolean bright;
    private static native void planColors(int[] out, boolean night, boolean light, int fill);
    // Mirrors the HOME_* plan in material.h. No color calculation per draw.
    static final int DOCK_TINT=0, PILL_TINT=1, FOLDER_TINT=2, CELL_TINT=3, FLAT_TINT=4,
        FROST_TINT=5, RIM_TINT=6, PHOTO_INK=7;
    final int[] homeColors = new int[8];
    private static final int CAPTION = 0, SEARCH = 1, DOT = 2, SHADOW = 3, BLUR = 4, OFFSET = 5,
        DOCK_COAT = 6, PILL_COAT = 7, ACCENT = 8;
    private final int[] ink = new int[9];
    private static native void planInk(int[] out, int[] base, int[] look, boolean night, boolean light,
        boolean lens, boolean launcher, boolean reduced, int mode, int palette,
        int fill, int accent, float density);
    boolean lightBackdrop() { return bright && host.look.v[Look.WASH] < 40; }
    private int captionInk=Color.WHITE, searchInk=Color.WHITE, dotInk=Color.WHITE;
    private float skyLeft, skyExtra;
    private void backdropBounds(RectF out,int width,int height) {
        float extra=skyExtra*height*.5f;
        out.set(skyLeft*width,-extra,(1+skyLeft+skyExtra)*width,height+extra);
    }
    private void photoContrast(boolean light) {
        if (bright==light) return;
        bright=light;
        releasePages();
        applyInk();
        invalidate();
    }
    private void bindMaterial(int[] style) {
        material = style;
        glassOffset = glass == null ? 0 : wallpaper.getHeight() - glass.getHeight();
        planInk(ink, homeColors, host.look.v, host.night, lightBackdrop(), host.glass.hasLens(),
            host.glass.launcher(), host.glass.values[18] != 0, host.powerBudget.mode, host.palette,
            style[13], style[17], d);
    }
    private void applyInk() {
        boolean darkInk=lightBackdrop();
        planColors(homeColors, host.night, darkInk, host.glass.values[13]);
        bindMaterial(material);
        captionInk = ink[CAPTION];
        searchInk = ink[SEARCH];
        dotInk = ink[DOT];
        searchType.setColor(searchInk);
        captions.setColor(captionInk);
        if (ink[SHADOW] == 0) captions.clearShadowLayer();
        else captions.setShadowLayer(Float.intBitsToFloat(ink[BLUR]), 0,
            Float.intBitsToFloat(ink[OFFSET]), ink[SHADOW]);
        View decor=host.getWindow().getDecorView();
        int bits=View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR|View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR;
        int old=decor.getSystemUiVisibility(), flags=darkInk?old|bits:old&~bits;
        if(flags!=old) decor.setSystemUiVisibility(flags);
    }
    private static native void layoutPlan(int w, int h, float d, int pitch, int icon, int label,
        boolean themed, float[] out);
    private static native void datePlan(float week, float day, float month, int offset, int today, float[] out);
    private static native void minutePlan(int hour, int minute, float[] out);
    // The round clock uses stepped hands. The bitmap face sweeps both,
    // while the adaptive icon sweeps only the minute hand.
    private static final int ANGLES = 5, HOUR = 0, MINUTE = 1, SWEEP_HOUR = 2, SWEEP_MINUTE = 3, SECOND = 4;
    private final float[] date = new float[34], angles = new float[60 * ANGLES];
    final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    final Paint dialType = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.SUBPIXEL_TEXT_FLAG);
    final float[] digitLeft = new float[13], digitBaseline = new float[13];
    private final Camera camera = new Camera();
    private final Matrix flip = new Matrix();
    final Paint line = new Paint(Paint.ANTI_ALIAS_FLAG);
    final RectF bounds = new RectF(), target = new RectF();
    final Rect crop = new Rect();
    final Path mask = new Path();
    final int[] pair = new int[2];
    final Typeface medium;
    // Measure and draw with the same paints. All glyph metrics and truncation
    // are computed on layout or date changes, outside the swipe loop.
    final android.text.TextPaint captions =
        new android.text.TextPaint(Paint.ANTI_ALIAS_FLAG | Paint.SUBPIXEL_TEXT_FLAG);
    final Paint searchType = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.SUBPIXEL_TEXT_FLAG);
    final String[] widgetTitles = new String[2];
    float captionBaseline, searchWidth, searchBaseline;
    private float folderScale;
    private int backdropWidth, backdropHeight;
    final PointF dateOrigin = new PointF(), weekdayOrigin = new PointF();
    final Paint monthType = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.SUBPIXEL_TEXT_FLAG);
    final Paint weekType = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.SUBPIXEL_TEXT_FLAG);
    final Paint dateType = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.SUBPIXEL_TEXT_FLAG);
    int[] material;
    private final android.graphics.drawable.GradientDrawable[] aeroPanes =
        new android.graphics.drawable.GradientDrawable[2];
    private final Paint frostPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final LauncherRim dockRim = new LauncherRim(), searchRim = new LauncherRim();
    private boolean ticking;
    boolean tabletMotion;
    private final Runnable secondTick = () -> {
        ticking = false;
        invalidate();
    };
    private void updateClock(boolean visible) {
        if (visible == ticking)
            return;
        ticking = visible;
        if (visible)
            postOnAnimationDelayed(secondTick, 1000 - System.currentTimeMillis() % 1000);
        else
            removeCallbacks(secondTick);
    }
    int iconSize, cellWidth, cellHeight;
    final int[] libraryGrid = new int[6];
    private Pages retained;
    private final android.util.SparseArray<GlassPane> folderGlass = new android.util.SparseArray<>();
    private final RectF folderBounds = new RectF();
    private final int[] folderBox = new int[6];
    private Home.Item sourceFolder;
    int commandCount;
    private Home.Item pressedItem;
    void removeBadge(Canvas c, float x, float y, float w, long time) {
        float alpha = time >= 0 ? Math.max(0, Math.min(1, (time - 50) / 150f)) : 1;
        float radius = w * .2f;
        paint.setColor(0xffeeedef);
        paint.setAlpha((int) (alpha * 243));
        c.drawCircle(x, y, radius, paint);
        line.setColor(0xff171719);
        line.setAlpha((int) (alpha * 255));
        line.setStrokeWidth(w * .03f);
        c.drawLine(x - radius * .45f, y, x + radius * .45f, y, line);
    }
    RectF source(Home.Item folder) {
        return folder == sourceFolder ? new RectF(folderBounds) : null;
    }
    // Record static page contents once in page-local coordinates. RenderNode
    // stores drawing operations, not another screen-sized RGBA layer.
    private final class Pages {
        final RenderNode[] nodes = new RenderNode[3];
        final int[] ids = {-1, -1, -1};
        final boolean[] clocks = new boolean[3];
        final int[] lastSecond = new int[3];
        boolean draw(Canvas c, int page, float offset, int start, int count) {
            int k = page % nodes.length;
            RenderNode node = nodes[k];
            if (node == null) {
                nodes[k] = node = new RenderNode("Home page");
                node.setPosition(0, 0, getWidth(), getHeight());
                node.setClipToBounds(false);
            }
            if (ids[k] != page || !node.hasDisplayList() || (clocks[k] && lastSecond[k] != second)) {
                ids[k] = page;
                clocks[k] = false;
                lastSecond[k] = second;
                Canvas record = node.beginRecording();
                try {
                    for (int i = start; i < start + count; i++) {
                        int row = i * STRIDE;
                        clocks[k] |= (drawApp(record, i, (int) plan.get(row + OP), true) & TICK) != 0;
                    }
                } finally {
                    node.endRecording();
                }
            }
            c.save();
            c.translate(offset, 0);
            c.drawRenderNode(node);
            c.restore();
            return clocks[k];
        }
        void clear() {
            for (RenderNode node : nodes)
                if (node != null)
                    node.discardDisplayList();
        }
    }
    void releasePages() {
        if (retained != null) {
            retained.clear();
            retained = null;
        }
    }
    final String[] days = new String[32], week = new String[7];
    String month, weekday;
    int offset, monthDays, today;
    private int second;
    Bitmap wallpaper, glass, softened, controlBlur;
    LibraryGlass.Texture libraryBackdrop;
    int libraryAlpha;
    private Bitmap iconRim;
    Bitmap tileRim() { return iconRim; }
    int wallpaperType = -2;
    volatile int generation;
    private boolean baking;
    private final AtomicReference<Runnable> readyGlass = new AtomicReference<>();
    private void presentGlass() {
        Runnable ready = readyGlass.getAndSet(null);
        if (ready != null)
            ready.run();
    }

    // Used once on cold start, before any pixels are exposed to the UI.
    // Personal wallpapers and app content never enter this disk cache.
    private int[] sceneKey(int palette, int[] profile, int[] style, long apk) {
        if (apk == 0)
            return null;
        // Widget cells are live views, outside the cached background and dock.
        int[] key = Arrays.copyOf(profile, 30 + style.length + 7);
        System.arraycopy(style, 0, key, 30, style.length);
        int at = 30 + style.length;
        key[at++] = 2; // Keep complete padded pane crops in the glass texture.
        key[at++] = palette;
        key[at++] = Float.floatToIntBits(d);
        key[at++] = host.art.local ? 1 : 0;
        key[at++] = (int) apk;
        key[at++] = (int) (apk >>> 32);
        key[at] = Build.FINGERPRINT.hashCode();
        return key;
    }

    // Start reading while Android constructs the window. The hint is never
    // displayed until the actual window, insets and full material key match.
    private static final class WarmScene {
        final int[] key;
        final long apk;
        final Bitmap bg, fg, rim;
        boolean published;
        WarmScene(int[] key, long apk, Bitmap bg, Bitmap fg, Bitmap rim) {
            this.key = key;
            this.apk = apk;
            this.bg = bg;
            this.fg = fg;
            this.rim = rim;
        }
    }
    static native void sceneIdle();
    // Called only by the optics worker, before publishing or uploading fg.
    private static Bitmap compactGlass(Bitmap fg, int top) {
        if (top <= 0) return fg;
        try {
            Bitmap tail = Bitmap.createBitmap(fg, 0, top, fg.getWidth(), fg.getHeight() - top);
            if (tail != fg) fg.recycle();
            return tail;
        } catch (OutOfMemoryError unavailable) {
            return fg;
        }
    }
    private volatile WarmScene warmScene;
    private Bitmap renderRim(int size, int[] style) {
        if (size < 1) return null;
        Bitmap layer = Bitmap.createBitmap(size, size, Bitmap.Config.ARGB_8888);
        if (!Home.iconRim(layer, d, style)) return null;
        if (!host.powerBudget.direct) layer.prepareToDraw();
        return layer;
    }
    private void preload(int palette, boolean rims) {
        try {
            String path = new File(host.getCacheDir(), "scene").getPath();
            int[] key = new int[30 + 19 + 7], size = new int[3];
            if (!Home.sceneHint(path, key, size)) return;
            long apk = new File(host.getApplicationInfo().sourceDir).lastModified();
            int[] style = Arrays.copyOfRange(key, 30, 49);
            if (!Arrays.equals(key, sceneKey(palette, Arrays.copyOf(key, 30), style, apk))) return;
            Bitmap bg = Bitmap.createBitmap(size[0], size[1], Bitmap.Config.ARGB_8888);
            Bitmap fg = Bitmap.createBitmap(size[0], size[2], Bitmap.Config.ARGB_8888);
            if (!Home.sceneCache(path, key, bg, fg, false)) {
                bg.recycle();
                fg.recycle();
                return;
            }
            bg.setHasAlpha(false);
            Bitmap rim = renderRim(rims ? Math.min(512, key[15]) : 0, style);
            warmScene = new WarmScene(key, apk, bg, fg, rim);
            host.loaded("scene-preloaded", host.launchNs);
        } catch (OutOfMemoryError ignored) {
            // Speculation is optional. Normal loading handles reduced memory.
        }
    }
    private boolean matches(WarmScene s, int w, int h, int palette, int[] profile, int[] style, int rim) {
        return s != null && s.bg.getWidth() == w && s.bg.getHeight() == h
            && (s.rim == null ? 0 : s.rim.getWidth()) == rim
            && Arrays.equals(s.key, sceneKey(palette, profile, style, s.apk));
    }
    int pointer = -1;
    private static native int contact(long ptr, int type, float x, float y, long ms,
        int velocity, ByteBuffer scene, int count, int[] pair);
    private static final int DROP_TIMER = -18, REMOVE_BADGE = -19;
    private VelocityTracker velocity;
    private final int maxVelocity, pagingSlop, touchSlop;
    private void releaseTracker() {
        if (velocity != null) {
            velocity.recycle();
            velocity = null;
        }
    }
    private boolean holdQueued;
    private final Runnable hold = () -> {
        holdQueued = false;
        if (pointer >= 0)
            event(4, 0, 0, SystemClock.uptimeMillis());
    };
    private void cancelHold() {
        // A fling has many moves beyond touch slop. Only the first one
        // needs to search Android's callback queues for the pending hold.
        if (!holdQueued) return;
        holdQueued = false;
        removeCallbacks(hold);
    }
    Surface(Home h) {
        super(h);
        host = h;
        prepareMonth();
        ViewConfiguration config = ViewConfiguration.get(h);
        maxVelocity = config.getScaledMaximumFlingVelocity();
        pagingSlop = config.getScaledPagingTouchSlop();
        touchSlop = config.getScaledTouchSlop();
        d = h.density;
        medium = h.art.font;
        material = h.glass.snapshot();
        if (h.powerBudget.preloadScene() && h.palette >= 0 && material[0] > 0 && material[1] > 0) {
            int palette = h.palette;
            boolean rims = h.glass.iconRims();
            h.optics.execute(() -> preload(palette, rims));
        }
        setFocusable(true);
        setClickable(true);
        digital.setTextAlign(Paint.Align.CENTER);
        iconPaint.setColor(Color.WHITE);
        dialType.setTypeface(medium);
        dialType.setTextSize(64);
        dialType.setLetterSpacing(-.028f);
        opticalWeight(dialType, .014f);
        captions.setTypeface(medium);
        captions.setTextAlign(Paint.Align.CENTER);
        captions.setColor(Color.WHITE);
        captions.setShadowLayer(1.1f * d, 0, .45f * d, 0xa0000000);
        searchType.setTypeface(medium);
        searchType.setColor(Home.INK);
        searchType.setLetterSpacing(.006f);
        weekType.setTypeface(medium);
        weekType.setColor(0xffea3532);
        weekType.setLetterSpacing(.006f);
        dateType.setTypeface(medium);
        dateType.setLetterSpacing(-.035f);
        dateType.setColor(0xff111114);
        line.setStyle(Paint.Style.STROKE);
        line.setStrokeCap(Paint.Cap.ROUND);
        for (int i = 1; i <= 31; i++) days[i] = Integer.toString(i);
        for (int i = 1; i <= 12; i++) {
            dialType.getTextBounds(days[i], 0, days[i].length(), glyphBounds);
            digitLeft[i] = -glyphBounds.exactCenterX();
            digitBaseline[i] = -glyphBounds.exactCenterY();
        }
        setContentDescription("Home. Activate to search apps.");
        syncTime();
    }
    private Bitmap monthImage;
    private Canvas monthCanvas;
    void prepareMonth() {
        int size = host.fast() || (host.lite() && host.powerBudget.tiny) ? 256 : 512;
        if (monthImage != null && monthImage.getWidth() == size) return;
        monthImage = Bitmap.createBitmap(size, size, Bitmap.Config.ARGB_8888);
        monthCanvas = new Canvas(monthImage);
        monthCanvas.scale(size / 512f, size / 512f);
        calendarStamp = -1;
    }
    private final Rect glyphBounds = new Rect();
    private int calendarStamp = -1;
    void syncTime() {
        Calendar c = Calendar.getInstance();
        if (host.look.v[Look.DIAL] == 2) {
            timeText = android.text.format.DateFormat.getTimeFormat(host).format(c.getTime());
            digitalWidth = 0;
        }
        minutePlan(c.get(Calendar.HOUR), c.get(Calendar.MINUTE), angles);
        int stamp = c.get(Calendar.YEAR) * 400 + c.get(Calendar.DAY_OF_YEAR);
        if (stamp == calendarStamp) {
            invalidate();
            return;
        }
        calendarStamp = stamp;
        releasePages();
        today = c.get(Calendar.DAY_OF_MONTH);
        monthDays = c.getActualMaximum(Calendar.DAY_OF_MONTH);
        Locale loc = Locale.getDefault();
        month = c.getDisplayName(Calendar.MONTH, Calendar.LONG, loc).toUpperCase(loc);
        c.setFirstDayOfWeek(Calendar.MONDAY);
        weekday = c.getDisplayName(Calendar.DAY_OF_WEEK, Calendar.SHORT, loc).toUpperCase(loc);
        c.set(Calendar.DAY_OF_MONTH, 1);
        offset = (c.get(Calendar.DAY_OF_WEEK) + 7 - c.getFirstDayOfWeek()) % 7;
        c.add(Calendar.DATE, -offset);
        for (int i = 0; i < 7; i++) {
            week[i] = c.getDisplayName(Calendar.DAY_OF_WEEK, Calendar.NARROW_FORMAT, loc);
            c.add(Calendar.DATE, 1);
        }
        // Normalize live icon type to a 256px em box. Center the ink, including
        // asymmetric side bearings on single digits and localized weekdays.
        // The 38/153 reference sizes measure differently in FreeSans.
        // Match the rendered cap and digit heights in the 165 px tile.
        weekType.setTextScaleX(.95f);
        weekType.setTextSize(38);
        dateType.setTextSize(166);
        monthType.setTypeface(host.art.bold);
        monthType.setStyle(Paint.Style.FILL);
        monthType.setTextSize(36);
        monthType.setLetterSpacing(0);
        datePlan(weekType.measureText(weekday), dateType.measureText(days[today]),
            monthType.measureText(month), offset, today, date);
        center(weekType, weekday, date[0], weekdayOrigin);
        center(dateType, days[today], date[1], dateOrigin);
        buildMonth();
        invalidate();
    }
    @Override
    public WindowInsets onApplyWindowInsets(WindowInsets in) {
        int t, b, l, r;
        if (Build.VERSION.SDK_INT >= 30) {
            Insets i = in.getInsetsIgnoringVisibility(
                WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
            t = i.top;
            b = i.bottom;
            l = i.left;
            r = i.right;
        } else {
            // Older decor views can consume stable insets before delivery
            // to this child. The root retains the unconsumed system bars.
            // Ignore transient IME height when computing the icon grid.
            WindowInsets root = getRootWindowInsets();
            if (root == null) root = in;
            t = Math.max(in.getStableInsetTop(), root.getStableInsetTop());
            b = Math.max(in.getStableInsetBottom(), root.getStableInsetBottom());
            l = Math.max(in.getStableInsetLeft(), root.getStableInsetLeft());
            r = Math.max(in.getStableInsetRight(), root.getStableInsetRight());
        }
        if (t != top || b != bottom || left != l || right != r) {
            left = l;
            right = r;
            top = t;
            bottom = b;
            layoutScene(true);
        }
        return in;
    }
    @Override
    protected void onSizeChanged(int w, int h, int ow, int oh) {
        layoutScene(true);
    }
    void layoutScene(boolean refresh) {
        repeatUntilNs = 0;
        int w = getWidth(), h = getHeight(), t = top, b = bottom;
        if (w <= left + right || h <= t + b || host.ptr == 0)
            return;
        host.dismissShortcuts();
        cancelHold();
        pointer = -1;
        pressedItem = null;
        releaseTracker();
        releasePages();
        folderGlass.clear();
        java.util.Arrays.fill(aeroPanes, null);
        Look look = host.look;
        dockFinish = Coating.forArea(host, Look.DOCK);
        searchFinish = Coating.forArea(host, Look.SEARCH);
        folderFinish = Coating.forArea(host, Look.FOLDERS);
        for (int i=0;i<2;i++) widgetFinish[i]=Coating.forArea(host,Look.LEFT+i);
        host.slots.style();
        styleBits = canvasStyle(look.v, host.themed, host.labels, host.lite());
        digital.setTypeface(host.art.bold);
        digitalWidth = 0;
        iconFilter = Coating.filter(look);
        iconPaint.setColorFilter(iconFilter);
        if (host.palette >= 0 || host.fast()) bright = false;
        applyInk();
        if (host.panels != null)
            host.panels.updateControlEdge();
        final int cols = host.columns, palette = host.palette, percent = host.percent;
        final int[] style = host.glass.snapshot();
        final int widgets = host.slots.mask();
        android.content.res.Configuration config = getResources().getConfiguration();
        boolean night = host.night;
        boolean tablet = config.smallestScreenWidthDp >= 500 || config.screenWidthDp >= 600;
        boolean unfolded = config.smallestScreenWidthDp >= 600
            && host.getPackageManager().hasSystemFeature("android.hardware.sensor.hinge_angle");
        searchType.setTextSize(host.dp(11.5f));
        opticalWeight(searchType, .012f);
        searchType.getTextBounds("Search", 0, 6, glyphBounds);
        searchBaseline = -glyphBounds.exactCenterY();
        searchWidth = searchType.measureText("Search") + host.dp(10) + host.dp(2);
        int pillWidth = (int) Math.ceil(searchWidth) + host.dp(6) * 2;
        // The last 11 words carry two widget requests and the resolved grid.
        int[] profile = {w, h, t, b, left, right, cols, pillWidth,
            config.smallestScreenWidthDp >= 720 ? 2 : tablet ? 1 : 0, unfolded ? 1 : 0,
            getLayoutDirection() == LAYOUT_DIRECTION_RTL ? 1 : 0,
            !host.labels                                  ? -1
                : host.prefs.getBoolean("flexible", true) ? 0
                                                          : 1,
            percent, widgets, 0, 0, 0, 0, 0, host.prefs.getInt("transition", 1), pagingSlop, touchSlop, 0, 0,
            0, 0, 0, 0, host.prefs.getInt("gridRows", 0), host.prefs.getInt("gridOffset", 0),
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
        WidgetEditor.requests(host.prefs, widgetPreview, profile);
        screenProfile = profile;
        byte[] folders = new byte[host.items.size()];
        for (int i = 0; i < folders.length; i++)
            if (host.items.get(i).folder())
                folders[i] = 1;
        tabletMotion = tablet && !unfolded;
        Home.size(host.ptr, profile, d, folders.length, host.reduced, folders);
        iconSize = profile[15];
        final int rimSize = host.glass.iconRims() ? Math.min(512, iconSize) : 0;
        cellWidth = profile[18];
        cellHeight = profile[27];
        System.arraycopy(profile, 21, libraryGrid, 0, 6);
        dockCount = profile[16];
        gridColumns = profile[17];
        // The background worker captures this layout's dimensions even when
        // the next rotation arrives before the current bake finishes.
        float[] layout = new float[17];
        layoutPlan(w, h, d, cellWidth, iconSize, profile[14], host.themed, layout);
        folderScale = layout[5];
        backdropWidth = (int) layout[15];
        backdropHeight = (int) layout[16];
        if (host.labels) {
            captions.setTextSize(profile[14] * (look.v[Look.FONT] / 100f));
            int weight = look.v[Look.WEIGHT];
            captions.setTypeface(weight == 2 ? host.art.bold : weight == 1 ? host.art.font : medium);
            captions.setLetterSpacing(layout[0]);
            if (weight==0) opticalWeight(captions, layout[1]);
            else captions.setStyle(Paint.Style.FILL);
            captions.getTextBounds("H", 0, 1, glyphBounds);
            captionBaseline = layout[2] - glyphBounds.top;
            float width = layout[3];
            for (Home.Item it : host.items) {
                String name = it.name;
                if (!host.themed && it.component != null
                    && it.component.getPackageName().equals(host.getPackageName())
                    && captions.measureText(name) > width) {
                    switch (it.component.getClassName()) {
                        case "HomeSettings":
                            name =
                                captions.measureText("Home Settings") <= width ? "Home Settings" : "Launcher";
                            break;
                        case "Controls":
                            name = "Controls";
                            break;
                    }
                }
                it.label = fitCaption(name, width);
            }
            for (int i = 0; i < 2; i++) {
                int span = Math.max(1, profile[32 + i * 4]);
                widgetTitles[i] = fitCaption(host.slots.label(i), layout[4] + (span - 2) * cellWidth);
            }
        }
        invalidate();
        if (host.fast()) {
            // A single 56 KiB opaque background, independent of screen size.
            // No wallpaper job, blur pyramid or icon rim in Fast mode.
            if (fastSky == null) {
                BitmapFactory.Options options = new BitmapFactory.Options();
                options.inScaled = false;
                options.inPreferredConfig = Bitmap.Config.RGB_565;
                fastSky = BitmapFactory.decodeResource(getResources(), R.drawable.legacy_sky, options);
            }
            ++generation;
            baking = false;
            readyGlass.set(null);
            warmScene = null;
            libraryBackdrop = null;
            wallpaper = glass = iconRim = softened = controlBlur = null;
            frostPaint.setShader(null);
            wallpaperType = -2;
            libraryAlpha = 0;
            bindMaterial(style);
            host.panels.backgroundChanged();
            if (host.glass.preview != null) host.glass.preview.invalidate();
            return;
        }
        fastSky = null;
        if (!refresh && (wallpaper != null || baking))
            return;
        baking = true;
        int id = ++generation;
        float k = layout[6];
        final boolean lite = host.lite(), frost = host.frost();
        int shift = lite ? PowerBudget.shift((int) layout[7], (int) layout[8], host.powerBudget.tiny) : 0;
        int width = Math.max(1, (int) layout[7] >> shift), height = Math.max(1, (int) layout[8] >> shift);
        final Bitmap reuse = wallpaper != null && wallpaperType == palette && palette >= 0
                && wallpaper.getWidth() == width && wallpaper.getHeight() == height
            ? wallpaper
            : null;
        // Only cold starts read or populate the disk cache. Interactive
        // adjustments and layout changes always stay in memory.
        final boolean first = wallpaper == null;
        final boolean cold = first && !lite && palette >= 0 && style[0] > 0 && style[1] > 0;
        int[] opticalProfile = profile.clone();
        opticalProfile[13] = 0; // Widgets have their own surfaces.
        if (style[0] == GlassOptions.LAUNCHER && style[2] > 0)
            style[2] = Math.max(1, Math.round(25 * k));
        WarmScene early;
        synchronized (this) {
            early = warmScene;
            if (!cold || !matches(early, width, height, palette, opticalProfile, style, rimSize))
                early = null;
            else early.published = true;
        }
        if (early != null) {
            wallpaper = early.bg;
            wallpaperType = palette;
            glass = early.fg;
            iconRim = early.rim;
            bindMaterial(style);
            host.loaded("home-glass", host.launchNs);
        }
        host.optics.execute(() -> {
            if (id != generation) return;
            WarmScene warm;
            synchronized (Surface.this) {
                warm = warmScene;
                warmScene = null;
            }
            try {
                boolean preloaded = cold && matches(warm, width, height, palette, opticalProfile, style, rimSize);
                // Rejected speculative pixels can double the scene footprint
                // until GC. Never recycle a plane handed to Android's canvas.
                if (!preloaded && warm != null && !warm.published) {
                    warm.bg.recycle();
                    warm.fg.recycle();
                    if (warm.rim != null) warm.rim.recycle();
                }
                Bitmap bg = preloaded ? warm.bg : reuse != null ? reuse :
                    Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
                // Keep the directory locks for icons and glass independent.
                File base = cold && !preloaded ? host.getCacheDir() : null;
                File dir = base != null ? new File(base, "scene") : null;
                int[] key = dir != null && (dir.isDirectory() || dir.mkdir())
                    ? sceneKey(palette, opticalProfile, style,
                        new File(host.getApplicationInfo().sourceDir).lastModified()) : null;
                Bitmap plane = preloaded ? warm.fg : null;
                if (key != null) {
                    // Size a cache hit before allocating the optical plane.
                    // A concurrent rename or damaged tail falls back to a full bake.
                    int[] found = new int[key.length], size = new int[3];
                    if (Home.sceneHint(dir.getPath(), found, size) && Arrays.equals(found, key)
                            && size[0] == width && size[1] == height) {
                        plane = Bitmap.createBitmap(width, size[2], Bitmap.Config.ARGB_8888);
                        if (!Home.sceneCache(dir.getPath(), key, bg, plane, false)) {
                            plane.recycle();
                            plane = null;
                        }
                    }
                }
                boolean cached = plane != null;
                int theme = palette;
                if (!cached && reuse == null && (theme < 0 || theme >= Artwork.STARTER)) {
                    boolean personal = theme < 0;
                    Bitmap photo;
                    if (personal) {
                        String path = new File(host.getFilesDir(), "wallpaper").getPath();
                        BitmapFactory.Options sample = new BitmapFactory.Options();
                        if (lite) {
                            sample.inJustDecodeBounds = true;
                            BitmapFactory.decodeFile(path, sample);
                            sample.inJustDecodeBounds = false;
                            sample.inSampleSize = 1 << PowerBudget.shift(sample.outWidth, sample.outHeight,
                                host.powerBudget.tiny);
                        }
                        photo = BitmapFactory.decodeFile(path, sample);
                    } else photo = host.art.starter(theme, false);
                    if (photo == null)
                        theme = 4;
                    else {
                        float z =
                            Math.max((float) width / photo.getWidth(), (float) height / photo.getHeight());
                        float x = (width - z * photo.getWidth()) / 2,
                              y = (height - z * photo.getHeight()) / 2;
                        Canvas c = new Canvas(bg);
                        c.drawColor(0xff162244);
                        c.drawBitmap(photo, null, new RectF(x, y, width - x, height - y),
                            new Paint(Paint.FILTER_BITMAP_FLAG));
                        theme = -1;
                        photo.recycle();
                    }
                }
                if (id != generation)
                    return;
                final boolean brightPhoto = palette<0 && theme<0 && lightPhoto(bg);
                // Never overlap the decoded full-resolution photo with a new
                // RGBA lens plane. A disabled lens needs only the wallpaper,
                // just as in Lite, but keeps Full's original flat fallback.
                Bitmap fg = lite || cached || style[0] == 0 || style[1] == 0 ? plane
                    : Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
                int shared = cached ? 0 : Home.bake(bg, fg, d, opticalProfile, reuse == null ? theme : -1, style);
                boolean ok = shared >= 0 && (lite || fg != null);
                host.loaded(cached ? "scene-hit" : "scene-rendered", host.launchNs);
                if (id != generation)
                    return;
                final Bitmap readyRim = preloaded ? warm.rim : ok ? renderRim(rimSize, style) : null;
                // A single small wallpaper pyramid for the three Home overlays.
                // Never recompute it in response to a finger or a frame callback.
                int sw = (int) layout[9], sh = (int) layout[10];
                // Every wallpaper starts with an opaque fill. Skip destination
                // blending during every Home frame, including partial swipes.
                if (!preloaded && reuse == null && ok) bg.setHasAlpha(false);
                if (!host.powerBudget.direct) bg.prepareToDraw();
                if (lite) {
                    finishLite(bg, id, palette, style, frost, brightPhoto);
                    return;
                }
                final Bitmap readyGlassPlane = ok ? compactGlass(fg, shared) : null;
                if (!ok && fg != null && !cached) fg.recycle();
                if (id == generation && ok && !cached && key != null && (palette < Artwork.STARTER || theme < 0))
                    Home.sceneCache(dir.getPath(), key, bg, readyGlassPlane, true);
                if (ok && !host.powerBudget.direct) readyGlassPlane.prepareToDraw();
                // Let the first Home frame use the final dock and wallpaper
                // as soon as both are immutable. The blur for hidden panels
                // can finish later. Subsequent theme edits still swap all
                // layers together. A finished full scene supersedes this one.
                if (first && ok && id == generation) {
                    readyGlass.set(() -> {
                        if (host.ptr == 0 || generation != id || wallpaper != null
                                || host.panels.overlayVisible()) return;
                        wallpaper = bg;
                        photoContrast(brightPhoto);
                        wallpaperType = palette;
                        iconRim = readyRim;
                        glass = readyGlassPlane;
                        bindMaterial(style);
                        host.loaded("home-glass", host.launchNs);
                        invalidate();
                    });
                    host.ui.post(this::presentGlass);
                }
                Bitmap controls = Bitmap.createScaledBitmap(
                    bg, (int) layout[11], (int) layout[12], false);
                if (controls == bg || !controls.isMutable())
                    controls = controls.copy(Bitmap.Config.ARGB_8888, true);
                Bitmap control = controls;
                if (!Home.blurPanel(controls)) {
                    // Keep the exact two-scale fallback. Usually the native pass
                    // succeeds, so neither fallback image needs to exist.
                    Bitmap small = Bitmap.createScaledBitmap(bg, sw * 4, sh * 4, true);
                    control = Bitmap.createScaledBitmap(small, sw, sh, true);
                }
                final Bitmap readyControl = control;
                // Keep a recipe until a visible App Library actually needs the
                // mixed surface. The source bitmaps are already owned by Home.
                int[] mix = LibraryGlass.material(style, LibraryGlass.fill(night));
                LibraryGlass.Texture shelfTexture = ok && style[0] != GlassOptions.LAUNCHER
                    ? new LibraryGlass.Texture(bg, readyControl, (int) layout[13], (int) layout[14],
                        mix, host.powerBudget.direct) : null;
                if (!host.powerBudget.direct) control.prepareToDraw();
                host.loaded("glass-ready", host.launchNs);
                readyGlass.set(() -> {
                    if (host.ptr != 0 && generation == id) {
                        boolean shown = first && wallpaper == bg;
                        if (!shown) {
                            folderGlass.clear();
                            releasePages();
                            host.loaded("home-glass", host.launchNs);
                        }
                        baking = false;
                        host.loaded("background", host.launchNs);
                        wallpaper = bg;
                        photoContrast(brightPhoto);
                        frostPaint.setShader(null);
                        libraryAlpha = mix[2];
                        libraryBackdrop = shelfTexture;
                        softened = readyControl;
                        host.panels.backgroundChanged();
                        controlBlur = readyControl;
                        wallpaperType = palette;
                        iconRim = readyRim;
                        glass = ok ? readyGlassPlane : null;
                        bindMaterial(style);
                        if (!shown) invalidate();
                        if (host.glass.preview != null)
                            host.glass.preview.invalidate();
                    }
                });
                host.ui.post(this::presentGlass);
            } catch (OutOfMemoryError e) {
                host.ui.post(() -> {
                    if (generation == id)
                        baking = false;
                });
                android.util.Log.w("GlassyAss", "Using simple glass on this device");
            } finally {
                if (generation == id) sceneIdle();
            }
        });
    }
    private final Path spotlight = new Path();
    private int locateSlot = -1;
    private int shade;

    void locate(int slot) {
        if (slot >= 0 && slot < host.items.size())
            event(7, slot, 0, 0);
    }

    // WidgetSlots draws the scrim after Android widgets, just like the
    // rest of the workspace. The aperture stays at the original icon size.
    void drawSpotlight(Canvas canvas) {
        if (shade != 0) {
            canvas.save();
            canvas.clipOutPath(spotlight);
            canvas.drawColor(shade);
            canvas.restore();
        }
    }
    void event(int type, float x, float y, long time) {
        event(type,x,y,time,0);
    }
    private void event(int type, float x, float y, long time, int speed) {
        int action = contact(host.ptr, type, x, y, time, speed, bytes, commandCount, pair);
        if (action == DROP_TIMER) {
            cancelHold();
            action = -1;
        } else if (action == REMOVE_BADGE) {
            int target = pair[0];
            // Identity is checked here because an Android package callback
            // can replace the item between the press and the release.
            if (target < -1)
                host.slots.confirmRemoval(-2 - target);
            else if (target >= 0 && target < host.items.size() && host.items.get(target) == pressedItem)
                host.catalog.removeFromHome(pressedItem);
            action = -1;
        }
        if (action >= 0 && action < host.items.size() && host.items.get(action).folder()) {
            int[] box = folderBox;
            box[0] = box[1] = 0;
            Home.launchPlan(bytes, commandCount, action, getWidth(), getHeight(), false, true, box);
            folderBounds.set(box[0], box[1], box[2], box[3]);
            sourceFolder = folderBounds.isEmpty() ? null : host.items.get(action);
        } else if (type == 0)
            sourceFolder = null;
        if (action != -1)
            host.action(action, pair);
        repeatUntilNs = 0;
        invalidate();
    }
    void cancel() {
        pressedItem = null;
        releaseTracker();
        cancelHold();
        pointer = -1;
        event(3, 0, 0, 0);
    }
    @Override
    public boolean onTouchEvent(MotionEvent e) {
        int action = e.getActionMasked();
        if (action == MotionEvent.ACTION_DOWN) {
            cancelHold();
            releaseTracker();
            velocity = VelocityTracker.obtain();
            velocity.addMovement(e);
            locateSlot = -1;
            pointer = e.getPointerId(0);
            event(0, e.getX(), e.getY(), e.getEventTime());
            int badge = pair[1];
            pressedItem = badge >= 0 && badge < host.items.size() ? host.items.get(badge) : null;
            if (pair[0] >= 0)
                holdQueued = postDelayed(hold, pair[0] > 0 ? pair[0] : ViewConfiguration.getLongPressTimeout());
        } else if (action == MotionEvent.ACTION_CANCEL) {
            host.dismissShortcuts();
            cancel();
        } else if (action == MotionEvent.ACTION_POINTER_DOWN) {
            cancelHold();
            if (pressedItem != null || host.shortcuts != null || host.panels.editing()) {
                host.dismissShortcuts();
                cancel();
            } else if (pointer >= 0) {
                int i = e.findPointerIndex(pointer);
                if (i >= 0) event(10, e.getX(i), e.getY(i), e.getEventTime());
            }
        } else if (action == MotionEvent.ACTION_POINTER_UP && pointer >= 0) {
            int up = e.getActionIndex();
            if (pointer == e.getPointerId(up)) {
                int other = up == 0 ? 1 : 0;
                pointer = e.getPointerId(other);
                event(10, e.getX(other), e.getY(other), e.getEventTime());
            }
            if (velocity != null) velocity.clear();
        } else if (pointer >= 0) {
            int i = e.findPointerIndex(pointer);
            if (i < 0) {
                cancel();
                return true;
            }
            if (velocity != null)
                velocity.addMovement(e);
            float x = e.getX(i), y = e.getY(i);
            if (action == MotionEvent.ACTION_MOVE) {
                // VelocityTracker already consumed the batched history. The pager
                // uses the current coordinates once per delivered MotionEvent.
                event(1, x, y, e.getEventTime());
            } else if (action == MotionEvent.ACTION_UP) {
                cancelHold();
                int release = 0;
                if (velocity != null) {
                    velocity.computeCurrentVelocity(1000, maxVelocity);
                    release = (int) velocity.getXVelocity(pointer);
                    releaseTracker();
                }
                pointer = -1;
                event(2, x, y, e.getEventTime(), release);
                pressedItem = null;
            }
        }
        return true;
    }
    @Override
    public boolean performClick() {
        super.performClick();
        host.library(true, null);
        return true;
    }
    @Override
    public boolean onKeyDown(int key, KeyEvent event) {
        switch (key) {
            case KeyEvent.KEYCODE_DPAD_LEFT:
                event(6, -1, 0, 0);
                return true;
            case KeyEvent.KEYCODE_DPAD_RIGHT:
                event(6, 1, 0, 0);
                return true;
            case KeyEvent.KEYCODE_MENU:
                host.settings();
                return true;
            case KeyEvent.KEYCODE_SEARCH:
                return performClick();
            default:
                return super.onKeyDown(key, event);
        }
    }
    // Offsets in dial_row.pane. Crop and target each hold four edges.
    private static final int BORDER = 9, INNER = 10, SMALL = 11, SEARCH_ALPHA = 12, SEARCH_STROKE = 13,
        LENS_X = 14, LENS_Y = 15, LENS_R = 16, HANDLE_X0 = 17, HANDLE_Y0 = 18, HANDLE_X1 = 19,
        HANDLE_Y1 = 20, TEXT_X = 21, TEXT_Y = 22;
    // A single tiny, immutable texture for every frosted surface. No mesh,
    // backdrop capture, separate control blur or per-scroll sampling jobs.
    private void finishLite(Bitmap bg, int id, int palette, int[] style, boolean frost, boolean brightPhoto) {
        Bitmap soft = null;
        if (frost && id == generation) {
            try {
                int w = Math.max(1, bg.getWidth() / 3), h = Math.max(1, bg.getHeight() / 3);
                Bitmap scaled = Bitmap.createScaledBitmap(bg, w, h, true);
                if (scaled == bg || !scaled.isMutable()) scaled = scaled.copy(Bitmap.Config.ARGB_8888, true);
                if (scaled != null && Home.blurPanel(scaled)) {
                    soft = scaled;
                    soft.setHasAlpha(false);
                    if (!host.powerBudget.direct) soft.prepareToDraw();
                }
            } catch (OutOfMemoryError ignored) {
                // The unblurred wallpaper is still usable.
            }
        }
        final Bitmap ready = soft;
        readyGlass.set(() -> {
            if (host.ptr == 0 || generation != id) return;
            folderGlass.clear();
            releasePages();
            wallpaperType = palette;
            wallpaper = bg;
            photoContrast(brightPhoto);
            libraryBackdrop = null;
            iconRim = glass = null;
            softened = controlBlur = ready;
            bindMaterial(style);
            baking = false;
            frostPaint.setShader(null);
            if (ready != null) {
                BitmapShader shader = new BitmapShader(ready, Shader.TileMode.CLAMP, Shader.TileMode.CLAMP);
                Matrix matrix = new Matrix();
                matrix.setScale((float)getWidth() / ready.getWidth(), (float)getHeight() / ready.getHeight());
                shader.setLocalMatrix(matrix);
                frostPaint.setShader(shader);
            }
            host.panels.backgroundChanged();
            invalidate();
            if (host.glass.preview != null) host.glass.preview.invalidate();
        });
        host.ui.post(this::presentGlass);
    }

    private void pane(Canvas c, int at, float x, float y, float w, float h, int tint, int op) {
        boolean small = plan.get(at + SMALL) != 0;
        Coating finish = small ? searchFinish : dockFinish;
        float r = plan.get(at);
        if ((op & COATING_ONLY) == 0) originalPane(c, at, x, y, w, h, tint, op, small, r);
        if (finish != null) finish.draw(c, x, y, w, h, r);
    }
    private void originalPane(Canvas c, int at, float x, float y, float w, float h,
                              int tint, int op, boolean small, float r) {
        if ((op & AERO) != 0) {
            int i = small ? 1 : 0;
            android.graphics.drawable.GradientDrawable pane = aeroPanes[i];
            if (pane == null) {
                pane = new android.graphics.drawable.GradientDrawable();
                LiteFinish.coat(pane, !host.night, d);
                aeroPanes[i] = pane;
            }
            if (pane.getCornerRadius() != r) pane.setCornerRadius(r);
            pane.setBounds(Math.round(x), Math.round(y), Math.round(x+w), Math.round(y+h));
            pane.draw(c);
            return;
        }
        bounds.set(x, y, x + w, y + h);
        if ((op & (FAST | FROST)) != 0) {
            boolean frost = (op & FROST) != 0;
            if (frost && frostPaint.getShader() != null) c.drawRoundRect(bounds, r, r, frostPaint);
            paint.setColor(frost ? homeColors[FROST_TINT] : host.night ? FAST_CARD : homeColors[FLAT_TINT]);
            c.drawRoundRect(bounds, r, r, paint);
            line.setStrokeWidth(plan.get(at + BORDER));
            line.setColor(frost ? 0x55ffffff : 0x60cceaff);
            c.drawRoundRect(bounds, r, r, line);
            return;
        }
        if ((op & LENS) != 0) {
            crop.set((int) plan.get(at + 1), (int) plan.get(at + 2),
                (int) plan.get(at + 3), (int) plan.get(at + 4));
            boolean launcher = (op & LAUNCHER) != 0, clip = launcher || (op & CLIP) != 0;
            if (!launcher) target.set(plan.get(at + 5), plan.get(at + 6), plan.get(at + 7), plan.get(at + 8));
            paint.setColor((op & CLIP) != 0 ? 0xaaffffff : Color.WHITE);
            if (clip) {
                c.save();
                mask.rewind();
                mask.addRoundRect(bounds, r, r, Path.Direction.CW);
                c.clipPath(mask);
            }
            drawGlass(c, launcher ? bounds : target);
            if (clip) c.restore();
            if (launcher) {
                (small ? searchRim : dockRim).draw(c, bounds, r, d, homeColors[RIM_TINT]);
                return;
            }
        }
        boolean flat = (op & FLAT) != 0;
        paint.setColor(flat ? homeColors[FLAT_TINT] : tint);
        c.drawRoundRect(bounds, r, r, paint);
        if ((op & TINT) != 0) {
            paint.setColor(ink[ACCENT]);
            c.drawRoundRect(bounds, r, r, paint);
        }
        // Keep the full rim inside the pane, including on fractional densities.
        float border = plan.get(at + BORDER);
        line.setColor(flat ? 0x1fffffff : 0x40ffffff);
        line.setStrokeWidth(border);
        bounds.inset(border * .5f, border * .5f);
        c.drawRoundRect(bounds, plan.get(at + INNER), plan.get(at + INNER), line);
    }
    // Offsets in dial_row.widget following the ten hosted-view fields.
    private static final int CORNER = 10, EDGE = 11, RADIUS = 12, HAND_WIDTH = 13, HOUR_Y = 14,
        MINUTE_Y = 15, SECOND_WIDTH = 16, TAIL_Y = 17, TIP_Y = 18, MINUTE_INSET = 19, SECOND_INSET = 20;
    private void clock(Canvas c, int row, float x, float y, float w, int op) {
        int at = row + DATA, tick = second * ANGLES;
        float cx = plan.get(row + CX), cy = plan.get(row + CY);
        Look look = host.look;
        if ((op & DIGITAL) != 0 && timeText != null) {
            // Width is stable while paging. Refit only on a new minute or resize.
            if (digitalWidth != w) {
                digitalWidth = w;
                digital.setTextSize(w * .28f);
                float width = digital.measureText(timeText);
                if (width > w * .9f) digital.setTextSize(digital.getTextSize() * w * .9f / width);
                digitalBaseline = (digital.ascent() + digital.descent()) * .5f;
            }
            digital.setColor(look.color(Look.CLOCK, Color.WHITE));
            c.drawText(timeText, cx, cy - digitalBaseline, digital);
            return;
        }
        if ((op & FACE) != 0) {
            paint.setColor(Color.WHITE);
            int layers = (op & TICK) == 0 ? 3 : 4;
            for (int i = 0; i < layers; i++) {
                float inset = i < 2 ? 0 : plan.get(at + (i == 2 ? MINUTE_INSET : SECOND_INSET));
                float angle = i == 0 ? 0 : angles[tick + SWEEP_HOUR + i - 1];
                target.set(x + inset, y + inset, x + w - inset, y + w - inset);
                c.save();
                c.rotate(angle, cx, cy);
                c.drawBitmap(host.art.face[i], null, target, paint);
                c.restore();
            }
            return;
        }
        float r = plan.get(at + RADIUS);
        paint.setColor(look.color(Look.FACE));
        c.drawCircle(cx, cy, r, paint);
        drawDial(c, roundDial, cx, cy, r, false, (op & BARE) != 0);
        line.setColor(host.look.color(Look.CLOCK));
        line.setStrokeWidth(plan.get(at + HAND_WIDTH));
        c.save();
        c.rotate(angles[tick + HOUR], cx, cy);
        c.drawLine(cx, cy, cx, plan.get(at + HOUR_Y), line);
        c.restore();
        c.save();
        c.rotate(angles[tick + MINUTE], cx, cy);
        c.drawLine(cx, cy, cx, plan.get(at + MINUTE_Y), line);
        c.restore();
        if ((op & TICK) == 0) return;
        c.save();
        c.rotate(angles[tick + SECOND], cx, cy);
        line.setColor(host.look.color(Look.HAND));
        line.setStrokeWidth(plan.get(at + SECOND_WIDTH));
        c.drawLine(cx, plan.get(at + TAIL_Y), cx, plan.get(at + TIP_Y), line);
        c.restore();
    }
    // A transparent clock hand baked into an adaptive icon can't track local
    // time. Draw the dial in normalized coordinates and reuse the widget tick.
    private void iconPlate(Canvas c, float x, float y, float w) {
        Artwork.outline(mask, w);
        mask.offset(x, y);
        paint.setColor(Color.WHITE);
        c.drawPath(mask, paint);
    }
    // C computes both normalized dials once. Batching the tick marks
    // reduces sixty separate line draws and rotations to two draw calls.
    private static native float[] dialPlan(boolean icon);
    private static final float[] roundDial = dialPlan(false), iconDial = dialPlan(true);
    private static final int DIAL_MARKS = 240, DIAL_DIGITS = DIAL_MARKS + 3, DIGIT_STRIDE = 3;
    private void drawDial(Canvas c, float[] marks, float cx, float cy, float scale, boolean icon, boolean bare) {
        c.save();
        c.translate(cx, cy);
        c.scale(scale, scale);
        line.setColor(icon ? 0xff222225 : host.look.color(Look.MARK));
        line.setStrokeWidth(marks[DIAL_MARKS]);
        c.drawLines(marks, 0, 48, line);
        line.setColor(icon ? 0xff97979c : 0xffaaaaaa);
        line.setStrokeWidth(marks[DIAL_MARKS + 1]);
        c.drawLines(marks, 48, 192, line);
        c.restore();
        if (bare) return;
        dialType.setColor(icon ? 0xff29292a : host.look.color(Look.MARK,Color.BLACK));
        // Keep translation in screen space and scale only the 64px glyph.
        float digitScale = marks[DIAL_MARKS + 2] * scale / 64f;
        for (int at = DIAL_DIGITS; at < marks.length; at += DIGIT_STRIDE) {
            int number = (int) marks[at];
            c.save();
            c.translate(cx + marks[at + 1] * scale, cy + marks[at + 2] * scale);
            c.scale(digitScale, digitScale);
            c.drawText(days[number], digitLeft[number], digitBaseline[number], dialType);
            c.restore();
        }
    }
    private void hand(Canvas c, float angle, float end) {
        c.save();
        c.rotate(angle);
        line.setStrokeWidth(.011f);
        c.drawLine(0, 0, 0, -.066f, line);
        line.setStrokeWidth(.044f);
        c.drawLine(0, -.066f, 0, -end, line);
        c.restore();
    }
    private void clockIcon(Canvas c, float x, float y, float w, int tick) {
        iconPlate(c, x, y, w);
        drawDial(c, iconDial, x + w / 2, y + w / 2, w, true, false);
        c.save();
        c.translate(x + w / 2, y + w / 2);
        c.scale(w, w);
        line.setColor(0xff141415);
        hand(c, angles[tick + HOUR], .244f);
        hand(c, angles[tick + SWEEP_MINUTE], .344f);
        paint.setColor(0xff141415);
        c.drawCircle(0, 0, .0275f, paint);
        if (!host.lite()) {
            line.setColor(0xffff9200);
            line.setStrokeWidth(.011f);
            c.rotate(angles[tick + SECOND]);
            c.drawLine(0, .066f, 0, -.388f, line);
            paint.setColor(0xffff9200);
            c.drawCircle(0, 0, .0165f, paint);
        }
        c.restore();
    }
    // The calendar template is cached until the date changes. Use the center of
    // the ink so "1" and "31" sit on the same column axis inside today's disc.
    private static final int MONTH_CELLS = 7 + 31, MONTH_STRIDE = 3;
    private final float[] monthCells = new float[MONTH_CELLS * MONTH_STRIDE];
    private final int[] monthColors = new int[MONTH_CELLS];
    private static native int monthPlan(int offset, int days, float header, int width, int height,
        float[] date, int ink, int weekend, int todayInk, float[] cells, int[] colors);
    private void monthCell(String text, int cell) {
        int at = cell * MONTH_STRIDE;
        float x = monthCells[at], y = monthCells[at + 1], radius = monthCells[at + 2];
        if (radius > 0) {
            monthCanvas.drawCircle(x, y, radius, paint);
            monthType.setTypeface(host.art.bold);
            monthType.setStyle(Paint.Style.FILL);
        } else if (cell >= 7) {
            monthType.setTypeface(medium);
            opticalWeight(monthType, .021f);
        }
        monthType.setColor(monthColors[cell]);
        monthType.getTextBounds(text, 0, text.length(), glyphBounds);
        monthCanvas.drawText(text, x - glyphBounds.exactCenterX(), y - glyphBounds.exactCenterY(), monthType);
    }
    private void buildMonth() {
        monthImage.eraseColor(Color.TRANSPARENT);
        final int accent = host.look.color(Look.MONTH), weekend = host.look.color(Look.WEEKEND);
        final int ink = host.look.color(Look.DAY);
        monthType.setTextSize(date[2]);
        monthType.getTextBounds(month, 0, month.length(), glyphBounds);
        float header = 57 - glyphBounds.top;
        monthType.setColor(accent);
        monthCanvas.drawText(month, 55 - glyphBounds.left, header, monthType);
        monthType.setLetterSpacing(0);
        monthType.setTextSize(32);
        monthType.getTextBounds("M", 0, 1, glyphBounds);
        int count = monthPlan(offset, monthDays, header, glyphBounds.width(), glyphBounds.height(),
            date, ink, weekend, host.look.color(Look.TODAY), monthCells, monthColors);
        if (count == 0) return;
        monthType.setTextSize(31);
        for (int i = 0; i < 7; i++) monthCell(week[i], i);
        monthType.setTextSize(34);
        monthType.setLetterSpacing(-.014f);
        paint.setColor(accent);
        for (int i = 7; i < count; i++) monthCell(days[i - 6], i);
    }
    private void calendar(Canvas c, float x, float y, float w, float h) {
        paint.setColor(Color.WHITE);
        target.set(x, y, x + w, y + h);
        c.drawBitmap(monthImage, null, target, paint);
    }
    // A fractional outline adds a little ink at small sizes without closing
    // the counters as a full bold face would. Keep source fonts unmodified.
    private static void opticalWeight(Paint type, float em) {
        type.setStyle(Paint.Style.FILL_AND_STROKE);
        type.setStrokeJoin(Paint.Join.ROUND);
        type.setStrokeWidth(type.getTextSize() * em);
    }
    private String fitCaption(String name, float width) {
        return TextUtils.ellipsize(name == null ? "" : name, captions, width, TextUtils.TruncateAt.END)
            .toString();
    }
    private void caption(Canvas c, String label, int row) {
        if (label != null)
            c.drawText(label, plan.get(row + LABEL_X), plan.get(row + LABEL_Y), captions);
    }
    private void center(Paint type, String value, float size, PointF origin) {
        type.setTextSize(size);
        type.getTextBounds(value, 0, value.length(), glyphBounds);
        origin.set(-glyphBounds.exactCenterX(), -glyphBounds.exactCenterY());
    }
    float folderUnit(float width) {
        return folderScale * width;
    }
    private static final int FOLDER_COLUMNS = 4, FOLDER_ROWS = 7, SPOT_X = 10, SPOT_Y = 11, TILE = 12;
    private static final int OPACITY = 13, OPAQUE = 0x30ffff;
    // Return the live-tile flags while the item is in hand. The optional
    // native folder map can be absent on a low-memory layout.
    private int drawApp(Canvas c, int i, int op, boolean recording) {
        int slot = (int) list.get(i * 8 + 1);
        if (slot < 0 || slot >= host.items.size()) return 0;
        Home.Item it = host.items.get(slot);
        int row = i * STRIDE, at = row + DATA;
        float x = plan.get(at), y = plan.get(at + 1), w = plan.get(at + 2);
        int opacity = (op & DIMMED) == 0 ? OPAQUE : (int) plan.get(at + OPACITY);
        boolean clock = false;
        if (it.folder()) {
            GlassPane folder = folderGlass.get(slot);
            if (folder == null && (op & FOLDER_GLASS) != 0) {
                folder = GlassPane.folder(this, Math.round(x), Math.round(y), Math.round(w));
                folderGlass.put(slot, folder);
            }
            if (folder != null) {
                c.save();
                c.translate(x, y);
                float k = w / folder.getBounds().width();
                c.scale(k, k);
                folder.draw(c);
                c.restore();
            } else if (folderFinish == null || !folderFinish.replaces()) {
                paint.setColor(host.glass.hasLens() ? homeColors[CELL_TINT] : homeColors[FLAT_TINT]);
                c.drawRoundRect(x, y, x + w, y + w, plan.get(at + 3), plan.get(at + 3), paint);
            }
            if (folderFinish != null) folderFinish.draw(c,x,y,w,w,plan.get(at + 3));
            float size = plan.get(at + TILE);
            int count = Math.min(9, it.members.size());
            for (int k = 0; k < count; k++) {
                float l = plan.get(at + FOLDER_COLUMNS + k % 3), t = plan.get(at + FOLDER_ROWS + k / 3);
                clock |= tile(c, it.members.get(k), l, t, size, opacity, second);
            }
            clock &= recording;
            op &= ~BADGE;
        } else
            clock = tile(c, it, x, y, w, opacity, second);
        if ((op & TITLE) != 0) caption(c, it.label, row);
        return (op & BADGE) | (clock ? TICK : 0);
    }
    // Keep the original source coordinates for layout. Normally the dock
    // and search pane lie entirely inside the retained lower texture.
    private final RectF lower = new RectF();
    private int glassOffset;
    private void drawGlass(Canvas c, RectF dest) {
        int offset = glassOffset;
        if (offset == 0 || crop.top >= offset) {
            crop.offset(0, -offset);
            c.drawBitmap(glass, crop, dest, paint);
            return;
        }
        // Folders sample the whole scene. A resize can also span the split
        // until its new bake arrives. Both rows at the join are identical.
        c.drawBitmap(wallpaper, crop, dest, paint);
        if (crop.bottom <= offset + 2 || crop.isEmpty()) return;
        float top = dest.top + dest.height() * (offset - crop.top) / crop.height();
        lower.set(dest.left, top, dest.right, dest.bottom);
        crop.set(crop.left, 0, crop.right, crop.bottom - offset);
        c.drawBitmap(glass, crop, lower, paint);
    }

    // Reuse the frame rows and keep replay references separate from the touch scene.
    // See surface_plan.h for the header and {kind, index, translation or side} entries.
    private static final int REPLAY_HEADER = 7, REPLAY_STRIDE = 3;
    private final float[] replay = new float[REPLAY_HEADER + 191 * REPLAY_STRIDE];
    private static native int replayPlan(ByteBuffer frame, int count, int width, int height,
        int backdropWidth, int backdropHeight, float skyLeft, float skyExtra, boolean glass,
        int items, int hosted, float[] out);

    // Replay only launcher-owned artwork from the last presented frame.
    // No new framePlan, hosted widget callbacks or screen capture.
    // The caller owns this small bitmap and must blur it before displaying it.
    Bitmap folderScene() {
        if (wallpaper == null || host.panels.overlayVisible()) return null;
        int hosted = (host.slots.active(0) ? 1 : 0) | (host.slots.active(1) ? 2 : 0);
        int end = replayPlan(frame, commandCount, getWidth(), getHeight(), backdropWidth, backdropHeight,
            skyLeft, skyExtra, glass != null, host.items.size(), hosted, replay);
        if (end == 0) return null;
        Bitmap image = Bitmap.createBitmap(backdropWidth, backdropHeight, Bitmap.Config.ARGB_8888);
        Canvas c = new Canvas(image);
        c.scale(replay[0], replay[1]);
        paint.setColor(Color.WHITE);
        bounds.set(replay[3], replay[4], replay[5], replay[6]);
        if (replay[2] == 0) c.drawBitmap(wallpaper, null, bounds, paint);
        else {
            crop.set(0, 0, wallpaper.getWidth(), wallpaper.getHeight());
            drawGlass(c, bounds);
        }
        for (int pos = REPLAY_HEADER; pos < end; pos += REPLAY_STRIDE) {
            int kind = (int) replay[pos], i = (int) replay[pos + 1];
            if (kind == 1) {
                c.save();
                c.translate(replay[pos + 2], 0);
                // Omit captions and avoid scheduling new miniature lenses.
                drawApp(c, i, 0, false);
                c.restore();
            } else {
                int j = i * 8, row = i * STRIDE, at = row + DATA;
                float side = replay[pos + 2], left = plan.get(at + 21), top = plan.get(at + 22);
                widgetPlate(c, kind, list.get(j + 2), list.get(j + 3), list.get(j + 4), list.get(j + 5),
                    plan.get(at + CORNER), 0);
                if (kind == 3) clock(c, row, left, top, side, (int) plan.get(row + OP));
                else calendar(c, left, top, side, side);
            }
        }
        return image;
    }
    private void widgetPlate(Canvas c,int kind,float x,float y,float w,float h,float radius,float border) {
        Coating plate=widgetFinish[kind-3];
        if (plate==null || !plate.replaces()) {
            paint.setColor(plate!=null ? 0x44282939 : border==0 ? 0xff1d1d1f : 0xf01d1d1f);
            c.drawRoundRect(x,y,x+w,y+h,radius,radius,paint);
            if (border>0) {
                line.setColor(0x50ffffff);
                line.setStrokeWidth(border);
                c.drawRoundRect(x,y,x+w,y+h,radius,radius,line);
            }
        }
        if (plate!=null) plate.draw(c,x,y,w,h,radius);
    }
    // Home, the dock, folders, search and the app library share the same icon.
    void drawTile(Canvas c, Home.Item it, float x, float y, float w, float alpha) {
        // Standalone tiles have their own invalidation schedule.
        int opacity = alpha == 1 ? OPAQUE :
            (int)(255 * alpha) | Math.round(255 * alpha) << 8 | Math.round(48 * alpha) << 16;
        tile(c, it, x, y, w, opacity, -1);
    }
    private boolean tile(Canvas c, Home.Item it, float x, float y, float w, int opacity, int tick) {
        bounds.set(x, y, x + w, y + w);
        boolean clock = it.live && it.style.equals("ic_clock_adaptive");
        if (host.themed && clock) {
            if (tick < 0) tick = currentSecond();
            clockIcon(c, x, y, w, tick * ANGLES);
        } else if (host.themed && it.live && it.style.equals("calendar_icon")) {
            iconPlate(c, x, y, w);
            c.save();
            c.translate(x, y);
            c.scale(w / 256, w / 256);
            c.drawText(weekday, 128 + weekdayOrigin.x, 58 + weekdayOrigin.y, weekType);
            c.drawText(days[today], 130 + dateOrigin.x, 151 + dateOrigin.y, dateType);
            c.restore();
        } else if (it.image != null) {
            if (opacity != OPAQUE) iconPaint.setAlpha(opacity & 255);
            c.drawBitmap(it.image, null, bounds, iconPaint);
            if (opacity != OPAQUE) iconPaint.setAlpha(255);
        } else {
            paint.setColor(0x00ffffff | (opacity >>> 16) << 24);
            c.drawRoundRect(bounds, w * .235f, w * .235f, paint);
        }
        if (iconRim != null) {
            paint.setColor(0x00ffffff | (opacity << 16));
            c.drawBitmap(iconRim, null, bounds, paint);
        }
        return clock;
    }
    private int currentSecond() {
        return host.lite() ? 0 : (int) (System.currentTimeMillis() / 1000 % 60);
    }
    // One callback covers paging, the page indicator, drag holds and edits.
    // A clock tick or an icon arriving must not leave duplicate delayed draws.
    private final Choreographer display = Choreographer.getInstance();
    private long vsyncNs, wakeAt = -1;
    private long repeatUntilNs;
    private final Choreographer.FrameCallback redraw = this::redrawFrame;
    private void redrawFrame(long frameNs) {
        // Skip traversal and Surface.lockCanvas entirely on identical vsyncs.
        // Other invalidations (live clock, new icon, input) still draw normally.
        if (frameNs < repeatUntilNs) {
            display.postFrameCallback(redraw);
            return;
        }
        wakeAt = -1;
        vsyncNs = frameNs;
        invalidate();
    }
    private void nextFrame(int delayMs) {
        long at = delayMs <= 0 ? delayMs : SystemClock.uptimeMillis() + delayMs;
        if (at == wakeAt) return;
        if (wakeAt >= 0) display.removeFrameCallback(redraw);
        wakeAt = at;
        if (delayMs >= 0) display.postFrameCallbackDelayed(redraw, delayMs);
    }
    private boolean hasDrawnHome;
    @Override
    protected void onDraw(Canvas c) {
        // Workers can finish while the first hardware canvas is being
        // created. Consume their snapshots before issuing any scene commands.
        if (host.apps.isEmpty() && !host.panels.overlayVisible())
            host.presentCatalog();
        if (wallpaper == null && !host.fast())
            presentGlass();
        if (host.traceLoad && !hasDrawnHome && !host.items.isEmpty()) {
            hasDrawnHome = true;
            host.loaded("home-draw", host.launchNs);
            if (Build.VERSION.SDK_INT >= 29 && isHardwareAccelerated())
                getViewTreeObserver().registerFrameCommitCallback(
                    () -> host.loaded("home-commit", host.launchNs));
        }
        second = currentSecond();
        boolean clockVisible = false;
        host.slots.begin();
        if (Build.VERSION.SDK_INT >= 29 && c.isHardwareAccelerated() && retained == null)
            retained = new Pages();
        long editTime = host.panels.editElapsed();
        boolean cachePages = retained != null && c.isHardwareAccelerated();
        // emit() reserves the final row of each stream for metadata.
        planBytes.putInt(191 * STRIDE * Float.BYTES, canvasInputs());
        int result = framePlan(host.ptr, vsyncNs, frame, null, getWidth(), getHeight(),
            glass == null ? 0 : glass.getWidth(), glass == null ? 0 : wallpaper.getHeight(),
            d, captionBaseline, folderScale, searchWidth, searchBaseline, material[3],
            EditMotion.seed(), editTime, cachePages, material[0] == GlassOptions.LAUNCHER);
        repeatUntilNs = result < 0 && vsyncNs > 0
            ? vsyncNs + (long) list.get(191 * 8) * 1000L : 0;
        vsyncNs = 0;
        int count = Math.abs(result);
        int wait = count > 0 ? (int) list.get(192 * 8 - 1) : 0;
        nextFrame(result < 0 || (editTime >= 0 && hasWindowFocus()) ? 0 : wait > 0 ? wait : -1);
        if (count > 0 && list.get(192 * 8 - 2) > 0)
            performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
        commandCount = count;
        final int meta = 191 * 8;
        skyLeft = count == 0 ? 0 : list.get(meta + 4);
        skyExtra = count == 0 ? 0 : list.get(meta + 5);
        if (!host.panels.overlayVisible()) {
            Bitmap sky = host.fast() ? fastSky : wallpaper;
            if (sky != null) {
                backdropBounds(bounds,getWidth(),getHeight());
                paint.setColor(Color.WHITE);
                c.drawBitmap(sky, null, bounds, paint);
            } else
                c.drawColor(host.fast() ? FAST_BG : 0xff1c3460);
            if (host.look.v[Look.WASH] != 0) c.drawColor(host.look.wash());
        }
        locateSlot = count == 0 ? -1 : (int)list.get(meta + 1);
        if (shade != 0 || locateSlot >= 0) host.slots.invalidate();
        shade = 0;
        int layer = 0;
        for (int i = 0; i < count; i++) {
            int row = i * STRIDE, at = row + DATA;
            int op = (int) plan.get(row + OP);
            if (op == 0) continue;
            int kind = op & KIND;
            if (kind == 9) {
                c.restoreToCount(layer);
                layer = 0;
                continue;
            }
            int j = i * 8;
            if (kind == 10) {
                int run = (int) list.get(j + 7);
                clockVisible |= retained.draw(c, (int) list.get(j + 1), list.get(j + 6), i + 1, run);
                i += run;
                continue;
            }
            boolean moving = (op & MOVE) != 0;
            if (moving) EditMotion.begin(c, plan, row + POSE);
            if (kind == 1) {
                if ((op & FOCUS) != 0) {
                    float x = list.get(j + 2), y = list.get(j + 3);
                    spotlight.rewind();
                    spotlight.addRoundRect(x, y, x + list.get(j + 4), y + list.get(j + 5),
                        plan.get(at + SPOT_X), plan.get(at + SPOT_Y), Path.Direction.CW);
                    shade = ((int)(list.get(meta + 3) * 255)) << 24;
                    float zoom = list.get(meta + 2);
                    c.save();
                    c.scale(zoom, zoom, plan.get(row + CX), plan.get(row + CY));
                }
                int flags = drawApp(c, i, op, false);
                clockVisible |= (flags & TICK) != 0;
                if ((op & FOCUS) != 0) c.restore();
                if ((flags & BADGE) != 0)
                    removeBadge(c, list.get(j + 2), list.get(j + 3), list.get(j + 4), editTime);
                if (moving) c.restore();
                continue;
            }
            float x = list.get(j + 2), y = list.get(j + 3), w = list.get(j + 4), h = list.get(j + 5);
            if (kind == 8) {
                int opacity = (int) plan.get(at);
                layer = opacity < 0 ? c.save() : c.saveLayerAlpha(0, 0, getWidth(), getHeight(), opacity);
                if ((op & ROTATE) != 0)
                    c.rotate(h, x, y);
                else if ((op & FLIP) != 0) {
                    camera.save();
                    camera.setLocation(0, 0, -8 * d);
                    camera.rotateY(-h);
                    camera.getMatrix(flip);
                    camera.restore();
                    flip.preTranslate(-x, -y);
                    flip.postTranslate(x, y);
                    c.concat(flip);
                } else if ((op & SCALE) != 0)
                    c.scale(w, w, x, y);
                continue;
            }
            switch (kind) {
                case 2:
                    pane(c, at, x, y, w, h, ink[DOCK_COAT], op);
                    break;
                case 3:
                case 4:
                    if ((op & HOSTED) != 0) {
                        host.slots.place(kind - 3, x, y, plan, at, row + POSE);
                    } else {
                        float side = Math.min(w, h);
                        float radius = plan.get(at + CORNER);
                        widgetPlate(c,kind,x,y,w,h,radius,plan.get(at+EDGE));
                        float left = plan.get(at + 21), top = plan.get(at + 22);
                        if (kind == 3) {
                            clock(c, row, left, top, side, op);
                            clockVisible |= (op & TICK) != 0;
                        } else
                            calendar(c, left, top, side, side);
                        if ((op & BADGE) != 0)
                            removeBadge(c, x, y, iconSize, editTime);
                    }
                    // The resize handle occupies the label baseline. The editor
                    // shows the selected widget name alongside its dimensions.
                    if ((op & TITLE) != 0) {
                        captions.setColor(host.look.color(Look.WIDGET_INK,captionInk));
                        caption(c,widgetTitles[kind-3],row);
                        captions.setColor(captionInk);
                    }
                    break;
                case 5:
                    pane(c, at, x, y, w, h, ink[PILL_COAT], op);
                    if ((op & FIND) != 0) {
                        line.setColor(searchInk);
                        int alpha = (int) plan.get(at + SEARCH_ALPHA);
                        line.setAlpha(alpha);
                        searchType.setAlpha(alpha);
                        line.setStrokeWidth(plan.get(at + SEARCH_STROKE));
                        c.drawCircle(plan.get(at + LENS_X), plan.get(at + LENS_Y), plan.get(at + LENS_R), line);
                        c.drawLine(plan.get(at + HANDLE_X0), plan.get(at + HANDLE_Y0), plan.get(at + HANDLE_X1),
                            plan.get(at + HANDLE_Y1), line);
                        c.drawText("Search", plan.get(at + TEXT_X), plan.get(at + TEXT_Y), searchType);
                    }
                    break;
                case 6:
                    paint.setColor(dotInk);
                    paint.setAlpha((int) plan.get(at + 1));
                    c.drawCircle(plan.get(row + CX), plan.get(row + CY), plan.get(at), paint);
                    break;
                case 7:
                    line.setColor((op & GROUP) == 0 ? 0xc0ffffff : 0xff8af5dc);
                    line.setStrokeWidth(plan.get(at + 5));
                    c.drawRoundRect(plan.get(at), plan.get(at + 1), plan.get(at + 2), plan.get(at + 3),
                        plan.get(at + 4), plan.get(at + 4), line);
                    break;
            }
            if (moving)
                c.restore();
        }
        host.slots.finish();
        updateClock(!host.lite() && clockVisible && host.slots.getAlpha() > 0 && isShown() && hasWindowFocus());
    }
    @Override
    public void onWindowFocusChanged(boolean yes) {
        super.onWindowFocusChanged(yes);
        if (yes)
            syncTime();
        else
            updateClock(false);
    }
    @Override
    protected void onWindowVisibilityChanged(int visibility) {
        super.onWindowVisibilityChanged(visibility);
        if (visibility == VISIBLE) {
            invalidate();
        } else {
            nextFrame(-1);
            repeatUntilNs = vsyncNs = 0;
            updateClock(false);
        }
    }
    @Override
    protected void onDetachedFromWindow() {
        nextFrame(-1);
        vsyncNs = 0;
        updateClock(false);
        releasePages();
        cancelHold();
        releaseTracker();
        super.onDetachedFromWindow();
    }
}
