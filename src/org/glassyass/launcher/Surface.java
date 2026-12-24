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
    final Home host;
    final float d;
    int top, bottom, left, right, dockCount = 4, gridColumns = 4;
    int[] screenProfile;
    final ByteBuffer bytes = ByteBuffer.allocateDirect(192 * 32).order(ByteOrder.nativeOrder());
    final FloatBuffer list = bytes.asFloatBuffer();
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
    float captionBaseline, searchWidth, searchBaseline, searchIcon, searchGap;
    final PointF dateOrigin = new PointF(), weekdayOrigin = new PointF();
    final Paint monthType = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.SUBPIXEL_TEXT_FLAG);
    final Paint weekType = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.SUBPIXEL_TEXT_FLAG);
    final Paint dateType = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.SUBPIXEL_TEXT_FLAG);
    int[] material;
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
            postDelayed(secondTick, 1000 - System.currentTimeMillis() % 1000);
        else
            removeCallbacks(secondTick);
    }
    int iconSize, cellWidth, cellHeight;
    final int[] libraryGrid = new int[6];
    private Pages retained;
    private final android.util.SparseArray<GlassPane> folderGlass = new android.util.SparseArray<>();
    private final RectF folderBounds = new RectF();
    private Home.Item sourceFolder;
    int commandCount;
    private int removeTarget = -1;
    private Home.Item pressedItem;
    // Match the on-screen command so the badge moves with its page.
    private int removeAt(float x, float y) {
        return host.panels.editing() ? Home.badgeAt(host.ptr, bytes, commandCount, x, y) : -1;
    }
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
        final float[] lastSecond = new float[3];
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
                    for (int i = 0; i < count; i++) {
                        int j = (start + i) * 8, slot = (int) list.get(j + 1);
                        Home.Item item = host.items.get(slot);
                        if (host.themed && liveClock(item))
                            clocks[k] = true;
                        drawApp(record, slot, Math.round(list.get(j + 2) - offset), list.get(j + 3),
                            list.get(j + 4), 1, false);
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
    private boolean liveClock(Home.Item item) {
        if (item.folder()) {
            for (int i = 0; i < Math.min(9, item.members.size()); i++)
                if (liveClock(item.members.get(i)))
                    return true;
            return false;
        }
        return item.live && item.style.equals("ic_clock_adaptive");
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
    float hour, minute, second;
    Bitmap wallpaper, glass, softened, controlBlur, libraryBackdrop;
    int libraryAlpha;
    private Bitmap iconRim;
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
    private int[] sceneKey(int palette, int[] profile, int[] style) {
        long apk = new File(host.getApplicationInfo().sourceDir).lastModified();
        if (apk == 0)
            return null;
        int[] key = Arrays.copyOf(profile, profile.length + style.length + 7);
        System.arraycopy(style, 0, key, profile.length, style.length);
        int at = profile.length + style.length;
        key[at++] = 1; // renderer revision
        key[at++] = palette;
        key[at++] = Float.floatToIntBits(d);
        key[at++] = host.art.local ? 1 : 0;
        key[at++] = (int) apk;
        key[at++] = (int) (apk >>> 32);
        key[at] = Build.FINGERPRINT.hashCode();
        return key;
    }
    int pointer = -1;
    float downX, downY;
    private VelocityTracker velocity;
    private final int maxVelocity, pagingSlop, touchSlop;
    private void releaseTracker() {
        if (velocity != null) {
            velocity.recycle();
            velocity = null;
        }
    }
    final Runnable hold = () -> {
        if (pointer >= 0)
            event(4, downX, downY, SystemClock.uptimeMillis());
    };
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
        setFocusable(true);
        setClickable(true);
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
    private final Bitmap monthImage = Bitmap.createBitmap(512, 512, Bitmap.Config.ARGB_8888);
    private final Canvas monthCanvas = new Canvas(monthImage);
    private final Rect glyphBounds = new Rect();
    private int calendarStamp = -1;
    void syncTime() {
        Calendar c = Calendar.getInstance();
        minute = c.get(Calendar.MINUTE);
        hour = c.get(Calendar.HOUR) + minute / 60;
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
        fit(weekType, weekday, 38, 208, weekdayOrigin);
        fit(dateType, days[today], 166, 222, dateOrigin);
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
            t = in.getStableInsetTop();
            b = in.getStableInsetBottom();
            l = in.getStableInsetLeft();
            r = in.getStableInsetRight();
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
        int w = getWidth(), h = getHeight(), t = top, b = bottom;
        if (w <= left + right || h <= t + b || host.ptr == 0)
            return;
        host.dismissShortcuts();
        removeCallbacks(hold);
        pointer = -1;
        releaseTracker();
        releasePages();
        folderGlass.clear();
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
        searchIcon = host.dp(10);
        searchGap = host.dp(2);
        searchWidth = searchType.measureText("Search") + searchIcon + searchGap;
        int pillWidth = (int) Math.ceil(searchWidth) + host.dp(6) * 2;
        // Input fields followed by five outputs from the C layout engine.
        int[] profile = {w, h, t, b, left, right, cols, pillWidth,
            config.smallestScreenWidthDp >= 720 ? 2 : tablet ? 1 : 0, unfolded ? 1 : 0,
            getLayoutDirection() == LAYOUT_DIRECTION_RTL ? 1 : 0,
            !host.labels                                  ? -1
                : host.prefs.getBoolean("flexible", true) ? 0
                                                          : 1,
            percent, widgets, 0, 0, 0, 0, 0, host.prefs.getInt("transition", 1), pagingSlop, 0, 0, 0,
            0, 0, 0, 0, host.prefs.getInt("gridRows", 0), host.prefs.getInt("gridOffset", 0)};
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
        if (host.labels) {
            int size = profile[14], pitch = profile[18];
            captions.setTextSize(size);
            captions.setLetterSpacing(size < 10 * d ? .018f : .011f);
            opticalWeight(captions, size < 10 * d ? .018f : .012f);
            captions.getTextBounds("H", 0, 1, glyphBounds);
            captionBaseline = Math.round(size * .37f) - glyphBounds.top;
            float width = Math.max(1, pitch - 2 * host.dp(4));
            if (host.themed)
                width = Math.min(width, Math.max(1, profile[15] + host.dp(2)));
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
            int widgetWidth = 2 * pitch - 2 * ((pitch - profile[15]) / 2);
            for (int i = 0; i < 2; i++) widgetTitles[i] = fitCaption(host.slots.label(i), widgetWidth);
        }
        invalidate();
        if (!refresh && (wallpaper != null || baking))
            return;
        baking = true;
        int id = ++generation;
        float k = (float) Math.min(1, Math.sqrt(1250000.0 / w / h));
        int width = Math.max(1, Math.round(w * k)), height = Math.max(1, Math.round(h * k));
        final Bitmap reuse = wallpaper != null && wallpaperType == palette && palette >= 0
                && wallpaper.getWidth() == width && wallpaper.getHeight() == height
            ? wallpaper
            : null;
        // Only cold starts read or populate the disk cache. Interactive
        // adjustments and layout changes always stay in memory.
        final boolean cold = wallpaper == null && palette >= 0 && style[0] > 0 && style[1] > 0;
        host.optics.execute(() -> {
            android.os.Process.setThreadPriority(android.os.Process.THREAD_PRIORITY_BACKGROUND);
            if (id != generation)
                return;
            try {
                Bitmap bg =
                    reuse != null ? reuse : Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
                Bitmap fg = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
                // Opaque calendar and clock faces have their own surfaces.
                int[] opticalProfile = profile.clone();
                opticalProfile[13] = 0;
                if (style[0] == GlassOptions.LAUNCHER && style[2] > 0)
                    style[2] = Math.max(1, Math.round(25 * k));
                // Keep the directory locks for icons and glass independent.
                File base = cold ? host.getCacheDir() : null;
                File dir = base != null ? new File(base, "scene") : null;
                int[] key = dir != null && (dir.isDirectory() || dir.mkdir())
                    ? sceneKey(palette, opticalProfile, style) : null;
                boolean cached = key != null && Home.sceneCache(dir.getPath(), key, bg, fg, false);
                int theme = palette;
                if (!cached && reuse == null && (theme < 0 || theme >= Artwork.STARTER)) {
                    boolean personal = theme < 0;
                    Bitmap photo = personal
                        ? BitmapFactory.decodeFile(new File(host.getFilesDir(), "wallpaper").getPath())
                        : host.art.starter(theme, false);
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
                        if (personal)
                            c.drawColor(0x24000000);
                        theme = -1;
                        photo.recycle();
                    }
                }
                if (id != generation)
                    return;
                boolean ok = cached || Home.bake(bg, fg, d, opticalProfile, reuse == null ? theme : -1, style);
                if (id == generation && ok && !cached && key != null && (palette < Artwork.STARTER || theme < 0))
                    Home.sceneCache(dir.getPath(), key, bg, fg, true);
                host.loaded(cached ? "scene-hit" : "scene-rendered", host.launchNs);
                if (id != generation)
                    return;
                Bitmap rim = null;
                if (ok && rimSize > 0) {
                    Bitmap layer = Bitmap.createBitmap(rimSize, rimSize, Bitmap.Config.ARGB_8888);
                    if (Home.iconRim(layer, d, style)) {
                        layer.prepareToDraw();
                        rim = layer;
                    }
                }
                final Bitmap readyRim = rim;
                // A single small wallpaper pyramid for the three Home overlays.
                // Never recompute it in response to a finger or a frame callback.
                int sw = Math.max(1, w / Math.max(1, host.dp(14)));
                int sh = Math.max(1, h / Math.max(1, host.dp(14)));
                Bitmap small = Bitmap.createScaledBitmap(bg, sw * 4, sh * 4, true);
                Bitmap soft = Bitmap.createScaledBitmap(small, sw, sh, true);
                Bitmap controls = Bitmap.createScaledBitmap(
                    bg, Math.max(1, Math.round(w * .2f)), Math.max(1, Math.round(h * .2f)), false);
                if (controls == bg || !controls.isMutable())
                    controls = controls.copy(Bitmap.Config.ARGB_8888, true);
                Bitmap control = Home.blurPanel(controls) ? controls : soft;
                // Blend the two fixed scales once. The library then draws
                // each moving pane with one texture and no path mask.
                Bitmap shelf = bg;
                int[] mix = LibraryGlass.material(style, LibraryGlass.fill(night));
                if (ok && style[0] != GlassOptions.LAUNCHER) {
                    float factor = Math.min(1f, (float) Math.sqrt(480000.0 / width / height));
                    try {
                        Bitmap layer = Bitmap.createBitmap(Math.max(1, Math.round(width * factor)),
                            Math.max(1, Math.round(height * factor)), Bitmap.Config.ARGB_8888);
                        Canvas canvas = new Canvas(layer);
                        Paint sample = new Paint(Paint.FILTER_BITMAP_FLAG);
                        Rect dest = new Rect(0, 0, layer.getWidth(), layer.getHeight());
                        canvas.drawBitmap(bg, null, dest, sample);
                        if (mix[0] > 0) {
                            sample.setAlpha(mix[0]);
                            canvas.drawBitmap(control, null, dest, sample);
                        }
                        canvas.drawColor(mix[1]);
                        layer.prepareToDraw();
                        shelf = layer;
                    } catch (OutOfMemoryError ignored) {
                        // Keep the original texture on low-memory devices.
                    }
                }
                Bitmap shelfTexture = shelf;
                control.prepareToDraw();
                soft.prepareToDraw();
                bg.prepareToDraw();
                if (ok)
                    fg.prepareToDraw();
                host.loaded("glass-ready", host.launchNs);
                readyGlass.set(() -> {
                    if (host.ptr != 0 && generation == id) {
                        folderGlass.clear();
                        releasePages();
                        baking = false;
                        host.loaded("background", host.launchNs);
                        wallpaper = bg;
                        libraryAlpha = mix[2];
                        libraryBackdrop = shelfTexture;
                        softened = control;
                        host.panels.backgroundChanged();
                        controlBlur = control;
                        wallpaperType = palette;
                        iconRim = readyRim;
                        glass = ok ? fg : null;
                        material = style;
                        invalidate();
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
        int action = Home.touch(host.ptr, type, x, y, time, speed, pair);
        if (type == 2 && action == -7 && host.panels.editing() && pair[0] >= 0
            && pair[0] < host.items.size() && host.items.get(pair[0]).folder())
            action = pair[0];
        if (action >= 0 && action < host.items.size() && host.items.get(action).folder()) {
            int[] box = new int[6];
            Home.launchPlan(bytes, commandCount, action, getWidth(), getHeight(), false, true, box);
            folderBounds.set(box[0], box[1], box[2], box[3]);
            sourceFolder = folderBounds.isEmpty() ? null : host.items.get(action);
        } else if (type == 0)
            sourceFolder = null;
        if (action != -1)
            host.action(action, pair);
        invalidate();
    }
    void cancel() {
        removeTarget = -1;
        pressedItem = null;
        releaseTracker();
        removeCallbacks(hold);
        pointer = -1;
        event(3, 0, 0, 0);
    }
    @Override
    public boolean onTouchEvent(MotionEvent e) {
        int action = e.getActionMasked();
        if (action == MotionEvent.ACTION_DOWN) {
            releaseTracker();
            velocity = VelocityTracker.obtain();
            velocity.addMovement(e);
            locateSlot = -1;
            pointer = e.getPointerId(0);
            downX = e.getX();
            downY = e.getY();
            removeTarget = removeAt(downX, downY);
            pressedItem = removeTarget >= 0 ? host.items.get(removeTarget) : null;
            event(0, downX, downY, e.getEventTime());
            if (removeTarget != -1)
                return true;
            int margin = host.dp(8);
            if (pair[0] >= 0
                && (pair[0] > 0
                    || (downX >= left + margin && downX < getWidth() - right - margin && downY >= top + margin
                        && downY < getHeight() - bottom - margin)))
                postDelayed(hold, pair[0] > 0 ? pair[0] : ViewConfiguration.getLongPressTimeout());
        } else if (action == MotionEvent.ACTION_CANCEL) {
            host.dismissShortcuts();
            cancel();
        } else if (action == MotionEvent.ACTION_POINTER_DOWN) {
            removeCallbacks(hold);
            if (removeTarget != -1 || host.shortcuts != null || host.panels.editing()) {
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
                downX = e.getX(other);
                downY = e.getY(other);
                event(10, downX, downY, e.getEventTime());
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
                if (Math.abs(x - downX) > touchSlop || Math.abs(y - downY) > touchSlop)
                    removeCallbacks(hold);
                event(1, x, y, e.getEventTime());
            } else if (action == MotionEvent.ACTION_UP) {
                removeCallbacks(hold);
                int release = 0;
                if (velocity != null) {
                    velocity.computeCurrentVelocity(1000, maxVelocity);
                    release = (int) velocity.getXVelocity(pointer);
                    releaseTracker();
                }
                pointer = -1;
                int target = removeTarget;
                Home.Item item = pressedItem;
                removeTarget = -1;
                pressedItem = null;
                if (target != -1 && Math.abs(x - downX) <= touchSlop && Math.abs(y - downY) <= touchSlop) {
                    boolean inside = target == removeAt(x, y);
                    event(3, x, y, e.getEventTime());
                    if (inside && target < -1)
                        host.slots.confirmRemoval(-2 - target);
                    else if (inside && target >= 0 && host.items.get(target) == item)
                        host.catalog.removeFromHome(item);
                } else
                    event(2, x, y, e.getEventTime(), release);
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
    private void pane(Canvas c, float x, float y, float w, float h, float r, float base, int tint) {
        r = Math.min(Math.min(w, h) * .5f, r * (.30f + .014f * material[3]));
        bounds.set(x, y, x + w, y + h);
        if (glass != null && material[0] == GlassOptions.LAUNCHER) {
            float sx = (float) glass.getWidth() / getWidth(), sy = (float) glass.getHeight() / getHeight();
            crop.set(Math.round(x * sx), Math.round(y * sy), Math.round((x + w) * sx), Math.round((y + h) * sy));
            paint.setColor(Color.WHITE);
            c.save();
            mask.rewind();
            mask.addRoundRect(bounds, r, r, Path.Direction.CW);
            c.clipPath(mask);
            c.drawBitmap(glass, crop, bounds, paint);
            c.restore();
            LauncherRim rim = h < 35 * d ? searchRim : dockRim;
            rim.draw(c, bounds, r, d, LauncherRim.wallpaper(host));
            return;
        }
        if (glass != null) {
            float sx = (float) glass.getWidth() / getWidth(), sy = (float) glass.getHeight() / getHeight();
            boolean widget = Math.abs(base - x) > 1;
            float inset = widget ? 0 : Math.min(5 * d, Math.min(y, getHeight() - y - h));
            crop.set(Math.round((base - inset) * sx), Math.round((y - inset) * sy),
                Math.round((base + w + inset) * sx), Math.round((y + h + inset) * sy));
            target.set(x - inset, y - inset, x + w + inset, y + h + inset);
            if (widget) {
                c.save();
                mask.rewind();
                mask.addRoundRect(bounds, r, r, Path.Direction.CW);
                c.clipPath(mask);
            }
            paint.setColor(Color.WHITE);
            c.drawBitmap(glass, crop, target, paint);
            if (widget)
                c.restore();
        }
        boolean flat = glass == null || (material[18] != 0 && h < 35 * d);
        int opacity = (tint >>> 24) * material[13] / 45;
        paint.setColor(flat ? 0xec22232b : ((tint & 0xffffff) | (Math.min(245, opacity) << 24)));
        c.drawRoundRect(bounds, r, r, paint);
        if (!flat && material[17] != 0) {
            int color = host.palette == 1 ? 0xff9652
                : host.palette == 2       ? 0x68deac
                : host.palette == 3       ? 0xe599ff
                                          : 0x84acff;
            paint.setColor((material[17] << 24) | color);
            c.drawRoundRect(bounds, r, r, paint);
        }
        // Keep the full rim inside the pane, including on fractional densities.
        float border = Math.max(1, host.dp(1));
        line.setColor(flat ? 0x1fffffff : 0x40ffffff);
        line.setStrokeWidth(border);
        bounds.inset(border * .5f, border * .5f);
        c.drawRoundRect(bounds, Math.max(0, r - border * .5f), Math.max(0, r - border * .5f), line);
    }
    private void dialDigit(Canvas c, int number, float x, float y, float size) {
        c.save();
        c.translate(x, y);
        c.scale(size / 64f, size / 64f);
        c.drawText(days[number], digitLeft[number], digitBaseline[number], dialType);
        c.restore();
    }
    private void clock(Canvas c, float x, float y, float w, float h) {
        float a = Math.min(w, h), cx = x + w * .5f, cy = y + h * .5f, r = a * .45f;
        if (host.art.local) {
            paint.setColor(Color.WHITE);
            for (int i = 0; i < 4; i++) {
                float inset = i == 2 ? host.dp(3) : i == 3 ? host.dp(5) : 0;
                float angle = i == 1 ? (hour + second / 3600) * 30
                    : i == 2         ? minute * 6 + second * .1f
                    : i == 3         ? second * 6
                                     : 0;
                target.set(x + inset, y + inset, x + w - inset, y + h - inset);
                c.save();
                c.rotate(angle, cx, cy);
                c.drawBitmap(host.art.face[i], null, target, paint);
                c.restore();
            }
            return;
        }
        paint.setColor(Color.WHITE);
        c.drawCircle(cx, cy, r, paint);
        drawDial(c, roundDial, cx, cy, r, false);
        line.setColor(0xff161619);
        line.setStrokeWidth(.05f * r);
        c.save();
        c.rotate(hour * 30, cx, cy);
        c.drawLine(cx, cy, cx, cy - r * .5f, line);
        c.restore();
        c.save();
        c.rotate(minute * 6, cx, cy);
        c.drawLine(cx, cy, cx, cy - r * .87f, line);
        c.restore();
        c.save();
        c.rotate(second * 6, cx, cy);
        line.setColor(0xffff9600);
        line.setStrokeWidth(.017f * r);
        c.drawLine(cx, cy + .12f * r, cx, cy - .95f * r, line);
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
    private static final float[] roundDial = Home.dial(false), iconDial = Home.dial(true);
    private void drawDial(Canvas c, float[] marks, float cx, float cy, float scale, boolean icon) {
        c.save();
        c.translate(cx, cy);
        c.scale(scale, scale);
        line.setColor(icon ? 0xff222225 : 0xff111111);
        line.setStrokeWidth(icon ? .013f : .018f);
        c.drawLines(marks, 0, 48, line);
        line.setColor(icon ? 0xff97979c : 0xffaaaaaa);
        line.setStrokeWidth(icon ? .008f : .018f);
        c.drawLines(marks, 48, 192, line);
        c.restore();
        dialType.setColor(icon ? 0xff29292a : Color.BLACK);
        int step = icon ? 3 : 1;
        for (int i = step; i <= 12; i += step) {
            int index = 240 + (i - 1) * 2;
            dialDigit(c, i, cx + marks[index] * scale, cy + marks[index + 1] * scale,
                (icon ? .139f : .22f) * scale);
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
    private void clockIcon(Canvas c, float x, float y, float w) {
        iconPlate(c, x, y, w);
        drawDial(c, iconDial, x + w / 2, y + w / 2, w, true);
        c.save();
        c.translate(x + w / 2, y + w / 2);
        c.scale(w, w);
        line.setColor(0xff141415);
        hand(c, 30 * hour, .244f);
        hand(c, 6 * minute + .1f * second, .344f);
        paint.setColor(0xff141415);
        c.drawCircle(0, 0, .0275f, paint);
        line.setColor(0xffff9200);
        line.setStrokeWidth(.011f);
        c.rotate(6 * second);
        c.drawLine(0, .066f, 0, -.388f, line);
        paint.setColor(0xffff9200);
        c.drawCircle(0, 0, .0165f, paint);
        c.restore();
    }
    // The 512px template is cached until the date changes. Use the center of
    // the ink so "1" and "31" sit on the same column axis inside today's disc.
    private void monthCell(String text, float x, float y, int color) {
        monthType.setColor(color);
        monthType.getTextBounds(text, 0, text.length(), glyphBounds);
        monthCanvas.drawText(text, x - glyphBounds.exactCenterX(), y - glyphBounds.exactCenterY(), monthType);
    }
    private void buildMonth() {
        monthImage.eraseColor(Color.TRANSPARENT);
        final int accent = 0xffff4539, weekend = 0xffabaeb6;
        monthType.setTypeface(host.art.bold);
        monthType.setStyle(Paint.Style.FILL);
        monthType.setTextSize(36);
        monthType.setLetterSpacing(0);
        float width = monthType.measureText(month);
        if (width > 402)
            monthType.setTextSize(36 * 402 / width);
        monthType.getTextBounds(month, 0, month.length(), glyphBounds);
        float header = 57 - glyphBounds.top;
        monthType.setColor(accent);
        monthCanvas.drawText(month, 55 - glyphBounds.left, header, monthType);
        monthType.setLetterSpacing(0);
        monthType.setTextSize(32);
        monthType.getTextBounds("M", 0, 1, glyphBounds);
        float[] centers = Home.monthLayout(offset, monthDays, header, glyphBounds.width(), glyphBounds.height());
        if (centers == null)
            return;
        monthType.setTextSize(31);
        for (int i = 0; i < 7; i++)
            monthCell(week[i], centers[2*i], centers[2*i + 1], i >= 5 ? weekend : Color.WHITE);
        monthType.setTextSize(34);
        monthType.setLetterSpacing(-.014f);
        paint.setColor(accent);
        for (int i = 1; i <= monthDays; i++) {
            int at = i + offset - 1;
            int index = (i + 6) * 2;
            float xx = centers[index], yy = centers[index + 1];
            if (i == today) {
                monthCanvas.drawCircle(xx, yy, centers[centers.length - 1], paint);
                monthType.setTypeface(host.art.bold);
                monthType.setStyle(Paint.Style.FILL);
            } else {
                monthType.setTypeface(medium);
                opticalWeight(monthType, .021f);
            }
            monthCell(days[i], xx, yy, at % 7 >= 5 && i != today ? weekend : Color.WHITE);
        }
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
    private void caption(Canvas c, String label, float x, float bottom) {
        if (host.labels && label != null)
            c.drawText(label, x, bottom + captionBaseline, captions);
    }
    private void fit(Paint type, String value, float size, float width, PointF origin) {
        type.setTextSize(size);
        float measured = type.measureText(value);
        if (measured > width)
            type.setTextSize(size * width / measured);
        type.getTextBounds(value, 0, value.length(), glyphBounds);
        origin.set(-glyphBounds.exactCenterX(), -glyphBounds.exactCenterY());
    }
    float folderUnit(float width) {
        return Math.min(2f, cellWidth / (float) Math.max(1, iconSize)) * width;
    }
    private void drawApp(Canvas c, int slot, float x, float y, float w, float alpha, boolean drag) {
        if (slot < 0 || slot >= host.items.size())
            return;
        Home.Item it = host.items.get(slot);
        if (drag || alpha < 1) {
            float inset = w * (drag ? -.06f : .035f);
            x += inset;
            y += inset;
            w -= 2 * inset;
        }
        bounds.set(x, y, x + w, y + w);
        paint.setColor(Color.WHITE);
        paint.setAlpha((int) (255 * alpha));
        if (it.folder()) {
            GlassPane folder = folderGlass.get(slot);
            if (folder == null && glass != null && !drag && alpha == 1 && x >= 0 && x + w <= getWidth()) {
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
            } else {
                paint.setColor(0xac323239);
                c.drawRoundRect(bounds, w * .25f, w * .25f, paint);
            }
            paint.setColor(Color.WHITE);
            float unit = folderUnit(w), tile = (w - .20f * unit) / 3, cell = tile + unit * .025f;
            for (int i = 0; i < Math.min(9, it.members.size()); i++) {
                float l = x + unit * .075f + i % 3 * cell, t = y + unit * .075f + i / 3 * cell;
                drawTile(c, it.members.get(i), l, t, tile, alpha);
            }
        } else
            drawTile(c, it, x, y, w, alpha);
        if (slot >= dockCount && !drag)
            caption(c, it.label, x + w * .5f, y + w);
    }
    // Home, the dock, folders, search and the app library share the same icon.
    void drawTile(Canvas c, Home.Item it, float x, float y, float w, float alpha) {
        bounds.set(x, y, x + w, y + w);
        paint.setColor(Color.WHITE);
        paint.setAlpha((int) (255 * alpha));
        if (host.themed && it.style.equals("ic_clock_adaptive") && it.live) {
            second = System.currentTimeMillis() / 1000 % 60;
            clockIcon(c, x, y, w);
        } else if (host.themed && it.style.equals("calendar_icon") && it.live) {
            iconPlate(c, x, y, w);
            c.save();
            c.translate(x, y);
            c.scale(w / 256, w / 256);
            c.drawText(weekday, 128 + weekdayOrigin.x, 58 + weekdayOrigin.y, weekType);
            c.drawText(days[today], 130 + dateOrigin.x, 151 + dateOrigin.y, dateType);
            c.restore();
        } else if (it.image != null)
            c.drawBitmap(it.image, null, bounds, paint);
        else {
            paint.setColor(0x30ffffff);
            paint.setAlpha(Math.round(48 * alpha));
            c.drawRoundRect(bounds, w * .235f, w * .235f, paint);
        }
        if (iconRim != null) {
            bounds.set(x, y, x + w, y + w);
            paint.setColor(Color.WHITE);
            paint.setAlpha(Math.round(255 * alpha));
            c.drawBitmap(iconRim, null, bounds, paint);
        }
    }
    private boolean hasDrawnHome;
    @Override
    protected void onDraw(Canvas c) {
        // Workers can finish while the first hardware canvas is being
        // created. Consume their snapshots before issuing any scene commands.
        if (host.apps.isEmpty() && !host.panels.overlayVisible())
            host.presentCatalog();
        if (wallpaper == null)
            presentGlass();
        if (host.traceLoad && !hasDrawnHome && !host.items.isEmpty()) {
            hasDrawnHome = true;
            host.loaded("home-draw", host.launchNs);
            if (Build.VERSION.SDK_INT >= 29 && isHardwareAccelerated())
                getViewTreeObserver().registerFrameCommitCallback(
                    () -> host.loaded("home-commit", host.launchNs));
        }
        if (!host.panels.overlayVisible()) {
            if (wallpaper != null) {
                bounds.set(0, 0, getWidth(), getHeight());
                paint.setColor(Color.WHITE);
                c.drawBitmap(wallpaper, null, bounds, paint);
            } else
                c.drawColor(0xff1c3460);
        }
        second = System.currentTimeMillis() / 1000 % 60;
        boolean clockVisible = false;
        host.slots.begin();
        int count = Home.scene(host.ptr, bytes);
        if (count < 0) {
            postInvalidateOnAnimation();
            count = -count;
        } else if (count > 0) {
            int ms = (int) list.get(192 * 8 - 1);
            if (ms > 0)
                postInvalidateDelayed(ms);
        }
        if (count > 0 && list.get(192 * 8 - 2) > 0)
            performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
        commandCount = count;
        final int meta = 191 * 8;
        locateSlot = count == 0 ? -1 : (int)list.get(meta + 1);
        if (shade != 0 || locateSlot >= 0) host.slots.invalidate();
        shade = 0;
        if (Build.VERSION.SDK_INT >= 29 && c.isHardwareAccelerated() && retained == null)
            retained = new Pages();
        long editTime = host.panels.editElapsed();
        if (editTime >= 0 && hasWindowFocus())
            postInvalidateOnAnimation();
        int layer = 0;
        for (int i = 0; i < count; i++) {
            int j = i * 8, kind = (int) list.get(j), slot = (int) list.get(j + 1);
            float x = list.get(j + 2), y = list.get(j + 3), w = list.get(j + 4), h = list.get(j + 5),
                  a = list.get(j + 6), flags = list.get(j + 7);
            if (kind == 10) {
                int run = (int) flags;
                if (retained != null && c.isHardwareAccelerated() && locateSlot < 0 && i + run < count) {
                    clockVisible |= retained.draw(c, slot, a, i + 1, run);
                    i += run;
                }
                continue;
            }
            if (kind == 8) {
                layer =
                    a < 1 ? c.saveLayerAlpha(0, 0, getWidth(), getHeight(), Math.round(a * 255)) : c.save();
                if (flags == 2)
                    c.rotate(h, x, y);
                else if (flags == 3) {
                    camera.save();
                    camera.setLocation(0, 0, -8 * d);
                    camera.rotateY(-h);
                    camera.getMatrix(flip);
                    camera.restore();
                    flip.preTranslate(-x, -y);
                    flip.postTranslate(x, y);
                    c.concat(flip);
                } else if (flags == 4)
                    c.scale(w, w, x, y);
                host.slots.transform((int) flags, x, y, w, h, a);
                continue;
            }
            if (kind == 9) {
                c.restoreToCount(layer);
                layer = 0;
                host.slots.transform(0, 0, 0, 1, 0, 1);
                continue;
            }
            if (layer == 0 && (x + w + (kind == 1 ? w * .5f : 0) < 0 || x - (kind == 1 ? w * .5f : 0) > getWidth()))
                continue;
            boolean moving = editTime >= 0 && ((kind == 1 && flags == 0) || kind == 3 || kind == 4);
            if (moving)
                EditMotion.begin(c, slot, x, y, w, h, kind != 1, editTime);
            switch (kind) {
                case 1:
                    if (slot == locateSlot) {
                        spotlight.rewind();
                        spotlight.addRoundRect(x, y, x + w, y + h, .24f*w, .24f*h, Path.Direction.CW);
                        shade = ((int)(list.get(meta + 3) * 255)) << 24;
                        float zoom = list.get(meta + 2);
                        c.save();
                        c.scale(zoom, zoom, x + w*.5f, y + h*.5f);
                        drawApp(c, slot, x, y, w, a, false);
                        c.restore();
                    } else
                        drawApp(c, slot, x, y, w, a, flags != 0);
                    if (host.panels.editing() && flags == 0 && slot >= 0 && slot < host.items.size()
                        && !host.items.get(slot).folder())
                        removeBadge(c, x, y, w, editTime);
                    if (host.themed && slot >= 0 && slot < host.items.size()) {
                        Home.Item item = host.items.get(slot);
                        if (item.live && item.style.equals("ic_clock_adaptive"))
                            clockVisible = true;
                    }
                    break;
                case 2:
                    pane(c, x, y, w, h, Math.min(w, h) * .35f, x, 0x2c8a8789);
                    break;
                case 3:
                case 4:
                    if (!host.slots.active(kind - 3)) {
                        paint.setColor(0xf01d1d1f);
                        c.drawRoundRect(x, y, x + w, y + h, w * .19f, w * .19f, paint);
                        line.setColor(0x50ffffff);
                        line.setStrokeWidth(Math.max(1, d * .5f));
                        c.drawRoundRect(x, y, x + w, y + h, w * .19f, w * .19f, line);
                    }
                    if (host.slots.active(kind - 3))
                        host.slots.place(kind - 3, x, y, w, h, editTime);
                    else if (kind == 3) {
                        clock(c, x, y, w, h);
                        clockVisible = true;
                    } else
                        calendar(c, x, y, w, h);
                    if (host.panels.editing() && !host.slots.active(kind - 3))
                        removeBadge(c, x, y, iconSize, editTime);
                    caption(c, widgetTitles[kind - 3], x + w / 2, y + h);
                    break;
                case 5:
                    pane(c, x, y, w, h, h * .5f, x, 0x3d858588);
                    if (a > 0) {
                        line.setColor(Home.INK);
                        line.setAlpha(Math.round(a * 255));
                        searchType.setAlpha(Math.round(a * 255));
                        line.setStrokeWidth(searchIcon * .11f);
                        float left = x + (w - searchWidth) * .5f;
                        float cx = left + searchIcon * .405f, cy = y + h * .5f - searchIcon * .095f;
                        c.drawCircle(cx, cy, searchIcon * .35f, line);
                        c.drawLine(cx + .255f * searchIcon, cy + .255f * searchIcon, cx + .535f * searchIcon,
                            cy + .535f * searchIcon, line);
                        c.drawText("Search", left + searchIcon + searchGap, y + h * .5f + searchBaseline,
                            searchType);
                    }
                    break;
                case 6:
                    paint.setColor(Color.WHITE);
                    paint.setAlpha((int) (a * 255));
                    c.drawCircle(x + w / 2, y + h / 2, w / 2, paint);
                    break;
                case 7:
                    line.setColor(flags == 0 ? 0xc0ffffff : 0xff8af5dc);
                    line.setStrokeWidth(flags == 0 ? d : 3 * d);
                    c.drawRoundRect(
                        x - 4 * d, y - 4 * d, x + w + 4 * d, y + h + 4 * d, w * .26f, w * .26f, line);
                    break;
            }
            if (moving)
                c.restore();
        }
        host.slots.finish();
        updateClock(clockVisible && host.slots.getAlpha() > 0 && isShown() && hasWindowFocus());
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
    protected void onDetachedFromWindow() {
        updateClock(false);
        releasePages();
        removeCallbacks(hold);
        releaseTracker();
        super.onDetachedFromWindow();
    }
}
