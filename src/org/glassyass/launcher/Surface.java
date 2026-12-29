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
    private int fastRequest, fastWidth, fastHeight;
    private DeviceWallpaper deviceWallpaper;
    Bitmap previewSky() { return host.fast() ? fastSky : wallpaper; }
    ColorFilter iconFilter;
    private Coating folderFinish;
    private final Coating[] paneFinish = new Coating[2];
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
    private final int[] tray = new int[12];
    static boolean duo(Home h) {
        if(h.prefs.contains("duoLayout")) return h.prefs.getBoolean("duoLayout",false);
        return h.getPackageManager().hasSystemFeature("android.hardware.sensor.hinge_angle");
    }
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
    private static final int STRIDE = 32, POSE = 2, CX = 5, CY = 6,
        LABEL_X = 7, DATA = 9;
    private final ByteBuffer planBytes = window(frame, SCENE_BYTES, FRAME_BYTES);
    private final FloatBuffer plan = planBytes.asFloatBuffer();
    private static native int framePlan(long ptr, long frameNs, ByteBuffer frame, int width,
        int height, int glassWidth, int glassHeight, float density, float baseline, float folderUnit,
        float searchWidth, float searchBaseline, int roundness, int seed, long elapsed, boolean retained,
        boolean launcher, int shade, boolean editing, int second, int minute);
    // Direct-buffer contract with dialplan.h. Android supplies the live
    // references. The GNU23 plan chooses the operations and their order.
    private static final int KIND = 15, BADGE = 16, FOCUS = 32, HOSTED = 64, TITLE = 128,
        TICK = 256, LENS = 4096, CLIP = 16384, TINT = 65536,
        FIND = 131072, MOVE = 8388608, FOLDER_GLASS = LENS;
    private static final int META = 191 * STRIDE, PAGE_TAGS = (META + 29) * Float.BYTES;
    private int argb(int word) { return planBytes.getInt(word * Float.BYTES); }
    private int styleBits;
    // surface_brush. Pane fills occupy 0..4. Editing a widget hides just its title.
    private static final int FOLDER_BASE = 5, PLATE = 6, WIDGET_TITLE = 8, FACE = 9, HOUR = 10,
        SECOND = 11, DIGITAL = 12, MARK = 13, NUMBER = 14, WASH = 15, BACKGROUND = 16, CONTROLS = 17;
    private static final int BADGE_RAMP = 20, BADGE_MS = 150;
    private final int[] brushes = new int[BADGE_RAMP + BADGE_MS + 1];
    private static native void brushPlan(int[] out, int[] look, int[] defaults, int[] base, int[] ink,
        int style, int mode, boolean night, boolean lens, boolean reduced);
    private int hostedSlots() {
        return (host.slots.active(0) ? 1 : 0) | (host.slots.active(1) ? 2 : 0);
    }
    private int canvasInputs() {
        return brushes[CONTROLS + 1 + selectedWidget] | hostedSlots()
            | (host.panels.editing() ? 16 : 0) | (host.movingWallpaper ? 128 : 0);
    }
    private static native boolean lightPhoto(Bitmap image);
    private boolean bright;
    private static native void planColors(int[] out, boolean night, boolean light, int fill, boolean systemLens);
    // Mirrors the HOME_* plan in material.h. No color calculation per draw.
    static final int DOCK_TINT=0, PILL_TINT=1, FOLDER_TINT=2, CELL_TINT=3, FLAT_TINT=4,
        FROST_TINT=5, RIM_TINT=6, PHOTO_INK=7;
    final int[] homeColors = new int[8];
    private static final int CAPTION = 0, SEARCH = 1, DOT = 2, SHADOW = 3, BLUR = 4, OFFSET = 5, ACCENT = 8;
    private final int[] ink = new int[9];
    private static native void planInk(int[] out, int[] base, int[] look, boolean night, boolean light,
        boolean lens, boolean launcher, boolean reduced, int mode, int palette,
        int fill, int accent, float density);
    boolean lightBackdrop() { return bright && host.look.v[Look.WASH] < 40; }
    private int captionInk=Color.WHITE, searchInk=Color.WHITE, dotInk=Color.WHITE;
    void photoContrast(boolean light) {
        if (bright==light) return;
        bright=light;
        releasePages();
        applyInk();
        invalidate();
    }
    private void bindMaterial(int[] style) {
        material = style;
        glassWidth = glass == null ? 0 : glass.getWidth();
        glassHeight = glass == null ? 0 : wallpaper.getHeight();
        glassOffset = glass == null ? 0 : glassHeight - glass.getHeight();
        plan.put(META + 30, glassHeight);
        plan.put(META + 31, glassOffset);
        planInk(ink, homeColors, host.look.v, host.night, lightBackdrop(), host.glass.hasLens(),
            host.glass.launcher(), host.glass.values[18] != 0, host.powerBudget.mode, host.palette,
            style[13], style[17], d);
        brushPlan(brushes, host.look.v, Look.colors, homeColors, ink, styleBits, host.powerBudget.mode,
            host.night, host.glass.hasLens(), style[18] != 0);
    }
    void styleFolderCaption(android.widget.TextView text) {
        text.setTextColor(captionInk);
        text.setShadowLayer(Float.intBitsToFloat(ink[BLUR]), 0, Float.intBitsToFloat(ink[OFFSET]), ink[SHADOW]);
    }
    private void applyInk() {
        boolean darkInk=lightBackdrop();
        planColors(homeColors, host.night, darkInk, host.glass.values[13],
            deviceWallpaper != null && host.glass.hasLens());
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
    private static final int TABLET_MOTION = 1, KEEP_SCENE = 2, REUSE_SKY = 4, COLD_SCENE = 8;
    private static native int[] screenPlan(int w, int h, int top, int bottom, int left, int right,
        int columns, int smallestDp, int widthDp, boolean hinge, boolean rtl, boolean labels,
        boolean flexible, int percent, int slots, int transition, int paging, int touch, int rows,
        int offset, float density, float measuredSearch);
    private static native float[] sceneLayout(float d, int[] profile, int[] look, boolean themed,
        boolean labels, boolean lite, boolean tiny, boolean refresh, boolean baking, boolean optics,
        int palette, int wallpaperType, int wallpaperWidth, int wallpaperHeight, float captionScale);
    private static native void photoCover(int width, int height, int sw, int sh, float[] layout);
    private static native void datePlan(float week, float day, float month, int offset, int today, float[] out);
    private static final int CALENDAR_RADIUS = (7 + 31) * 3;
    private static native int monthPlan(int offset, int days, float header, int width, int height, float[] data);
    private static native int minutePlan(int hour, int minute, boolean dateChanged, float[] out);
    // The round clock uses stepped hands. The bitmap face sweeps both,
    // while the adaptive icon sweeps only the minute hand.
    private int minute;
    // Date changes consume the calendar commands synchronously before
    // minutePlan replaces them with the adaptive icon's hand angles.
    private final float[] dialData = new float[1 + 60 + 60];
    final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    final Paint dialType = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.SUBPIXEL_TEXT_FLAG);
    private final float[] faces;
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
    private String searchLabel = "Search";
    float captionBaseline, searchWidth, searchBaseline;
    private float folderScale;
    private int backdropWidth, backdropHeight;
    private static final int DATE_ORIGIN = 61, DATE_METRICS = 117;
    final Paint monthType = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.SUBPIXEL_TEXT_FLAG);
    final Paint weekType = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.SUBPIXEL_TEXT_FLAG);
    final Paint dateType = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.SUBPIXEL_TEXT_FLAG);
    int[] material;
    private final android.graphics.drawable.GradientDrawable[] aeroPanes =
        new android.graphics.drawable.GradientDrawable[2];
    private final Paint frostPaint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
    private final LauncherRim[] paneRim = {new LauncherRim(), new LauncherRim()};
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
    float appLabelPx;
    final int[] libraryGrid = new int[6];
    private Pages retained;
    private final android.util.SparseArray<GlassPane> folderGlass = new android.util.SparseArray<>();
    private final RectF folderBounds = new RectF();
    private final int[] folderBox = new int[6];
    private Home.Item sourceFolder;
    private float badgeRadius, badgeWidth, badgeHalf;
    int commandCount;
    private Home.Item pressedItem;
    // WidgetSlots passes the same icon size used to compile the built-in badges.
    void removeBadge(Canvas c, float x, float y, float iconWidth, long time) {
        int age = time < 0 || time >= 200 ? BADGE_MS : Math.max(0, (int)time - 50);
        float r = badgeRadius, stroke = badgeWidth, half = badgeHalf;
        if (iconWidth != iconSize) {
            r = iconWidth * .2f;
            stroke = iconWidth * .03f;
            half = r * .45f;
        }
        badge(c, x, y, r, stroke, x - half, x + half, brushes[BADGE_RAMP + age]);
    }
    private void badge(Canvas c, float x, float y, float radius, float stroke, float start, float end,
                       int alpha) {
        paint.setColor(0x00eeedef | (alpha << 24));
        c.drawCircle(x, y, radius, paint);
        line.setColor(0x00171719 | ((alpha & 0xff00) << 16));
        line.setStrokeWidth(stroke);
        c.drawLine(start, y, end, y, line);
    }
    RectF source(Home.Item folder) {
        return folder == sourceFolder ? new RectF(folderBounds) : null;
    }
    // Record static page contents once in page-local coordinates. RenderNode
    // stores drawing operations, not another screen-sized RGBA layer.
    private final class Pages {
        final RenderNode[] nodes = new RenderNode[2];
        // Native skips all child rows on a hit. Validate the lists before
        // planning so an Android eviction becomes a normal recording miss.
        void validate() {
            for (int k = 0; k < nodes.length; k++) {
                RenderNode node = nodes[k];
                if (node != null && !node.hasDisplayList())
                    planBytes.putShort(PAGE_TAGS + k * Short.BYTES, (short) -1);
            }
        }
        boolean draw(Canvas c, int at) {
            int k = (int) plan.get(at + 4);
            RenderNode node = nodes[k];
            if (node == null) {
                nodes[k] = node = new RenderNode("Home page");
                node.setPosition(0, 0, getWidth(), getHeight());
                node.setClipToBounds(false);
            }
            // Cache hits already contributed to the frame's tick request.
            boolean clock = false;
            if (plan.get(at + 5) < 0) {
                Canvas record = node.beginRecording();
                try {
                    int end = (int) plan.get(at + 3);
                    for (int row = (int) plan.get(at + 2); row < end; row += STRIDE)
                        clock |= (drawApp(record, row, (int) plan.get(row), true) & TICK) != 0;
                } finally {
                    node.endRecording();
                }
                planBytes.putShort(PAGE_TAGS + k * Short.BYTES,
                    (short) plan.get(at + (clock ? 7 : 6)));
            }
            c.save();
            c.translate(plan.get(at + 1), 0);
            c.drawRenderNode(node);
            c.restore();
            return clock;
        }
        void clear() {
            for (RenderNode node : nodes)
                if (node != null) node.discardDisplayList();
        }
    }
    void releasePages() {
        if (retained != null) retained.clear();
        retained = null;
    }
    private final String[] dates = new String[7 + 31];
    private String weekday, todayText;
    private int second;
    Bitmap wallpaper, glass, softened, controlBlur;
    LibraryGlass.Texture libraryBackdrop;
    int libraryAlpha;
    static final class Rim {
        final Bitmap image;
        final int inset;

        Rim(Bitmap image, int inset) {
            this.image = image;
            this.inset = inset;
        }

        void draw(Canvas c, RectF dst, Paint paint, boolean unit) {
            // A split clip changes filter rounding on scaled bitmaps.
            // Use it only at native pixel size on the direct software path.
            if (inset > 0 && unit && !c.isHardwareAccelerated()
                    && dst.width() == image.getWidth() && dst.height() == image.getHeight()) {
                int saved = c.save();
                c.clipOutRect(dst.left + inset, dst.top + inset, dst.right - inset, dst.bottom - inset);
                c.drawBitmap(image, null, dst, paint);
                c.restoreToCount(saved);
            } else c.drawBitmap(image, null, dst, paint);
        }
    }
    private Rim iconRim;
    Rim tileRim() { return iconRim; }
    int wallpaperType = -2;
    volatile int generation;
    private boolean baking;
    private final AtomicReference<Runnable> readyGlass = new AtomicReference<>();
    private void presentGlass() {
        Runnable ready = readyGlass.getAndSet(null);
        if (ready != null)
            ready.run();
    }

    // A speculative probe supplies no profile and receives the cached style.
    // A measured probe always gets a write key, with zero dimensions on miss.
    private static final int CACHE_WIDTH = 56, CACHE_HEIGHT = 57, CACHE_TAIL = 58;
    private static native int[] sceneHint(String dir, int[] profile, int[] style,
        int palette, int density, boolean local, long apk, int fingerprint);
    private static native boolean sceneMatches(int[] hint, int[] profile, int[] style,
        int palette, int density, boolean local, int fingerprint);
    private int[] probeScene(String dir, int[] profile, int[] style, int palette) {
        long apk = new File(host.getApplicationInfo().sourceDir).lastModified();
        return sceneHint(dir, profile, style, palette, Float.floatToIntBits(d), host.art.local,
            apk, Build.FINGERPRINT.hashCode());
    }

    // Start reading while Android constructs the window. The hint is never
    // displayed until the actual window, insets and full material key match.
    private static final class WarmScene {
        final int[] key;
        final Bitmap bg, fg;
        final Rim rim;
        boolean published;
        WarmScene(int[] key, Bitmap bg, Bitmap fg, Rim rim) {
            this.key = key;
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
    private Rim renderRim(int size, int[] style) {
        if (size < 1) return null;
        Bitmap layer = Bitmap.createBitmap(size, size, Bitmap.Config.ARGB_8888);
        int inset = Home.iconRim(layer, d, style);
        if (inset < 0) return null;
        if (!host.powerBudget.direct) layer.prepareToDraw();
        return new Rim(layer, inset);
    }
    private void preload(int palette, boolean rims) {
        try {
            String path = new File(host.getCacheDir(), "scene").getPath();
            int[] style = new int[19];
            int[] key = probeScene(path, null, style, palette);
            if (key == null) return;
            Bitmap bg = Bitmap.createBitmap(key[CACHE_WIDTH], key[CACHE_HEIGHT], Bitmap.Config.ARGB_8888);
            Bitmap fg = Bitmap.createBitmap(key[CACHE_WIDTH], key[CACHE_TAIL], Bitmap.Config.ARGB_8888);
            if (!Home.sceneCache(path, key, bg, fg, false)) {
                bg.recycle();
                fg.recycle();
                return;
            }
            bg.setHasAlpha(false);
            Rim rim = renderRim(rims ? Math.min(512, key[15]) : 0, style);
            warmScene = new WarmScene(key, bg, fg, rim);
            host.loaded("scene-preloaded", host.launchNs);
        } catch (OutOfMemoryError ignored) {
            // Speculation is optional. Normal loading handles reduced memory.
        }
    }
    private boolean matches(WarmScene s, int w, int h, int palette, int[] profile, int[] style, int rim) {
        return s != null && s.bg.getWidth() == w && s.bg.getHeight() == h
            && (s.rim == null ? 0 : s.rim.image.getWidth()) == rim
            && sceneMatches(s.key, profile, style, palette, Float.floatToIntBits(d), host.art.local,
                Build.FINGERPRINT.hashCode());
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
        for (int i = 1; i <= 31; i++) dates[i + 6] = Integer.toString(i);
        for (int i = 1; i <= 12; i++) {
            String digit = dates[i + 6];
            dialType.getTextBounds(digit, 0, digit.length(), glyphBounds);
            dialData[2*i - 2] = glyphBounds.exactCenterX();
            dialData[2*i - 1] = glyphBounds.exactCenterY();
        }
        faces = dialPlan(dialData);
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_YES);
        syncTime();
    }
    private Bitmap monthImage;
    private byte[] monthRuns;
    private boolean separateMonth;
    private Canvas monthCanvas;
    void prepareMonth() {
        // Power profile changes can arrive while the slot is hidden or hosted.
        if (monthImage != null || monthRuns != null) allocateMonth();
    }
    private void allocateMonth() {
        int size = host.fast() || (host.lite() && host.powerBudget.tiny) ? 256 : 512;
        if (monthRuns != null && size == 512) return;
        if (monthImage != null && monthImage.getWidth() == size) return;
        discardMonth();
        monthImage = Bitmap.createBitmap(size, size, Bitmap.Config.ARGB_8888);
        monthCanvas = new Canvas(monthImage);
        monthCanvas.scale(size / 512f, size / 512f);
        calendarStamp = -1;
    }
    private void discardMonth() {
        if (monthRuns != null) host.art.clearMonth();
        monthImage = null;
        monthCanvas = null;
        monthRuns = null;
    }
    private void ensureMonth() {
        if (monthImage != null || monthRuns != null) return;
        allocateMonth();
        syncTime();
    }
    private final Rect glyphBounds = new Rect();
    private int calendarStamp = -1;
    void syncTime() {
        Calendar c = Calendar.getInstance();
        if (host.look.v[Look.DIAL] == 2) {
            timeText = android.text.format.DateFormat.getTimeFormat(host).format(c.getTime());
            digitalWidth = 0;
        }
        int hour = c.get(Calendar.HOUR), minutes = c.get(Calendar.MINUTE);
        int stamp = c.get(Calendar.YEAR) * 400 + c.get(Calendar.DAY_OF_YEAR);
        boolean changed = stamp != calendarStamp;
        if (changed) {
            calendarStamp = stamp;
            releasePages();
            buildMonth(c);
        }
        minute = minutePlan(hour, minutes, changed, dialData);
        invalidate();
    }
    private void buildMonth(Calendar c) {
        int stamp = calendarStamp;
        int today = c.get(Calendar.DAY_OF_MONTH), monthDays = c.getActualMaximum(Calendar.DAY_OF_MONTH);
        todayText = dates[today + 6];
        Locale loc = Locale.getDefault();
        String month = c.getDisplayName(Calendar.MONTH, Calendar.LONG, loc).toUpperCase(loc);
        c.setFirstDayOfWeek(Calendar.MONDAY);
        weekday = c.getDisplayName(Calendar.DAY_OF_WEEK, Calendar.SHORT, loc).toUpperCase(loc);
        c.set(Calendar.DAY_OF_MONTH, 1);
        int offset = (c.get(Calendar.DAY_OF_WEEK) + 7 - c.getFirstDayOfWeek()) % 7;
        c.add(Calendar.DATE, -offset);
        for (int i = 0; i < 7; i++) {
            dates[i] = c.getDisplayName(Calendar.DAY_OF_WEEK, Calendar.NARROW_FORMAT, loc);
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
        datePlan(weekType.measureText(weekday), dateType.measureText(todayText),
            monthType.measureText(month), offset, today, dialData);
        measureDate(weekType, weekday, dialData[0], DATE_METRICS);
        measureDate(dateType, todayText, dialData[1], DATE_METRICS + 2);
        // Live calendar icons still need the date and centered type above.
        if (monthRuns != null) {
            discardMonth();
            allocateMonth();
            calendarStamp = stamp;
        }
        if (monthImage == null) return;
        monthImage.eraseColor(Color.TRANSPARENT);
        int accent = host.look.color(Look.MONTH);
        monthType.setTextSize(dialData[2]);
        monthType.getTextBounds(month, 0, month.length(), glyphBounds);
        float header = 57 - glyphBounds.top;
        monthType.setColor(accent);
        monthCanvas.drawText(month, 55 - glyphBounds.left, header, monthType);
        monthType.setLetterSpacing(0);
        monthType.setTextSize(32);
        monthType.getTextBounds("M", 0, 1, glyphBounds);
        int count = monthPlan(offset, monthDays, header, glyphBounds.width(), glyphBounds.height(), dialData);
        monthType.setTextSize(31);
        paint.setColor(accent);
        for (int cell = 0, at = 0; cell < count; cell++) {
            if (cell == 7) {
                monthType.setTextSize(34);
                monthType.setLetterSpacing(-.014f);
            }
            float x = dialData[at++], y = dialData[at++];
            int key = (int) dialData[at++];
            if (key < 0) {
                monthType.setTypeface(medium);
                opticalWeight(monthType, .021f);
                key = -key;
            } else if (key == Look.TODAY) {
                monthCanvas.drawCircle(x, y, dialData[CALENDAR_RADIUS], paint);
                monthType.setTypeface(host.art.bold);
                monthType.setStyle(Paint.Style.FILL);
            }
            String text = dates[cell];
            monthType.setColor(host.look.color(key));
            monthType.getTextBounds(text, 0, text.length(), glyphBounds);
            monthCanvas.drawText(text, x - glyphBounds.exactCenterX(), y - glyphBounds.exactCenterY(), monthType);
        }
        if (!separateMonth && host.art.shareMonth(monthImage)) {
            monthRuns = Artwork.packMonth(monthImage);
            if (monthRuns != null) {
                monthCanvas.setBitmap(null);
                monthCanvas = null;
                monthImage.recycle();
                monthImage = null;
            }
        }
    }

    private void drawMonth(Canvas c) {
        if (monthRuns != null) {
            Bitmap shared = c.isHardwareAccelerated() ? null : host.art.calendar(monthRuns);
            if (shared != null) {
                c.drawBitmap(shared, null, target, paint);
                return;
            }
            // A hardware display list retains the pixels beyond this call.
            separateMonth = true;
            discardMonth();
            ensureMonth();
            paint.setColor(Color.WHITE);
        }
        c.drawBitmap(monthImage, null, target, paint);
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
    void reloadWallpaper() {
        wallpaperType = -2;
        layoutScene(true);
    }

    private void fastBackground(int palette, int width, int height, int request) {
        host.optics.execute(() -> {
            try {
                Bitmap photo = Wallpapers.image(host, palette, width, height, 320);
                if (photo == null) return;
                int dim = Wallpapers.size(width, height, 320);
                int w = dim >>> 16, h = dim & 65535;
                float[] crop = new float[4];
                photoCover(w, h, photo.getWidth(), photo.getHeight(), crop);
                Bitmap sky = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888);
                Canvas c = new Canvas(sky);
                c.drawColor(FAST_BG);
                c.drawBitmap(photo, null, new RectF(crop[0], crop[1], crop[2], crop[3]),
                    new Paint(Paint.FILTER_BITMAP_FLAG));
                photo.recycle();
                boolean light = lightPhoto(sky);
                host.ui.post(() -> {
                    if (host.ptr == 0 || request != fastRequest) { sky.recycle(); return; }
                    fastSky = sky;
                    photoContrast(light);
                    invalidate();
                });
            } catch (RuntimeException | OutOfMemoryError ignored) { /* Keep the small fallback. */ }
        });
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
        paneFinish[0] = Coating.forArea(host, Look.DOCK);
        paneFinish[1] = Coating.forArea(host, Look.SEARCH);
        folderFinish = Coating.forArea(host, Look.FOLDERS);
        for (int i=0;i<2;i++) widgetFinish[i]=Coating.forArea(host,Look.LEFT+i);
        host.slots.style();
        digital.setTypeface(host.art.bold);
        digitalWidth = 0;
        iconFilter = Coating.filter(look);
        iconPaint.setColorFilter(iconFilter);
        final int palette = host.palette;
        boolean system = palette == Wallpapers.SYSTEM;
        if (system && deviceWallpaper == null) {
            bright = true;
            deviceWallpaper = new DeviceWallpaper(host);
        } else if (!system && deviceWallpaper != null) {
            deviceWallpaper.stop();
            deviceWallpaper = null;
            bright = false;
        }
        if (palette >= 0 && palette < Artwork.STARTER) bright = false;
        final int[] style = host.glass.snapshot();
        android.content.res.Configuration config = getResources().getConfiguration();
        boolean night = host.night;
        boolean book = duo(host);
        searchType.setTextSize(host.dp(11.5f));
        opticalWeight(searchType, .012f);
        searchLabel = host.tr("Search");
        searchType.setTextLocale(host.language.locale);
        searchType.getTextBounds(searchLabel, 0, searchLabel.length(), glyphBounds);
        searchBaseline = -glyphBounds.exactCenterY();
        int[] profile = screenPlan(w, h, t, b, left, right, host.columns, config.smallestScreenWidthDp,
            config.screenWidthDp, book, getLayoutDirection() == LAYOUT_DIRECTION_RTL, host.labels,
            host.labels && host.prefs.getBoolean("flexible", true), host.percent, host.slots.mask(),
            host.prefs.getInt("transition", 1), pagingSlop, touchSlop, host.prefs.getInt("gridRows", 0),
            host.prefs.getInt("gridOffset", 0), d, searchType.measureText(searchLabel));
        // Home.size reuses this word for the resolved label size.
        searchWidth = Float.intBitsToFloat(profile[14]);
        WidgetEditor.requests(host.prefs, widgetPreview, profile);
        screenProfile = profile;
        byte[] folders = new byte[host.items.size()];
        for (int i = 0; i < folders.length; i++)
            if (host.items.get(i).folder())
                folders[i] = 1;
        int previousTray = tray[3] + dockCount;
        int suggestions = !book && config.smallestScreenWidthDp >= 600 ? host.slots.suggestedCount() : 0;
        Home.size(host.ptr, profile, d, folders.length, host.reduced, folders, suggestions, tray, host.restoreAnchor);
        if (folders.length>0) host.restoreAnchor=0;
        if (tray[2] > 0 && previousTray != tray[3] + profile[16]) refresh = true;
        // Only the resolved built-in right slot uses this 256/512px plane.
        // Previously submitted bitmaps may still belong to a display list.
        if (profile[36] > 0 && !host.slots.active(1)) ensureMonth();
        else discardMonth();
        iconSize = profile[15];
        cellWidth = profile[18];
        cellHeight = profile[27];
        System.arraycopy(profile, 21, libraryGrid, 0, 6);
        dockCount = profile[16];
        gridColumns = profile[17];
        host.slots.tabletDock(tray, iconSize);
        if (access != null) access.changed(true);
        // The background worker captures this layout's dimensions even when
        // the next rotation arrives before the current bake finishes.
        final boolean lite = host.lite(), frost = host.frost(), first = wallpaper == null;
        float[] layout = sceneLayout(d, profile, look.v, host.themed, host.labels, lite,
            host.powerBudget.tiny, refresh, baking, style[0] > 0 && style[1] > 0, palette, wallpaperType,
            first ? 0 : wallpaper.getWidth(), first ? 0 : wallpaper.getHeight(), host.sp(13) / (13 * d));
        styleBits = (int) layout[23];
        applyInk();
        if (host.panels != null) host.panels.updateControlEdge();
        badgeRadius = layout[28];
        badgeWidth = layout[29];
        badgeHalf = layout[30];
        int flags = (int) layout[24];
        appLabelPx = layout[25];
        tabletMotion = (flags & TABLET_MOTION) != 0;
        final int rimSize = host.glass.iconRims() ? (int) layout[4] : 0;
        folderScale = layout[5];
        backdropWidth = (int) layout[15];
        backdropHeight = (int) layout[16];
        if (host.labels) {
            captions.setTextSize(layout[21]);
            captions.setTypeface(layout[22] == 2 ? host.art.bold : layout[22] == 1 ? host.art.font : medium);
            captions.setLetterSpacing(layout[0]);
            if (layout[1] != 0) opticalWeight(captions, layout[1]);
            else captions.setStyle(Paint.Style.FILL);
            captions.getTextBounds("H", 0, 1, glyphBounds);
            captionBaseline = layout[2] - glyphBounds.top;
            float width = layout[3];
            for (Home.Item it : host.items) {
                it.label = fitCaption(host.iconCaption(it), width);
            }
            for (int i = 0; i < widgetTitles.length; i++)
                widgetTitles[i] = fitCaption(host.slots.label(i), layout[17 + i]);
        }
        invalidate();
        if (system || host.fast()) {
            // System wallpaper lives behind the window. Fast mode retains
            // just one small image, with no glass planes or blur pyramid.
            if (system) {
                fastSky = null;
                ++fastRequest;
            } else if (fastSky == null) {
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
            wallpaper = glass = softened = controlBlur = null;
            iconRim = null;
            frostPaint.setShader(null);
            if (!system && (wallpaperType != palette || fastWidth != w || fastHeight != h)) {
                fastWidth = w;
                fastHeight = h;
                fastBackground(palette, w, h, ++fastRequest);
            }
            wallpaperType = palette;
            host.glass.paneCache.clear();
            libraryAlpha = 0;
            bindMaterial(style);
            host.panels.backgroundChanged();
            if (host.glass.preview != null) host.glass.preview.invalidate();
            return;
        }
        fastSky = null;
        fastWidth = fastHeight = 0;
        ++fastRequest;
        if ((flags & KEEP_SCENE) != 0) return;
        baking = true;
        host.glass.paneCache.clear();
        int id = ++generation;
        int width = (int) layout[7], height = (int) layout[8];
        final Bitmap reuse = (flags & REUSE_SKY) != 0 ? wallpaper : null;
        final boolean cold = (flags & COLD_SCENE) != 0;
        int[] opticalProfile = profile.clone();
        if (tray[2] > 0) opticalProfile[20] = tray[3];
        opticalProfile[13] = 0; // Widgets have their own surfaces.
        if (style[0] == GlassOptions.LAUNCHER && style[2] > 0)
            style[2] = (int) layout[6];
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
                    if (warm.rim != null) warm.rim.image.recycle();
                }
                Bitmap bg = preloaded ? warm.bg : reuse != null ? reuse :
                    Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
                // Keep the directory locks for icons and glass independent.
                File base = cold && !preloaded ? host.getCacheDir() : null;
                File dir = base != null ? new File(base, "scene") : null;
                String cachePath = dir != null && (dir.isDirectory() || dir.mkdir()) ? dir.getPath() : null;
                int[] key = cachePath == null ? null : probeScene(cachePath, opticalProfile, style, palette);
                Bitmap plane = preloaded ? warm.fg : null;
                if (key != null && key[CACHE_WIDTH] == width && key[CACHE_HEIGHT] == height) {
                    plane = Bitmap.createBitmap(width, key[CACHE_TAIL], Bitmap.Config.ARGB_8888);
                    // Revalidate the actual planes in case another worker replaced the file.
                    if (!Home.sceneCache(cachePath, key, bg, plane, false)) {
                        plane.recycle();
                        plane = null;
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
                        photoCover(width, height, photo.getWidth(), photo.getHeight(), layout);
                        Canvas c = new Canvas(bg);
                        c.drawColor(0xff162244);
                        c.drawBitmap(photo, null, new RectF(layout[0], layout[1], layout[2], layout[3]),
                            new Paint(Paint.FILTER_BITMAP_FLAG));
                        theme = -1;
                        photo.recycle();
                    }
                }
                if (id != generation)
                    return;
                final boolean brightPhoto = ((palette < 0 && theme < 0) || ThemeChoice.optional(palette)) && lightPhoto(bg);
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
                final Rim readyRim = preloaded ? warm.rim : ok ? renderRim(rimSize, style) : null;
                // A single small wallpaper pyramid for the three Home overlays.
                // Never recompute it in response to a finger or a frame callback.
                int sw = (int) layout[9], sh = (int) layout[10];
                // Every wallpaper starts with an opaque fill. Skip destination
                // blending during every Home frame, including partial swipes.
                if (!preloaded && reuse == null && ok) bg.setHasAlpha(false);
                if (!host.powerBudget.direct) bg.prepareToDraw();
                if (lite) {
                    finishLite(bg, id, palette, style, frost, brightPhoto, layout);
                    return;
                }
                final Bitmap readyGlassPlane = ok ? compactGlass(fg, shared) : null;
                if (!ok && fg != null && !cached) fg.recycle();
                if (id == generation && ok && !cached && key != null && (palette < Artwork.STARTER || theme < 0))
                    Home.sceneCache(cachePath, key, bg, readyGlassPlane, true);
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
                    Bitmap small = Bitmap.createScaledBitmap(bg, (int) layout[19], (int) layout[20], true);
                    control = Bitmap.createScaledBitmap(small, sw, sh, true);
                }
                final Bitmap readyControl = control;
                // Keep a recipe until a visible App Library actually needs the
                // mixed surface. The source bitmaps are already owned by Home.
                int[] mix = LibraryGlass.material(style, night);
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
                        ZeroPage.prewarm(host);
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
    private HomeAccessibility access;
    private static native int accessibilityPlan(long ptr, int hosted, int[] out);
    int readTargets(int[] out) {
        return accessibilityPlan(host.ptr, hostedSlots(), out);
    }
    @Override public HomeAccessibility getAccessibilityNodeProvider() {
        if (access == null) access = new HomeAccessibility(this);
        return access;
    }
    @Override public boolean dispatchHoverEvent(MotionEvent e) {
        return getAccessibilityNodeProvider().explore(e) || super.dispatchHoverEvent(e);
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
        if (type == 0) sourceFolder = null;
        activate(action);
        if (access != null && (type == 2 || type == 3 || (type >= 5 && type <= 9)))
            access.changed(type == 8 || type == 9);
    }
    void activate(int action) {
        if (action >= 0 && action < host.items.size() && host.items.get(action).folder()) {
            int[] box = folderBox;
            box[0] = box[1] = 0;
            Home.launchPlan(bytes, commandCount, action, getWidth(), getHeight(), false, true, box);
            folderBounds.set(box[0], box[1], box[2], box[3]);
            sourceFolder = folderBounds.isEmpty() ? null : host.items.get(action);
        }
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
    private static final int BORDER = 9, INNER = 10, SEARCH_ALPHA = 12;
    // A single tiny, immutable texture for every frosted surface. No mesh,
    // backdrop capture, separate control blur or per-scroll sampling jobs.
    private void finishLite(Bitmap bg, int id, int palette, int[] style, boolean frost, boolean brightPhoto,
                            float[] layout) {
        Bitmap soft = null;
        if (frost && id == generation) {
            try {
                Bitmap scaled = Bitmap.createScaledBitmap(bg, (int) layout[26], (int) layout[27], true);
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
            iconRim = null;
            glass = null;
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

    // Pane modes: coating only, Aero, Fast, Frost, flat, launcher, clipped or plain lens.
    private static final int MASK_PATH = 128, BRUSH_SHIFT = 4, BRUSH_MASK = 7;
    private void pane(Canvas c, int row, float x, float y, float w, float h, int op) {
        plan.position(row + POSE);
        int i = (int) plan.get(), mode = (int) plan.get();
        Coating finish = paneFinish[i];
        float r = plan.get(row + DATA);
        if (mode != 0) originalPane(c, row, x, y, op, i, mode, r);
        if (finish != null) finish.draw(c, x, y, w, h, r);
    }
    private void originalPane(Canvas c, int row, float x, float y, int op, int i, int mode, float r) {
        int at = row + DATA;
        if (mode == 1) {
            android.graphics.drawable.GradientDrawable pane = aeroPanes[i];
            if (pane == null) {
                pane = new android.graphics.drawable.GradientDrawable();
                LiteFinish.coat(pane, !host.night, d);
                aeroPanes[i] = pane;
            }
            if (pane.getCornerRadius() != r) pane.setCornerRadius(r);
            pane.setBounds((int) plan.get(), (int) plan.get(), (int) plan.get(), (int) plan.get());
            pane.draw(c);
            return;
        }
        bounds.set(x, y, plan.get(), plan.get());
        if (mode == 3 && frostPaint.getShader() != null) c.drawRoundRect(bounds, r, r, frostPaint);
        if ((op & LENS) != 0) {
            plan.position(at + 1);
            crop.set((int) plan.get(), (int) plan.get(), (int) plan.get(), (int) plan.get());
            if (mode != 5) target.set(plan.get(), plan.get(), plan.get(), plan.get());
            paint.setColor((op & CLIP) != 0 ? 0xaaffffff : Color.WHITE);
            if ((op & MASK_PATH) != 0) {
                c.save();
                mask.rewind();
                mask.addRoundRect(bounds, r, r, Path.Direction.CW);
                c.clipPath(mask);
            }
            drawGlass(c, mode == 5 ? bounds : target, op, plan.get(row + 20));
            if ((op & MASK_PATH) != 0) c.restore();
            if (mode == 5) {
                paneRim[i].draw(c, bounds, r, d, homeColors[RIM_TINT]);
                return;
            }
        }
        paint.setColor(brushes[(op >> BRUSH_SHIFT) & BRUSH_MASK]);
        c.drawRoundRect(bounds, r, r, paint);
        if ((op & TINT) != 0) {
            paint.setColor(ink[ACCENT]);
            c.drawRoundRect(bounds, r, r, paint);
        }
        // Keep the full rim inside the pane, including on fractional densities.
        line.setColor(argb(row + 6));
        line.setStrokeWidth(plan.get(at + BORDER));
        if (mode >= 4) bounds.inset(plan.get(row + LABEL_X), plan.get(row + LABEL_X + 1));
        float inner = plan.get(at + INNER);
        c.drawRoundRect(bounds, inner, inner, line);
    }
    // Widget payload 10 selects calendar, digital, round, bare or 3/4 bitmap layers.
    private void clock(Canvas c, int row, int mode) {
        int at = row + DATA;
        float cx = plan.get(row + CX), cy = plan.get(row + CY);
        if (mode == -1 && timeText != null) {
            float w = plan.get(at + 19);
            // Width is stable while paging. Refit only on a new minute or resize.
            if (digitalWidth != w) {
                digitalWidth = w;
                digital.setTextSize(plan.get(at + 20));
                float width = digital.measureText(timeText);
                if (width > w * .9f) digital.setTextSize(digital.getTextSize() * w * .9f / width);
                digitalBaseline = (digital.ascent() + digital.descent()) * .5f;
            }
            digital.setColor(brushes[DIGITAL]);
            c.drawText(timeText, cx, cy - digitalBaseline, digital);
            return;
        }
        if (mode >= 3) {
            paint.setColor(Color.WHITE);
            for (int i = 0; i < mode; i++) {
                if (i != 1) target.set(plan.get(), plan.get(), plan.get(), plan.get());
                float angle = plan.get(META + 13 + i);
                c.save();
                c.rotate(angle, cx, cy);
                Bitmap layer = host.art.clockLayer(i, c);
                if (layer != null) c.drawBitmap(layer, null, target, paint);
                c.restore();
            }
            return;
        }
        int hands = (int) plan.get();
        float r = plan.get();
        paint.setColor(brushes[FACE]);
        c.drawCircle(cx, cy, r, paint);
        drawDial(c, cx, cy, r, -1, mode == 2);
        line.setColor(brushes[HOUR]);
        line.setStrokeWidth(plan.get(at + 21));
        for (int i = 0; i < hands; i++) {
            c.save();
            c.rotate(plan.get(META + 10 + i), cx, cy);
            if (i == 2) {
                line.setColor(brushes[SECOND]);
                line.setStrokeWidth(plan.get(at + 22));
            }
            c.drawLine(cx, plan.get(), cx, plan.get(), line);
            c.restore();
        }
    }
    // A transparent clock hand baked into an adaptive icon can't track local
    // time. Draw the dial in normalized coordinates and reuse the widget tick.
    private void iconPlate(Canvas c, float x, float y, float w) {
        Artwork.outline(mask, w);
        mask.offset(x, y);
        paint.setColor(Color.WHITE);
        c.drawPath(mask, paint);
    }
    // Both faces use the same measured font. The icon hands and caps share
    // the face transform, with only the numerals entering glyph space.
    private static native float[] dialPlan(float[] centers);
    private static final int MARKS = 240, DIGITS = MARKS + 3, ICON_FACE = DIGITS + 12 * 3,
        ICON_SECONDS = ICON_FACE + DIGITS + 4 * 3, HANDS = ICON_SECONDS + 60 * 4, CAP = HANDS + 8;
    private void drawDial(Canvas c, float cx, float cy, float scale, int tick, boolean bare) {
        boolean icon = tick >= 0;
        int base = icon ? ICON_FACE : 0;
        c.save();
        c.translate(cx, cy);
        c.scale(scale, scale);
        line.setColor(icon ? 0xff222225 : brushes[MARK]);
        line.setStrokeWidth(faces[base + MARKS]);
        c.drawLines(faces, base, 48, line);
        line.setColor(icon ? 0xff97979c : 0xffaaaaaa);
        line.setStrokeWidth(faces[base + MARKS + 1]);
        c.drawLines(faces, base + 48, 192, line);
        if (!bare) {
            if (icon) c.save();
            dialType.setColor(icon ? 0xff29292a : brushes[NUMBER]);
            float digitScale = faces[base + MARKS + 2];
            c.scale(digitScale, digitScale);
            int end = icon ? ICON_SECONDS : ICON_FACE;
            for (int at = base + DIGITS; at < end; at += 3)
                c.drawText(dates[(int)faces[at]], faces[at + 1], faces[at + 2], dialType);
            if (icon) c.restore();
        }
        if (icon) {
            line.setColor(0xff141415);
            for (int at = HANDS; at < CAP; at += 4) {
                c.save();
                c.rotate(dialData[at == HANDS ? 0 : 1 + tick]);
                line.setStrokeWidth(faces[at]);
                c.drawLine(0, 0, 0, faces[at+1], line);
                line.setStrokeWidth(faces[at+2]);
                c.drawLine(0, faces[at+1], 0, faces[at+3], line);
                c.restore();
            }
            paint.setColor(0xff141415);
            c.drawCircle(0, 0, faces[CAP], paint);
            if (!host.lite()) {
                line.setColor(0xffff9200);
                line.setStrokeWidth(faces[CAP+1]);
                int at = ICON_SECONDS + tick * 4;
                c.drawLine(faces[at], faces[at+1], faces[at+2], faces[at+3], line);
                paint.setColor(0xffff9200);
                c.drawCircle(0, 0, faces[CAP+2], paint);
            }
        }
        c.restore();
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
        if (label != null) {
            plan.position(row + LABEL_X);
            c.drawText(label, plan.get(), plan.get(), captions);
        }
    }
    private void measureDate(Paint type, String value, float size, int at) {
        type.setTextSize(size);
        type.getTextBounds(value, 0, value.length(), glyphBounds);
        dialData[at] = glyphBounds.exactCenterX();
        dialData[at+1] = glyphBounds.exactCenterY();
    }
    float folderUnit(float width) {
        return folderScale * width;
    }
    private static final int FOLDER_COLUMNS = 4, TILE = 12;
    private final float[] folderColumns = new float[3];
    private static final int OPACITY = 13, OPAQUE = 0x30ffff;
    // Return the live-tile flags while the item is in hand. The optional
    // native folder map can be absent on a low-memory layout.
    private int drawApp(Canvas c, int row, int op, boolean recording) {
        int slot = (int) plan.get(row + 23);
        if (slot < 0 || slot >= host.items.size()) return 0;
        Home.Item it = host.items.get(slot);
        int at = row + DATA;
        plan.position(at);
        float x = plan.get(), y = plan.get(), w = plan.get();
        int opacity = (int) plan.get(at + OPACITY);
        boolean clock = false;
        if (it.folder()) {
            float radius = plan.get();
            GlassPane folder = folderGlass.get(slot);
            if (folder == null && (op & FOLDER_GLASS) != 0) {
                plan.position(row + 24);
                folder = GlassPane.folder(this, (int) plan.get(), (int) plan.get(), (int) plan.get());
                folderGlass.put(slot, folder);
            }
            if (folder != null) {
                c.save();
                c.translate(x, y);
                float k = w / folder.getBounds().width();
                c.scale(k, k);
                folder.draw(c);
                c.restore();
            } else if (brushes[FOLDER_BASE] != 0) {
                paint.setColor(brushes[FOLDER_BASE]);
                c.drawRoundRect(x, y, plan.get(row + 27), plan.get(row + 28), radius, radius, paint);
            }
            if (folderFinish != null) folderFinish.draw(c,x,y,w,w,radius);
            float size = plan.get(at + TILE);
            int count = Math.min(9, it.members.size());
            // Native lays out three columns followed by three rows. Read
            // each coordinate just once, including on retained-page misses.
            plan.position(at + FOLDER_COLUMNS);
            for (int col = 0; col < 3; col++) folderColumns[col] = plan.get();
            for (int k = 0; k < count;) {
                float top = plan.get();
                for (int col = 0; col < 3 && k < count; col++)
                    clock |= tile(c, it.members.get(k++), folderColumns[col], top, size, opacity, second);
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
    private int glassWidth, glassHeight, glassOffset;
    private static final int WALL = 262144, LOWER = 524288;
    private void drawGlass(Canvas c, RectF dest, int layers, float top) {
        c.drawBitmap((layers & WALL) == 0 ? glass : wallpaper, crop, dest, paint);
        if ((layers & LOWER) == 0) return;
        lower.set(dest.left, top, dest.right, dest.bottom);
        crop.set(crop.left, 0, crop.right, crop.bottom - glassOffset);
        c.drawBitmap(glass, crop, lower, paint);
    }

    private static native int replayPlan(ByteBuffer frame, int count, int width, int height,
        int backdropWidth, int backdropHeight, boolean glass,
        int items, int hosted, int second, int minute);

    // Reuse the last frame, including its plate and clock geometry. Replay
    // replaces the draw links only after the frame has been presented.
    Bitmap folderScene() {
        if (wallpaper == null || host.panels.overlayVisible()) return null;
        if (replayPlan(frame, commandCount, getWidth(), getHeight(), backdropWidth, backdropHeight,
                glass != null, host.items.size(), hostedSlots(), second, minute) == 0) return null;
        Bitmap image = Bitmap.createBitmap(backdropWidth, backdropHeight, Bitmap.Config.ARGB_8888);
        Canvas c = new Canvas(image);
        plan.position(META + 20);
        c.scale(plan.get(), plan.get());
        paint.setColor(Color.WHITE);
        boolean lens = plan.get() != 0;
        bounds.set(plan.get(), plan.get(), plan.get(), plan.get());
        if (!lens) c.drawBitmap(wallpaper, null, bounds, paint);
        else {
            crop.set(0, 0, wallpaper.getWidth(), wallpaper.getHeight());
            drawGlass(c, bounds, (int) plan.get(), plan.get());
        }
        for (int row = (int) plan.get(META + 19); row >= 0; row = (int) plan.get(row + 1)) {
            if (((int) plan.get(row) & KIND) == 1) {
                float dx = plan.get(row + 29);
                if (dx != 0) {
                    c.save();
                    c.translate(dx, 0);
                }
                drawApp(c, row, 0, false);
                if (dx != 0) c.restore();
            } else widget(c, row);
        }
        return image;
    }
    private void widget(Canvas c, int row) {
        int at = row + DATA;
        plan.position(at);
        float x = plan.get(), y = plan.get(), w = plan.get(), h = plan.get();
        float right = plan.get(), bottom = plan.get(), radius = plan.get(), border = plan.get();
        int slot = (int) plan.get(), base = brushes[PLATE + slot];
        Coating plate = widgetFinish[slot];
        if (base != 0) {
            paint.setColor(base == -1 ? argb(at + 9) : base);
            c.drawRoundRect(x, y, right, bottom, radius, radius, paint);
            if (border > 0) {
                line.setColor(0x50ffffff);
                line.setStrokeWidth(border);
                c.drawRoundRect(x, y, right, bottom, radius, radius, line);
            }
        }
        if (plate != null) plate.draw(c, x, y, w, h, radius);
        plan.position(at + 10);
        int mode = (int) plan.get();
        if (mode != 0) clock(c, row, mode);
        else {
            // A hosted view can detach between presentation and folder replay.
            ensureMonth();
            paint.setColor(Color.WHITE);
            target.set(plan.get(), plan.get(), plan.get(), plan.get());
            drawMonth(c);
        }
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
            iconPlate(c, x, y, w);
            drawDial(c, x + w / 2, y + w / 2, w, tick, false);
        } else if (host.themed && it.live && it.style.equals("calendar_icon")) {
            iconPlate(c, x, y, w);
            c.save();
            c.translate(x, y);
            c.scale(w / 256, w / 256);
            c.drawText(weekday, dialData[DATE_ORIGIN], dialData[DATE_ORIGIN+1], weekType);
            c.drawText(todayText, dialData[DATE_ORIGIN+2], dialData[DATE_ORIGIN+3], dateType);
            c.restore();
        } else if (it.image != null) {
            if (opacity != OPAQUE) iconPaint.setAlpha(opacity & 255);
            c.drawBitmap(it.image, null, bounds, iconPaint);
            if (opacity != OPAQUE) iconPaint.setAlpha(255);
        } else {
            paint.setColor(0x00ffffff | (opacity >>> 16) << 24);
            c.drawRoundRect(bounds, w * .235f, w * .235f, paint);
        }
        if (iconRim != null && (!it.ownShape || (it.live && (clock || it.style.equals("calendar_icon"))))) {
            paint.setColor(0x00ffffff | (opacity << 16));
            c.drawBitmap(iconRim.image, null, bounds, paint);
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
    private static final int HAPTIC = 1, CLOCK_TICK = 2, INVALIDATE_SLOTS = 4;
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
        host.slots.begin();
        long editTime = host.panels.editElapsed();
        boolean cachePages = Build.VERSION.SDK_INT >= 29 && c.isHardwareAccelerated();
        if (cachePages) {
            if (retained == null) planBytes.putInt(PAGE_TAGS, -1);
            else retained.validate();
        }
        // emit() reserves the final row of each stream for metadata.
        planBytes.putInt(META * Float.BYTES, canvasInputs());
        int result = framePlan(host.ptr, vsyncNs, frame, getWidth(), getHeight(),
            glassWidth, glassHeight, d, captionBaseline, folderScale, searchWidth, searchBaseline, material[3],
            EditMotion.seed(), editTime, cachePages, material[0] == GlassOptions.LAUNCHER,
            shade, editTime >= 0 && hasWindowFocus(), second, minute);
        if (result == Integer.MIN_VALUE) throw new IllegalStateException("Invalid Canvas batch");
        commandCount = Math.abs(result);
        repeatUntilNs = result < 0 && vsyncNs > 0 ? vsyncNs + (long) plan.get(META + 2) * 1000L : 0;
        vsyncNs = 0;
        nextFrame((int) plan.get(META + 1));
        int signals = (int) plan.get(META + 3);
        boolean clockVisible = (signals & CLOCK_TICK) != 0;
        if ((signals & HAPTIC) != 0) performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
        if (!host.panels.overlayVisible()) {
            Bitmap sky = previewSky();
            if (deviceWallpaper != null) {
                deviceWallpaper.pan(plan.get(META + 17), plan.get(META + 18));
            } else if (sky != null) {
                plan.position(META + 6);
                bounds.set(plan.get(), plan.get(), plan.get(), plan.get());
                paint.setColor(Color.WHITE);
                c.drawBitmap(sky, null, bounds, paint);
            } else
                c.drawColor(brushes[BACKGROUND]);
            if (brushes[WASH] != 0) c.drawColor(brushes[WASH]);
        }
        if ((signals & INVALIDATE_SLOTS) != 0) host.slots.invalidate();
        shade = 0;
        int layer = 0;
        for (int row = (int) plan.get(META); row >= 0; row = (int) plan.get(row + 1)) {
            int at = row + DATA, op = (int) plan.get(row), kind = op & KIND;
            boolean moving = (op & MOVE) != 0;
            if (moving) EditMotion.begin(c, plan, row + POSE);
            switch (kind) {
                case 9:
                    c.restoreToCount(layer);
                    layer = 0;
                    continue;
                case 10:
                    if (retained == null) retained = new Pages();
                    clockVisible |= retained.draw(c, at);
                    continue;
                case 1: {
                    boolean focus = (op & FOCUS) != 0;
                    if (focus) {
                        plan.position(META + 19);
                        spotlight.rewind();
                        spotlight.addRoundRect(plan.get(), plan.get(), plan.get(), plan.get(),
                            plan.get(), plan.get(), Path.Direction.CW);
                        float zoom = plan.get();
                        shade = argb(META + 28);
                        c.save();
                        c.scale(zoom, zoom, plan.get(), plan.get());
                    }
                    int flags = drawApp(c, row, op, false);
                    clockVisible |= (flags & TICK) != 0;
                    if (focus) c.restore();
                    if ((flags & BADGE) != 0) {
                        int j = row / 4;
                        plan.position(row + 29);
                        badge(c, list.get(j + 2), list.get(j + 3), plan.get(row + 19), plan.get(row + 20),
                            plan.get(), plan.get(), (int) plan.get());
                    }
                    break;
                }
                case 8: case 11: case 12: case 13: {
                    int opacity = (int) plan.get(at);
                    layer = opacity < 0 ? c.save() : c.saveLayerAlpha(0, 0, getWidth(), getHeight(), opacity);
                    if (kind == 8) continue;
                    plan.position(at + 2);
                    float x = plan.get(), y = plan.get(), amount = plan.get();
                    if (kind == 11) c.rotate(amount, x, y);
                    else if (kind == 12) {
                        camera.save();
                        camera.setLocation(0, 0, plan.get());
                        camera.rotateY(amount);
                        camera.getMatrix(flip);
                        camera.restore();
                        flip.preTranslate(plan.get(), plan.get());
                        flip.postTranslate(x, y);
                        c.concat(flip);
                    } else c.scale(amount, amount, x, y);
                    continue;
                }
                case 3:
                case 4:
                    int slot = kind - 3;
                    if ((op & HOSTED) != 0) {
                        int j = row / 4;
                        host.slots.place(slot, list.get(j + 2), list.get(j + 3), plan, at, row + POSE);
                    } else {
                        widget(c, row);
                        if ((op & BADGE) != 0)
                            removeBadge(c, plan.get(at), plan.get(at + 1), iconSize, editTime);
                    }
                    // The resize handle occupies the label baseline. The editor
                    // shows the selected widget name alongside its dimensions.
                    if ((op & TITLE) != 0) {
                        captions.setColor(brushes[WIDGET_TITLE]);
                        caption(c,widgetTitles[slot],row);
                        captions.setColor(captionInk);
                    }
                    break;
                case 2:
                case 5:
                    list.position(row / 4 + 2);
                    pane(c, row, list.get(), list.get(), list.get(), list.get(), op);
                    if ((op & FIND) != 0) {
                        line.setColor(searchInk);
                        plan.position(at + SEARCH_ALPHA);
                        int alpha = (int) plan.get();
                        line.setAlpha(alpha);
                        searchType.setAlpha(alpha);
                        line.setStrokeWidth(plan.get());
                        c.drawCircle(plan.get(), plan.get(), plan.get(), line);
                        c.drawLine(plan.get(), plan.get(), plan.get(), plan.get(), line);
                        c.drawText(searchLabel, plan.get(), plan.get(), searchType);
                    }
                    break;
                case 6:
                    paint.setColor(dotInk);
                    plan.position(row + CY);
                    paint.setAlpha((int) plan.get());
                    c.drawCircle(plan.get(), plan.get(), plan.get(), paint);
                    break;
                case 7:
                    line.setColor(argb(at + 6));
                    plan.position(row + LABEL_X);
                    line.setStrokeWidth(plan.get());
                    float radius = plan.get();
                    c.drawRoundRect(plan.get(), plan.get(), plan.get(), plan.get(), radius, radius, line);
                    break;
            }
            if (moving)
                c.restore();
        }
        if (tray[8]>0) host.slots.todayFrame(plan.get(META+5));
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
        if (deviceWallpaper != null) {
            deviceWallpaper.stop();
            deviceWallpaper = null;
        }
        nextFrame(-1);
        vsyncNs = 0;
        updateClock(false);
        releasePages();
        cancelHold();
        releaseTracker();
        super.onDetachedFromWindow();
    }
}
