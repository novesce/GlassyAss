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
import java.nio.*;
import java.text.*;
import java.util.*;
import java.util.concurrent.*;
import org.json.*;

// Android owns activity resolution, permissions, bitmap uploads and text shaping.
// The C core emits one retained command buffer in device pixels.
public final class Home extends Activity {
    static {
        System.loadLibrary("glassyass");
    }
    static native float[] dial(boolean icon);
    static native float[] monthLayout(int first, int days, float header, int width, int height);
    static native int[] order(int[] codes, int columns, int dock);
    static native int googleRank(String name);
    static native boolean iconCrop(Bitmap bitmap, int[] crop);
    static native long create();
    private static native void trimOptics();
    static native void destroy(long ptr);
    static native void size(
        long ptr, int[] profile, float density, int count, boolean reduced, byte[] folders);
    static native int boundaries(long ptr);
    static native int panelMotion(long ptr, int action, int edges, int current, float start, int slop,
        float dx, float dy, long ms, float[] result);
    static native void releaseVelocity(long ptr, int speed);
    static native float pull(float ratio);
    static native float pullReturn(float seconds);
    static native int folderPixel(int raw, int width, int pages);
    static native int[] releasePage(int start, int pages, int width, int raw, float delta, float travel,
        int velocity, float density, int slop, boolean tablet);
    static native int touch(long ptr, int action, float x, float y, long time, int[] pair);
    static native int scene(long ptr, ByteBuffer out);
    static native boolean blurPanel(Bitmap base);
    static native boolean iconRim(Bitmap output, float density, int[] tuning);
    static native boolean rim(Bitmap output, float radius, float density, int color, boolean control);
    static native boolean lens(
        Bitmap base, Bitmap glass, int pad, float radius, float depth, float density, int[] tuning);
    static native boolean sceneCache(String dir, int[] key, Bitmap bg, Bitmap glass, boolean store);
    static native boolean bake(
        Bitmap base, Bitmap glass, float density, int[] profile, int palette, int[] tuning);

    static final class Item {
        final String key, original, style;
        String name, filter, section;
        long installed;
        int category = ApplicationInfo.CATEGORY_UNDEFINED;
        final ComponentName component;
        Bitmap image;
        boolean game, live;
        final ArrayList<Item> members;
        String label;
        Item(ComponentName activity, String name, Bitmap image, ArrayList<Item> members) {
            this.name = original = name;
            style = activity == null ? "" : Artwork.style(activity.getPackageName());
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
    final Runnable refresh = () -> scan();
    SharedPreferences prefs;
    Surface surface;
    WidgetSlots slots;
    PanelHost panels;
    Guard guard;
    long ptr;
    float density;
    int columns, palette, percent;
    volatile int revision;
    private String[] defaultHandlers;
    Artwork art;
    GlassOptions glass;
    boolean themed;
    boolean widgets, labels, reduced;
    Dialog popup;
    private long resumeUntil;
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
        set.setInterpolator(new android.view.animation.DecelerateInterpolator(1.5f));
        slots.startAnimation(set);
    }
    @Override public void onWindowFocusChanged(boolean focus) {
        super.onWindowFocusChanged(focus);
        if (focus && slots != null) {
            SettingsHub.applyNavigation(this);
            resumeMotion();
        }
    }
    @Override public boolean dispatchTouchEvent(MotionEvent e) {
        if (e.getActionMasked() == MotionEvent.ACTION_DOWN && slots != null && slots.getAnimation() != null)
            slots.clearAnimation();
        return super.dispatchTouchEvent(e);
    }
    final BroadcastReceiver packages = new BroadcastReceiver() {
        public void onReceive(Context c, Intent i) {
            if (Intent.ACTION_PACKAGE_REMOVED.equals(i.getAction())
                && i.getBooleanExtra(Intent.EXTRA_REPLACING, false))
                return;
            ui.removeCallbacks(refresh);
            ui.postDelayed(refresh, 200);
        }
    };
    final BroadcastReceiver clock = new BroadcastReceiver() {
        public void onReceive(Context c, Intent i) {
            surface.syncTime();
        }
    };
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
    @Override
    public void onCreate(Bundle state) {
        super.onCreate(state);
        density = getResources().getDisplayMetrics().density;
        prefs = getSharedPreferences("home", MODE_PRIVATE);
        columns = prefs.getInt("columns", 0);
        percent = prefs.getInt("size", 100);
        art = new Artwork(this);
        palette = prefs.getInt("palette", art.local ? Artwork.STARTER + 3 : 4);
        if (!art.local && palette >= Artwork.STARTER)
            palette = 4;
        themed = art.local && prefs.getBoolean("icons", true);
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
        surface = new Surface(this);
        slots = new WidgetSlots(this, state);
        guard = new Guard(this);
        panels = new PanelHost(this);
        setContentView(panels);
        if (Build.VERSION.SDK_INT >= 33)
            getOnBackInvokedDispatcher().registerOnBackInvokedCallback(
                android.window.OnBackInvokedDispatcher.PRIORITY_DEFAULT, this::onBackPressed);
        IntentFilter changes = new IntentFilter();
        changes.addAction(Intent.ACTION_PACKAGE_ADDED);
        changes.addAction(Intent.ACTION_PACKAGE_REMOVED);
        changes.addAction(Intent.ACTION_PACKAGE_CHANGED);
        changes.addDataScheme("package");
        registerReceiver(packages, changes);
        IntentFilter time = new IntentFilter(Intent.ACTION_TIME_TICK);
        time.addAction(Intent.ACTION_TIME_CHANGED);
        time.addAction(Intent.ACTION_TIMEZONE_CHANGED);
        time.addAction(Intent.ACTION_DATE_CHANGED);
        registerReceiver(clock, time);
        IntentFilter unlock = new IntentFilter(Intent.ACTION_USER_PRESENT);
        unlock.addAction(Intent.ACTION_SCREEN_OFF);
        registerReceiver(presence, unlock);
        loaded("created", launchNs);
    }
    @Override
    protected void onStart() {
        super.onStart();
        slots.start();
    }
    @Override
    protected void onStop() {
        slots.stop();
        releaseWorkingSet();
        super.onStop();
    }
    @Override
    public void onTrimMemory(int level) {
        super.onTrimMemory(level);
        if (surface != null)
            releaseWorkingSet();
    }
    private void releaseWorkingSet() {
        surface.releasePages();
        LauncherRim.trim();
        if (!optics.isShutdown())
            optics.execute(Home::trimOptics);
    }
    @Override
    protected void onSaveInstanceState(Bundle out) {
        super.onSaveInstanceState(out);
        slots.save(out);
    }
    @Override
    protected void onResume() {
        super.onResume();
        SettingsHub.applyNavigation(this);
        boolean oldMotion = reduced;
        reduced = prefs.getBoolean("reduced", false)
            || Settings.Global.getFloat(getContentResolver(), Settings.Global.ANIMATOR_DURATION_SCALE, 1)
                == 0;
        surface.syncTime();
        // Insets, size, settings and inventory changes own relayout. A
        // normal return from an app must preserve already rendered folders.
        if (oldMotion != reduced || surface.wallpaper == null)
            surface.layoutScene(false);
    }
    @Override
    protected void onPause() {
        slots.clearAnimation();
        surface.cancel();
        super.onPause();
    }
    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        guard.cancelPending();
        if (popup != null && popup.isShowing())
            popup.dismiss();
        else if (!panels.reset())
            surface.event(5, 0, 0, 0);
    }
    @Override
    public void onBackPressed() {
        if (!panels.back())
            surface.event(5, 0, 0, 0);
    }
    @Override
    protected void onDestroy() {
        guard.cancelPending();
        panels.reset();
        surface.generation++;
        unregisterReceiver(presence);
        unregisterReceiver(clock);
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
    static int role(String pkg) {
        String style = Artwork.style(pkg);
        if (style.equals("call_icon"))
            return 0;
        if (style.equals("message_icon"))
            return 1;
        if (pkg.endsWith(".webview.shell") || pkg.contains(".fenix") || pkg.contains(".firefox")
            || pkg.endsWith(".browser") || pkg.endsWith(".sbrowser") || pkg.endsWith(".chrome"))
            return 2;
        if (style.equals("store_icon"))
            return 3;
        return 4;
    }
    private void shortcut(IconCache cache, ArrayList<Item> list, String id, String name, String key, int edge) {
        ComponentName cn = new ComponentName(getPackageName(), id);
        Bitmap icon = cache.get(id, key);
        if (icon == null) {
            icon = art.render(key, getDrawable(R.drawable.launcher), edge);
            cache.put(id, key, icon);
        }
        list.add(new Item(cn, name, icon, null));
    }
    static int rank(Item it) {
        switch (it.component.getClassName()) {
            case "HomeSettings":
                return 0;
            case "Forecast":
                return 1;
            case "Themes":
                return 6;
            case "Security":
                return 8;
            case "GamePicks":
                return 9;
            case "Controls":
                return 10;
            case "Library":
                return 11;
            case "Calculator":
                return 4;
        }
        switch (it.style) {
            case "weather_icon":
                return 1;
            case "calendar_icon":
                return 2;
            case "photos_icon":
                return 3;
            case "calculator_icon":
                return 4;
            case "ic_clock_adaptive":
                return 5;
            case "voice_icon":
                return 16;
            case "music_icon":
                return 17;
            case "contact_icon":
                return 19;
        }
        String k = it.component.getPackageName();
        if (k.contains("reminder") || k.endsWith(".tasks"))
            return 18;
        if (k.equals("com.instagram.android"))
            return 13;
        if (k.equals("com.zhiliaoapp.musically") || k.equals("com.ss.android.ugc.trill"))
            return 14;
        if (k.equals("org.telegram.messenger"))
            return 15;
        return 50;
    }
    // When a device has several activities for one role, give the stock
    // replacement to just one. Keep the other apps recognizable in search.
    private Map<String, ResolveInfo> themedActivities(List<ResolveInfo> visible, String[] handlers) {
        Map<String, ResolveInfo> chosen = new HashMap<>();
        Map<String, Integer> scores = new HashMap<>();
        String sms = handlers[1], dial = handlers[0];
        for (ResolveInfo ri : visible) {
            ActivityInfo activity = ri.activityInfo;
            if (activity == null || !activity.exported)
                continue;
            String pkg = activity.packageName;
            String style = Artwork.style(pkg);
            if (style.isEmpty() || pkg.equals("com.sec.android.app.popupcalculator")
                || (googleRank(pkg) >= 0 && !style.equals("photos_icon")))
                continue;
            int score = googleRank(pkg) >= 0                                   ? 3
                : pkg.equals(sms) || pkg.equals(dial)                          ? 0
                : pkg.startsWith("com.sec.") || pkg.startsWith("com.samsung.") ? 1
                                                                               : 2;
            if (score < scores.getOrDefault(style, 4)) {
                scores.put(style, score);
                chosen.put(style, ri);
            }
        }
        return chosen;
    }
    // Only the icons worker accesses ResolveInfo. It publishes immutable
    // bitmaps to the UI in batches, tagged with the inventory generation.
    private static final class Pending {
        final Item item;
        final ResolveInfo info;
        final String style;
        final long stamp;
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
            "com.android.vending", resolved(new Intent(Intent.ACTION_SENDTO, Uri.parse("mailto:")))};
    }
    void scan() {
        int version = ++revision;
        boolean usePack = themed;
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
            String[] roles = handlers();
            Map<String, ResolveInfo> defaults = usePack ? themedActivities(visible, roles) : Collections.emptyMap();
            loaded("query", scanning);
            int budget = Math.min(32 * 1024 * 1024, (int) (Runtime.getRuntime().maxMemory() / 9));
            int edge =
                Math.min(dp(76), Math.max(48, (int) Math.sqrt(budget / 4f / Math.max(1, visible.size()))));
            try (IconCache cache = new IconCache(this, edge, usePack)) {
                collect(version, usePack, scanning, pm, visible, roles, defaults, edge, cache);
            } finally {
                android.os.Process.setThreadPriority(android.os.Process.THREAD_PRIORITY_BACKGROUND);
            }
        });
    }
    private void collect(int version, boolean usePack, long scanning, PackageManager pm, List<ResolveInfo> visible,
        String[] roles, Map<String, ResolveInfo> defaults, int edge, IconCache cache) {
        ArrayList<Item> result = new ArrayList<>();
        LinkedHashMap<String, Pending> pending = new LinkedHashMap<>();
        Map<String, PackageInfo> packages = new HashMap<>();
        Set<ComponentName> found = new HashSet<>();
        Map<String, ?> settings = prefs.getAll();
        int hits = 0;
        for (ResolveInfo ri : visible) {
            if (version != revision || Thread.currentThread().isInterrupted())
                return;
            ActivityInfo info = ri.activityInfo;
            if (info == null || !info.exported || info.packageName.equals(getPackageName()))
                continue;
            ComponentName key = new ComponentName(info.packageName, info.name);
            if (!found.add(key))
                continue;
            String label;
            try {
                label = ri.loadLabel(pm).toString().trim();
            } catch (RuntimeException ignored) {
                label = info.packageName;
            }
            String type = Artwork.style(info.packageName);
            if (defaults.get(type) != ri)
                type = "";
            if (type.equals("photos_icon"))
                label = "Photos";
            if (usePack)
                type = prefs.getString("icon." + key.flattenToString(), type);
            PackageInfo pkg = packages.computeIfAbsent(info.packageName, name -> {
                try {
                    return pm.getPackageInfo(name, 0);
                } catch (PackageManager.NameNotFoundException | SecurityException ignored) {
                    return null;
                }
            });
            long stamp = pkg == null ? 0 : pkg.lastUpdateTime;
            Item entry = new Item(key, label, cache.get(ri, type, stamp), null);
            entry.live = type.equals(entry.style);
            entry.installed = pkg == null ? 0 : pkg.firstInstallTime;
            entry.category = info.applicationInfo.category;
            entry.game = entry.category == ApplicationInfo.CATEGORY_GAME;
            if (entry.image == null)
                pending.put(entry.key, new Pending(entry, ri, type, stamp));
            else
                hits++;
            result.add(entry);
        }
        shortcut(cache, result, "HomeSettings", "Settings Launcher", "launcher_settings_icon", edge);
        if (result.stream().noneMatch(it -> it.style.equals("weather_icon")))
            shortcut(cache, result, "Forecast", "Weather", "weather_icon", edge);
        if (result.stream().noneMatch(it -> it.style.equals("calculator_icon")))
            shortcut(cache, result, "Calculator", "Calculator", "calculator_icon", edge);
        shortcut(cache, result, "Themes", "Themes", "ic_theme_pack", edge);
        shortcut(cache, result, "Security", "App Lock", "ic_app_lock", edge);
        shortcut(cache, result, "GamePicks", "Game Picks", "ic_game_hub", edge);
        shortcut(cache, result, "Controls", "Control Center", "ic_control_center", edge);
        shortcut(cache, result, "Library", "App Picks", "ic_app_hub", edge);
        for (Item item : result) {
            Object custom = settings.get("name." + item.key);
            if (custom instanceof String) {
                item.name = (String) custom;
                item.filter = fold(item.name);
            }
        }
        if (traceLoad)
            loaded("metadata hits=" + hits + " misses=" + pending.size(), scanning);
        ArrayList<Item> discovered = new ArrayList<>(result);
        Catalog.sort(this, result);
        // A hot launch doesn't render any new icons. On a cold launch,
        // finish only the dock and first page before publishing the inventory.
        if (!pending.isEmpty()) {
            for (String key : frontKeys(result)) {
                if (version != revision || Thread.currentThread().isInterrupted())
                    return;
                Pending job = pending.remove(key);
                if (job != null) {
                    job.item.image = decode(job, pm, edge, cache);
                    job.item.image.prepareToDraw();
                }
            }
        }
        loaded("front", scanning);
        Runnable publish = () -> bind(version, result, discovered, roles);
        if (version == 1) {
            firstCatalog = publish;
            ui.post(this::presentCatalog);
        } else
            ui.post(publish);
        android.os.Process.setThreadPriority(android.os.Process.THREAD_PRIORITY_BACKGROUND);
        // Offscreen bitmaps arrive without rebuilding the model or resetting a swipe.
        ArrayList<Pending> rest = new ArrayList<>(pending.values());
        for (int i = 0; i < rest.size(); i += 12) {
            final int first = i;
            Bitmap[] batch = new Bitmap[Math.min(12, rest.size() - i)];
            for (int n = 0; n < batch.length; n++) {
                if (version != revision || Thread.currentThread().isInterrupted())
                    return;
                batch[n] = decode(rest.get(i + n), pm, edge, cache);
            }
            ui.post(() -> {
                if (ptr == 0 || revision != version)
                    return;
                for (int n = 0; n < batch.length; n++)
                    rest.get(first + n).item.image = batch[n];
                surface.releasePages();
                surface.invalidate();
                for (Tile tile : waiting)
                    if (tile.item != null && tile.item.image != null)
                        tile.invalidate();
                waiting.removeIf(tile -> tile.item == null || tile.item.image != null);
            });
        }
        loaded("icons", scanning);
    }
    private Bitmap decode(Pending job, PackageManager pm, int edge, IconCache cache) {
        try {
            Bitmap b = art.application(pm, job.info, job.style, edge);
            if (b != null) {
                cache.put(job.info, job.style, job.stamp, b);
                return b;
            }
        } catch (RuntimeException ignored) {
            // A package may disappear during a scan. Do not cache the fallback.
        }
        return art.render("", pm.getDefaultActivityIcon(), edge);
    }
    private Set<String> frontKeys(List<Item> result) {
        LinkedHashSet<String> front = new LinkedHashSet<>();
        try {
            JSONArray order = new JSONArray(prefs.getString("order", "[]"));
            for (int i = 0; i < Math.min(28, order.length()); i++) {
                JSONObject folder = order.optJSONObject(i);
                JSONArray members = folder == null ? null : folder.optJSONArray("apps");
                if (members == null)
                    front.add(order.optString(i));
                else
                    for (int j = 0; j < Math.min(4, members.length()); j++)
                        front.add(members.optString(j));
            }
        } catch (JSONException ignored) { }
        if (front.isEmpty()) {
            // Initial setup, before there is a saved placement.
            for (Item item : result)
                if (rank(item) < 50 || role(item.component.getPackageName()) < 4)
                    front.add(item.key);
            for (Item item : result) {
                if (front.size() >= 24)
                    break;
                front.add(item.key);
            }
        }
        return front;
    }
    private void bind(int version, ArrayList<Item> result, ArrayList<Item> discovered, String[] roles) {
        if (ptr == 0 || revision != version)
            return;
        if (surface.getWidth() == 0) {
            // Initial placement needs the measured dock, including on tablets.
            surface.addOnLayoutChangeListener(new View.OnLayoutChangeListener() {
                @Override public void onLayoutChange(View v, int l, int t, int r, int b,
                    int oldL, int oldT, int oldR, int oldB) {
                    v.removeOnLayoutChangeListener(this);
                    bind(version, result, discovered, roles);
                }
            });
            return;
        }
        if (popup != null && !apps.isEmpty())
            popup.dismiss();
        Set<String> previous = prefs.getStringSet("known", Collections.emptySet());
        if (!prefs.getBoolean("add", true) && prefs.contains("order"))
            for (Item it : result)
                if (!previous.contains(it.key))
                    hidden.add(it.key);
        HashSet<String> known = new HashSet<>();
        for (Item it : result) known.add(it.key);
        if (!previous.equals(known))
            prefs.edit().putStringSet("known", known).apply();
        if (version != 1 && !panels.editing())
            panels.reset();
        apps.clear();
        apps.addAll(result);
        defaultHandlers = roles;
        catalog.scanned(discovered);
        arrange();
        loaded("arranged", launchNs);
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
        items.clear();
        LinkedHashMap<String, Item> map = new LinkedHashMap<>();
        for (Item app : apps)
            if (!hidden.contains(app.key) && !concealed.contains(app.key))
                map.put(app.key, app);
        JSONArray order;
        try {
            order = new JSONArray(prefs.getString("order", "[]"));
        } catch (JSONException e) {
            order = new JSONArray();
        }
        for (int i = 0; i < order.length(); i++) {
            JSONObject folder = order.optJSONObject(i);
            if (folder == null) {
                Item app = map.remove(order.optString(i));
                if (app != null)
                    items.add(app);
            } else {
                ArrayList<Item> group = new ArrayList<>();
                JSONArray content = folder.optJSONArray("apps");
                if (content != null)
                    for (int k = 0; k < content.length(); k++) {
                        Item app = map.remove(content.optString(k));
                        if (app != null)
                            group.add(app);
                    }
                if (group.size() == 1)
                    items.add(group.get(0));
                if (group.size() > 1)
                    items.add(new Item(null, folder.optString("name", "Folder"), null, group));
            }
        }
        ArrayList<Item> rest = new ArrayList<>(map.values());
        if (order.length() == 0)
            defaults(rest);
        else
            items.addAll(rest);
        save();
    }
    String resolved(Intent intent) {
        ResolveInfo info = getPackageManager().resolveActivity(intent, PackageManager.MATCH_DEFAULT_ONLY);
        return info != null && info.activityInfo != null ? info.activityInfo.packageName : "";
    }
    void defaults(ArrayList<Item> rest) {
        int columns = surface.gridColumns, dock = surface.dockCount;
        int mail = dock == 5 ? 1 : dock >= 6 ? 4 : -1;
        int camera = dock >= 5 ? dock == 5 ? 4 : 5 : -1;
        String[] handlers = defaultHandlers == null ? handlers() : defaultHandlers.clone();
        String mailApp = "";
        if (mail >= 0) {
            mailApp = handlers[4];
            String preferred = mailApp;
            if (rest.stream().noneMatch(it -> preferred.equals(it.component.getPackageName()))) {
                for (Item app : rest)
                    if (app.style.equals("mail_icon")) {
                        mailApp = app.component.getPackageName();
                        break;
                    }
            }
            if (mail == 1)
                handlers[1] = mailApp;
        }
        ArrayList<Item> google = new ArrayList<>(), games = new ArrayList<>();
        boolean otherPhotos = rest.stream().anyMatch(
            it -> it.style.equals("photos_icon") && googleRank(it.component.getPackageName()) < 0);
        for (Item it : rest) {
            String pkg = it.component.getPackageName();
            if (!pkg.equals(mailApp) && googleRank(pkg) >= 0
                && (otherPhotos || !it.style.equals("photos_icon")))
                google.add(it);
            else if (it.game && games.size() < 4)
                games.add(it);
        }
        if (google.size() >= 2) {
            google.sort(Comparator.comparingInt(it -> googleRank(it.component.getPackageName())));
            rest.removeAll(google);
            rest.add(new Item(null, "Google", null, google));
        }
        if (games.size() >= 2) {
            rest.removeAll(games);
            rest.add(new Item(null, "Games", null, games));
        }
        int[] hints = new int[rest.size()];
        for (int i = 0; i < hints.length; i++) {
            Item it = rest.get(i);
            if (it.folder()) {
                hints[i] = it.name.equals("Google") ? 1700 : 2200;
                continue;
            }
            String pkg = it.component.getPackageName();
            int role = role(pkg.toLowerCase(Locale.ROOT));
            if (role == 4 || role == mail)
                role = -1;
            if (camera >= 0 && it.style.equals("camera_icon"))
                role = camera;
            if (mail >= 0 && pkg.equals(mailApp))
                role = mail;
            for (int j = 0; j < 4; j++)
                if (handlers[j].equals(pkg))
                    role = j;
            int score = role >= 0 && role < 4 && handlers[role].equals(pkg) ? 0
                : pkg.equals("org.mozilla.fenix")                           ? 1
                : pkg.startsWith("com.samsung.")                            ? 2
                : pkg.endsWith(".webview.shell")                            ? 99
                                                                            : 5;
            int priority = pkg.startsWith("com.samsung.") || pkg.startsWith("com.sec.") ? 0 : 1;
            hints[i] = role >= 0 ? role * 100 + score : (10 + rank(it)) * 100 + priority;
        }
        for (int i : order(hints, columns, dock)) items.add(rest.get(i));
    }
    void restoreLayout() {
        new AlertDialog.Builder(this)
            .setTitle("Restore home layout?")
            .setMessage("Recreate the dock, folders and pages from your installed apps. This replaces your "
                + "manual arrangement.")
            .setNegativeButton("Cancel", null)
            .setPositiveButton("Restore",
                (d, w) -> {
                    prefs.edit()
                        .remove("order")
                        .putBoolean("arrange", false)
                        .putInt("columns", 0)
                        .putInt("size", 100)
                        .putBoolean("widgets", true)
                        .remove("widgetMask")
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
    void save() {
        JSONArray order = new JSONArray();
        try {
            for (Item app : items) {
                if (!app.folder()) {
                    order.put(app.key);
                    continue;
                }
                JSONArray children = new JSONArray();
                for (Item child : app.members) children.put(child.key);
                order.put(new JSONObject().put("name", app.name).put("apps", children));
            }
        } catch (JSONException e) {
            throw new IllegalStateException(e);
        }
        prefs.edit()
            .putString("order", order.toString())
            .putStringSet("hidden", new HashSet<>(hidden))
            .apply();
        surface.layoutScene(false);
    }
    void safe(Intent intent) {
        safe(intent, null);
    }
    private void safe(Intent intent, Rect icon) {
        try {
            if (icon == null)
                startActivity(intent);
            else {
                intent.setSourceBounds(icon);
                boolean motion = !reduced && prefs.getBoolean("remote_animation", true);
                ActivityOptions options = motion
                    ? ActivityOptions.makeScaleUpAnimation(surface, icon.left, icon.top, icon.width(), icon.height())
                    : ActivityOptions.makeCustomAnimation(this, 0, 0);
                startActivity(intent, options.toBundle());
            }
        } catch (ActivityNotFoundException | SecurityException e) {
            Toast.makeText(this, "No available app for this action", Toast.LENGTH_SHORT).show();
        }
    }
    boolean visible(Item app) {
        return !concealed.contains(app.key);
    }
    void launch(Item it) { launch(it, null); }
    private void launch(Item it, Rect icon) {
        if (!visible(it))
            return;
        if (!it.folder() && guard.requires(it)) {
            guard.authenticate(() -> open(it, null));
            return;
        }
        open(it, icon);
    }
    private void open(Item it, Rect icon) {
        if (!visible(it))
            return;
        if (!it.folder() && prefs.getBoolean("suggest", true))
            catalog.opened(it);
        if (it.folder())
            library(false, it);
        else if (it.component.getPackageName().equals(getPackageName())) {
            switch (it.component.getClassName()) {
                case "HomeSettings":
                    settings();
                    break;
                case "Themes":
                    glass.panel();
                    break;
                case "Library":
                    library(false, null);
                    break;
                case "Calculator":
                    Calculator.show(this);
                    break;
                case "Forecast":
                    safe(new Intent(Intent.ACTION_VIEW, Uri.parse("https://weather.com/")));
                    break;
                case "Security":
                    guard.panel();
                    break;
                case "GamePicks": {
                    ArrayList<Item> games = new ArrayList<>();
                    for (Item app : apps)
                        if (app.game && visible(app))
                            games.add(app);
                    library(false, new Item(null, "Games", null, games));
                    break;
                }
                case "Controls":
                    controls();
                    break;
            }
        } else {
            // A launcher entry point must start or resume the app's own task.
            // Some splash activities finish immediately when nested in Home.
            safe(Intent.makeMainActivity(it.component).addFlags(
                Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_RESET_TASK_IF_NEEDED), icon);
        }
    }
    void controls() {
        new ControlPanel(this).show();
    }
    void action(int code, int[] match) {
        if (code >= 0) {
            if (code < items.size())
                launch(items.get(code), surface.iconBounds(code));
            return;
        }
        int a = match[0], b = match[1];
        switch (code) {
            case -2:
            case -3: {
                String type = code == -2 ? "ic_clock_adaptive" : "calendar_icon";
                for (Item it : apps)
                    if (type.equals(it.style)) {
                        if (!visible(it))
                            return;
                        launch(it);
                        return;
                    }
                if (code == -2)
                    safe(new Intent(AlarmClock.ACTION_SHOW_ALARMS));
                else
                    safe(new Intent(Intent.ACTION_VIEW,
                        Uri.parse("content://com.android.calendar/time/" + System.currentTimeMillis())));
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
                if (a >= 0 && a < items.size())
                    menu(items.get(a));
                break;
            case -15:
            case -8:
            case -9:
                if (a < 0 || b < 0 || a >= items.size() || b >= items.size() || a == b)
                    break;
                if (code == -9) {
                    ArrayList<Item> group = new ArrayList<>();
                    Item from = items.get(a), to = items.get(b);
                    if (to.folder())
                        group.addAll(to.members);
                    else
                        group.add(to);
                    if (from.folder())
                        group.addAll(from.members);
                    else
                        group.add(from);
                    items.set(b, new Item(null, to.folder() ? to.name : "Folder", null, group));
                    items.remove(a);
                } else if (code == -15 || (prefs.getBoolean("arrange", false)
                    && a >= surface.dockCount && b >= surface.dockCount))
                    // Dense grid slots already skip widgets. Fill the source vacancy
                    // in reading order without sorting folders, apps or the dock.
                    items.add(b, items.remove(a));
                else
                    Collections.swap(items, a, b);
                surface.performHapticFeedback(HapticFeedbackConstants.CLOCK_TICK);
                save();
                break;
            case -13:
                edit(false);
                break;
            case -12:
                slots.change(a);
                break;
            case -11:
                if (a >= surface.dockCount && a < items.size() - 1) {
                    items.add(items.remove(a));
                    save();
                }
                break;
            case -10:
                surface.performHapticFeedback(HapticFeedbackConstants.LONG_PRESS);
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
        t.setText(s);
        t.setTextSize(size);
        t.setTextColor(INK);
        t.setTypeface(size >= 19 ? art.bold : art.font);
        t.setLetterSpacing(size >= 19 ? -.015f : .008f);
        t.setGravity(Gravity.CENTER_VERTICAL);
        return t;
    }
    TextView button(String s, Runnable run) {
        TextView b = title(s, 15);
        b.setGravity(Gravity.CENTER);
        b.setPadding(dp(10), 0, dp(10), 0);
        b.setMinHeight(dp(46));
        b.setBackground(new RippleDrawable(
            android.content.res.ColorStateList.valueOf(0x337effeb), rounded(0x13ffffff, 15), null));
        b.setOnClickListener(v -> run.run());
        return b;
    }
    void close() {
        if (popup != null)
            popup.dismiss();
        panels.reset();
    }
    void edit(boolean enabled) {
        panels.edit(enabled);
    }
    void row(LinearLayout box, String s, Runnable run) {
        TextView v = button(s, run);
        v.setGravity(Gravity.CENTER_VERTICAL);
        v.setPadding(dp(16), 0, dp(16), 0);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, -2);
        lp.topMargin = dp(6);
        box.addView(v, lp);
    }
    void header(LinearLayout box, String heading, String label, Runnable action) {
        LinearLayout bar = new LinearLayout(this);
        bar.setGravity(Gravity.CENTER_VERTICAL);
        TextView t = title(heading, 24);
        t.setMaxLines(1);
        t.setEllipsize(TextUtils.TruncateAt.END);
        bar.addView(t, new LinearLayout.LayoutParams(0, -2, 1));
        if (label != null) {
            bar.addView(button(label, action));
            bar.addView(new Space(this), dp(5), 1);
        }
        bar.addView(button("Done", this::close));
        box.addView(bar);
        bar.setPadding(0, 0, 0, dp(10));
    }
    void sheet(LinearLayout content, boolean tall, EditText focus) {
        sheet(content, tall, focus, false);
    }
    void sheet(LinearLayout content, boolean tall, EditText focus, boolean floating) {
        close();
        Dialog dialog = popup = new Dialog(this, android.R.style.Theme_Material_NoActionBar);
        Window win = dialog.getWindow();
        win.setBackgroundDrawable(new ColorDrawable(0));
        win.addFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND);
        win.setDimAmount(floating ? .42f : .26f);
        if (floating && Build.VERSION.SDK_INT >= 31 && prefs.getBoolean("blur", true)) {
            WindowManager.LayoutParams attrs = win.getAttributes();
            attrs.flags |= WindowManager.LayoutParams.FLAG_BLUR_BEHIND;
            attrs.setBlurBehindRadius(dp(20));
            win.setAttributes(attrs);
        }
        win.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE
            | (focus == null ? WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN
                             : WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE));
        dialog.setCanceledOnTouchOutside(true);
        FrameLayout parent = new FrameLayout(this);
        parent.setOnClickListener(v -> dialog.dismiss());
        content.setClickable(true);
        GradientDrawable g = rounded(0xfc191c25, 30);
        g.setStroke(Math.max(1, dp(.65f)), 0x52ffffff);
        if (!floating) {
            content.setBackground(g);
            content.setPadding(dp(18), dp(18), dp(18), dp(18));
        }
        int width = Math.max(dp(180), Math.min(dp(560), surface.getWidth() - dp(24)));
        if (floating)
            width = surface.getWidth() - surface.left - surface.right;
        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(width, tall ? -1 : -2, Gravity.CENTER);
        // Center inside the safe area. Centered child margins would shift the
        // whole dialog above the status bar when the IME has a large inset.
        parent.setPadding(0, surface.top + dp(12), 0, surface.bottom + dp(12));
        if (Build.VERSION.SDK_INT >= 30) {
            // Edge-to-edge dialogs no longer resize their content for the IME.
            // The grid can shrink, while the search field stays above the keys.
            win.setDecorFitsSystemWindows(false);
            parent.setOnApplyWindowInsetsListener((v, in) -> {
                Insets bars =
                    in.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
                int keyboard = in.getInsets(WindowInsets.Type.ime()).bottom;
                int bottom = Math.max(keyboard, Math.max(bars.bottom, surface.bottom) + dp(12));
                int top = Math.max(bars.top, surface.top) + dp(12);
                v.setPadding(bars.left, top, bars.right, bottom);
                return in;
            });
        }
        parent.addView(content, lp);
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
        e.setPadding(dp(14), dp(8), dp(14), dp(8));
        e.setMinHeight(dp(48));
        e.setBackground(rounded(0x20000000, 16));
        return e;
    }
    private final Set<Tile> waiting = Collections.newSetFromMap(new WeakHashMap<>());
    final class Tile extends View {
        Item item;
        Tile() {
            super(Home.this);
        }
        @Override
        protected void onDraw(Canvas c) {
            if (item == null)
                return;
            if (item.image == null)
                waiting.add(this);
            surface.drawTile(c, item, 0, 0, getWidth(), 1);
            if (themed && item.live && isShown() && hasWindowFocus()) {
                int period = item.style.equals("ic_clock_adaptive") ? 1000
                    : item.style.equals("calendar_icon")            ? 60000
                                                                    : 0;
                if (period > 0)
                    postInvalidateDelayed(period - System.currentTimeMillis() % period);
            }
        }
    }
    final class Library extends BaseAdapter {
        final ArrayList<Item> source, visible = new ArrayList<>();
        boolean rows, forceRows;
        Library(ArrayList<Item> source) {
            this.source = source;
            visible.addAll(source);
        }
        void filter(String value, GridView grid) {
            String q = fold(value.trim());
            if (rows != (forceRows || !q.isEmpty())) {
                rows = forceRows || !q.isEmpty();
                grid.setNumColumns(rows ? 1 : GridView.AUTO_FIT);
                grid.setVerticalSpacing(rows ? 0 : dp(8));
                grid.setSelection(0);
            }
            visible.clear();
            for (Item it : source)
                if (it.filter.contains(q))
                    visible.add(it);
            if (!q.isEmpty())
                visible.sort(Comparator.comparingInt(it
                    -> it.filter.equals(q)        ? 0
                        : it.filter.startsWith(q) ? 1
                                                  : 2));
            notifyDataSetChanged();
        }
        public int getCount() {
            return visible.size();
        }
        public Item getItem(int i) {
            return visible.get(i);
        }
        void select(int i, boolean remember) {
            if (i < 0 || i >= getCount())
                return;
            // Closing the search field can synchronously clear the filter.
            Item selected = getItem(i);
            if (remember)
                catalog.remember(selected);
            close();
            launch(selected);
        }
        public long getItemId(int i) {
            return i;
        }
        public View getView(int i, View old, ViewGroup parent) {
            return LibraryShelf.resultRow(Home.this, parent, old, getItem(i), i, getCount());
        }
    }
    int homeSlot(Item item) {
        for (int i = 0; i < items.size(); i++) {
            Item entry = items.get(i);
            if (entry == item || (entry.folder() && entry.members.contains(item)))
                return i;
        }
        return -1;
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
                list.select(0, true);
            return true;
        });
        FrameLayout body = new FrameLayout(this);
        grid.setNumColumns(GridView.AUTO_FIT);
        grid.setColumnWidth(dp(75));
        grid.setStretchMode(GridView.STRETCH_COLUMN_WIDTH);
        grid.setVerticalSpacing(dp(8));
        grid.setClipToPadding(false);
        grid.setPadding(0, dp(14), 0, dp(12));
        grid.setOnItemClickListener((p, v, i, id) -> list.select(i, !e.getText().toString().trim().isEmpty()));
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
                row(box, shortcut.getShortLabel().toString(), () -> {
                    close();
                    Runnable run = () -> {
                        try {
                            la.startShortcut(shortcut, null, null);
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
    void menu(Item it) {
        LinearLayout box = column();
        header(box, it.name, null, null);
        int pos = items.indexOf(it);
        if (it.folder()) {
            if (pos < 0)
                return;
            EditText rename = field("Folder name");
            rename.setFilters(new InputFilter[] {new InputFilter.LengthFilter(30)});
            rename.setText(it.name);
            rename.selectAll();
            box.addView(rename);
            row(box, "Rename", () -> {
                String name = rename.getText().toString().trim();
                if (!name.isEmpty() && pos >= 0)
                    items.set(pos, new Item(null, name, null, it.members));
                save();
                close();
            });
            row(box, "Edit folder contents", () -> catalog.editFolder(it));
            row(box, "Remove folder from Home", () -> catalog.removeFolder(it));
            row(box, "Ungroup apps", () -> {
                items.remove(pos);
                items.addAll(pos, it.members);
                save();
                close();
            });
        } else {
            boolean remove = !hidden.contains(it.key);
            int owner = homeSlot(it);
            if (owner >= 0 && items.get(owner).folder()) {
                Item folder = items.get(owner);
                row(box, "Move out of " + folder.name, () -> FolderPages.takeOut(this, folder, it));
            }
            row(box, "Change app name", () -> catalog.renameApp(it));
            row(box, "Choose library category", () -> catalog.assign(it));
            row(box, remove ? "Remove from Home Screen" : "Add to Home Screen", () -> {
                if (remove)
                    hidden.add(it.key);
                else
                    hidden.remove(it.key);
                close();
                arrange();
            });
            if (!it.component.getPackageName().equals(getPackageName())) {
                row(box, "Hide app", () -> catalog.hide(it));
                if (art.local)
                    row(box, "Change icon", () -> art.choose(this, it));
                row(box, guard.requires(it) ? "Remove app lock" : "Require device unlock",
                    () -> guard.change(it));
                addShortcuts(box, it);
            }
            row(box, "App info", () -> {
                close();
                safe(new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
                    Uri.fromParts("package", it.component.getPackageName(), null)));
            });
        }
        if (pos >= surface.dockCount)
            row(box, "Move to dock", () -> {
                LinearLayout dock = column();
                header(dock, "Replace in dock", null, null);
                for (int i = 0; i < surface.dockCount; i++) {
                    int target = i;
                    row(dock, items.get(i).name, () -> {
                        Collections.swap(items, pos, target);
                        save();
                        close();
                    });
                }
                sheet(dock, false, null);
            });
        row(box, "Edit Home Screen", () -> {
            close();
            edit(true);
        });
        row(box, "Home settings", this::settings);
        LinearLayout outer = column();
        ScrollView scroll = new ScrollView(this);
        scroll.addView(box);
        outer.addView(scroll);
        sheet(outer, false, null);
        outer.setBackground(GlassPane.wallpaper(this, outer, 0xc3202028, dp(30), .2f));
    }
    void group(LinearLayout box, String label, String[] options, int selected,
        java.util.function.IntConsumer choose) {
        TextView caption = title(label, 14);
        caption.setTextColor(DIM);
        caption.setPadding(dp(2), dp(15), 0, dp(8));
        box.addView(caption);
        LinearLayout bar = new LinearLayout(this);
        for (int i = 0; i < options.length; i++) {
            int index = i;
            TextView choice = button(options[i], () -> choose.accept(index));
            choice.setTextSize(14);
            choice.setPadding(dp(2), 0, dp(2), 0);
            if (i == selected) {
                choice.setBackground(rounded(0xffa5f3e4, 16));
                choice.setTextColor(0xff14293b);
            }
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, -2, 1);
            lp.leftMargin = lp.rightMargin = dp(2);
            bar.addView(choice, lp);
        }
        box.addView(bar);
    }
    void toggle(LinearLayout box, String text, String key, boolean state) {
        Switch s = new Switch(this);
        s.setTypeface(art.font);
        s.setText(text);
        s.setTextColor(INK);
        s.setMinHeight(dp(52));
        s.setTextSize(15);
        s.setChecked(state);
        s.setOnCheckedChangeListener((view, value) -> {
            prefs.edit().putBoolean(key, value).apply();
            if (key.equals("widgets")) {
                widgets = value;
                if (value)
                    prefs.edit().remove("widgetMask").apply();
                surface.layoutScene(true);
                settings();
                return;
            }
            if (key.equals("blur")) {
                surface.layoutScene(true);
                return;
            }
            if (key.equals("recents") && !value)
                prefs.edit().remove("history").apply();
            if (key.equals("suggest") && !value) {
                SharedPreferences.Editor ed = prefs.edit();
                for (String pref : prefs.getAll().keySet())
                    if (pref.startsWith("opened.") || pref.startsWith("usage."))
                        ed.remove(pref);
                ed.apply();
            }
            if (key.equals("icons")) {
                themed = value;
                scan();
            }
            if (key.equals("labels"))
                labels = value;
            if (key.equals("reduced"))
                reduced = value
                    || Settings.Global.getFloat(
                           getContentResolver(), Settings.Global.ANIMATOR_DURATION_SCALE, 1)
                        == 0;
            surface.layoutScene(key.equals("widgets") || key.equals("labels"));
        });
        box.addView(s);
    }
    void applyOptions() {
        prefs.edit().putInt("columns", columns).putInt("palette", palette).putInt("size", percent).apply();
        surface.layoutScene(true);
        appearance();
    }
    void settings() {
        new SettingsHub(this).show();
    }
    void appearance() {
        LinearLayout sheet = column(), box = column();
        header(sheet, "Appearance", null, null);
        ScrollView scroll = new ScrollView(this);
        scroll.addView(box);
        sheet.addView(scroll, new LinearLayout.LayoutParams(-1, 0, 1));
        group(box, "Wallpaper", new String[] {"Tide", "Dusk", "Jade", "Iris", "Night"}, palette, i -> {
            palette = i;
            applyOptions();
        });
        if (art.local)
            art.starters(this, box);
        row(box, "Choose a photo", () -> {
            Intent photo = new Intent(Intent.ACTION_OPEN_DOCUMENT)
                               .addCategory(Intent.CATEGORY_OPENABLE)
                               .setType("image/*");
            try {
                startActivityForResult(photo, 11);
            } catch (ActivityNotFoundException ex) {
                Toast.makeText(this, "No image picker", Toast.LENGTH_SHORT).show();
            }
        });
        row(box, "Liquid Ass    ›", glass::panel);
        group(box, "Icon size", new String[] {"80%", "90%", "100%", "110%", "120%"}, percent / 10 - 8, i -> {
            percent = 80 + i * 10;
            applyOptions();
        });
        if (art.local)
            toggle(box, "Original icon pack", "icons", themed);
        group(
            box, "Home columns", new String[] {"Auto", "4", "5", "6"}, columns == 0 ? 0 : columns - 3, i -> {
                columns = i == 0 ? 0 : i + 3;
                applyOptions();
            });
        toggle(box, "Clock and calendar", "widgets", widgets);
        if (widgets) {
            row(box, "Left widget   ·   " + slots.label(0), () -> slots.change(0));
            row(box, "Right widget   ·   " + slots.label(1), () -> slots.change(1));
        }
        toggle(box, "App names", "labels", labels);
        toggle(box, "Reduce motion", "reduced", prefs.getBoolean("reduced", false));
        toggle(box, "Scale labels with icons", "flexible", prefs.getBoolean("flexible", true));
        toggle(box, "Blur effects", "blur", prefs.getBoolean("blur", true));
        toggle(box, "Add new apps to Home", "add", prefs.getBoolean("add", true));
        toggle(box, "Auto Arrange Home Screen", "arrange", prefs.getBoolean("arrange", false));
        sheet(sheet, true, null);
    }
    void chooseDefault() {
        close();
        if (Build.VERSION.SDK_INT >= 29) {
            RoleManager r = getSystemService(RoleManager.class);
            if (r != null && r.isRoleAvailable(RoleManager.ROLE_HOME)
                && !r.isRoleHeld(RoleManager.ROLE_HOME)) {
                safe(r.createRequestRoleIntent(RoleManager.ROLE_HOME));
                return;
            }
        }
        safe(new Intent(Settings.ACTION_HOME_SETTINGS));
    }
    @Override
    protected void onActivityResult(int code, int result, Intent data) {
        super.onActivityResult(code, result, data);
        if (slots.result(code, result, data) || guard.result(code, result))
            return;
        if (code != 11 || result != RESULT_OK || data == null || data.getData() == null)
            return;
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
                File temp = new File(getFilesDir(), "new-wallpaper");
                try (OutputStream out = new FileOutputStream(temp)) {
                    if (!image.compress(Bitmap.CompressFormat.JPEG, 93, out))
                        throw new IOException();
                } finally {
                    image.recycle();
                }
                if (!temp.renameTo(new File(getFilesDir(), "wallpaper")))
                    throw new IOException();
                ui.post(() -> {
                    if (ptr != 0) {
                        palette = -1;
                        applyOptions();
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
