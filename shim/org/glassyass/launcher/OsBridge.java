// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.ActivityManager;
import android.app.NativeActivity;
import android.app.role.RoleManager;
import android.content.*;
import android.content.pm.*;
import android.content.res.Configuration;
import android.content.res.Resources;
import android.database.Cursor;
import android.graphics.*;
import android.graphics.drawable.AdaptiveIconDrawable;
import android.graphics.drawable.Drawable;
import android.hardware.camera2.CameraCharacteristics;
import android.hardware.camera2.CameraManager;
import android.media.AudioManager;
import android.net.Uri;
import android.net.wifi.WifiManager;
import android.os.*;
import android.provider.MediaStore;
import android.provider.Settings;
import android.util.DisplayMetrics;
import android.view.*;
import android.view.inputmethod.InputMethodManager;
import java.io.*;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.util.*;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/**
 * Minimal Zero-UI Android OS Bridge extending NativeActivity.
 * All UI, layout, optics, gestures, search, Mini Apps, and legacy logic execute in pure C23.
 * Zero JNI calls occur on active render, scroll, or input hot paths.
 */
public class OsBridge extends NativeActivity {
    static {
        System.loadLibrary("glassyass");
    }

    // Must match shim/os_bridge_jni.h & src/core/ipc_protocol.h
    private static final int SHM_HEADER_BYTES = 512;
    private static final int SLOT_BYTES       = 320;
    private static final int RING_CAP         = 256;
    private static final int BULK_BYTES       = 4 * 1024 * 1024;
    private static final int OS_RING_OFFSET   = SHM_HEADER_BYTES;
    private static final int C23_RING_OFFSET  = OS_RING_OFFSET + RING_CAP * SLOT_BYTES;
    private static final int BULK_OFFSET      = C23_RING_OFFSET + RING_CAP * SLOT_BYTES;
    private static final int TOTAL_BYTES      = BULK_OFFSET + BULK_BYTES;

    private static final int OFF_C23_HEAD     = 192;
    private static final int OFF_C23_TAIL     = 256;

    // OS -> C23 message IDs
    private static final int MSG_CATALOG_BATCH    = 1;
    private static final int MSG_ICON_BATCH       = 2;
    private static final int MSG_PACKAGE_CHANGED  = 3;
    private static final int MSG_INSETS_CHANGED   = 4;
    private static final int MSG_DEVICE_STATE     = 5;
    private static final int MSG_MEDIA_SESSION    = 7;
    private static final int MSG_GALLERY_BATCH    = 11;
    private static final int MSG_WEATHER_RESPONSE = 12;
    private static final int MSG_INTENT_HOME_NEW  = 16;
    private static final int MSG_FONT_DATA        = 18;
    private static final int MSG_DEFAULT_HANDLERS = 19;
    private static final int MSG_KEY_INPUT        = 20;

    // C23 -> OS command IDs
    private static final int CMD_SCAN_APPS        = 100;
    private static final int CMD_FETCH_ICONS      = 101;
    private static final int CMD_LAUNCH_APP       = 102;
    private static final int CMD_UNINSTALL_APP    = 104;
    private static final int CMD_APP_INFO         = 105;
    private static final int CMD_SET_DEFAULT_HOME = 106;
    private static final int CMD_TOGGLE_TORCH     = 110;
    private static final int CMD_SET_BRIGHTNESS   = 111;
    private static final int CMD_SET_VOLUME       = 112;
    private static final int CMD_SET_SILENT       = 113;
    private static final int CMD_SET_ROTATION     = 114;
    private static final int CMD_SET_TIMEOUT      = 115;
    private static final int CMD_MEDIA_KEY        = 116;
    private static final int CMD_OPEN_SETTINGS    = 117;
    private static final int CMD_SCAN_QR          = 118;
    private static final int CMD_SET_IME          = 120;
    private static final int CMD_QUERY_GALLERY    = 121;
    private static final int CMD_FETCH_WEATHER    = 122;
    private static final int CMD_CHECK_UPDATE     = 123;
    private static final int CMD_FETCH_ICON_SPEC  = 127;

    private native int nativeBindIpc(ByteBuffer shm, String filesDir, String cacheDir);
    private native int nativePushEvent(int type, int flags, int bulkOffset, int bulkLength, byte[] payload);

    private ByteBuffer shm;
    private final Object bulkLock = new Object();
    private int bulkCursor = 0;
    private int bulkWrapFloor = 0;
    private ExecutorService ioPool;
    private ExecutorService iconPool;
    private boolean torchOn = false;
    private BroadcastReceiver pkgReceiver;
    private final Map<String, ResolveInfo> resolveMap = new HashMap<>();

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        shm = ByteBuffer.allocateDirect(TOTAL_BYTES).order(ByteOrder.LITTLE_ENDIAN);
        nativeBindIpc(shm, getFilesDir().getAbsolutePath(), getCacheDir().getAbsolutePath());
        ioPool = Executors.newSingleThreadExecutor();
        iconPool = Executors.newSingleThreadExecutor();

        configureWindow();
        super.onCreate(savedInstanceState);

        // Push real GNU FreeSans Regular & Bold TTF bytes once at startup (before catalog/icons)
        pushFontsSync();
        pushInsets();
        pushDeviceState();
        pushDefaultHandlers();
        registerPackageReceiver();
        Updates.schedule(this);
        scanCatalogAsync();
    }

    @SuppressWarnings("deprecation")
    private void configureWindow() {
        Window w = getWindow();
        if (w == null) return;
        w.addFlags(WindowManager.LayoutParams.FLAG_DRAWS_SYSTEM_BAR_BACKGROUNDS);
        w.setStatusBarColor(Color.TRANSPARENT);
        w.setNavigationBarColor(Color.TRANSPARENT);
        if (Build.VERSION.SDK_INT >= 30) {
            w.setDecorFitsSystemWindows(false);
        } else {
            w.getDecorView().setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
        }
        w.getDecorView().setOnApplyWindowInsetsListener((v, insets) -> {
            pushInsetsFromWindow(insets);
            return insets;
        });
    }

    @Override
    protected void onResume() {
        super.onResume();
        pushInsets();
        pushDeviceState();
        pushMediaSession();
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        nativePushEvent(MSG_INTENT_HOME_NEW, 0, 0, 0, null);
    }

    @Override
    protected void onDestroy() {
        if (pkgReceiver != null) {
            try { unregisterReceiver(pkgReceiver); } catch (RuntimeException ignored) {}
            pkgReceiver = null;
        }
        if (iconPool != null) iconPool.shutdownNow();
        if (ioPool != null) ioPool.shutdownNow();
        super.onDestroy();
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        if (event != null && (event.getAction() == KeyEvent.ACTION_DOWN || event.getAction() == KeyEvent.ACTION_MULTIPLE)) {
            int code = event.getKeyCode();
            String chars = event.getAction() == KeyEvent.ACTION_MULTIPLE ? event.getCharacters() : null;
            if (chars == null) {
                int uni = event.getUnicodeChar();
                if (uni > 0 && uni != '\n' && uni != '\r') {
                    chars = new String(Character.toChars(uni));
                }
            }
            if (chars != null || code == KeyEvent.KEYCODE_DEL || code == KeyEvent.KEYCODE_ENTER
                    || code == KeyEvent.KEYCODE_BACK || code == KeyEvent.KEYCODE_ESCAPE) {
                ByteBuffer p = ByteBuffer.allocate(72).order(ByteOrder.LITTLE_ENDIAN);
                p.putInt(event.getAction());
                p.putInt(code);
                if (chars != null) {
                    byte[] utf8 = chars.getBytes(StandardCharsets.UTF_8);
                    int n = Math.min(utf8.length, 63);
                    p.put(utf8, 0, n);
                }
                nativePushEvent(MSG_KEY_INPUT, 0, 0, 0, p.array());
                if (code != KeyEvent.KEYCODE_BACK) return true;
            }
        }
        return super.dispatchKeyEvent(event);
    }

    private int allocBulk(int len) {
        int aligned = (len + 63) & ~63;
        synchronized (bulkLock) {
            if (aligned > BULK_BYTES) return -1;
            if (bulkCursor + aligned > BULK_BYTES) {
                bulkCursor = bulkWrapFloor;
                if (bulkCursor + aligned > BULK_BYTES) {
                    bulkCursor = 0;
                    bulkWrapFloor = 0;
                }
            }
            int off = bulkCursor;
            bulkCursor += aligned;
            return off;
        }
    }

    private void pushFontsSync() {
        int end0 = loadRawFont(R.font.freesans, 0);
        int end1 = loadRawFont(R.font.freesans_bold, 1);
        synchronized (bulkLock) {
            // Keep startup font bytes untouched until wraparound isn't needed
            bulkWrapFloor = Math.max(end0, end1);
            if (bulkWrapFloor > BULK_BYTES / 2 + 512 * 1024) {
                bulkWrapFloor = 0;
            }
        }
    }

    private int loadRawFont(int resId, int fontKind) {
        try (InputStream in = getResources().openRawResource(resId)) {
            ByteArrayOutputStream baos = new ByteArrayOutputStream(512 * 1024);
            byte[] tmp = new byte[32768];
            int n;
            while ((n = in.read(tmp)) != -1) baos.write(tmp, 0, n);
            byte[] data = baos.toByteArray();
            int off = allocBulk(data.length);
            if (off >= 0) {
                synchronized (shm) {
                    ByteBuffer dup = shm.duplicate();
                    dup.position(BULK_OFFSET + off);
                    dup.put(data);
                }
                nativePushEvent(MSG_FONT_DATA, fontKind, off, data.length, null);
                return (off + data.length + 63) & ~63;
            }
        } catch (Throwable ignored) {}
        return 0;
    }

    private void pushDefaultHandlers() {
        String[] pkgs = new String[4];
        PackageManager pm = getPackageManager();
        Intent[] intents = new Intent[] {
            new Intent(Intent.ACTION_DIAL, Uri.parse("tel:")),
            new Intent(Intent.ACTION_SENDTO, Uri.parse("smsto:")),
            new Intent(Intent.ACTION_VIEW, Uri.parse("https://example.com")),
            new Intent(Intent.ACTION_SENDTO, Uri.parse("mailto:"))
        };
        for (int i = 0; i < 4; i++) {
            try {
                ResolveInfo ri = pm.resolveActivity(intents[i], PackageManager.MATCH_DEFAULT_ONLY);
                if (ri != null && ri.activityInfo != null && ri.activityInfo.packageName != null) {
                    pkgs[i] = ri.activityInfo.packageName;
                }
            } catch (RuntimeException ignored) {}
        }
        byte[] payload = new byte[256];
        for (int i = 0; i < 4; i++) {
            if (pkgs[i] != null) {
                byte[] b = pkgs[i].getBytes(StandardCharsets.UTF_8);
                System.arraycopy(b, 0, payload, i * 64, Math.min(b.length, 63));
            }
        }
        nativePushEvent(MSG_DEFAULT_HANDLERS, 0, 0, 0, payload);
    }

    @SuppressWarnings("deprecation")
    private void pushInsets() {
        DisplayMetrics dm = getResources().getDisplayMetrics();
        Configuration cfg = getResources().getConfiguration();
        int top = 0, bottom = 0;
        int resId = getResources().getIdentifier("status_bar_height", "dimen", "android");
        if (resId > 0) top = getResources().getDimensionPixelSize(resId);
        int navId = getResources().getIdentifier("navigation_bar_height", "dimen", "android");
        if (navId > 0) bottom = getResources().getDimensionPixelSize(navId);
        sendInsetsPayload(dm.widthPixels, dm.heightPixels, top, bottom, 0, 0, 0, 0, 0, 0, 0, dm.density, cfg);
    }

    @SuppressWarnings("deprecation")
    private void pushInsetsFromWindow(WindowInsets insets) {
        DisplayMetrics dm = getResources().getDisplayMetrics();
        Configuration cfg = getResources().getConfiguration();
        int top = 0, bottom = 0, left = 0, right = 0;
        int ct = 0, cb = 0, cl = 0, cr = 0, ime = 0;
        if (Build.VERSION.SDK_INT >= 30) {
            Insets bars = insets.getInsets(WindowInsets.Type.systemBars());
            top = bars.top; bottom = bars.bottom; left = bars.left; right = bars.right;
            Insets cut = insets.getInsets(WindowInsets.Type.displayCutout());
            ct = cut.top; cb = cut.bottom; cl = cut.left; cr = cut.right;
            ime = insets.getInsets(WindowInsets.Type.ime()).bottom;
        } else {
            top = insets.getSystemWindowInsetTop();
            bottom = insets.getSystemWindowInsetBottom();
            left = insets.getSystemWindowInsetLeft();
            right = insets.getSystemWindowInsetRight();
            if (Build.VERSION.SDK_INT >= 28 && insets.getDisplayCutout() != null) {
                DisplayCutout dc = insets.getDisplayCutout();
                ct = dc.getSafeInsetTop(); cb = dc.getSafeInsetBottom();
                cl = dc.getSafeInsetLeft(); cr = dc.getSafeInsetRight();
            }
        }
        sendInsetsPayload(dm.widthPixels, dm.heightPixels, top, bottom, left, right, ct, cb, cl, cr, ime, dm.density, cfg);
    }

    private void sendInsetsPayload(int w, int h, int top, int bottom, int left, int right,
                                   int ct, int cb, int cl, int cr, int ime, float density, Configuration cfg) {
        int flags = 0;
        if (cfg.getLayoutDirection() == View.LAYOUT_DIRECTION_RTL) flags |= 1;
        if (cfg.smallestScreenWidthDp >= 600) flags |= 2;
        if (cfg.smallestScreenWidthDp >= 840) flags |= 4;
        if ((cfg.uiMode & Configuration.UI_MODE_NIGHT_MASK) == Configuration.UI_MODE_NIGHT_YES) flags |= 16;

        ByteBuffer p = ByteBuffer.allocate(56).order(ByteOrder.LITTLE_ENDIAN);
        p.putInt(w); p.putInt(h);
        p.putInt(top); p.putInt(bottom); p.putInt(left); p.putInt(right);
        p.putInt(ct); p.putInt(cb); p.putInt(cl); p.putInt(cr);
        p.putInt(ime);
        p.putFloat(density);
        p.putInt(cfg.smallestScreenWidthDp);
        p.putInt(flags);
        nativePushEvent(MSG_INSETS_CHANGED, 0, 0, 0, p.array());
    }

    private void pushDeviceState() {
        ActivityManager am = (ActivityManager) getSystemService(ACTIVITY_SERVICE);
        ActivityManager.MemoryInfo mi = new ActivityManager.MemoryInfo();
        if (am != null) am.getMemoryInfo(mi);
        PowerManager pm = (PowerManager) getSystemService(POWER_SERVICE);
        BatteryManager bm = (BatteryManager) getSystemService(BATTERY_SERVICE);
        AudioManager au = (AudioManager) getSystemService(AUDIO_SERVICE);
        WifiManager wm = (WifiManager) getApplicationContext().getSystemService(WIFI_SERVICE);

        int battery = 100;
        if (bm != null) {
            int pct = bm.getIntProperty(BatteryManager.BATTERY_PROPERTY_CAPACITY);
            if (pct >= 0 && pct <= 100) battery = pct;
        }
        int flags = 0;
        if (am != null && am.isLowRamDevice()) flags |= (1 << 0);
        if (pm != null && pm.isPowerSaveMode()) flags |= (1 << 1);
        try { if (wm != null && wm.isWifiEnabled()) flags |= (1 << 3); } catch (RuntimeException ignored) {}
        if (torchOn) flags |= (1 << 6);
        try {
            if (Settings.System.getInt(getContentResolver(), Settings.System.ACCELEROMETER_ROTATION, 0) != 0)
                flags |= (1 << 7);
        } catch (RuntimeException ignored) {}
        if (au != null && au.getRingerMode() != AudioManager.RINGER_MODE_NORMAL) flags |= (1 << 8);
        if (Settings.canDrawOverlays(this)) flags |= (1 << 9);
        if (Settings.System.canWrite(this)) flags |= (1 << 10);
        if (ControlMusic.granted(this)) flags |= (1 << 11);

        ByteBuffer p = ByteBuffer.allocate(48).order(ByteOrder.LITTLE_ENDIAN);
        p.putLong(mi.totalMem);
        p.putLong(mi.availMem);
        p.putInt(Build.VERSION.SDK_INT);
        p.putInt(am != null ? am.getMemoryClass() : 128);
        p.putInt(Runtime.getRuntime().availableProcessors());
        p.putInt(battery);
        p.putFloat(1.0f);
        p.putFloat(1.0f);
        p.putInt(flags);
        nativePushEvent(MSG_DEVICE_STATE, 0, 0, 0, p.array());
    }

    private void pushMediaSession() {
        String[] snap = ControlMusic.snapshot(this);
        if (snap == null) return;
        byte[] payload = new byte[200];
        byte[] t = snap[0].getBytes(StandardCharsets.UTF_8);
        byte[] a = snap[1].getBytes(StandardCharsets.UTF_8);
        System.arraycopy(t, 0, payload, 0, Math.min(t.length, 95));
        System.arraycopy(a, 0, payload, 96, Math.min(a.length, 95));
        payload[192] = (byte) ("1".equals(snap[2]) ? 1 : 0);
        payload[193] = 1;
        nativePushEvent(MSG_MEDIA_SESSION, 0, 0, 0, payload);
    }

    private void registerPackageReceiver() {
        pkgReceiver = new BroadcastReceiver() {
            @Override public void onReceive(Context context, Intent intent) {
                nativePushEvent(MSG_PACKAGE_CHANGED, 0, 0, 0, null);
                scanCatalogAsync();
            }
        };
        IntentFilter f = new IntentFilter();
        f.addAction(Intent.ACTION_PACKAGE_ADDED);
        f.addAction(Intent.ACTION_PACKAGE_REMOVED);
        f.addAction(Intent.ACTION_PACKAGE_CHANGED);
        f.addDataScheme("package");
        if (Build.VERSION.SDK_INT >= 33) {
            registerReceiver(pkgReceiver, f, RECEIVER_NOT_EXPORTED);
        } else {
            registerReceiver(pkgReceiver, f);
        }
    }

    private static long fnv1a64(String s) {
        long h = 0xcbf29ce484222325L;
        byte[] b = s.getBytes(StandardCharsets.UTF_8);
        for (byte value : b) {
            h ^= (value & 0xffL);
            h *= 0x100000001b3L;
        }
        return h;
    }

    @SuppressWarnings("deprecation")
    private void scanCatalogAsync() {
        if (ioPool == null || ioPool.isShutdown()) return;
        ioPool.execute(() -> {
            try {
                PackageManager pm = getPackageManager();
                Intent main = new Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_LAUNCHER);
                List<ResolveInfo> list = pm.queryIntentActivities(main, 0);
                String selfPkg = getPackageName();
                List<ResolveInfo> filtered = new ArrayList<>();
                Map<String, ResolveInfo> map = new HashMap<>();
                for (ResolveInfo ri : list) {
                    if (ri.activityInfo == null || !ri.activityInfo.exported) continue;
                    if (selfPkg.equals(ri.activityInfo.packageName)) continue;
                    String comp = ri.activityInfo.packageName + "/" + ri.activityInfo.name;
                    if (!map.containsKey(comp)) {
                        map.put(comp, ri);
                        filtered.add(ri);
                    }
                }
                synchronized (resolveMap) {
                    resolveMap.clear();
                    resolveMap.putAll(map);
                }

                final int recSize = 384; // sizeof(struct ga_app_wire_record)
                int count = Math.min(filtered.size(), 1024);
                int totalBytes = count * recSize;
                int off = allocBulk(totalBytes);
                if (off < 0) return;

                ByteBuffer stage = ByteBuffer.allocate(totalBytes).order(ByteOrder.LITTLE_ENDIAN);
                for (int i = 0; i < count; i++) {
                    ResolveInfo ri = filtered.get(i);
                    ActivityInfo ai = ri.activityInfo;
                    String comp = ai.packageName + "/" + ai.name;
                    CharSequence cs = ri.loadLabel(pm);
                    String label = cs != null && cs.length() > 0 ? cs.toString() : ai.packageName;
                    long appId = fnv1a64(comp);
                    int flags = 16; // exported
                    int cat = -1;
                    long installTime = 0;
                    long rev = 1;
                    if (ai.applicationInfo != null) {
                        if ((ai.applicationInfo.flags & ApplicationInfo.FLAG_SYSTEM) != 0) flags |= 1;
                        cat = ai.applicationInfo.category;
                        if (cat == ApplicationInfo.CATEGORY_GAME
                                || (ai.applicationInfo.flags & ApplicationInfo.FLAG_IS_GAME) != 0) {
                            flags |= 2;
                        }
                    }
                    try {
                        PackageInfo pi = pm.getPackageInfo(ai.packageName, 0);
                        installTime = pi.firstInstallTime;
                        rev = pi.lastUpdateTime ^ ((long) pi.versionCode << 32);
                    } catch (PackageManager.NameNotFoundException ignored) {}

                    int base = i * recSize;
                    stage.position(base);
                    stage.putLong(appId);
                    stage.putLong(rev);
                    stage.putInt(0); // user_serial
                    stage.putInt(flags);
                    stage.putInt(cat);
                    stage.putInt(0); // badge_count
                    stage.putLong(installTime);
                    byte[] cb = comp.getBytes(StandardCharsets.UTF_8);
                    stage.position(base + 40);
                    stage.put(cb, 0, Math.min(cb.length, 191));
                    byte[] lb = label.getBytes(StandardCharsets.UTF_8);
                    stage.position(base + 232);
                    stage.put(lb, 0, Math.min(lb.length, 95));
                }

                synchronized (shm) {
                    ByteBuffer dup = shm.duplicate();
                    dup.position(BULK_OFFSET + off);
                    dup.put(stage.array(), 0, totalBytes);
                }
                ByteBuffer meta = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN);
                meta.putInt(count);
                meta.putInt(recSize);
                nativePushEvent(MSG_CATALOG_BATCH, 0, off, totalBytes, meta.array());
            } catch (Throwable ignored) {}
        });
    }

    private Bitmap decodeWhiteSur(String name, int edge, boolean live) {
        if (edge < 1 || name == null || name.isEmpty() || name.indexOf('/') >= 0) return null;
        String dir = live ? "whitesur-live/" : "whitesur/";
        try (InputStream is = getAssets().open(dir + name + ".webp")) {
            BitmapFactory.Options opt = new BitmapFactory.Options();
            opt.inDensity = 162;
            opt.inTargetDensity = edge;
            opt.inScaled = true;
            opt.inPreferredConfig = Bitmap.Config.ARGB_8888;
            Bitmap src = BitmapFactory.decodeStream(is, null, opt);
            if (src == null) return null;
            try {
                if (src.getWidth() >= edge && src.getHeight() >= edge) {
                    int x = (src.getWidth() - edge) / 2;
                    int y = (src.getHeight() - edge) / 2;
                    Bitmap out = Bitmap.createBitmap(edge, edge, Bitmap.Config.ARGB_8888);
                    Canvas c = new Canvas(out);
                    c.drawBitmap(src, new Rect(x, y, x + edge, y + edge), new Rect(0, 0, edge, edge), null);
                    return out;
                }
                return Bitmap.createScaledBitmap(src, edge, edge, true);
            } finally {
                src.recycle();
            }
        } catch (Throwable ignored) {
            return null;
        }
    }

    private Bitmap decodeAppDrawable(String comp, int edge) {
        ResolveInfo ri;
        synchronized (resolveMap) {
            ri = resolveMap.get(comp);
        }
        Drawable d = null;
        PackageManager pm = getPackageManager();
        if (ri != null && ri.activityInfo != null) {
            ActivityInfo app = ri.activityInfo;
            int id = ri.icon != 0 && ri.resolvePackageName == null ? ri.icon : app.getIconResource();
            if (id != 0) {
                try {
                    Resources res = pm.getResourcesForApplication(app.applicationInfo);
                    d = res.getDrawableForDensity(id, edge > 144 ? 640 : 480, null);
                } catch (Throwable ignored) {}
            }
            if (d == null) {
                try { d = ri.loadIcon(pm); } catch (Throwable ignored) {}
            }
        } else {
            ComponentName cn = ComponentName.unflattenFromString(comp);
            if (cn != null) {
                try { d = pm.getActivityIcon(cn); } catch (Throwable ignored) {}
            }
        }
        if (d == null) return null;

        Bitmap out = Bitmap.createBitmap(edge, edge, Bitmap.Config.ARGB_8888);
        Canvas c = new Canvas(out);
        if (d instanceof AdaptiveIconDrawable) {
            AdaptiveIconDrawable ad = (AdaptiveIconDrawable) d;
            ad.setBounds(0, 0, edge, edge);
            if (ad.getBackground() != null) ad.getBackground().draw(c);
            if (ad.getForeground() != null) ad.getForeground().draw(c);
        } else {
            int w = d.getIntrinsicWidth(), h = d.getIntrinsicHeight();
            if (w <= 0 || h <= 0) { w = h = edge; }
            float scale = edge / (float) Math.max(w, h);
            int dw = Math.max(1, Math.round(w * scale));
            int dh = Math.max(1, Math.round(h * scale));
            int l = (edge - dw) / 2, t = (edge - dh) / 2;
            d.setBounds(l, t, l + dw, t + dh);
            d.draw(c);
        }
        return out;
    }

    private void fetchIconSpecAsync(long appId, int edge, String spec, String fallbackComp) {
        if (iconPool == null || iconPool.isShutdown()) return;
        iconPool.execute(() -> {
            try {
                int sz = Math.max(24, Math.min(192, edge));
                Bitmap bmp = null;
                int iconFlags = 0; // bit0=whitesur
                if (spec != null && spec.startsWith("ws-live:")) {
                    bmp = decodeWhiteSur(spec.substring(8), sz, true);
                    if (bmp != null) iconFlags = 1;
                } else if (spec != null && spec.startsWith("ws:")) {
                    bmp = decodeWhiteSur(spec.substring(3), sz, false);
                    if (bmp != null) iconFlags = 1;
                }
                if (bmp == null && fallbackComp != null && !fallbackComp.isEmpty()) {
                    bmp = decodeAppDrawable(fallbackComp, sz);
                }
                if (bmp == null && spec != null && spec.contains("/")) {
                    bmp = decodeAppDrawable(spec, sz);
                }
                if (bmp == null) return;

                try {
                    int pixelBytes = sz * sz * 4;
                    int recBytes = 64; // sizeof(struct ga_icon_wire_record)
                    int total = recBytes + pixelBytes;
                    int off = allocBulk(total);
                    if (off < 0) return;

                    ByteBuffer px = ByteBuffer.allocate(pixelBytes);
                    bmp.copyPixelsToBuffer(px);

                    ByteBuffer rec = ByteBuffer.allocate(recBytes).order(ByteOrder.LITTLE_ENDIAN);
                    rec.putLong(appId);
                    rec.putLong(1L); // revision
                    rec.putInt(sz);
                    rec.putInt(sz);
                    rec.putInt(sz * 4);
                    rec.putInt(iconFlags); // format/flags (0=raw app drawable, 1=whitesur pre-cropped)
                    rec.putInt(off + recBytes); // pixel_offset in bulk
                    rec.putInt(pixelBytes);

                    synchronized (shm) {
                        ByteBuffer dup = shm.duplicate();
                        dup.position(BULK_OFFSET + off);
                        dup.put(rec.array());
                        dup.put(px.array());
                    }
                    ByteBuffer meta = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN);
                    meta.putInt(1); // count
                    meta.putInt(recBytes);
                    nativePushEvent(MSG_ICON_BATCH, iconFlags, off, total, meta.array());
                } finally {
                    bmp.recycle();
                }
            } catch (Throwable ignored) {}
        });
    }

    private static String readCString(byte[] buf, int off, int maxLen) {
        int end = off;
        int limit = Math.min(buf.length, off + maxLen);
        while (end < limit && buf[end] != 0) end++;
        return new String(buf, off, end - off, StandardCharsets.UTF_8);
    }

    // Invoked strictly OFF hot paths by shim/os_bridge_jni.c
    public void drainOsCommands() {
        if (shm == null) return;
        ByteBuffer view = shm.duplicate().order(ByteOrder.LITTLE_ENDIAN);
        int head = view.getInt(OFF_C23_HEAD);
        int tail = view.getInt(OFF_C23_TAIL);
        byte[] payload = new byte[256];
        while (tail != head) {
            int idx = tail & (RING_CAP - 1);
            int slotOff = C23_RING_OFFSET + idx * SLOT_BYTES;
            int type = view.getShort(slotOff) & 0xffff;
            int flags = view.getShort(slotOff + 2) & 0xffff;
            int bulkOff = view.getInt(slotOff + 8);
            int bulkLen = view.getInt(slotOff + 12);
            view.position(slotOff + 16);
            view.get(payload, 0, 256);
            tail++;
            view.putInt(OFF_C23_TAIL, tail);
            handleCommand(type, flags, bulkOff, bulkLen, payload);
        }
    }

    private void handleCommand(int type, int flags, int bulkOff, int bulkLen, byte[] payload) {
        ByteBuffer p = ByteBuffer.wrap(payload).order(ByteOrder.LITTLE_ENDIAN);
        switch (type) {
            case CMD_SCAN_APPS:
                scanCatalogAsync();
                break;
            case CMD_FETCH_ICON_SPEC: {
                long appId = p.getLong(0);
                int edge = p.getInt(8);
                String spec = readCString(payload, 16, 120);
                String comp = readCString(payload, 136, 120);
                fetchIconSpecAsync(appId, edge, spec, comp);
                break;
            }
            case CMD_LAUNCH_APP: {
                String comp = readCString(payload, 0, 192);
                ComponentName cn = ComponentName.unflattenFromString(comp);
                if (cn != null) {
                    runOnUiThread(() -> {
                        try {
                            Intent i = new Intent(Intent.ACTION_MAIN)
                                .addCategory(Intent.CATEGORY_LAUNCHER)
                                .setComponent(cn)
                                .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_RESET_TASK_IF_NEEDED);
                            startActivity(i);
                        } catch (Throwable ignored) {}
                    });
                }
                break;
            }
            case CMD_UNINSTALL_APP: {
                String pkg = readCString(payload, 0, 192);
                int slash = pkg.indexOf('/');
                if (slash > 0) pkg = pkg.substring(0, slash);
                final String targetPkg = pkg;
                runOnUiThread(() -> {
                    try {
                        startActivity(new Intent(Intent.ACTION_DELETE, Uri.parse("package:" + targetPkg))
                            .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
                    } catch (Throwable ignored) {}
                });
                break;
            }
            case CMD_APP_INFO: {
                String pkg = readCString(payload, 0, 192);
                int slash = pkg.indexOf('/');
                if (slash > 0) pkg = pkg.substring(0, slash);
                final String targetPkg = pkg;
                runOnUiThread(() -> {
                    try {
                        startActivity(new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
                            Uri.parse("package:" + targetPkg)).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
                    } catch (Throwable ignored) {}
                });
                break;
            }
            case CMD_SET_DEFAULT_HOME:
                runOnUiThread(() -> {
                    try {
                        if (Build.VERSION.SDK_INT >= 29) {
                            RoleManager rm = getSystemService(RoleManager.class);
                            if (rm != null && rm.isRoleAvailable(RoleManager.ROLE_HOME) && !rm.isRoleHeld(RoleManager.ROLE_HOME)) {
                                startActivityForResult(rm.createRequestRoleIntent(RoleManager.ROLE_HOME), 1001);
                                return;
                            }
                        }
                        startActivity(new Intent(Settings.ACTION_HOME_SETTINGS).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
                    } catch (Throwable ignored) {}
                });
                break;
            case CMD_TOGGLE_TORCH:
                try {
                    CameraManager cm = (CameraManager) getSystemService(CAMERA_SERVICE);
                    if (cm != null) {
                        for (String id : cm.getCameraIdList()) {
                            Boolean hasFlash = cm.getCameraCharacteristics(id).get(CameraCharacteristics.FLASH_INFO_AVAILABLE);
                            if (Boolean.TRUE.equals(hasFlash)) {
                                torchOn = !torchOn;
                                cm.setTorchMode(id, torchOn);
                                break;
                            }
                        }
                    }
                    pushDeviceState();
                } catch (Throwable ignored) {}
                break;
            case CMD_SET_BRIGHTNESS: {
                float val = Math.max(0.05f, Math.min(1.0f, p.getFloat(0)));
                runOnUiThread(() -> {
                    WindowManager.LayoutParams lp = getWindow().getAttributes();
                    lp.screenBrightness = val;
                    getWindow().setAttributes(lp);
                });
                if (Settings.System.canWrite(this)) {
                    try {
                        Settings.System.putInt(getContentResolver(), Settings.System.SCREEN_BRIGHTNESS_MODE,
                            Settings.System.SCREEN_BRIGHTNESS_MODE_MANUAL);
                        Settings.System.putInt(getContentResolver(), Settings.System.SCREEN_BRIGHTNESS, Math.round(val * 255f));
                    } catch (Throwable ignored) {}
                }
                break;
            }
            case CMD_SET_VOLUME: {
                float val = Math.max(0f, Math.min(1f, p.getFloat(0)));
                AudioManager au = (AudioManager) getSystemService(AUDIO_SERVICE);
                if (au != null) {
                    int max = au.getStreamMaxVolume(AudioManager.STREAM_MUSIC);
                    au.setStreamVolume(AudioManager.STREAM_MUSIC, Math.round(val * max), 0);
                }
                break;
            }
            case CMD_SET_SILENT: {
                int mode = p.getInt(0);
                AudioManager au = (AudioManager) getSystemService(AUDIO_SERVICE);
                if (au != null) {
                    try {
                        au.setRingerMode(mode != 0 ? AudioManager.RINGER_MODE_VIBRATE : AudioManager.RINGER_MODE_NORMAL);
                    } catch (SecurityException ignored) {}
                }
                pushDeviceState();
                break;
            }
            case CMD_SET_ROTATION: {
                int autoRot = p.getInt(0);
                if (Settings.System.canWrite(this)) {
                    try {
                        Settings.System.putInt(getContentResolver(), Settings.System.ACCELEROMETER_ROTATION, autoRot != 0 ? 1 : 0);
                    } catch (Throwable ignored) {}
                }
                pushDeviceState();
                break;
            }
            case CMD_SET_TIMEOUT: {
                int ms = p.getInt(0);
                if (Settings.System.canWrite(this)) {
                    try {
                        Settings.System.putInt(getContentResolver(), Settings.System.SCREEN_OFF_TIMEOUT, Math.max(15000, ms));
                    } catch (Throwable ignored) {}
                }
                break;
            }
            case CMD_MEDIA_KEY: {
                int keyCode = p.getInt(0);
                AudioManager au = (AudioManager) getSystemService(AUDIO_SERVICE);
                if (au != null) {
                    long t = SystemClock.uptimeMillis();
                    au.dispatchMediaKeyEvent(new KeyEvent(t, t, KeyEvent.ACTION_DOWN, keyCode, 0));
                    au.dispatchMediaKeyEvent(new KeyEvent(t, t, KeyEvent.ACTION_UP, keyCode, 0));
                }
                pushMediaSession();
                break;
            }
            case CMD_OPEN_SETTINGS: {
                String action = readCString(payload, 0, 192);
                if (action.isEmpty()) action = Settings.ACTION_SETTINGS;
                final String act = action;
                runOnUiThread(() -> {
                    try {
                        startActivity(new Intent(act).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
                    } catch (Throwable ignored) {
                        try { startActivity(new Intent(Settings.ACTION_SETTINGS).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)); }
                        catch (Throwable ignored2) {}
                    }
                });
                break;
            }
            case CMD_SCAN_QR:
                runOnUiThread(() -> {
                    for (String act : new String[] {
                            "com.sec.android.app.camera.action.SCAN_QR_CODE",
                            "com.google.zxing.client.android.SCAN",
                            "android.media.action.STILL_IMAGE_CAMERA"}) {
                        try {
                            startActivity(new Intent(act).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
                            return;
                        } catch (Throwable ignored) {}
                    }
                });
                break;
            case CMD_SET_IME: {
                final boolean show = p.getInt(0) != 0;
                runOnUiThread(() -> {
                    InputMethodManager imm = (InputMethodManager) getSystemService(INPUT_METHOD_SERVICE);
                    View decor = getWindow() != null ? getWindow().getDecorView() : null;
                    if (imm != null && decor != null) {
                        if (show) {
                            decor.setFocusable(true);
                            decor.setFocusableInTouchMode(true);
                            decor.requestFocus();
                            imm.showSoftInput(decor, InputMethodManager.SHOW_FORCED);
                        } else {
                            imm.hideSoftInputFromWindow(decor.getWindowToken(), 0);
                        }
                    }
                });
                break;
            }
            case CMD_QUERY_GALLERY:
                queryGalleryAsync();
                break;
            case CMD_FETCH_WEATHER: {
                float lat = p.getFloat(0);
                float lon = p.getFloat(4);
                fetchWeatherAsync(lat, lon);
                break;
            }
            case CMD_CHECK_UPDATE:
                Updates.checkNow(this);
                break;
            default:
                break;
        }
    }

    private void queryGalleryAsync() {
        if (ioPool == null || ioPool.isShutdown()) return;
        ioPool.execute(() -> {
            try {
                String[] proj = { MediaStore.Images.Media._ID, MediaStore.Images.Media.DISPLAY_NAME, MediaStore.Images.Media.BUCKET_DISPLAY_NAME };
                try (Cursor c = getContentResolver().query(MediaStore.Images.Media.EXTERNAL_CONTENT_URI,
                        proj, null, null, MediaStore.Images.Media.DATE_ADDED + " DESC")) {
                    int count = c != null ? Math.min(c.getCount(), 64) : 0;
                    ByteBuffer meta = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN);
                    meta.putInt(count);
                    meta.putInt(0);
                    nativePushEvent(MSG_GALLERY_BATCH, 0, 0, 0, meta.array());
                }
            } catch (Throwable ignored) {}
        });
    }

    private void fetchWeatherAsync(float lat, float lon) {
        if (ioPool == null || ioPool.isShutdown()) return;
        ioPool.execute(() -> {
            try {
                String urlStr = String.format(Locale.US,
                    "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f&current=temperature_2m,weather_code,is_day&daily=weather_code,temperature_2m_max,temperature_2m_min&timezone=auto",
                    lat, lon);
                HttpURLConnection conn = (HttpURLConnection) new URL(urlStr).openConnection();
                conn.setConnectTimeout(8000);
                conn.setReadTimeout(8000);
                if (conn.getResponseCode() == 200) {
                    ByteArrayOutputStream baos = new ByteArrayOutputStream();
                    try (InputStream is = conn.getInputStream()) {
                        byte[] buf = new byte[4096];
                        int n;
                        while ((n = is.read(buf)) != -1 && baos.size() < 65536) baos.write(buf, 0, n);
                    }
                    byte[] data = baos.toByteArray();
                    int off = allocBulk(data.length);
                    if (off >= 0) {
                        synchronized (shm) {
                            ByteBuffer dup = shm.duplicate();
                            dup.position(BULK_OFFSET + off);
                            dup.put(data);
                        }
                        nativePushEvent(MSG_WEATHER_RESPONSE, 0, off, data.length, null);
                    }
                }
                conn.disconnect();
            } catch (Throwable ignored) {}
        });
    }
}
