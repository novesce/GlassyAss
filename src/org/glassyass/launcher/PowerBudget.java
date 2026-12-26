// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.ActivityManager;
import android.os.Build;
import android.os.PowerManager;

// The same low-work renderer runs on battery and AC. Load limits change
// only with hardware capabilities, thermal pressure and window visibility.
final class PowerBudget {
    private static native int configure(int plan, boolean hot, boolean hidden, int api);
    private static final int CANVAS = 1, PRELOAD = 2, THERMAL = 4;
    private static final int BOOT = 64, LEGACY = 128, DIRECT = 256, SAVE = 512,
        LAYOUT = 1024, REFRESH = 2048;
    final PowerManager power;
    static final int AUTO = 0, FULL = 1, FROST = 2, AERO = 3, FAST = 4;
    private static final String PROFILE = "renderProfile";
    private static native int detect(boolean low, int heap, int api, boolean emulator, int selected);
    static native int shift(int width, int height, boolean tiny);
    static native boolean batchWorker(boolean enable);
    private static native int canvasPlan(long heap, long available, int width, int height,
                                         int span, int pitch, boolean trimming, int plan);
    static final int BACKDROP = 1 << 16;
    int layersForCanvas(int width, int height, int span, int pitch, boolean trimming) {
        if ((permits & CANVAS) == 0) return 0;
        Runtime rt = Runtime.getRuntime();
        long heap = rt.maxMemory(), available = heap - rt.totalMemory() + rt.freeMemory();
        return canvasPlan(heap, available, width, height, span, pitch, trimming, plan);
    }

    private final int profile;
    private int plan, permits;
    final boolean tiny, direct;
    final int automatic;
    int choice;
    volatile int mode;

    // A positive software probe is valid for this boot and OS image only.
    // Never infer a hardware driver from a failed probe or persist an EGL handle.
    private static final String RASTER_BOOT = "rasterBoot.v1";
    private static native int renderPlan(int profile, int selected, int previous, boolean sameBoot, int boot);
    private final boolean sameBoot;

    private void select(int next) {
        plan = next;
        choice = next & 7;
        mode = (next >> 3) & 7;
        configure(hidden);
    }

    private void configure(boolean offscreen) {
        hidden = offscreen;
        permits = configure(plan, hot, offscreen, Build.VERSION.SDK_INT);
    }

    boolean preloadScene() { return (permits & PRELOAD) != 0; }

    // FAST is the smallest hardware tier. Explicit Fast keeps the regular
    // layout. A manual Legacy session leaves the previous renderer intact.
    boolean automaticLegacy() { return (plan & LEGACY) != 0; }

    void regular(Home h) {
        android.content.SharedPreferences.Editor edit = h.prefs.edit().remove("legacyHome");
        if (automaticLegacy()) edit.putInt(PROFILE, FAST);
        edit.apply();
        h.recreate();
    }

    void choose(Home h, int selected) {
        int next = renderPlan(profile, selected, plan, sameBoot, -1);
        if (next == 0) return;
        stop();
        select(next);
        h.prefs.edit().putInt(PROFILE, choice).apply();
        if (automaticLegacy()) {
            h.useLegacy(false);
            return;
        }
        if (h.active) start();
        if ((next & LAYOUT) != 0) {
            h.panels.reset();
            h.controlBackground.trim();
            h.refreshMotion();
            if ((next & REFRESH) != 0) {
                h.surface.prepareMonth();
                h.surface.syncTime();
                // Batch repeated changes until Home is visible again.
                h.refresh.run();
            }
            h.surface.layoutScene(true);
        }
    }
    private boolean hot, hidden;
    private Runnable stopThermal;
    private int thermalSession;

    PowerBudget(Home home) {
        // The system thermal callback can outlive this Activity and its bitmap caches.
        power = home.getApplicationContext().getSystemService(PowerManager.class);
        ActivityManager am = home.getSystemService(ActivityManager.class);
        int selected = home.prefs.getInt(PROFILE, AUTO);
        profile = detect(am.isLowRamDevice(), am.getMemoryClass(), Build.VERSION.SDK_INT,
            Build.HARDWARE.equals("ranchu") || Build.HARDWARE.equals("goldfish"), selected);
        tiny = (profile & 8) != 0;
        automatic = profile & 7;
        int boot = -1;
        long token = -1;
        if ((profile & BOOT) != 0) {
            try {
                boot = android.provider.Settings.Global.getInt(home.getContentResolver(),
                    android.provider.Settings.Global.BOOT_COUNT, -1);
                if (boot >= 0) token = ((long)boot << 32) | (Build.FINGERPRINT.hashCode() & 0xffffffffL);
            } catch (RuntimeException unsupported) {
                // Some vendor builds restrict global settings.
                boot = -1;
            }
        }
        sameBoot = token >= 0 && home.prefs.getLong(RASTER_BOOT, -1) == token;
        select(renderPlan(profile, selected, 0, sameBoot, boot));
        direct = (plan & DIRECT) != 0;
        if ((plan & SAVE) != 0)
            home.prefs.edit().putLong(RASTER_BOOT, token).apply();
        if (home.traceLoad)
            android.util.Log.d("GlassyLoad", "profile " + mode + " automatic " + automatic + " tiny " + tiny
                + " direct canvas " + direct);
    }

    void start() {
        configure(false);
        if ((permits & THERMAL) != 0 && stopThermal == null) {
            try {
                stopThermal = Thermal.listen(power, this, ++thermalSession);
            } catch (RuntimeException unsupported) {
                // A vendor without a working thermal service can still render.
                hot = false;
                configure(false);
            }
        }
    }

    void stop() {
        configure(true);
        if (stopThermal == null) return;
        // A queued callback can outlive removal and arrive after the next start.
        ++thermalSession;
        try {
            stopThermal.run();
        } catch (RuntimeException unavailable) {
            // The service may already have gone away.
        }
        stopThermal = null;
    }

    // Isolate Android 10 classes from the Android 8 class loader.
    private static final class Thermal {
        static Runnable listen(PowerManager pm, PowerBudget owner, int session) {
            PowerManager.OnThermalStatusChangedListener listener = level -> {
                boolean warm = level >= PowerManager.THERMAL_STATUS_MODERATE;
                if (session != owner.thermalSession || owner.hidden || warm == owner.hot) return;
                owner.hot = warm;
                owner.configure(false);
            };
            pm.addThermalStatusListener(listener);
            return () -> pm.removeThermalStatusListener(listener);
        }
    }
}
