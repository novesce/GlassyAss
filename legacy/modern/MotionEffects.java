// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher.legacy;

import android.app.Activity;
import android.app.ActivityManager;
import android.app.ActivityOptions;
import android.content.Context;
import android.content.Intent;
import android.os.PowerManager;
import android.provider.Settings;
import android.view.View;
import android.view.animation.DecelerateInterpolator;

// Loaded once on API 21+. No per-frame listeners, bitmap captures or extra
// layers. A running transition is replaced on the same render node.
public final class MotionEffects implements Workspace.Motion {
    private final DecelerateInterpolator ease = new DecelerateInterpolator();
    private PowerManager power;

    public boolean ready(Activity home) {
        ActivityManager manager = (ActivityManager)home.getSystemService(Context.ACTIVITY_SERVICE);
        if (manager == null || manager.isLowRamDevice() || manager.getMemoryClass() < 96
                || Runtime.getRuntime().availableProcessors() < 2) return false;
        ActivityManager.MemoryInfo memory = new ActivityManager.MemoryInfo();
        manager.getMemoryInfo(memory);
        power = (PowerManager)home.getSystemService(Context.POWER_SERVICE);
        return power != null && memory.totalMem > (1L << 30) && !memory.lowMemory;
    }

    private boolean enabled(View view, boolean launch) {
        if (view == null || !view.isHardwareAccelerated() || !view.isShown()) return false;
        try {
            if (power.isPowerSaveMode()) return false;
            android.content.ContentResolver resolver = view.getContext().getContentResolver();
            return Settings.Global.getFloat(resolver, Settings.Global.ANIMATOR_DURATION_SCALE, 1) > 0
                && (!launch || Settings.Global.getFloat(resolver,
                    Settings.Global.TRANSITION_ANIMATION_SCALE, 1) > 0);
        } catch (RuntimeException unavailable) {
            return false;
        }
    }

    public void reveal(View view, int distance) {
        if (!enabled(view, false)) return;
        view.animate().cancel();
        view.setTranslationY(distance);
        view.animate().translationY(0).setDuration(145).setInterpolator(ease).start();
    }

    public void open(Activity home, Intent intent, View source, int edge) {
        if (enabled(source, true) && source.getWidth() >= edge && source.getHeight() >= edge) {
            int x = (source.getWidth() - edge) / 2;
            int y = Math.min(source.getPaddingTop(), source.getHeight() - edge);
            ActivityOptions zoom = ActivityOptions.makeScaleUpAnimation(source, x, y, edge, edge);
            home.startActivity(intent, zoom.toBundle());
        } else home.startActivity(intent);
    }
}
