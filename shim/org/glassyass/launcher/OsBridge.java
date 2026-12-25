// SPDX-License-Identifier: GPL-3.0-only
// Ultra-minimal zero-logic OS Bridge (NativeActivity + NotificationListener + InstallReceiver).
// ZERO Views, ZERO Canvas, ZERO Adapters, ZERO Animations, ZERO Layout/Search/Business logic.
package org.glassyass.launcher;

import android.app.*;
import android.app.role.RoleManager;
import android.appwidget.*;
import android.content.*;
import android.content.pm.*;
import android.database.Cursor;
import android.graphics.Bitmap;
import android.graphics.drawable.*;
import android.hardware.camera2.CameraManager;
import android.media.*;
import android.media.session.*;
import android.net.Uri;
import android.os.*;
import android.provider.*;
import android.service.notification.NotificationListenerService;
import android.util.DisplayMetrics;
import android.view.*;
import android.view.inputmethod.InputMethodManager;
import java.io.*;
import java.net.*;
import java.nio.*;
import java.nio.charset.StandardCharsets;
import java.util.List;
import java.util.concurrent.*;
public final class OsBridge extends NativeActivity {
    static { System.loadLibrary("glassyass"); }
    private static final int SHM_HDR = 512, RING_CAP = 256, SLOT_SZ = 320, BULK_SZ = 4 * 1024 * 1024;
    private static final int C23_RING_OFF = SHM_HDR + RING_CAP * SLOT_SZ, BULK_OFF = C23_RING_OFF + RING_CAP * SLOT_SZ;
    private static final int C23_HEAD_OFF = 192, C23_TAIL_OFF = 256, REQ_AUTH = 701, REQ_ROLE = 702, REQ_WIDGET = 703, REQ_PICK = 704;
    private static volatile OsBridge active;
    private ByteBuffer shm;
    private AppWidgetHost widgetHost;
    private final ExecutorService bg = Executors.newSingleThreadExecutor();
    private boolean torchOn;

    private native int nativeBindIpc(ByteBuffer buffer, String filesDir, String cacheDir);
    private native int nativePushEvent(int type, int flags, int bulkOff, int bulkLen, byte[] payload);

    @Override protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        active = this;
        shm = ByteBuffer.allocateDirect(BULK_OFF + BULK_SZ).order(ByteOrder.LITTLE_ENDIAN);
        nativeBindIpc(shm, getFilesDir().getAbsolutePath(), getCacheDir().getAbsolutePath());
        widgetHost = new AppWidgetHost(this, 0x4741);
        widgetHost.startListening();
        pushDeviceState();
    }
    @Override protected void onNewIntent(Intent intent) { super.onNewIntent(intent); setIntent(intent); nativePushEvent(16, 0, 0, 0, null); }
    @Override public void onWindowFocusChanged(boolean hasFocus) { super.onWindowFocusChanged(hasFocus); if (hasFocus) pushInsets(); }
    @Override protected void onDestroy() {
        if (widgetHost != null) widgetHost.stopListening();
        bg.shutdownNow();
        if (active == this) active = null;
        super.onDestroy();
    }
    @Override protected void onActivityResult(int req, int res, Intent data) {
        super.onActivityResult(req, res, data);
        if (req == REQ_AUTH) nativePushEvent(10, res == RESULT_OK ? 1 : 0, 0, 0, new byte[]{(byte)(res == RESULT_OK ? 1 : 0)});
        else if (req == REQ_WIDGET && res == RESULT_OK && data != null)
            nativePushEvent(6, 1, 0, 0, ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putInt(data.getIntExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, -1)).array());
    }

    // Invoked strictly OFF hot paths by C23 via minimal JNIEnv* vtable when c23_to_os has commands.
    public void drainOsCommands() {
        if (shm == null) return;
        int head = shm.getInt(C23_HEAD_OFF), tail = shm.getInt(C23_TAIL_OFF);
        while (tail != head) {
            int base = C23_RING_OFF + (tail & (RING_CAP - 1)) * SLOT_SZ;
            int type = shm.getShort(base) & 0xffff, flags = shm.getShort(base + 2) & 0xffff, boff = shm.getInt(base + 8), blen = shm.getInt(base + 12);
            byte[] p = new byte[256];
            ByteBuffer dup = shm.duplicate().order(ByteOrder.LITTLE_ENDIAN); dup.position(base + 16); dup.get(p);
            shm.putInt(C23_TAIL_OFF, ++tail);
            dispatchCmd(type, flags, boff, blen, p);
        }
    }

    @SuppressWarnings("deprecation")
    private void dispatchCmd(int type, int flags, int boff, int blen, byte[] p) {
        ByteBuffer pb = ByteBuffer.wrap(p).order(ByteOrder.LITTLE_ENDIAN);
        try {
            switch (type) {
                case 100: bg.execute(this::scanAppsBatch); break;
                case 101: bg.execute(() -> fetchIconBatch(flags, boff, blen)); break;
                case 102: launchApp(cstr(p, 0, 192), pb.getInt(192), pb.getInt(196), pb.getInt(200), pb.getInt(204)); break;
                case 104: startActivity(new Intent(Intent.ACTION_DELETE, Uri.parse("package:" + cstr(p, 0, 128)))); break;
                case 105: startActivity(new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.parse("package:" + cstr(p, 0, 128)))); break;
                case 106: requestDefaultHome(); break;
                case 107: startActivityForResult(new Intent(AppWidgetManager.ACTION_APPWIDGET_PICK).putExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, widgetHost.allocateAppWidgetId()), REQ_WIDGET); break;
                case 108: widgetHost.deleteAppWidgetId(pb.getInt(0)); break;
                case 109: AppWidgetManager.getInstance(this).updateAppWidgetOptions(pb.getInt(0), new Bundle()); break;
                case 110: { CameraManager cm = (CameraManager)getSystemService(CAMERA_SERVICE); if (cm != null && cm.getCameraIdList().length > 0) { cm.setTorchMode(cm.getCameraIdList()[0], flags != 0); torchOn = flags != 0; } break; }
                case 111: if (Settings.System.canWrite(this)) Settings.System.putInt(getContentResolver(), Settings.System.SCREEN_BRIGHTNESS, pb.getInt(0)); break;
                case 112: ((AudioManager)getSystemService(AUDIO_SERVICE)).setStreamVolume(pb.getInt(0), pb.getInt(4), 0); break;
                case 113: ((AudioManager)getSystemService(AUDIO_SERVICE)).setRingerMode(pb.getInt(0)); break;
                case 114: if (Settings.System.canWrite(this)) Settings.System.putInt(getContentResolver(), Settings.System.ACCELEROMETER_ROTATION, pb.getInt(0)); break;
                case 115: if (Settings.System.canWrite(this)) Settings.System.putInt(getContentResolver(), Settings.System.SCREEN_OFF_TIMEOUT, pb.getInt(0)); break;
                case 116: { AudioManager am = (AudioManager)getSystemService(AUDIO_SERVICE); if (am != null) { int kc = pb.getInt(0); am.dispatchMediaKeyEvent(new KeyEvent(KeyEvent.ACTION_DOWN, kc)); am.dispatchMediaKeyEvent(new KeyEvent(KeyEvent.ACTION_UP, kc)); } break; }
                case 117: startActivity(new Intent(cstr(p, 0, 128)).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)); break;
                case 118: startActivity(new Intent("com.google.zxing.client.android.SCAN").addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)); break;
                case 119: { KeyguardManager km = (KeyguardManager)getSystemService(KEYGUARD_SERVICE); Intent it = km == null ? null : km.createConfirmDeviceCredentialIntent(cstr(p, 0, 96), ""); if (it != null) startActivityForResult(it, REQ_AUTH); else nativePushEvent(10, 1, 0, 0, new byte[]{1}); break; }
                case 120: { InputMethodManager imm = (InputMethodManager)getSystemService(INPUT_METHOD_SERVICE); if (imm != null && getWindow() != null) { if (flags != 0) imm.showSoftInput(getWindow().getDecorView(), InputMethodManager.SHOW_IMPLICIT); else imm.hideSoftInputFromWindow(getWindow().getDecorView().getWindowToken(), 0); } break; }
                case 121: bg.execute(this::queryGalleryBatch); break;
                case 122: bg.execute(() -> fetchWeatherHttp(cstr(p, 0, 240))); break;
                case 123: bg.execute(() -> sideloadApk(cstr(p, 0, 240))); break;
                case 124: case 125: startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"), REQ_PICK); break;
                default: break;
            }
        } catch (Throwable ignored) {}
    }

    private void scanAppsBatch() {
        LauncherApps la = (LauncherApps)getSystemService(LAUNCHER_APPS_SERVICE);
        UserManager um = (UserManager)getSystemService(USER_SERVICE);
        PackageManager pm = getPackageManager();
        ByteBuffer out = shm.duplicate().order(ByteOrder.LITTLE_ENDIAN);
        int off = 0, count = 0;
        for (UserHandle u : um.getUserProfiles()) {
            long serial = um.getSerialNumberForUser(u);
            for (LauncherActivityInfo info : la.getActivityList(null, u)) {
                if (off + 384 > BULK_SZ / 2 || count >= 2048) break;
                ComponentName cn = info.getComponentName();
                if (getPackageName().equals(cn.getPackageName())) continue;
                String comp = cn.flattenToString(), label = String.valueOf(info.getLabel());
                ApplicationInfo ai = info.getApplicationInfo();
                long rev = 0, inst = 0;
                try { PackageInfo pi = pm.getPackageInfo(cn.getPackageName(), 0); rev = pi.lastUpdateTime; inst = pi.firstInstallTime; } catch (Exception ignored) {}
                int pos = BULK_OFF + off, fl = ((ai.flags & ApplicationInfo.FLAG_SYSTEM) != 0 ? 1 : 0) | (ai.category == ApplicationInfo.CATEGORY_GAME ? 2 : 0) | (serial != 0 ? 4 : 0) | 16;
                out.putLong(pos, fnv64(comp + "#" + serial)).putLong(pos + 8, rev).putInt(pos + 16, (int)serial)
                   .putInt(pos + 20, fl).putInt(pos + 24, ai.category).putInt(pos + 28, 0).putLong(pos + 32, inst);
                putFixedStr(out, pos + 40, 192, comp); putFixedStr(out, pos + 232, 96, label);
                off += 384; count++;
            }
        }
        nativePushEvent(1, count, 0, off, null);
    }

    private void fetchIconBatch(int edgePx, int reqOff, int reqCount) {
        int px = Math.max(24, Math.min(128, edgePx > 0 ? edgePx : 64)), batch = Math.min(16, Math.max(0, reqCount));
        PackageManager pm = getPackageManager();
        ByteBuffer b = shm.duplicate().order(ByteOrder.LITTLE_ENDIAN);
        int hdrOff = BULK_SZ / 2, pixOff = hdrOff + batch * 64, written = 0;
        for (int i = 0; i < batch; i++) {
            byte[] cb = new byte[192]; b.position(BULK_OFF + reqOff + i * 192); b.get(cb);
            String comp = cstr(cb, 0, 192); ComponentName cn = ComponentName.unflattenFromString(comp);
            if (cn == null) continue;
            try {
                Drawable d = pm.getActivityIcon(cn);
                if (d instanceof AdaptiveIconDrawable) d = ((AdaptiveIconDrawable)d).getForeground();
                if (!(d instanceof BitmapDrawable) || ((BitmapDrawable)d).getBitmap() == null) continue;
                Bitmap bm = Bitmap.createScaledBitmap(((BitmapDrawable)d).getBitmap(), px, px, true);
                if (bm.getConfig() != Bitmap.Config.ARGB_8888) bm = bm.copy(Bitmap.Config.ARGB_8888, false);
                int bytes = px * px * 4; if (pixOff + bytes > BULK_SZ) break;
                int hp = BULK_OFF + hdrOff + written * 64;
                b.putLong(hp, fnv64(comp + "#0")).putLong(hp + 8, 0).putInt(hp + 16, px).putInt(hp + 20, px)
                 .putInt(hp + 24, px * 4).putInt(hp + 28, 0).putInt(hp + 32, pixOff).putInt(hp + 36, bytes);
                ByteBuffer dst = shm.duplicate(); dst.position(BULK_OFF + pixOff); dst.limit(BULK_OFF + pixOff + bytes);
                bm.copyPixelsToBuffer(dst); pixOff += bytes; written++;
            } catch (Throwable ignored) {}
        }
        nativePushEvent(2, written, hdrOff, pixOff - hdrOff, null);
    }

    private void launchApp(String comp, int x, int y, int w, int h) {
        ComponentName cn = ComponentName.unflattenFromString(comp); if (cn == null) return;
        Intent it = new Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_LAUNCHER).setComponent(cn)
            .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_RESET_TASK_IF_NEEDED);
        if (w > 0 && h > 0 && getWindow() != null) startActivity(it, ActivityOptions.makeScaleUpAnimation(getWindow().getDecorView(), x, y, w, h).toBundle());
        else startActivity(it);
    }

    private void requestDefaultHome() {
        if (Build.VERSION.SDK_INT >= 29) {
            RoleManager rm = (RoleManager)getSystemService(ROLE_SERVICE);
            if (rm != null && rm.isRoleAvailable(RoleManager.ROLE_HOME) && !rm.isRoleHeld(RoleManager.ROLE_HOME)) {
                startActivityForResult(rm.createRequestRoleIntent(RoleManager.ROLE_HOME), REQ_ROLE); return;
            }
        }
        startActivity(new Intent(Settings.ACTION_HOME_SETTINGS).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
    }

    private void queryGalleryBatch() {
        String[] cols = { MediaStore.Images.Media._ID, MediaStore.Images.Media.DATE_MODIFIED };
        ByteBuffer b = shm.duplicate().order(ByteOrder.LITTLE_ENDIAN);
        int off = BULK_SZ - 65536, n = 0;
        try (Cursor c = getContentResolver().query(MediaStore.Images.Media.EXTERNAL_CONTENT_URI, cols, null, null, MediaStore.Images.Media.DATE_MODIFIED + " DESC")) {
            while (c != null && c.moveToNext() && n < 256) { b.putLong(BULK_OFF + off + n * 16, c.getLong(0)).putLong(BULK_OFF + off + n * 16 + 8, c.getLong(1)); n++; }
        } catch (Throwable ignored) {}
        nativePushEvent(11, n, off, n * 16, null);
    }

    private void fetchWeatherHttp(String urlStr) {
        try {
            HttpURLConnection con = (HttpURLConnection)URI.create(urlStr).toURL().openConnection();
            con.setConnectTimeout(6000); con.setReadTimeout(6000);
            try (InputStream in = con.getInputStream()) {
                byte[] buf = new byte[32768]; int total = 0, r;
                while (total < buf.length && (r = in.read(buf, total, buf.length - total)) > 0) total += r;
                int off = BULK_SZ - 32768; ByteBuffer dst = shm.duplicate(); dst.position(BULK_OFF + off); dst.put(buf, 0, total);
                nativePushEvent(12, con.getResponseCode(), off, total, null);
            }
        } catch (Throwable ignored) { nativePushEvent(12, 0, 0, 0, null); }
    }

    private void sideloadApk(String apkPath) {
        try {
            PackageInstaller pi = getPackageManager().getPackageInstaller();
            int sid = pi.createSession(new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL));
            try (PackageInstaller.Session s = pi.openSession(sid); OutputStream out = s.openWrite("base.apk", 0, -1); FileInputStream in = new FileInputStream(apkPath)) {
                byte[] buf = new byte[16384]; int r; while ((r = in.read(buf)) > 0) out.write(buf, 0, r); s.fsync(out);
                s.commit(PendingIntent.getBroadcast(this, sid, new Intent(this, InstallReceiver.class), PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_MUTABLE).getIntentSender());
            }
        } catch (Throwable ignored) { nativePushEvent(13, 0, 0, 0, null); }
    }

    @SuppressWarnings("deprecation")
    private void pushInsets() {
        DisplayMetrics dm = getResources().getDisplayMetrics();
        WindowInsets wi = getWindow() != null ? getWindow().getDecorView().getRootWindowInsets() : null;
        DisplayCutout dc = (wi != null && Build.VERSION.SDK_INT >= 28) ? wi.getDisplayCutout() : null;
        ByteBuffer p = ByteBuffer.allocate(56).order(ByteOrder.LITTLE_ENDIAN).putInt(dm.widthPixels).putInt(dm.heightPixels)
            .putInt(wi != null ? wi.getSystemWindowInsetTop() : 0).putInt(wi != null ? wi.getSystemWindowInsetBottom() : 0)
            .putInt(wi != null ? wi.getSystemWindowInsetLeft() : 0).putInt(wi != null ? wi.getSystemWindowInsetRight() : 0)
            .putInt(dc != null ? dc.getSafeInsetTop() : 0).putInt(dc != null ? dc.getSafeInsetBottom() : 0)
            .putInt(dc != null ? dc.getSafeInsetLeft() : 0).putInt(dc != null ? dc.getSafeInsetRight() : 0)
            .putInt(0).putFloat(dm.density).putInt(getResources().getConfiguration().smallestScreenWidthDp).putInt(0);
        nativePushEvent(4, 0, 0, 0, p.array());
    }

    private void pushDeviceState() {
        ActivityManager am = (ActivityManager)getSystemService(ACTIVITY_SERVICE);
        ActivityManager.MemoryInfo mi = new ActivityManager.MemoryInfo(); if (am != null) am.getMemoryInfo(mi);
        PowerManager pm = (PowerManager)getSystemService(POWER_SERVICE);
        float aScale = Settings.Global.getFloat(getContentResolver(), Settings.Global.ANIMATOR_DURATION_SCALE, 1f);
        float tScale = Settings.Global.getFloat(getContentResolver(), Settings.Global.TRANSITION_ANIMATION_SCALE, 1f);
        int fl = (am != null && am.isLowRamDevice() ? 1 : 0) | (pm != null && pm.isPowerSaveMode() ? 2 : 0) | (torchOn ? 64 : 0) | (Settings.System.canWrite(this) ? 1024 : 0);
        ByteBuffer p = ByteBuffer.allocate(44).order(ByteOrder.LITTLE_ENDIAN).putLong(mi.totalMem).putLong(mi.availMem)
            .putInt(Build.VERSION.SDK_INT).putInt(am != null ? am.getMemoryClass() : 96).putInt(Runtime.getRuntime().availableProcessors())
            .putInt(100).putFloat(aScale).putFloat(tScale).putInt(fl);
        nativePushEvent(5, 0, 0, 0, p.array());
    }

    private static long fnv64(String s) { long h = 0xcbf29ce484222325L; for (byte b : s.getBytes(StandardCharsets.UTF_8)) h = (h ^ (b & 0xffL)) * 0x100000001b3L; return h; }
    private static String cstr(byte[] b, int off, int max) { int n = 0; while (n < max && off + n < b.length && b[off + n] != 0) n++; return new String(b, off, n, StandardCharsets.UTF_8); }
    private static void putFixedStr(ByteBuffer b, int pos, int cap, String s) { byte[] u = s.getBytes(StandardCharsets.UTF_8); int n = Math.min(u.length, cap - 1); for (int i = 0; i < n; i++) b.put(pos + i, u[i]); b.put(pos + n, (byte)0); }
    public static final class MediaBridge extends NotificationListenerService {
        @Override public void onListenerConnected() { publishActiveMedia(); }
        public void publishActiveMedia() {
            OsBridge host = active; if (host == null) return;
            try {
                List<MediaController> cs = ((MediaSessionManager)getSystemService(MEDIA_SESSION_SERVICE)).getActiveSessions(new ComponentName(this, MediaBridge.class));
                if (cs.isEmpty()) return;
                MediaMetadata m = cs.get(0).getMetadata(); PlaybackState ps = cs.get(0).getPlaybackState();
                ByteBuffer p = ByteBuffer.allocate(256).order(ByteOrder.LITTLE_ENDIAN).putInt(ps != null ? ps.getState() : 0)
                    .putLong(ps != null ? ps.getPosition() : 0L).putLong(m != null ? m.getLong(MediaMetadata.METADATA_KEY_DURATION) : 0L);
                putFixedStr(p, 20, 116, m != null && m.getString(MediaMetadata.METADATA_KEY_TITLE) != null ? m.getString(MediaMetadata.METADATA_KEY_TITLE) : "");
                putFixedStr(p, 136, 116, m != null && m.getString(MediaMetadata.METADATA_KEY_ARTIST) != null ? m.getString(MediaMetadata.METADATA_KEY_ARTIST) : "");
                host.nativePushEvent(7, 1, 0, 0, p.array());
            } catch (Throwable ignored) {}
        }
    }
    public static final class InstallReceiver extends BroadcastReceiver {
        @Override public void onReceive(Context ctx, Intent intent) {
            OsBridge host = active; if (host == null || intent == null) return;
            int st = intent.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
            host.nativePushEvent(13, st == PackageInstaller.STATUS_SUCCESS ? 1 : 0, st, 0, null);
        }
    }
    public static final class LauncherEntry extends Activity {
        @Override protected void onCreate(Bundle saved) { super.onCreate(saved); startActivity(new Intent(this, OsBridge.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_SINGLE_TOP)); finish(); }
    }
}
