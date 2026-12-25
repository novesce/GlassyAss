// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.ActivityManager;
import android.os.Build;
import android.os.PowerManager;

// The same low-work renderer runs on battery and AC. Load limits change
// only with hardware capabilities, thermal pressure and window visibility.
final class PowerBudget {
    private static native void configure(boolean lowRam, boolean hot, boolean hidden);
    private final PowerManager power;
    static final int AUTO = 0, FULL = 1, FROST = 2, AERO = 3, FAST = 4;
    private static final String PROFILE = "renderProfile";
    private static native int detect(boolean low, int heap, int api);
    static native int shift(int width, int height, boolean tiny);
    static native boolean batchWorker(boolean enable);
    private static native int canvasPlan(long heap, long available, int width, int height,
                                         int span, int pitch, boolean trimming, boolean solid);
    static final int BACKDROP = 1 << 16;
    int layersForCanvas(int width, int height, int span, int pitch, boolean trimming) {
        if (hot || hidden) return 0;
        Runtime rt = Runtime.getRuntime();
        long heap = rt.maxMemory(), available = heap - rt.totalMemory() + rt.freeMemory();
        return canvasPlan(heap, available, width, height, span, pitch, trimming, mode == FAST);
    }

    private final boolean reportedLow;
    private boolean lowRam;
    final boolean tiny, direct;
    final int automatic;
    int choice;
    volatile int mode;

    private void select(int selected) {
        choice = selected >= AUTO && selected <= FAST ? selected : AUTO;
        mode = choice == AUTO ? automatic : choice;
        // Keep small scratch and icon staging limits even when the
        // user selects full glass on a memory-constrained device.
        lowRam = reportedLow || automatic == AERO || automatic == FAST || mode != FULL;
        configure(lowRam, hot, hidden);
    }

    boolean preloadScene() { return !lowRam && !hot && !hidden; }

    // FAST is the smallest hardware tier. Explicit Fast keeps the regular
    // layout. A manual Legacy session leaves the previous renderer intact.
    boolean automaticLegacy() { return choice == AUTO && automatic == FAST; }

    void regular(Home h) {
        android.content.SharedPreferences.Editor edit = h.prefs.edit().remove("legacyHome");
        if (automaticLegacy()) edit.putInt(PROFILE, FAST);
        edit.apply();
        h.recreate();
    }

    void choose(Home h, int selected) {
        if (selected == choice) return;
        int before = mode;
        stop();
        select(selected);
        h.prefs.edit().putInt(PROFILE, choice).apply();
        if (automaticLegacy()) {
            h.useLegacy(false);
            return;
        }
        if (h.active) start();
        if (mode != before) {
            h.panels.reset();
            h.controlBackground.trim();
            h.refreshMotion();
            if (mode == FAST || before == FAST || (tiny && (mode == FULL || before == FULL))) {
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
        power = home.getSystemService(PowerManager.class);
        ActivityManager am = home.getSystemService(ActivityManager.class);
        reportedLow = am.isLowRamDevice();
        int profile = detect(reportedLow, am.getMemoryClass(), Build.VERSION.SDK_INT);
        tiny = (profile & 8) != 0;
        automatic = profile & 7;
        select(home.prefs.getInt(PROFILE, AUTO));
        // No EGL context probe is needed for the smallest Home.
        direct = automaticLegacy() || SoftwareDisplay.useCanvas(automatic != FULL);
        if (home.traceLoad)
            android.util.Log.d("GlassyLoad", "profile " + mode + " automatic " + automatic + " tiny " + tiny
                + " direct canvas " + direct);
    }

    void start() {
        hidden = false;
        configure(lowRam, hot, false);
        if (!lowRam && stopThermal == null && Build.VERSION.SDK_INT >= 29) {
            try {
                stopThermal = Thermal.listen(power, this, ++thermalSession);
            } catch (RuntimeException unsupported) {
                // A vendor without a working thermal service can still render.
                hot = false;
                configure(false, false, false);
            }
        }
    }

    void stop() {
        hidden = true;
        configure(lowRam, hot, true);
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
                configure(owner.lowRam, warm, false);
            };
            pm.addThermalStatusListener(listener);
            return () -> pm.removeThermalStatusListener(listener);
        }
    }
}
