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
    private final boolean lowRam;
    private boolean hot, hidden;
    private Runnable stopThermal;
    private int thermalSession;

    PowerBudget(Home home) {
        power = home.getSystemService(PowerManager.class);
        lowRam = home.getSystemService(ActivityManager.class).isLowRamDevice();
        configure(lowRam, false, false);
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
