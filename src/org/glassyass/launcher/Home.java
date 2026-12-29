// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.*;
import android.app.role.RoleManager;
import android.content.*;
import android.content.pm.*;
import android.graphics.*;
import android.graphics.drawable.*;
import android.net.Uri;
import android.os.*;
import android.provider.*;
import android.text.*;
import android.view.*;
import android.view.inputmethod.EditorInfo;
import android.widget.*;
import java.io.*;
import java.lang.ref.WeakReference;
import java.nio.*;
import java.text.*;
import java.util.*;
import java.util.concurrent.*;
import org.json.*;

// Android owns activity resolution, permissions, bitmap uploads and text shaping.
// The C core emits one retained command buffer in device pixels.
public final class Home extends LauncherActivity {
    static {
        System.loadLibrary("glassyass");
    }
    static native long create();
    private static native long readLabels(String dir, long context, String[] labels);
    private static native void writeLabels(String dir, long signature, String[] labels);
    private static native void trimOptics();
    static native void destroy(long ptr);
    private static native int dockPins(long ptr, int pins);
    int dockCapacity() { return dockPins(ptr, -1); }
    static native void size(
        long ptr, int[] profile, float density, int count, boolean reduced, byte[] folders,
        int suggestions, int[] tray, int anchor);
    private static native int pageAnchor(long ptr);
    int restoreAnchor;
    static native int touch(long ptr, int action, float x, float y, long time, int velocity, int[] pair);
    static native int launchPlan(ByteBuffer scene, int count, int slot, int w, int h,
        boolean reduced, boolean animate, int[] box);
    static native int badgeAt(long ptr, ByteBuffer scene, int count, float x, float y);
    static native boolean blurBitmap(Bitmap base, float folderDensity);
    static boolean blurPanel(Bitmap base) { return blurBitmap(base, 0); }
    static native int iconRim(Bitmap output, float density, int[] tuning);
    static native boolean rim(Bitmap output, float radius, float density, int color, boolean control);
    static native boolean lens(
        Bitmap base, Bitmap glass, int pad, float radius, float depth, float density, int[] tuning,
        float backdropBlur);
    static native boolean sceneCache(String dir, int[] key, Bitmap bg, Bitmap glass, boolean store);
    // A negative value signals failure. Otherwise the result is the
    // number of initial rows that can be shared with the wallpaper.
    static native int bake(
        Bitmap base, Bitmap glass, float density, int[] profile, int palette, int[] tuning);

    static final class Item {
        final String key, original, style;
        // role_fields packs normal and low-power subscriptions into one word.
        private static final int FLAGS = 1, ARTWORK = 2, PRELOAD = 1, INCLUDED = 2;
        final int flags;
        final boolean preload;
        final long placement;
        String name, filter, section;
        long installed;
        int category = ApplicationInfo.CATEGORY_UNDEFINED;
        final ComponentName component;
        Bitmap image;
        boolean game, live, ownShape;
        boolean mini, miniDefault, miniHidden;
        String miniIcon;
        int iconVersion;
        final ArrayList<Item> members;
        String label;
        private Object slotOwner;
        private int slot;
        Item(ComponentName activity, String name, Bitmap image, ArrayList<Item> members) {
            this(activity, name, image, members, activity == null ? null : new Artwork.Roles(activity), 0);
        }
        Item(ComponentName activity, String name, Bitmap image, ArrayList<Item> members,
            Artwork.Roles roles, int row) {
            this.name = original = name;
            int offset = row * Artwork.Roles.FIELDS;
            style = roles == null ? "" : roles.style(row);
            flags = roles == null ? 0 : roles.fields[offset + FLAGS] & 63;
            preload = (flags & PRELOAD) != 0;
            miniDefault = (flags & INCLUDED) != 0;
            placement = roles == null ? 0 : roles.placement[row];
            this.filter = fold(name);
            this.component = activity;
            this.image = image;
            this.members = members;
            key = activity == null ? "" : activity.flattenToString();
        }
        boolean folder() {
            return members != null;
        }
    }
    static final int INK = 0xfff8faff, DIM = 0xffc3cddd;
    final ExecutorService icons = Executors.newSingleThreadExecutor();
    final ExecutorService optics = Executors.newSingleThreadExecutor();
    final ArrayList<Item> items = new ArrayList<>(), apps = new ArrayList<>();
    private HomeOrder homeOrder = new HomeOrder(apps);
    private Object slotOwner = new Object();
    final HashSet<String> hidden = new HashSet<>();
    // "hidden" is the existing set of library-only shortcuts. The separate
    // private set also excludes entries from discovery and search.
    final HashSet<String> concealed = new HashSet<>();
    final Catalog catalog = new Catalog(this);
    // Opt in with adb shell setprop log.tag.GlassyLoad DEBUG. No app identifiers.
    final boolean traceLoad = android.util.Log.isLoggable("GlassyLoad", android.util.Log.DEBUG);
    final long launchNs = SystemClock.elapsedRealtimeNanos();
    void loaded(String stage, long startNs) {
        if (traceLoad)
            android.util.Log.d("GlassyLoad", stage + " " + (SystemClock.elapsedRealtimeNanos() - startNs) / 1000 + " us");
    }
    final Handler ui = new Handler(Looper.getMainLooper());
    // The first traversal can be busy creating a GPU context while the
    // worker finishes. Pick up completed work before recording that frame,
    // without waiting for a package query or for another main-loop turn.
    private volatile Runnable firstCatalog;
    void presentCatalog() {
        Runnable ready = firstCatalog;
        if (ready != null) {
            firstCatalog = null;
            ready.run();
        }
    }
    PowerBudget powerBudget;
    private org.glassyass.launcher.legacy.Workspace legacy;

    void useLegacy(boolean manual) {
        if (manual) prefs.edit().putBoolean("legacyHome", true).apply();
        MiniTask task = tool;
        close();
        if (task != null) task.finishAndRemoveTask();
        recreate();
    }

    private void attachLegacy() {
        guard = new Guard(this);
        final Set<String> privateApps = prefs.getStringSet("concealed", Collections.emptySet());
        legacy = new org.glassyass.launcher.legacy.Workspace(this, true) {
            private final Artwork tiles = new Artwork(Home.this, false);
            @Override protected boolean visible(String key) { return !privateApps.contains(key); }
            @Override protected String[] styles(List<ResolveInfo> apps) {
                if (!tiles.local || !prefs.getBoolean("icons", true)) return null;
                Artwork.Roles roles = new Artwork.Roles(apps, handlers(), getPackageName(), true);
                String[] out = new String[apps.size()];
                for (int i = 0; i < apps.size(); i++)
                    if (roles.theme(i) != 0) out[i] = roles.style(i);
                return out;
            }
            @Override protected Bitmap tile(ComponentName app, String style, int size)
                    throws PackageManager.NameNotFoundException {
                String choice = prefs.getString("icon." + app.flattenToString(), null);
                if (Artwork.personal(choice)) style = choice;
                if (style != null && !style.isEmpty()) {
                    Bitmap art = tiles.render(style, null, size, true);
                    if (art != null) return art;
                }
                return tiles.render("", getPackageManager().getActivityIcon(app), size, false);
            }
            @Override protected void authorize(ComponentName app, Runnable open) {
                if (guard.locked.contains(app.getPackageName())) guard.authenticate(open);
                else open.run();
            }
        };
        TextView regular = new TextView(this);
        regular.setText("Regular Home");
        regular.setTextSize(14);
        regular.setTextColor(0xffd2f7ff);
        regular.setGravity(Gravity.CENTER);
        regular.setPadding(controls[12], 0, controls[6], 0);
        regular.setFocusable(true);
        regular.setOnClickListener(v -> powerBudget.regular(this));
        legacy.attach(R.drawable.pinned_glass, R.drawable.legacy_sky, R.layout.viewport,
                regular, !prefs.getBoolean("reduced", false));
        Updates.schedule(this);
        if (prefs.getBoolean("icons", true) && !IconPack.ready(getFilesDir()))
            fetchIcons();
    }
    boolean active;
    private boolean scanPending;
    boolean lite() { return powerBudget.mode != PowerBudget.FULL; }
    boolean frost() { return powerBudget.mode == PowerBudget.FROST; }
    boolean aero() { return powerBudget.mode == PowerBudget.AERO; }
    boolean fast() { return powerBudget.mode == PowerBudget.FAST; }
    boolean blur() { return !lite() && prefs.getBoolean("blur", true); }
    void refreshMotion() {
        reduced = lite() || prefs.getBoolean("reduced", false)
            || Settings.Global.getFloat(getContentResolver(), Settings.Global.ANIMATOR_DURATION_SCALE, 1) == 0;
    }
    final Runnable refresh = () -> {
        if (active) scan();
        else scanPending = true;
    };
    SharedPreferences prefs;
    Language language;
    String tr(String label) { return language.text(label); }

    // Compact icon captions only. Search indexing, accessibility and user
    // renames all retain the complete app name.
    String iconCaption(Item item) {
        if (item.mini && item.original.equals(item.name)) {
            switch (item.component.getClassName()) {
                // Android's own Settings can be on this same page.
                case "HomeSettings": return tr("Launcher");
                case "Controls": return tr("Controls");
            }
        }
        return item.name;
    }
    Look look;
    final Textures textures = new Textures();
    Surface surface;
    WidgetSlots slots;
    PanelHost panels;
    Guard guard;
    long ptr;
    float density;
    int columns, palette, percent;
    boolean night, fromFunctions, movingWallpaper;
    void refreshMode() {
        boolean next = SettingsHub.isDark(this);
        if (night == next) return;
        night = next;
        surface.layoutScene(true);
    }
    volatile int revision;
    private int boundRevision;
    Artwork art;
    GlassOptions glass;
    boolean themed;
    boolean widgets, labels, reduced;
    Dialog popup, setupDialog;
    MiniTask tool;
    Activity owner() { return tool==null ? this : tool; }
    ShortcutMenu shortcuts;
    void dismissShortcuts() {
        if (shortcuts != null) shortcuts.dismiss(false);
    }
    private void peek(int slot) {
        if (panels.editing() || slot < 0 || slot >= items.size() || popup != null) return;
        int[] anchor = new int[6];
        launchPlan(surface.bytes, surface.commandCount, slot, surface.getWidth(), surface.getHeight(),
                   false, true, anchor);
        if (anchor[2] <= anchor[0] || anchor[3] <= anchor[1]) return;
        dismissShortcuts();
        shortcuts = new ShortcutMenu(this, items.get(slot), anchor);
        shortcuts.open();
    }
    final ControlBackground controlBackground = new ControlBackground();
    final ControlActions controlActions = new ControlActions();
    private long resumeUntil;
    private ControlEdgeWindow edgeWindow;
    private long edgeRequested;
    Dialog controlSetup;
    private boolean firstGuide;

    // Only the live handle can arm an open. An outside intent to the
    // exported Home activity must never be enough to trigger the panel.
    void openEdgeControls() {
        if (active || isFinishing() || isDestroyed() || !ControlPosition.enabled(this)) return;
        edgeRequested = SystemClock.uptimeMillis();
        safe(new Intent(this, Home.class).setAction(getPackageName() + ".EDGE")
            .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_NO_ANIMATION));
    }

    private boolean screenOff;
    private final BroadcastReceiver presence = new BroadcastReceiver() {
        @Override public void onReceive(Context context, Intent event) {
            if (Intent.ACTION_SCREEN_OFF.equals(event.getAction())) {
                screenOff = true;
                resumeUntil = 0;
            } else if (screenOff) {
                screenOff = false;
                resumeUntil = SystemClock.uptimeMillis() + 1000;
                resumeMotion();
            }
        }
    };
    private void resumeMotion() {
        if (!hasWindowFocus() || resumeUntil == 0)
            return;
        boolean fresh = SystemClock.uptimeMillis() < resumeUntil;
        resumeUntil = 0;
        if (!fresh || reduced || !prefs.getBoolean("unlock_animation", false)
            || panels.editing() || panels.overlayVisible() || popup != null)
            return;
        // Apply a presentation-only transform, without changing panel transforms.
        android.view.animation.AnimationSet set = new android.view.animation.AnimationSet(true);
        set.addAnimation(new android.view.animation.AlphaAnimation(.5f, 1));
        set.addAnimation(new android.view.animation.ScaleAnimation(.92f, 1, .92f, 1,
            slots.getWidth() / 2f, slots.getHeight() / 2f));
        set.setDuration(300);
        set.setInterpolator(SpringMotion.TIMING);
        slots.startAnimation(set);
    }
    @Override public void onWindowFocusChanged(boolean focus) {
        super.onWindowFocusChanged(focus);
        if (focus && slots != null) {
            if (pendingWidget>=0 && tool==null) {
                int slot=pendingWidget;
                pendingWidget=-1;
                WidgetEditor.open(this,slot);
                return;
            }
            MiniTask.ready(this);
            SettingsHub.applyNavigation(this);
            resumeMotion();
        }
    }
    @Override public boolean dispatchTouchEvent(MotionEvent e) {
        if (zoom != null) return true;
        if (e.getActionMasked() == MotionEvent.ACTION_DOWN && slots != null && slots.getAnimation() != null)
            slots.clearAnimation();
        return super.dispatchTouchEvent(e);
    }
    final BroadcastReceiver packages = new BroadcastReceiver() {
        public void onReceive(Context c, Intent i) {
            if (Intent.ACTION_PACKAGE_REMOVED.equals(i.getAction())
                && i.getBooleanExtra(Intent.EXTRA_REPLACING, false))
                return;
            if (!active) {
                scanPending = true;
                return;
            }
            ui.removeCallbacks(refresh);
            ui.postDelayed(refresh, 200);
        }
    };
    final BroadcastReceiver clock = new BroadcastReceiver() {
        public void onReceive(Context c, Intent i) {
            if (active) {
                surface.syncTime();
                slots.tick();
                refreshMode();
            }
        }
    };
    // home_controls indexes integral dp directly, then title faces and tracking.
    private static final int TITLE_FACES = 76, LAST_SIZE = 35, TRACKING = 112;
    private static final String[] SWITCHES = {"movingWallpaper", "widgets", "blur", "recents",
        "suggest", "icons", "labels", "reduced"};
    private static final int EFFECTS = 114, WALLPAPER = 1, WIDGETS = 2, RESTORE_MASK = 4, REBAKE = 8,
        HISTORY = 16, USAGE = 32, ICONS = 64, LABELS = 128, MOTION = 256;
    private static native int[] controlsPlan(float density, String[] keys);
    private int[] controls;
    // Ask Android for the actual size of each role. Large font settings
    // can scale 12sp captions differently from 18sp search fields.
    float sp(float size) {
        return android.util.TypedValue.applyDimension(android.util.TypedValue.COMPLEX_UNIT_SP,
            size, getResources().getDisplayMetrics());
    }
    int dp(float v) {
        return Math.round(v * density);
    }
    private static final java.util.regex.Pattern MARKS = java.util.regex.Pattern.compile("\\p{M}");
    static String fold(String s) {
        for (int i = 0; i < s.length(); i++)
            if (s.charAt(i) >= 128) {
                s = MARKS.matcher(Normalizer.normalize(s, Normalizer.Form.NFD)).replaceAll("");
                break;
            }
        return s.toLowerCase(Locale.ROOT);
    }
    // UI thread only. A replacement Home can join the same transfer without
    // keeping the previous Activity alive or blocking the glass worker on TLS.
    private static CompletableFuture<Boolean> pendingPack;
    private CompletableFuture<Boolean> watchedPack;
    private long lastIconFetch;

    private void fetchIcons() {
        if (!prefs.getBoolean("icons", true)) return;
        long now = SystemClock.elapsedRealtime();
        if (lastIconFetch != 0 && now - lastIconFetch < 30_000L) return;
        lastIconFetch = now;
        if (pendingPack == null || pendingPack.isDone()) {
            File files = getFilesDir(), cache = getCacheDir();
            pendingPack = CompletableFuture.supplyAsync(() -> {
                android.os.Process.setThreadPriority(android.os.Process.THREAD_PRIORITY_BACKGROUND);
                try {
                    return IconPack.download(files, cache) || IconPack.ready(files);
                } catch (IOException | RuntimeException offline) {
                    return false;
                }
            }, task -> new Thread(task, "Icon download").start());
        }
        if (pendingPack == watchedPack) return;
        watchedPack = pendingPack;
        WeakReference<Home> owner = new WeakReference<>(this);
        pendingPack.thenAcceptAsync(ready -> {
            Home home = owner.get();
            if (ready && home != null) home.packReady();
        }, ui::post);
    }

    private void packReady() {
        if (isFinishing() || isDestroyed() || !prefs.getBoolean("icons", true)) return;
        if (legacy != null) {
            recreate();
            return;
        }
        if (ptr == 0 || art.local) return;
        art = new Artwork(this);
        themed = art.local;
        scan();
        if (surface != null) surface.layoutScene(true);
    }

    private void migrateBundledIcons() {
        if (prefs.getBoolean("bundledIconsV1", false)) return;
        SharedPreferences.Editor ed = prefs.edit()
            .putBoolean("icons", true)
            .putBoolean("bundledIconsV1", true);
        for (String key : prefs.getAll().keySet())
            if (key.startsWith("ws.") || key.equals("whiteSur"))
                ed.remove(key);
        ed.apply();
    }

    @Override
    public void onCreate(Bundle state) {
        super.onCreate(state);
        density = getResources().getDisplayMetrics().density;
        controls = controlsPlan(density, SWITCHES);
        prefs = getSharedPreferences("home", MODE_PRIVATE);
        migrateBundledIcons();
        look = Look.read(prefs.getString("look", null));
        if (look == null) look = new Look();
        powerBudget = new PowerBudget(this);
        if (!powerBudget.direct) getWindow().addFlags(WindowManager.LayoutParams.FLAG_HARDWARE_ACCELERATED);
        if (powerBudget.automaticLegacy() || prefs.getBoolean("legacyHome", false)) {
            attachLegacy();
            return;
        }
        language = new Language(this);
        firstGuide = !prefs.contains("known") && !prefs.contains("order") && !prefs.contains("guide_seen");
        edgeWindow = new ControlEdgeWindow(this);
        night = SettingsHub.isDark(this);
        movingWallpaper = prefs.getBoolean("movingWallpaper", false);
        columns = prefs.getInt("columns", 0);
        percent = prefs.getInt("size", 100);
        art = new Artwork(this);
        palette = prefs.getInt("palette", art.starters ? Artwork.STARTER + 3 : 4);
        if (!art.starters && palette >= Artwork.STARTER && !ThemeChoice.optional(palette))
            palette = 4;
        themed = art.local && prefs.getBoolean("icons", true);
        refreshMotion();
        glass = new GlassOptions(this);
        widgets = prefs.getBoolean("widgets", true);
        labels = prefs.getBoolean("labels", true);
        hidden.addAll(prefs.getStringSet("hidden", Collections.emptySet()));
        concealed.addAll(prefs.getStringSet("concealed", Collections.emptySet()));
        if (Build.VERSION.SDK_INT >= 30)
            getWindow().setDecorFitsSystemWindows(false);
        else
            getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
        if (Build.VERSION.SDK_INT >= 29)
            getWindow().setNavigationBarContrastEnforced(false);
        ptr = create();
        if (ptr == 0)
            throw new OutOfMemoryError("Cannot create home screen");

        // Start package I/O while Android constructs the window and widget host.
        scan();
        if (!art.local && prefs.getBoolean("icons", true))
            fetchIcons();
        surface = new Surface(this);
        restoreAnchor=state==null?0:state.getInt("homeAnchor",0);
        slots = new WidgetSlots(this, state);
        guard = new Guard(this);
        panels = new PanelHost(this);
        setContentView(panels);
        // Surface, PanelHost and the covered backdrop each paint an opaque
        // base, including the pre-wallpaper fallback. Avoid the window's
        // redundant full-screen color fill on the CPU renderer.
        if (powerBudget.direct) getWindow().setBackgroundDrawable(null);
        textures.restore(this);
        if (Build.VERSION.SDK_INT >= 33)
            getOnBackInvokedDispatcher().registerOnBackInvokedCallback(
                android.window.OnBackInvokedDispatcher.PRIORITY_DEFAULT, this::onBackPressed);
        IntentFilter changes = new IntentFilter();
        changes.addAction(Intent.ACTION_PACKAGE_ADDED);
        changes.addAction(Intent.ACTION_PACKAGE_REMOVED);
        changes.addAction(Intent.ACTION_PACKAGE_CHANGED);
        changes.addDataScheme("package");
        registerReceiver(packages, changes);
        IntentFilter unlock = new IntentFilter(Intent.ACTION_USER_PRESENT);
        unlock.addAction(Intent.ACTION_SCREEN_OFF);
        registerReceiver(presence, unlock);
        loaded("created", launchNs);
        // Keep package signing and JobScheduler I/O out of the launch burst.
        android.content.Context app = getApplicationContext();
        ui.postDelayed(() -> Updates.schedule(app), 1000);
    }
    @Override
    protected void onStart() {
        super.onStart();
        if (legacy != null) return;
        edgeWindow.hide();
        powerBudget.start();
        active = true;
        panels.cacheCanvas();
        IntentFilter time = new IntentFilter(Intent.ACTION_TIME_TICK);
        time.addAction(Intent.ACTION_TIME_CHANGED);
        time.addAction(Intent.ACTION_TIMEZONE_CHANGED);
        time.addAction(Intent.ACTION_DATE_CHANGED);
        registerReceiver(clock, time);
        if (scanPending) {
            scanPending = false;
            ui.removeCallbacks(refresh);
            scan();
        }
        slots.start();
    }
    // A Home intent can be an app return or a second Home press. Android
    // delivers onNewIntent before onResume, even when onStart already ran.
    private boolean returningFromStop;
    @Override
    protected void onStop() {
        returningFromStop = true;
        if (legacy != null) {
            legacy.trim();
            super.onStop();
            return;
        }
        active = false;
        if (zoom != null) zoom.remove();
        if (leavingPanel) {
            leavingPanel = false;
            if (!panels.inLibrary()) close();
        }
        unregisterReceiver(clock);
        powerBudget.stop();
        slots.stop();
        releaseWorkingSet(false);
        super.onStop();
        if (!isFinishing() && !isChangingConfigurations() && (popup == null || popup != controlSetup))
            edgeWindow.show();
    }
    @Override
    public void onTrimMemory(int level) {
        super.onTrimMemory(level);
        if (legacy != null) legacy.trim();
        if (glass != null) {
            if (level == ComponentCallbacks2.TRIM_MEMORY_UI_HIDDEN) glass.paneCache.hidden();
            else glass.paneCache.clear();
        }
        if (surface != null)
            releaseWorkingSet(active && level < ComponentCallbacks2.TRIM_MEMORY_UI_HIDDEN);
    }
    private void releaseWorkingSet(boolean running) {
        if (popup == null) controlBackground.trim();
        if (panels != null) panels.trimCanvas(running);
        surface.releasePages();
        LauncherRim.trim();
        if (!optics.isShutdown())
            optics.execute(Home::trimOptics);
    }
    @Override
    protected void onSaveInstanceState(Bundle out) {
        super.onSaveInstanceState(out);
        if (slots != null) slots.save(out);
        if (ptr!=0) out.putInt("homeAnchor",restoreAnchor>0?restoreAnchor:pageAnchor(ptr));
    }
    @Override
    protected void onResume() {
        super.onResume();
        returningFromStop = false;
        if (legacy != null) {
            Updates.announce(this);
            if (prefs.getBoolean("icons", true) && !IconPack.ready(getFilesDir()))
                fetchIcons();
            return;
        }
        if (zoom != null) zoom.remove();
        leavingPanel = false;
        panels.updateControlEdge();
        refreshMode();
        SettingsHub.applyNavigation(this);
        Updates.announce(this);
        if (!art.local && prefs.getBoolean("icons", true))
            fetchIcons();
        boolean oldMotion = reduced;
        refreshMotion();
        surface.syncTime();
        // Insets, size, settings and inventory changes own relayout. A
        // normal return from an app must preserve already rendered folders.
        if (oldMotion != reduced || (!fast() && surface.wallpaper == null))
            surface.layoutScene(false);
    }
    @Override
    protected void onPause() {
        if (legacy != null) {
            super.onPause();
            return;
        }
        if (zoom != null && zoom.waiting()) zoom.remove();
        slots.clearAnimation();
        dismissShortcuts();
        surface.cancel();
        super.onPause();
    }
    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        if (legacy != null) {
            guard.cancelPending();
            if (!returningFromStop) legacy.reset();
            return;
        }
        if (zoom != null) zoom.remove();
        boolean edge = edgeRequested != 0 && SystemClock.uptimeMillis() - edgeRequested < 2000
            && (getPackageName() + ".EDGE").equals(intent.getAction());
        edgeRequested = 0;
        if (edge && ControlPosition.enabled(this) && prefs.getBoolean("cc_overlay", false)
                && Settings.canDrawOverlays(this) && guard.km != null && !guard.km.isKeyguardLocked()) {
            guard.cancelPending();
            showControls(() -> moveTaskToBack(true));
            return;
        }
        guard.cancelPending();
        if (Intent.ACTION_MAIN.equals(intent.getAction()) && returningFromStop) {
            if (!panels.inLibrary()) close();
            return;
        }
        if (Intent.ACTION_MAIN.equals(intent.getAction()) && intent.hasCategory(Intent.CATEGORY_HOME)) {
            controlReturn = null;
            leavingPanel = false;
            close();
            surface.event(5, 0, 0, 0);
        } else if (popup != null && popup.isShowing())
            popup.dismiss();
        else if (shortcuts != null)
            shortcuts.dismiss(true);
        else if (!panels.back())
            surface.event(5, 0, 0, 0);
    }
    @Override
    public void onBackPressed() {
        if (legacy != null) {
            legacy.back();
            return;
        }
        if (zoom != null) {
            zoom.remove();
            return;
        }
        if (shortcuts != null)
            shortcuts.dismiss(true);
        else if (!panels.back())
            surface.event(5, 0, 0, 0);
    }
    @Override
    protected void onDestroy() {
        MiniTask.forget(this);
        if (legacy != null) {
            guard.cancelPending();
            legacy.destroy();
            super.onDestroy();
            return;
        }
        if (zoom != null) zoom.remove();
        edgeWindow.hide();
        controlActions.stop();
        guard.cancelPending();
        panels.reset();
        surface.generation++;
        unregisterReceiver(presence);
        unregisterReceiver(packages);
        if (popup != null)
            popup.dismiss();
        icons.shutdownNow();
        optics.shutdownNow();
        ui.removeCallbacksAndMessages(null);
        destroy(ptr);
        ptr = 0;
        super.onDestroy();
    }
    static native String[] roleNames(boolean shortcuts);
    static native int classify(String[] names, String[] handlers, boolean themed,
        int[] fields, long[] placement);
    private static native int[] roleLayout(long[] placement, int columns, int dock);

    private void shortcut(IconCache cache, ArrayList<Item> list, Artwork.Roles roles,
        int cursor, int row, int edge, boolean usePack, Map<String, ?> settings) {
        String[] data = Artwork.Roles.shortcuts;
        String id = data[cursor++], name = data[cursor++], key = data[cursor];
        ComponentName cn = new ComponentName(getPackageName(), id);
        String defaultIcon = key;
        key = Artwork.chosenIcon(settings, cn.flattenToString(), key, usePack);
        Bitmap icon = cache.get(id, key);
        if (icon == null) {
            icon = art.render(key, getDrawable(R.drawable.launcher), edge, usePack, name);
            if (icon == null) icon = art.render(defaultIcon, getDrawable(R.drawable.launcher), edge, usePack, name);
            else cache.put(id, key, icon);
        }
        Item shortcut = new Item(cn, name, icon, null, roles, row);
        shortcut.ownShape = art.selection.shaped(key);
        shortcut.miniIcon = defaultIcon;
        shortcut.mini = true;
        list.add(shortcut);
    }
    // Home, folders and search refer to the same item. Editing a built-in
    // must not run the placement planner or add it back to Home.
    void iconChanged(Item item) {
        close();
        if (!item.mini || revision != boundRevision || !apps.contains(item)) {
            scan();
            return;
        }
        int version = ++item.iconVersion;
        int edge = item.image.getWidth();
        boolean usePack = themed || !ThemeChoice.selected(prefs).isEmpty();
        String key = Artwork.chosenIcon(prefs.getAll(), item.key, item.miniIcon, usePack);
        icons.execute(() -> {
            Bitmap image = art.render(key, getDrawable(R.drawable.launcher), edge, usePack, item.original);
            boolean shaped = art.selection.shaped(key);
            ui.post(() -> {
                if (ptr == 0 || item.iconVersion != version || !apps.contains(item)) return;
                item.image = image;
                item.ownShape = shaped;
                surface.layoutScene(false);
                MiniTask.refresh(item);
            });
        });
    }
    void nameChanged(Item item, String name) {
        close();
        if (revision != boundRevision || !apps.contains(item)) {
            scan();
            return;
        }
        item.name = name;
        item.filter = fold(name);
        // Only the alphabetical index changes. Preserve the workspace and
        // its nested member lists, including an explicitly empty dock.
        Catalog.sort(this, apps);
        homeOrder = new HomeOrder(apps);
        surface.layoutScene(false);
        if (item.mini) MiniTask.refresh(item);
    }
    // Only the icons worker accesses ResolveInfo. It publishes immutable
    // bitmaps to the UI in batches, tagged with the inventory generation.
    private static final class Pending {
        final Item item;
        final ResolveInfo info;
        final String style;
        final long stamp;
        Bitmap decoded;
        Pending(Item it, ResolveInfo ri, String type, long update) {
            item = it;
            info = ri;
            style = type;
            stamp = update;
        }
    }
    private String[] handlers() {
        return new String[] {resolved(new Intent(Intent.ACTION_DIAL, Uri.parse("tel:"))),
            resolved(new Intent(Intent.ACTION_SENDTO, Uri.parse("smsto:"))),
            resolved(new Intent(Intent.ACTION_VIEW, Uri.parse("https://example.org"))),
            resolved(new Intent(Intent.ACTION_SENDTO, Uri.parse("mailto:")))};
    }
    // The role batch indexes package revisions by first occurrence. Keep
    // duplicate rows in the label signature, but publish only the first.
    private static final int DUPLICATE = 64, UNCACHED = 128, PACKAGE_SHIFT = 8;
    private static native int iconEdge(long heap, float density, int apps, boolean fast, boolean tiny);
    void scan() {
        int version = ++revision;
        boolean usePack = themed || !ThemeChoice.selected(prefs).isEmpty();
        icons.execute(() -> {
            if (version != revision || Thread.currentThread().isInterrupted())
                return;
            // Keep the first screen at ordinary priority. Offscreen work
            // stays in Android's background scheduling group.
            android.os.Process.setThreadPriority(version == 1 ? android.os.Process.THREAD_PRIORITY_DEFAULT
                                                             : android.os.Process.THREAD_PRIORITY_BACKGROUND);
            long scanning = SystemClock.elapsedRealtimeNanos();
            PackageManager pm = getPackageManager();
            Intent q = new Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_LAUNCHER);
            List<ResolveInfo> visible = pm.queryIntentActivities(q, 0);
            Artwork.Roles roles = new Artwork.Roles(visible, handlers(), getPackageName(), usePack);
            loaded("query", scanning);
            int edge = iconEdge(Runtime.getRuntime().maxMemory(), density, visible.size(), fast(),
                lite() && powerBudget.tiny);
            String installed = ThemeChoice.selected(prefs).isEmpty() ? prefs.getString(InstalledIcons.KEY,"") : "";
            InstalledIcons pack = new InstalledIcons(pm, installed, visible);
            try (IconCache cache = new IconCache(this, edge, usePack, version, pack)) {
                collect(version, usePack, scanning, pm, visible, roles, edge, cache);
            } finally {
                android.os.Process.setThreadPriority(android.os.Process.THREAD_PRIORITY_BACKGROUND);
            }
        });
    }
    private void collect(int version, boolean usePack, long scanning, PackageManager pm, List<ResolveInfo> visible,
        Artwork.Roles roles, int edge, IconCache cache) {
        int n = visible.size();
        ArrayList<Item> result = new ArrayList<>(roles.placement.length);
        IconFeed feed = new IconFeed(version, n);
        Map<String, ?> settings = prefs.getAll();
        // Resolve the package revision once. A cold start can otherwise map
        // resources from every installed APK just to read the same names.
        File directory = getCacheDir();
        long context = directory == null ? 0 : cache.labelContext();
        String[] labels = new String[n];
        long[] times = new long[2 * n];
        BitSet resolved = new BitSet(n);
        int eligible = 0;
        for (int row = 0; row < n; ++row) {
            if (version != revision || Thread.currentThread().isInterrupted()) return;
            int flags = row * Artwork.Roles.FIELDS + Item.FLAGS;
            int owner = (roles.fields[flags] >>> PACKAGE_SHIFT) - 1;
            if (owner < 0) {
                labels[row] = "";
                continue;
            }
            ResolveInfo ri = visible.get(row);
            ActivityInfo info = ri.activityInfo;
            if (!resolved.get(owner)) {
                try {
                    PackageInfo pkg = pm.getPackageInfo(info.packageName, 0);
                    if (pkg != null) {
                        times[2 * owner] = pkg.lastUpdateTime;
                        times[2 * owner + 1] = pkg.firstInstallTime;
                        resolved.set(owner);
                    }
                } catch (PackageManager.NameNotFoundException | SecurityException ignored) {}
            }
            long stamp = times[2 * owner];
            // Dynamic/external labels and unknown revisions always go to
            // PackageManager. The cache uses the icon resource configuration
            // plus the complete ordered set of resolvable activities.
            if (stamp <= 0 || ri.nonLocalizedLabel != null
                    || info.nonLocalizedLabel != null || info.applicationInfo.nonLocalizedLabel != null
                    || (ri.resolvePackageName != null && !ri.resolvePackageName.equals(info.packageName))) {
                labels[row] = "";
                roles.fields[flags] |= UNCACHED;
            } else if (context != 0) {
                ++eligible;
                labels[row] = info.packageName + "/" + info.name + "/" + info.applicationInfo.uid
                    + "/" + stamp + "/" + times[2 * owner + 1] + "/" + ri.labelRes
                    + "/" + info.labelRes + "/" + info.applicationInfo.labelRes + "/" + ri.resolvePackageName;
            }
        }
        long snapshot = eligible == 0 ? 0 : readLabels(directory.getPath(), context, labels);
        if (traceLoad) loaded((snapshot < 0 ? "label-hit " : "label-miss ") + eligible, scanning);
        for (int row = 0; row < n; ++row) {
            if (version != revision || Thread.currentThread().isInterrupted()) return;
            int flags = roles.fields[row * Artwork.Roles.FIELDS + Item.FLAGS];
            int owner = (flags >>> PACKAGE_SHIFT) - 1;
            if (owner < 0 || (flags & DUPLICATE) != 0) {
                labels[row] = "-";
                continue;
            }
            ResolveInfo ri = visible.get(row);
            ActivityInfo info = ri.activityInfo;
            ComponentName key = new ComponentName(info.packageName, info.name);
            boolean uncached = (flags & UNCACHED) != 0;
            String label;
            if (snapshot < 0 && !uncached) label = labels[row];
            else {
                try {
                    label = ri.loadLabel(pm).toString().trim();
                    labels[row] = uncached ? "-" : label;
                } catch (RuntimeException ignored) {
                    if (snapshot > 0) snapshot = 0;
                    label = info.packageName;
                }
            }
            String type = Artwork.Roles.styles[roles.fields[row * Artwork.Roles.FIELDS + Item.ARTWORK]];
            if (roles.theme(row) == Artwork.Roles.PHOTOS)
                label = "Photos";
            Item entry = new Item(key, label, null, null, roles, row);
            type = Artwork.chosenIcon(settings, entry.key, type, usePack);
            if (cache.pack.covers(entry.key) && !settings.containsKey("icon." + entry.key))
                type = "@" + type;
            entry.ownShape = art.selection.shaped(type);
            entry.live = usePack && !type.isEmpty() && type.equals(entry.style);
            entry.installed = times[2 * owner + 1];
            entry.category = info.applicationInfo.category;
            entry.game = entry.category == ApplicationInfo.CATEGORY_GAME;
            cache.queue(entry, ri, type, times[2 * owner], feed);
            result.add(entry);
        }
        cache.finishReads(feed);
        if (snapshot > 0 && version == revision)
            writeLabels(directory.getPath(), snapshot, labels);
        int hits = result.size() - feed.size;
        int row = n;
        for (int cursor = 0; cursor < Artwork.Roles.shortcuts.length; cursor += 3)
            shortcut(cache, result, roles, cursor, row++, edge, usePack, settings);
        for (Item item : result) {
            Object custom = settings.get("name." + item.key);
            if (custom instanceof String) {
                item.name = (String) custom;
                item.filter = fold(item.name);
            }
        }
        if (traceLoad)
            loaded("metadata hits=" + hits + " misses=" + feed.size, scanning);
        ArrayList<Item> discovered = new ArrayList<>(result);
        Catalog.sort(this, result);
        HomeOrder order = new HomeOrder(result);
        order.read(result, prefs.getString("order", "[]"));
        // A hot launch doesn't render any new icons. On a cold launch,
        // finish only the dock and first page before publishing the inventory.
        if (feed.size != 0) {
            int front = order.preload(result);
            for (int i = 0; i < front; i++) {
                if (version != revision || Thread.currentThread().isInterrupted())
                    return;
                int index = result.get(order.appAt(i)).slot - 1;
                if (index >= 0 && feed.jobs[index] != null) {
                    Pending job = feed.jobs[index];
                    feed.jobs[index] = null;
                    job.item.image = decode(job, pm, edge, cache);
                    if (!powerBudget.direct) job.item.image.prepareToDraw();
                }
            }
        }
        loaded("front", scanning);
        Runnable publish = () -> bind(version, result, discovered, order);
        if (version == 1) {
            firstCatalog = publish;
            ui.post(this::presentCatalog);
        } else
            ui.post(publish);
        android.os.Process.setThreadPriority(android.os.Process.THREAD_PRIORITY_BACKGROUND);
        // Offscreen bitmaps arrive without rebuilding the model or resetting a swipe.
        int remaining = 0;
        for (int i = 0; i < feed.size; ++i) {
            Pending job = feed.jobs[i];
            if (job != null) feed.jobs[remaining++] = job;
        }
        if (remaining == 0) return;
        Arrays.fill(feed.jobs, remaining, feed.size, null);
        boolean batch = PowerBudget.batchWorker(true);
        try {
            for (int i = 0; i < remaining;) {
                int end = i + Math.min(12, remaining - i);
                do {
                    if (version != revision || Thread.currentThread().isInterrupted()) return;
                    Pending job = feed.jobs[i++];
                    job.decoded = decode(job, pm, edge, cache);
                } while (i < end);
                feed.publish(end);
            }
        } finally {
            if (batch) PowerBudget.batchWorker(false);
        }
        loaded("icons", scanning);
    }

    // One producer, one UI consumer. A burst of cache hits must not queue
    // multiple invalidations and page rebuilds ahead of touch input.
    private final class IconFeed implements Runnable, IconCache.Miss {
        Pending[] jobs;
        final int version, capacity;
        int size;
        final java.util.concurrent.atomic.AtomicBoolean posted = new java.util.concurrent.atomic.AtomicBoolean();
        volatile int ready;
        int applied;
        IconFeed(int version, int capacity) {
            this.version = version;
            this.capacity = capacity;
        }
        @Override public void enqueue(Item item, ResolveInfo info, String style, long stamp) {
            if (jobs == null) jobs = new Pending[capacity];
            jobs[size] = new Pending(item, info, style, stamp);
            // Before bind there is no slot owner. Save replaces this index.
            item.slot = ++size;
        }
        // Publishing ready transfers ownership of that prefix to the UI.
        void publish(int count) {
            ready = count;
            if (posted.compareAndSet(false, true))
                ui.post(() -> {
                    if (ptr == 0 || revision != version) return;
                    if (active && surface.isAttachedToWindow()) surface.postOnAnimation(this);
                    else run();
                });
        }
        @Override public void run() {
            posted.set(false);
            if (ptr == 0 || revision != version) return;
            int end = ready;
            if (applied >= end) return;
            for (; applied < end; ++applied) {
                Pending job = jobs[applied];
                job.item.image = job.decoded;
                jobs[applied] = null;
            }
            surface.releasePages();
            surface.invalidate();
            waiting.removeIf(tile -> {
                if (tile.item == null) return true;
                if (tile.item.image == null) return false;
                tile.invalidate();
                return true;
            });
        }
    }
    private Bitmap decode(Pending job, PackageManager pm, int edge, IconCache cache) {
        try {
            String style = job.style;
            if (style.startsWith("@")) {
                style = style.substring(1);
                Drawable mapped = cache.pack.drawable(job.item.key);
                if (mapped != null) {
                    try {
                        Bitmap image = art.render("", mapped, edge, false, job.item.original);
                        cache.put(job.info, job.style, job.stamp, image);
                        return image;
                    } catch (RuntimeException ignored) { /* stale split resource */ }
                }
                return art.application(pm, job.info, style, edge, job.item.original);
            }
            Bitmap b = art.application(pm, job.info, style, edge, job.item.original);
            if (b != null) {
                cache.put(job.info, job.style, job.stamp, b);
                return b;
            }
        } catch (RuntimeException ignored) {
            // A package may disappear during a scan. Do not cache the fallback.
        }
        return art.render("", pm.getDefaultActivityIcon(), edge);
    }
    private void bind(int version, ArrayList<Item> result, ArrayList<Item> discovered, HomeOrder order) {
        if (ptr == 0 || revision != version)
            return;
        if (surface.getWidth() == 0) {
            // Initial placement needs the measured dock, including on tablets.
            surface.addOnLayoutChangeListener(new View.OnLayoutChangeListener() {
                @Override public void onLayoutChange(View v, int l, int t, int r, int b,
                    int oldL, int oldT, int oldR, int oldB) {
                    v.removeOnLayoutChangeListener(this);
                    bind(version, result, discovered, order);
                }
            });
            return;
        }
        // Neither the permissions sheet nor the glass preview owns catalog
        // rows. A refresh (including an icon size change) can leave them open.
        if (popup != null && popup != controlSetup && popup != setupDialog && !apps.isEmpty()
            && (glass.preview == null || glass.preview.getRootView() != popup.getWindow().getDecorView()))
            popup.dismiss();
        Set<String> previous = prefs.getStringSet("known", Collections.emptySet());
        HashSet<String> known = new HashSet<>();
        for (Item it : result) {
            known.add(it.key);
            // Read at publication so a scan cannot undo a newer switch change.
            if (it.mini)
                it.miniHidden = !prefs.getBoolean("mini." + it.key, it.miniDefault);
        }
        if (!previous.equals(known))
            prefs.edit().putStringSet("known", known).apply();
        if (version != 1 && !panels.editing())
            panels.reset();
        boundRevision = version;
        apps.clear();
        apps.addAll(result);
        catalog.scanned(discovered);
        homeOrder = order;
        homeOrder.restore(this, previous);
        slots.refreshSuggestions();
        loaded("arranged", launchNs);
        MiniTask.ready(this);
        if (firstGuide) {
            firstGuide = false;
            surface.postOnAnimation(() -> {
                if (active && popup == null && !isFinishing() && !isDestroyed())
                    Welcome.show(this);
            });
        }
        if (powerBudget.direct) return;
        ArrayList<Bitmap> front = new ArrayList<>(24);
        for (Item app : items) {
            if (front.size() >= 24)
                break;
            if (app.folder()) {
                for (int i = 0; i < Math.min(4, app.members.size()) && front.size() < 24; i++)
                    front.add(app.members.get(i).image);
            } else
                front.add(app.image);
        }
        icons.execute(() -> {
            for (Bitmap icon : front)
                if (icon != null)
                    icon.prepareToDraw();
        });
    }
    void arrange() {
        homeOrder.restore(this, null);
    }
    String resolved(Intent intent) {
        ResolveInfo info = getPackageManager().resolveActivity(intent, PackageManager.MATCH_DEFAULT_ONLY);
        return info != null && info.activityInfo != null ? info.activityInfo.packageName : "";
    }
    void defaults(ArrayList<Item> rest) {
        long[] placement = new long[rest.size()];
        // The priority byte has one spare bit for game membership.
        for (int i = 0; i < placement.length; ++i) {
            Item app = rest.get(i);
            placement[i] = app.placement | (app.game ? 1L << 39 : 0);
        }
        int[] plan = roleLayout(placement, surface.gridColumns, dockCapacity());
        for (int i = 2; i < plan.length;) {
            int index = plan[i++];
            if (index >= 0) items.add(rest.get(index));
            else {
                int count = plan[~index];
                ArrayList<Item> members = new ArrayList<>(count);
                while (count-- > 0) members.add(rest.get(plan[i++]));
                items.add(new Item(null, index == -1 ? "Google" : "Games", null, members));
            }
        }
    }
    void restoreLayout() {
        new AlertDialog.Builder(owner())
            .setTitle("Restore home layout?")
            .setMessage("Recreate the dock, folders and pages from your installed apps. This replaces your "
                + "manual arrangement.")
            .setNegativeButton("Cancel", null)
            .setPositiveButton("Restore",
                (d, w) -> {
                    prefs.edit()
                        .remove("order")
                        .remove("dockPins")
                        .putBoolean("arrange", false)
                        .putInt("columns", 0)
                        .remove("gridRows").remove("gridOffset")
                        .putInt("size", 100)
                        .putBoolean("widgets", true)
                        .remove("widgetMask")
                        .remove("widgetCells0").remove("widgetCells1")
                        .putBoolean("labels", true)
                        .apply();
                    columns = 0;
                    surface.layoutScene(false);
                    percent = 100;
                    labels = widgets = true;
                    close();
                    arrange();
                    surface.layoutScene(true);
                })
            .show();
    }
    // A narrower rotated profile can temporarily show fewer slots.
    // Renaming a folder must not discard the remaining pins.
    int pinnedCount;
    void save() {
        save(false, pinnedCount);
    }
    private static native void savePlan(int count, int pins, boolean preserve, int position,
        int members, int[] out);
    private static final int INSERT_AT = 0, SAVED_PINS = 1, WRITE_ORDER = 2;
    private final int[] editPlan = new int[3];
    void save(boolean preserveOrder, int pins) {
        save(preserveOrder, pins, -1, null);
    }
    private void save(boolean preserveOrder, int pins, int position, ArrayList<Item> expand) {
        savePlan(items.size(), pins, preserveOrder, position, expand == null ? 0 : expand.size(), editPlan);
        if (expand != null) {
            items.set(position, expand.get(0));
            items.addAll(editPlan[INSERT_AT], expand.subList(1, expand.size()));
        }
        // Every workspace edit, including folder changes, passes through save.
        // A fresh identity invalidates detached apps and replaced folders in O(1).
        slotOwner = new Object();
        // Stream into Android's JSON writer instead of retaining a second
        // tree of folder objects and member arrays until the edit commits.
        JSONStringer order = editPlan[WRITE_ORDER] == 0 ? null : new JSONStringer();
        try {
            if (order != null) order.array();
            for (int slot = 0; slot < items.size(); slot++) {
                Item app = items.get(slot);
                app.slotOwner = slotOwner;
                app.slot = slot;
                if (!app.folder()) {
                    if (order != null) order.value(app.key);
                    continue;
                }
                if (order != null) {
                    order.object();
                    if (app.name != null) order.key("name").value(app.name);
                    order.key("apps").array();
                }
                for (int i = 0; i < app.members.size(); i++) {
                    Item child = app.members.get(i);
                    child.slotOwner = slotOwner;
                    child.slot = slot;
                    if (order != null) order.value(child.key);
                }
                if (order != null) order.endArray().endObject();
            }
            if (order != null) order.endArray();
        } catch (JSONException e) {
            throw new IllegalStateException(e);
        }
        SharedPreferences.Editor editor = prefs.edit().putStringSet("hidden", new HashSet<>(hidden));
        pins = editPlan[SAVED_PINS];
        pinnedCount = pins;
        dockPins(ptr, pins);
        if (order != null)
            editor.putString("order", order.toString()).putInt("dockPins", pins);
        editor.apply();
        surface.layoutScene(false);
    }
    // Freeze both coordinate spaces while the tile is attached. Panels and
    // dialogs can disappear synchronously when close() clears their focus.
    static final class Launch {
        final Rect bounds;
        final Bundle options;
        final boolean animate;
        Launch(Rect bounds, Bundle options, boolean animate) {
            this.bounds = bounds;
            this.options = options;
            this.animate = animate;
        }
    }
    Launch capture(View tile) {
        return capture(tile, null, 0, -1);
    }
    private Launch capture(View tile, ByteBuffer scene, int count, int slot) {
        int[] box = new int[6];
        boolean attached = tile != null && tile.isAttachedToWindow() && tile.isShown();
        if (attached)
            tile.getLocationOnScreen(box);
        int mode = launchPlan(scene, count, slot, attached ? tile.getWidth() : 0,
            attached ? tile.getHeight() : 0, reduced, prefs.getBoolean("remote_animation", true), box);
        Rect bounds = new Rect(box[0], box[1], box[2], box[3]);
        if (traceLoad)
            android.util.Log.d("GlassyLoad", "launch mode=" + mode + " bounds=" + bounds.toShortString());
        ActivityOptions options;
        switch (mode) {
            case 1: // LAUNCH_ZOOM
                // Platform fallback for widgets, shortcuts and detached sources.
                options = ActivityOptions.makeScaleUpAnimation(tile, box[4], box[5],
                    bounds.width(), bounds.height());
                break;
            case 2: // LAUNCH_INSTANT
                options = ActivityOptions.makeCustomAnimation(this, 0, 0);
                break;
            default:
                return null;
        }
        return new Launch(bounds.isEmpty() ? null : bounds, options.toBundle(), mode == 1);
    }
    void safe(Intent intent) {
        safe(intent, null);
    }
    void safe(Intent intent, Launch origin) {
        try {
            if (origin != null) {
                intent.setSourceBounds(origin.bounds);
                if (!origin.animate) intent.addFlags(Intent.FLAG_ACTIVITY_NO_ANIMATION);
            }
            boolean instant = (intent.getFlags() & Intent.FLAG_ACTIVITY_NO_ANIMATION) != 0;
            boolean internal = intent.getComponent() != null &&
                getPackageName().equals(intent.getComponent().getPackageName());
            if (internal) intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
            Activity from = owner();
            Bundle options = origin == null || instant ? null : origin.options;
            // Hand the finished zoom directly to our Mini App's first frame.
            // Without a scene transition Android 12+ can insert a blank splash
            // even when the app disables window previews. No shared view copy.
            if (internal && instant && origin != null && origin.animate && zoom != null &&
                    Build.VERSION.SDK_INT >= 31)
                options = ActivityOptions.makeSceneTransitionAnimation(from).toBundle();
            from.startActivity(intent, options);
        } catch (ActivityNotFoundException | SecurityException e) {
            if (zoom != null) zoom.remove();
            leavingPanel = false;
            Toast.makeText(this, "No available app for this action", Toast.LENGTH_SHORT).show();
        }
    }
    boolean visible(Item app) {
        return !app.miniHidden && !concealed.contains(app.key);
    }
    // One preference transaction and one C layout pass even when hiding all.
    void miniVisible(Item target, boolean show) {
        SharedPreferences.Editor editor = prefs.edit();
        for (Item item : apps) {
            if (!item.mini || (target != null && item != target)) continue;
            item.miniHidden = !show;
            editor.putBoolean("mini." + item.key, show);
        }
        editor.apply();
        arrange();
    }
    LaunchZoom zoom;
    boolean leavingPanel;
    void launchFrom(Item item, View tile) {
        if (zoom != null) return;
        Launch origin = capture(tile);
        // Retain the source window until the task covers it, including
        // folders and Control Center. An early dismiss flashes Home.
        leavingPanel = origin != null && (popup != null || panels.overlayVisible())
            && !item.folder() && visible(item) && !guard.requires(item)
            && !getPackageName().equals(item.component.getPackageName());
        if (!leavingPanel && !panels.inLibrary()) close();
        launch(item, origin);
    }
    void launch(Item it, Launch icon) {
        if (zoom != null || !visible(it))
            return;
        if (!it.folder() && guard.requires(it)) {
            guard.authenticate(() -> open(it, icon));
            return;
        }
        open(it, icon);
    }
    private void open(Item it, Launch icon) {
        if (!visible(it))
            return;
        if (!it.folder() && prefs.getBoolean("suggest", true))
            catalog.opened(it);
        if (it.folder()) {
            library(false, it);
            return;
        }
        boolean mini=it.component.getPackageName().equals(getPackageName());
        Intent intent;
        if (mini) {
            Class<? extends Activity> task=MiniTask.component(it.component.getClassName());
            if (task == MiniTask.Controls.class && !ControlPosition.enabled(this)) {
                Toast.makeText(this, "Control Center is off. Enable it in launcher settings.", Toast.LENGTH_SHORT).show();
                return;
            }
            if (task==null) return;
            intent=new Intent(this,task);
        } else {
            // A launcher entry point must start or resume the app's own task.
            // Some splash activities finish immediately when nested in Home.
            intent = Intent.makeMainActivity(it.component).addFlags(
                Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_RESET_TASK_IF_NEEDED
                    | Intent.FLAG_ACTIVITY_NO_ANIMATION);
        }
        // Mini Apps and external apps share the same icon-origin spring.
        // Only suppress a Mini App's platform zoom if we drew our own.
        if (icon != null && icon.animate && !reduced && !guard.requires(it)
                && LaunchZoom.start(this, icon.bounds, it.image, mini, () -> {
                    if (visible(it) && !guard.requires(it)) {
                        safe(intent.addFlags(Intent.FLAG_ACTIVITY_NO_ANIMATION), icon);
                    } else {
                        leavingPanel = false;
                        zoom.remove();
                    }
                })) return;
        safe(intent, icon);
    }
    private Runnable controlReturn;
    void disableControls() {
        prefs.edit().putBoolean("cc_enabled", false).apply();
        edgeRequested = 0;
        controlReturn = null;
        edgeWindow.hide();
        panels.updateControlEdge();
        MiniTask.closeControls(this);
    }
    void controls() { showControls(null); }
    void previewControls() { showControls(() -> ControlSettings.show(this)); }
    void showControls(Runnable back) {
        if (!ControlPosition.enabled(this)) return;
        controlReturn = back;
        controlBackground.prepare(this);
        new ControlPanel(this).show();
    }
    void editControls() {
        Runnable back = controlReturn;
        ControlEditor.show(this, () -> showControls(back));
    }
    void controlBack() {
        Runnable back = controlReturn;
        controlReturn = null;
        close();
        if (back != null && !isFinishing() && !isDestroyed()) back.run();
    }
    void action(int code, int[] match) {
        if (code >= 0) {
            if (code < items.size()) {
                Item item = items.get(code);
                launch(item, item.folder() ? null : capture(surface, surface.bytes, surface.commandCount, code));
            }
            return;
        }
        int a = match[0], b = match[1];
        switch (code) {
            case -2:
            case -3: {
                if (slots.active(-code - 2)) return;
                Launch widget = capture(surface, surface.bytes, surface.commandCount, code);
                String type = code == -2 ? "ic_clock_adaptive" : "calendar_icon";
                for (Item it : apps)
                    if (type.equals(it.style)) {
                        if (!visible(it))
                            return;
                        launch(it, widget);
                        return;
                    }
                if (code == -2)
                    safe(new Intent(AlarmClock.ACTION_SHOW_ALARMS), widget);
                else
                    safe(new Intent(Intent.ACTION_VIEW,
                        Uri.parse("content://com.android.calendar/time/" + System.currentTimeMillis())), widget);
                break;
            }

            case -4:
                library(true, null);
                break;
            case -5:
                library(false, null);
                break;
            case -6:
                surface.performHapticFeedback(HapticFeedbackConstants.LONG_PRESS);
                edit(true);
                break;
            case -7:
                if (shortcuts != null) break;
                if (a >= 0 && a < items.size())
                    menu(items.get(a));
                break;
            case -15:
            case HomeOrder.PIN:
            case HomeOrder.UNPIN:
            case -8:
            case -9:
            case -11:
                homeOrder.move(this, code, a, b, true);
                break;
            case -13:
                edit(false);
                break;
            case -12:
                slots.change(a);
                break;
            case -10:
                surface.performHapticFeedback(HapticFeedbackConstants.LONG_PRESS);
                peek(a);
                break;
            case -14:
                if (shortcuts != null) shortcuts.dismiss(true);
                break;
        }
    }

    GradientDrawable rounded(int color, float radius) {
        GradientDrawable shape = new GradientDrawable();
        shape.setColor(color);
        shape.setCornerRadius(dp(radius));
        return shape;
    }
    LinearLayout column() {
        LinearLayout l = new LinearLayout(this);
        l.setOrientation(LinearLayout.VERTICAL);
        return l;
    }
    TextView title(String s, int size) {
        TextView t = new TextView(this);
        if (language != null) t.setTextLocale(language.locale);
        t.setText(s);
        t.setTextSize(size);
        t.setTextColor(INK);
        int face = controls[TITLE_FACES + Math.max(0, Math.min(LAST_SIZE, size))];
        t.setTypeface(face != 0 ? art.bold : art.font);
        t.setLetterSpacing(Float.intBitsToFloat(controls[TRACKING + face]));
        t.setGravity(Gravity.CENTER_VERTICAL);
        return t;
    }
    TextView button(String s, Runnable run) {
        TextView b = title(s, 15);
        b.setGravity(Gravity.CENTER);
        b.setPadding(controls[10], 0, controls[10], 0);
        b.setMinHeight(controls[46]);
        b.setBackground(new RippleDrawable(
            android.content.res.ColorStateList.valueOf(0x337effeb), rounded(0x13ffffff, 15), null));
        if (run != null)
            b.setOnClickListener(v -> run.run());
        return b;
    }
    AlertDialog.Builder editorAlert() {
        return new AlertDialog.Builder(owner(), SettingsHub.isDark(this)
            ? android.R.style.Theme_Material_Dialog_Alert : android.R.style.Theme_Material_Light_Dialog_Alert);
    }
    void close() {
        if (legacy != null) return;
        dismissShortcuts();
        if (popup != null)
            popup.dismiss();
        panels.reset();
    }
    int pendingWidget=-1;
    void edit(boolean enabled) {
        panels.edit(enabled);
    }
    TextView row(LinearLayout box, String s, Runnable run) {
        TextView v = button(s, run);
        v.setGravity(Gravity.CENTER_VERTICAL);
        v.setPadding(controls[16], 0, controls[16], 0);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, -2);
        lp.topMargin = controls[6];
        box.addView(v, lp);
        return v;
    }
    void header(LinearLayout box, String heading, String label, Runnable action) {
        LinearLayout bar = new LinearLayout(this);
        bar.setGravity(Gravity.CENTER_VERTICAL);
        TextView t = title(tr(heading), 24);
        t.setMaxLines(1);
        t.setEllipsize(TextUtils.TruncateAt.END);
        bar.addView(t, new LinearLayout.LayoutParams(0, -2, 1));
        if (label != null) {
            bar.addView(button(tr(label), action));
            bar.addView(new Space(this), controls[5], 1);
        }
        bar.addView(button(tr("Done"), this::close));
        box.addView(bar);
        bar.setPadding(0, 0, 0, controls[10]);
    }
    // launch_shell.h. The last two words are refreshed in place on inset changes.
    private static final int SHEET_W = 0, SHEET_H = 1, SHEET_RADIUS = 2, SHEET_STROKE = 3,
        SHEET_PAD = 4, SHEET_GAP = 5, SHEET_TOP = 6, SHEET_BOTTOM = 7;
    private static native float sheetPlan(int[] out, float density, int width, int left, int right,
        int top, int bottom, boolean tall, boolean floating);
    private static native void sheetInsets(int[] out, int gap, int top, int bottom,
        int barTop, int barBottom, int ime);

    void sheet(LinearLayout content, boolean tall, EditText focus) {
        sheet(content, tall, focus, false);
    }
    void sheet(LinearLayout content, boolean tall, EditText focus, boolean floating) {
        sheet(content,tall,focus,floating,null);
    }
    void sheet(LinearLayout content, boolean tall, EditText focus, boolean floating, EditorPalette palette) {
        close();
        Dialog dialog = popup = new Dialog(owner(), palette == null
            ? android.R.style.Theme_Material_NoActionBar : palette.theme());
        Window win = dialog.getWindow();
        win.setBackgroundDrawable(new ColorDrawable(0));
        win.addFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND);
        int[] plan = new int[8];
        win.setDimAmount(sheetPlan(plan, density, surface.getWidth(), surface.left, surface.right,
            surface.top, surface.bottom, tall, floating));
        win.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE
            | (focus == null ? WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN
                             : WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE));
        dialog.setCanceledOnTouchOutside(true);
        FrameLayout parent = new FrameLayout(this);
        parent.setOnClickListener(v -> dialog.dismiss());
        content.setClickable(true);
        if (plan[SHEET_STROKE] != 0) {
            GradientDrawable g = new GradientDrawable();
            g.setColor(palette == null ? 0xfc191c25 : palette.paper);
            g.setCornerRadius(plan[SHEET_RADIUS]);
            g.setStroke(plan[SHEET_STROKE], palette == null ? 0x52ffffff : palette.rule);
            content.setBackground(g);
            int pad = plan[SHEET_PAD];
            content.setPadding(pad, pad, pad, pad);
        }
        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(plan[SHEET_W], plan[SHEET_H], Gravity.CENTER);
        // Center inside the safe area. Centered child margins would shift the
        // whole dialog above the status bar when the IME has a large inset.
        parent.setPadding(0, plan[SHEET_TOP], 0, plan[SHEET_BOTTOM]);
        if (Build.VERSION.SDK_INT >= 30) {
            // Edge-to-edge dialogs no longer resize their content for the IME.
            // The grid can shrink, while the search field stays above the keys.
            win.setDecorFitsSystemWindows(false);
            parent.setOnApplyWindowInsetsListener((v, in) -> {
                Insets bars =
                    in.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
                int keyboard = in.getInsets(WindowInsets.Type.ime()).bottom;
                sheetInsets(plan, plan[SHEET_GAP], surface.top, surface.bottom, bars.top, bars.bottom, keyboard);
                v.setPadding(bars.left, plan[SHEET_TOP], bars.right, plan[SHEET_BOTTOM]);
                return in;
            });
        }
        parent.addView(content, lp);
        parent.setLayoutDirection(language.direction);
        win.setWindowAnimations(0);
        SpringMotion.sheet(content);
        dialog.setContentView(parent);
        dialog.setOnDismissListener(d -> {
            if (popup == dialog)
                popup = null;
        });
        dialog.show();
        win.setLayout(-1, -1);
        if (focus != null) {
            focus.requestFocus();
            focus.post(() -> {
                if (focus.isAttachedToWindow())
                    getSystemService(android.view.inputmethod.InputMethodManager.class)
                        .showSoftInput(focus, 0);
            });
        }
    }
    EditText field(String hint) {
        EditText e = new EditText(this);
        e.setTypeface(art.font);
        e.setLetterSpacing(.008f);
        e.setSingleLine();
        e.setHint(hint);
        e.setHintTextColor(DIM);
        e.setTextSize(16);
        e.setTextColor(INK);
        e.setPadding(controls[14], controls[8], controls[14], controls[8]);
        e.setMinHeight(controls[48]);
        e.setBackground(rounded(0x20000000, 16));
        return e;
    }
    private final Set<Tile> waiting = Collections.newSetFromMap(new WeakHashMap<>());
    // Recently Added and an app's own category can display the same clock.
    // Use one uptime-based Looper deadline per period across all tiles.
    // Invalidate in the animation phase, before this frame's traversal.
    private final class TilePulse implements Choreographer.FrameCallback {
        final int period;
        boolean deferred;
        final ArrayList<Tile> waiting = new ArrayList<>();
        TilePulse(int period) { this.period = period; }

        void add(Tile tile) {
            if (waiting.isEmpty())
                Choreographer.getInstance().postFrameCallbackDelayed(this,
                    period - System.currentTimeMillis() % period);
            waiting.add(tile);
        }
        void remove(Tile tile) {
            if (waiting.remove(tile) && waiting.isEmpty()) {
                Choreographer.getInstance().removeFrameCallback(this);
                deferred = false;
            }
        }
        @Override public void doFrame(long frameTimeNanos) {
            // Avoid an independent software buffer lock for the clock just
            // before the first drag. A stationary finger gets one bounded wait.
            if (this == seconds && !deferred && shelfDown != 0) {
                int delay = LibraryShelf.clockDelay(shelfDown);
                if (delay > 0) {
                    deferred = true;
                    Choreographer.getInstance().postFrameCallbackDelayed(this, delay);
                    return;
                }
            }
            fire();
        }
        void fire() {
            boolean stamp = this == seconds && !deferred && powerBudget.direct;
            deferred = false;
            // Only tiles actually drawn will subscribe for the next tick.
            for (int i = waiting.size() - 1; i >= 0; --i) {
                Tile tile = waiting.remove(i);
                tile.pulse = null;
                if (tile.item != null && tile.item.live && tile.isShown() && tile.hasWindowFocus()) {
                    if (stamp) {
                        shelfTick = SystemClock.uptimeMillis();
                        stamp = false;
                    }
                    tile.invalidate();
                }
            }
        }
    }
    private final TilePulse seconds = new TilePulse(1000), minutes = new TilePulse(60000);

    private final TilePulse[] pulses = {null, seconds, minutes};
    private long shelfDown, shelfTick;
    boolean beginShelfContact(long down) {
        shelfDown = down;
        long tick = shelfTick;
        shelfTick = 0;
        return tick != 0 && LibraryShelf.clockOverlap(tick, down);
    }
    void endShelfContact() {
        shelfDown = 0;
        if (seconds.deferred) {
            Choreographer.getInstance().removeFrameCallback(seconds);
            seconds.fire();
        }
    }

    final class Tile extends View {
        Item item;
        private TilePulse pulse;
        Tile() {
            super(Home.this);
        }
        private void subscribe(TilePulse next) {
            if (pulse == next) return;
            if (pulse != null) pulse.remove(this);
            pulse = next;
            if (pulse != null) pulse.add(this);
        }
        @Override
        protected void onDetachedFromWindow() {
            subscribe(null);
            super.onDetachedFromWindow();
        }
        @Override
        public void onWindowFocusChanged(boolean focused) {
            super.onWindowFocusChanged(focused);
            if (!focused) subscribe(null);
            else if (item != null && item.live) invalidate();
        }
        @Override
        protected void onDraw(Canvas c) {
            if (item == null)
                return;
            if (item.image == null)
                waiting.add(this);
            surface.drawTile(c, item, 0, 0, getWidth(), 1);
            subscribe(item.live && (item.flags & 12) != 0 && isShown() && hasWindowFocus()
                ? pulses[(item.flags >>> (lite() ? 4 : 2)) & 3] : null);
        }
    }
    final class Library extends BaseAdapter {
        final ArrayList<Item> source, visible = new ArrayList<>();
        private Catalog.SearchIndex index;
        boolean rows, forceRows;
        Library(ArrayList<Item> source) {
            this.source = source;
            // LibraryShelf.attach applies the initial filter after the
            // grid, its headings and the visibility rules are in place.
        }
        private void showAll() {
            visible.clear();
            for (Item item : source)
                if (Home.this.visible(item)) visible.add(item);
        }
        void filter(String value, GridView grid) {
            String q = value.isEmpty() ? "" : fold(value.trim());
            if (rows != (forceRows || !q.isEmpty())) {
                rows = forceRows || !q.isEmpty();
                grid.setNumColumns(rows ? 1 : GridView.AUTO_FIT);
                grid.setVerticalSpacing(rows ? 0 : controls[8]);
                grid.setSelection(0);
            }
            // Browsing the shelf needs only the ordered app references.
            // Allocate and pack the native text index once, on first use.
            if (q.isEmpty()) showAll();
            else {
                if (index == null) index = catalog.new SearchIndex(source, false);
                index.find(q, visible);
            }
            notifyDataSetChanged();
        }
        public int getCount() {
            return visible.size();
        }
        public Item getItem(int i) {
            return visible.get(i);
        }
        void select(int i, boolean remember, View row) {
            if (i < 0 || i >= getCount())
                return;
            // Closing the search field can synchronously clear the filter.
            Item selected = getItem(i);
            if (remember)
                catalog.remember(selected);
            launchFrom(selected, LibraryShelf.resultIcon(row, selected));
        }
        public long getItemId(int i) {
            return i;
        }
        public View getView(int i, View old, ViewGroup parent) {
            return LibraryShelf.resultRow(Home.this, parent, old, getItem(i), i, getCount());
        }
    }
    int homeSlot(Item item) {
        return item != null && item.slotOwner == slotOwner ? item.slot : -1;
    }
    void library(boolean keyboard, Item folder) {
        if (folder != null) {
            FolderPages.show(this, folder);
            return;
        }
        panels.open(keyboard ? PanelHost.SEARCH : PanelHost.LIBRARY);
    }
    LibraryShelf populateLibrary(LinearLayout box) {
        ArrayList<Item> sorted = catalog.available(false);
        Library list = new Library(sorted);
        GridView grid = new GridView(this);
        EditText e = field("Search apps");
        e.setImeOptions(EditorInfo.IME_ACTION_SEARCH);
        e.addTextChangedListener(new TextWatcher() {
            public void beforeTextChanged(CharSequence s, int a, int b, int c) {}
            public void onTextChanged(CharSequence s, int a, int b, int c) {
                list.filter(s.toString(), grid);
            }
            public void afterTextChanged(Editable t) {}
        });
        e.setOnEditorActionListener((v, id, key) -> {
            if (!e.getText().toString().trim().isEmpty())
                list.select(0, true, grid.getFirstVisiblePosition() == 0 ? grid.getChildAt(0) : null);
            return true;
        });
        FrameLayout body = new FrameLayout(this);
        grid.setNumColumns(GridView.AUTO_FIT);
        grid.setColumnWidth(controls[75]);
        grid.setStretchMode(GridView.STRETCH_COLUMN_WIDTH);
        grid.setVerticalSpacing(controls[8]);
        grid.setClipToPadding(false);
        grid.setPadding(0, controls[14], 0, controls[12]);
        grid.setOnItemClickListener((p, v, i, id) -> list.select(i, !e.getText().toString().trim().isEmpty(), v));
        grid.setOnItemLongClickListener((p, v, i, id) -> {
            menu(list.getItem(i));
            return true;
        });
        TextView empty = title("No matching apps", 16);
        empty.setGravity(Gravity.CENTER);
        body.addView(grid);
        body.addView(empty);
        grid.setEmptyView(empty);
        grid.setAdapter(list);
        LibraryShelf shelf = new LibraryShelf(this, sorted);
        shelf.attach(box, e, body, list, grid);
        return shelf;
    }
    private void addShortcuts(LinearLayout box, Item item) {
        LauncherApps la = getSystemService(LauncherApps.class);
        if (la == null || !la.hasShortcutHostPermission())
            return;
        LauncherApps.ShortcutQuery q = new LauncherApps.ShortcutQuery()
                                           .setActivity(item.component)
                                           .setPackage(item.component.getPackageName())
                                           .setQueryFlags(LauncherApps.ShortcutQuery.FLAG_MATCH_MANIFEST
                                               | LauncherApps.ShortcutQuery.FLAG_MATCH_DYNAMIC);
        try {
            List<ShortcutInfo> list = la.getShortcuts(q, android.os.Process.myUserHandle());
            if (list == null)
                return;
            for (int i = 0; i < Math.min(3, list.size()); i++) {
                ShortcutInfo shortcut = list.get(i);
                if (!shortcut.isEnabled())
                    continue;
                TextView row = row(box, shortcut.getShortLabel().toString(), null);
                row.setOnClickListener(v -> {
                    Launch origin = capture(v);
                    close();
                    Runnable run = () -> {
                        try {
                            la.startShortcut(shortcut, origin == null ? null : origin.bounds,
                                origin == null ? null : origin.options);
                        } catch (RuntimeException ex) {
                            Toast.makeText(this, "Shortcut unavailable", Toast.LENGTH_SHORT).show();
                        }
                    };
                    if (guard.requires(item))
                        guard.authenticate(run);
                    else
                        run.run();
                });
            }
        } catch (SecurityException | IllegalStateException ignored) {
        }
    }
    // Ordered rows from launch_shell.h. Keep Android object identity, permissions
    // and all checks that need current click-time state on this side.
    private static final int FOLDER_NAME = 0, FOLDER_EDIT = 1, FOLDER_REMOVE = 2, UNGROUP = 3,
        TAKE_OUT = 4, RENAME = 5, CATEGORY = 6, REMOVE = 7, ADD = 8, ICON = 9,
        HIDE_MINI = 10, HIDE_APP = 11, LOCK = 12, SHORTCUTS = 13, INFO = 14,
        UNPIN = 15, PIN = 16, EDIT = 17, CUSTOMIZE = 18, SETTINGS = 19;
    private int[] menuRows;
    private String[] menuLabels;
    private static native int itemMenu(int owner, int dock, boolean topLevel, boolean inFolder,
        boolean folder, boolean hidden, boolean themed, boolean mini, boolean external,
        int[] rows, String[] labels);

    void menu(Item it) {
        int owner = homeSlot(it);
        Item parent = owner < 0 ? null : items.get(owner);
        if (menuRows == null) menuRows = new int[21];
        String[] labels = menuLabels == null ? new String[21] : null;
        int plan = itemMenu(owner, surface.dockCount, parent == it, parent != null && parent.folder(),
            it.folder(), hidden.contains(it.key), themed, it.mini,
            !it.folder() && !it.mini && !it.component.getPackageName().equals(getPackageName()), menuRows, labels);
        if (labels != null) menuLabels = labels;
        int count = plan & 255, translate = plan >>> 8;
        if (count == 0) return;
        LinearLayout box = column();
        header(box, it.name, null, null);
        int pos = menuRows[0];
        for (int i = 1; i < count; ++i) {
            int action = menuRows[i];
            if (action == SHORTCUTS) {
                addShortcuts(box, it);
                continue;
            }
            String text = menuLabels[action];
            if ((translate & (1 << action)) != 0) text = tr(text);
            if (action == FOLDER_NAME) renameRow(box, it, pos, text);
            else {
                if (action == TAKE_OUT) text += parent.name;
                if (action == LOCK && guard.requires(it)) text = menuLabels[20];
                TextView entry = row(box, text, () -> menuAction(it, parent, pos, action));
                if (action == REMOVE || action == FOLDER_REMOVE || action == UNGROUP)
                    entry.setTextColor(0xffff807a);
            }
        }
        LinearLayout outer = column();
        ScrollView scroll = new SpringScroll(this);
        scroll.addView(box);
        outer.addView(scroll);
        EditorPalette palette = new EditorPalette(this);
        palette.sheet(outer,false,null);
        outer.setBackground(GlassPane.wallpaper(this, outer, palette.dark ? 0xc3202028 : 0xe8fafafd, controls[30], .2f));
    }

    private void renameRow(LinearLayout box, Item it, int pos, String text) {
        EditText rename = field("Folder name");
        rename.setFilters(new InputFilter[] {new InputFilter.LengthFilter(30)});
        rename.setText(it.name);
        rename.selectAll();
        box.addView(rename);
        row(box, text, () -> {
            String name = rename.getText().toString().trim();
            if (!name.isEmpty()) items.set(pos, new Item(null, name, null, it.members));
            save();
            close();
        });
    }

    // Capture the action and position, never the reusable menu buffer.
    private void menuAction(Item it, Item folder, int pos, int action) {
        switch (action) {
        case FOLDER_EDIT: catalog.editFolder(it); break;
        case FOLDER_REMOVE: catalog.removeFolder(it); break;
        case UNGROUP:
            if (homeSlot(it) != pos) return;
            // Keep the other pins in place when expanding a dock folder.
            save(false, pinnedCount, pos, it.members);
            close();
            break;
        case TAKE_OUT: FolderPages.takeOut(this, folder, it); break;
        case RENAME: catalog.renameApp(it); break;
        case CATEGORY: catalog.assign(it); break;
        case REMOVE:
        case ADD:
            if (action == REMOVE) hidden.add(it.key);
            else hidden.remove(it.key);
            close();
            arrange();
            break;
        case ICON: art.choose(this, it); break;
        case HIDE_MINI:
            close();
            miniVisible(it, false);
            break;
        case HIDE_APP: catalog.hide(it); break;
        case LOCK: guard.change(it); break;
        case INFO:
            close();
            safe(new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
                Uri.fromParts("package", it.component.getPackageName(), null)));
            break;
        case UNPIN:
            close();
            if (homeSlot(it) == pos) {
                homeOrder.move(this, HomeOrder.UNPIN, pos, 0, false);
                surface.locate(homeSlot(it));
            }
            break;
        case PIN:
            if (surface.dockCount < dockCapacity()) {
                close();
                if (homeSlot(it) == pos)
                    homeOrder.move(this, HomeOrder.PIN, pos, surface.dockCount, false);
                return;
            }
            LinearLayout dock = column();
            header(dock, "Replace in dock", null, null);
            for (int i = 0; i < surface.dockCount; i++) {
                int target = i;
                row(dock, items.get(i).name, () -> {
                    homeOrder.move(this, -8, pos, target, false);
                    close();
                });
            }
            new EditorPalette(this).sheet(dock,false,null);
            break;
        case EDIT:
            close();
            edit(true);
            break;
        case CUSTOMIZE: new Customize(this).show(); break;
        case SETTINGS: settings(); break;
        }
    }
    void group(LinearLayout box, String label, String[] options, int selected,
        java.util.function.IntConsumer choose) {
        group(box, label, options, selected, null, choose);
    }
    private void group(LinearLayout box, String label, String[] options, int first, int[] values,
        java.util.function.IntConsumer choose) {
        TextView caption = title(tr(label), 14);
        caption.setTextColor(DIM);
        caption.setPadding(controls[2], controls[15], 0, controls[8]);
        box.addView(caption);
        LinearLayout bar = new LinearLayout(this);
        for (int i = 0; i < options.length; i++) {
            int value = values == null ? i : values[first + i];
            int index = value < 0 ? ~value : value;
            TextView choice = button(options[i], () -> choose.accept(index));
            choice.setTextSize(14);
            choice.setPadding(controls[2], 0, controls[2], 0);
            if (values == null ? i == first : value < 0) {
                choice.setBackground(rounded(0xffa5f3e4, 16));
                choice.setTextColor(0xff14293b);
            }
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, -2, 1);
            lp.leftMargin = lp.rightMargin = controls[2];
            bar.addView(choice, lp);
        }
        box.addView(bar);
    }
    void toggle(LinearLayout box, String text, String key, boolean state) {
        Switch s = new Switch(this);
        s.setTypeface(art.font);
        s.setText(tr(text));
        s.setTextColor(INK);
        s.setMinHeight(controls[52]);
        s.setTextSize(15);
        s.setChecked(state);
        int slot = 0;
        while (slot < SWITCHES.length && !SWITCHES[slot].equals(key)) ++slot;
        int actions = slot == SWITCHES.length ? 0 : controls[EFFECTS + slot];
        s.setOnCheckedChangeListener((view, value) -> {
            int effect = value ? actions >>> 16 : actions & 0xffff;
            prefs.edit().putBoolean(key, value).apply();
            if ((effect & WALLPAPER) != 0) {
                movingWallpaper = value;
                surface.invalidate();
                return;
            }
            if ((effect & WIDGETS) != 0) widgets = value;
            if ((effect & RESTORE_MASK) != 0 && prefs.getInt("widgetMask", 3) == 0)
                prefs.edit().remove("widgetMask").apply();
            if ((effect & HISTORY) != 0) prefs.edit().remove("history").apply();
            if ((effect & USAGE) != 0) {
                SharedPreferences.Editor ed = prefs.edit();
                for (String pref : prefs.getAll().keySet())
                    if (pref.startsWith("opened.") || pref.startsWith("usage.")) ed.remove(pref);
                ed.apply();
            }
            if ((effect & ICONS) != 0) {
                themed = art.local && value;
                if (value && !art.local) fetchIcons();
                scan();
            }
            if ((effect & LABELS) != 0) labels = value;
            if ((effect & MOTION) != 0) refreshMotion();
            surface.layoutScene((effect & REBAKE) != 0);
            if ((effect & WIDGETS) != 0) settings();
        });
        box.addView(s);
    }
    void applyOptions() {
        prefs.edit().putInt("columns", columns).putInt("palette", palette).putInt("size", percent).apply();
        surface.layoutScene(true);
        appearance();
    }
    void settings() {
        if (tool!=null) new SettingsHub(this).show();
        else {
            close();
            safe(new Intent(this,MiniTask.Settings.class));
        }
    }
    private static native void optionRows(int percent, int columns, int palette, int[] rows);
    private final int[] optionValues = new int[14];

    void appearance() {
        LinearLayout sheet = column(), box = column();
        header(sheet, "Appearance", null, null);
        ScrollView scroll = new SpringScroll(this);
        scroll.addView(box);
        sheet.addView(scroll, new LinearLayout.LayoutParams(-1, 0, 1));
        optionRows(percent, columns, palette, optionValues);
        group(box, "Wallpaper", new String[] {"Tide", "Dusk", "Jade", "Iris", "Night"}, 0, optionValues, i -> {
            palette = i;
            applyOptions();
        });
        if (art.starters)
            art.starters(this, box);
        toggle(box, "Moving wallpaper", "movingWallpaper", movingWallpaper);
        row(box, tr("Choose a photo"), () -> {
            Intent photo = new Intent(Intent.ACTION_OPEN_DOCUMENT)
                               .addCategory(Intent.CATEGORY_OPENABLE)
                               .setType("image/*");
            try {
                owner().startActivityForResult(photo, 11);
            } catch (ActivityNotFoundException ex) {
                Toast.makeText(this, "No image picker", Toast.LENGTH_SHORT).show();
            }
        });
        row(box, "Liquid Ass    ›", glass::panel);
        group(box, "Icon size", new String[] {"80%", "90%", "100%", "110%", "120%"}, 5, optionValues, i -> {
            percent = i;
            applyOptions();
        });
        toggle(box, "Original icon pack", "icons", prefs.getBoolean("icons", true));
        group(
            box, "Home columns", new String[] {"Auto", "4", "5", "6"}, 10, optionValues, i -> {
                columns = i;
                applyOptions();
            });
        toggle(box, "Clock and calendar", "widgets", widgets);
        if (widgets) {
            row(box, slots.slotTitle(0), () -> slots.change(0));
            row(box, slots.slotTitle(1), () -> slots.change(1));
        }
        toggle(box, "App names", "labels", labels);
        toggle(box, "Reduce motion", "reduced", prefs.getBoolean("reduced", false));
        toggle(box, "Scale labels with icons", "flexible", prefs.getBoolean("flexible", true));
        toggle(box, "Blur effects", "blur", prefs.getBoolean("blur", true));
        toggle(box, "Add new apps to Home", "add", prefs.getBoolean("add", true));
        toggle(box, "Auto Arrange Home Screen", "arrange", prefs.getBoolean("arrange", false));
        new EditorPalette(this).sheet(sheet,true,null);
    }
    private static final int REQUEST_HOME = 273;
    void chooseDefault() {
        close();
        if (Build.VERSION.SDK_INT >= 29) {
            RoleManager r = getSystemService(RoleManager.class);
            if (r != null && r.isRoleAvailable(RoleManager.ROLE_HOME)
                && !r.isRoleHeld(RoleManager.ROLE_HOME)) {
                try {
                    owner().startActivityForResult(r.createRequestRoleIntent(RoleManager.ROLE_HOME), REQUEST_HOME);
                    return;
                } catch (ActivityNotFoundException | SecurityException ignored) {
                    // Some vendors expose the role but only allow changes in Settings.
                }
            }
        }
        safe(new Intent(Settings.ACTION_HOME_SETTINGS));
    }
    @Override
    public void onRequestPermissionsResult(int code, String[] permissions, int[] result) {
        super.onRequestPermissionsResult(code, permissions, result);
        if (code==WidgetBoard.READ_EVENTS && slots!=null) { slots.tick(); return; }
        controlActions.permission(this, code, result);
    }
    @Override
    protected void onActivityResult(int code, int result, Intent data) {
        super.onActivityResult(code, result, data);
        if (legacy != null) {
            guard.result(code, result);
            return;
        }
        toolResult(code,result,data);
    }
    void toolResult(int code,int result,Intent data) {
        if (code == IconEditor.REQUEST) {
            if (result == RESULT_OK && data != null) {
                String key = data.getStringExtra("component");
                for (Item app : apps) if (app.key.equals(key)) {
                    iconChanged(app);
                    return;
                }
                scan();
            }
            return;
        }
        if (code == ThemePicker.IMPORT) {
            if (result == RESULT_OK && data != null && data.getData() != null)
                ThemePicker.importFile(this, data.getData());
            return;
        }
        if (StyleFiles.result(this,code,result,data)) return;
        if (code == LauncherFonts.PICK) {
            LauncherFonts.result(this,result,data);
            return;
        }
        if (code == Textures.PICK) {
            textures.result(this,result,data);
            return;
        }
        if (code == REQUEST_HOME) {
            if (!new SettingsHub(this).isDefaultHome()) {
                popup = new AlertDialog.Builder(owner())
                    .setTitle("GlassyAss isn’t your Home app yet")
                    .setMessage("Choose GlassyAss as the default Home app in Android settings to use it when you press Home.")
                    .setPositiveButton("Home settings", (dialog, which) -> safe(new Intent(Settings.ACTION_HOME_SETTINGS)))
                    .setNegativeButton("Not now", null)
                    .setOnDismissListener(dialog -> { if (popup == dialog) popup = null; }).show();
            }
            return;
        }
        if (slots.result(code, result, data) || guard.result(code, result))
            return;
        if ((code != 11 && code != 911) || result != RESULT_OK || data == null || data.getData() == null)
            return;
        String destination = code == 911 ? "control-image" : "wallpaper";
        Uri uri = data.getData();
        optics.execute(() -> {
            try {
                BitmapFactory.Options o = new BitmapFactory.Options();
                o.inJustDecodeBounds = true;
                try (InputStream stream = getContentResolver().openInputStream(uri)) {
                    BitmapFactory.decodeStream(stream, null, o);
                }
                if (o.outWidth <= 0 || o.outHeight <= 0)
                    throw new IOException();
                o.inJustDecodeBounds = false;
                o.inSampleSize = 1;
                while (Math.max(o.outWidth, o.outHeight) / o.inSampleSize > 3000) o.inSampleSize *= 2;
                Bitmap image;
                try (InputStream stream = getContentResolver().openInputStream(uri)) {
                    image = BitmapFactory.decodeStream(stream, null, o);
                }
                if (image == null)
                    throw new IOException();
                File temp = new File(getFilesDir(), "new-" + destination);
                try (OutputStream out = new FileOutputStream(temp)) {
                    if (!image.compress(Bitmap.CompressFormat.JPEG, 93, out))
                        throw new IOException();
                } finally {
                    image.recycle();
                }
                if (!temp.renameTo(new File(getFilesDir(), destination)))
                    throw new IOException();
                ui.post(() -> {
                    if (ptr != 0) {
                        if (code == 911)
                            controlBackground.changed(this);
                        else {
                            palette = -1;
                            applyOptions();
                        }
                    }
                });
            } catch (IOException | RuntimeException | OutOfMemoryError ex) {
                ui.post(() -> {
                    if (ptr != 0)
                        Toast.makeText(this, "Unable to open that photo", Toast.LENGTH_SHORT).show();
                });
            }
        });
    }
}
