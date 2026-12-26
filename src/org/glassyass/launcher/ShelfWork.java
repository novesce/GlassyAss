// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.os.Build;
import android.os.PerformanceHintManager;
import android.os.Process;
import android.view.Display;
import android.view.View;

// The direct canvas does the raster work on the main thread. Give Android
// the measured work on that thread only. No priority boost or affinity pin.
final class ShelfWork implements Runnable {
    private final View view;
    private PerformanceHintManager.Session session;
    private long target, earliest, interval, refreshAt;

    ShelfWork(View view) { this.view = view; }

    void visible(boolean shown) {
        view.removeCallbacks(this);
        if (!shown) stop();
        else if (session == null) view.post(this);
    }

    private long period() {
        Display display = view.getDisplay();
        float hz = display == null ? 0 : display.getRefreshRate();
        return hz >= 1 && hz <= 1000 ? Math.round(1e9 / hz) : 0;
    }

    @Override public void run() {
        if (session != null || !view.isAttachedToWindow() || !view.isShown()
                || view.isHardwareAccelerated()) return;
        try {
            PerformanceHintManager manager = view.getContext().getSystemService(PerformanceHintManager.class);
            target = period();
            if (manager == null || target == 0) return;
            interval = manager.getPreferredUpdateRateNanos();
            if (interval <= 0) return;
            session = manager.createHintSession(new int[]{Process.myTid()}, target);
            if (session != null && Build.VERSION.SDK_INT >= 35)
                session.setPreferPowerEfficiency(true);
        } catch (RuntimeException unsupported) {
            stop();
        }
    }

    long begin() {
        return session == null ? 0 : System.nanoTime();
    }

    void finish(long start) {
        if (start == 0 || session == null) return;
        long end = System.nanoTime();
        if (end <= start || end < earliest) return;
        try {
            // Recheck adaptive refresh without querying the display per frame.
            if (end >= refreshAt) {
                long next = period();
                if (next != 0 && next != target) {
                    session.updateTargetWorkDuration(next);
                    target = next;
                }
                refreshAt = end + 1_000_000_000L;
            }
            session.reportActualWorkDuration(end - start);
            earliest = end + interval;
        } catch (RuntimeException unsupported) {
            stop();
        }
    }

    private void stop() {
        if (session == null) return;
        try { session.close(); }
        catch (RuntimeException ignored) { }
        session = null;
        earliest = 0;
    }
}
