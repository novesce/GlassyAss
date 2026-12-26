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

    static final int DEVICE=0, MEMORY=1, REVEAL=2, OPEN=3;
    static final int LOW_RAM=1, LOW_MEMORY=2, POWER_SERVICE=4, ACCELERATED=8, SHOWN=16, SAVING=32;
    private final int[] pivot = new int[2];
    private boolean nativeReady;

    public void useNative(boolean enabled) { nativeReady = enabled; }

    // a/b are heap MiB and core count for DEVICE, view bounds for OPEN.
    static int javaEffect(int stage, int flags, int a, int b, long ram, float animator,
            float transition, int padding, int edge, int[] xy) {
        if (stage == DEVICE) return (flags & LOW_RAM) == 0 && a >= 96 && b >= 2 ? 1 : 0;
        if (stage == MEMORY) return (flags & POWER_SERVICE) != 0 && (flags & LOW_MEMORY) == 0
                && ram > (1L << 30) ? 1 : 0;
        if ((flags & ACCELERATED) == 0 || (flags & SHOWN) == 0 || (flags & SAVING) != 0
                || !(animator > 0)) return 0;
        if (stage == REVEAL) return 145;
        if (stage != OPEN || !(transition > 0) || a < edge || b < edge
                || xy == null || xy.length < 2) return 0;
        xy[0] = (a - edge) / 2;
        xy[1] = Math.min(padding, b - edge);
        return 1;
    }

    private int plan(int stage, int flags, int a, int b, long ram, float animator,
            float transition, int padding, int edge) {
        return nativeReady
                ? Workspace.effect(stage, flags, a, b, ram, animator, transition, padding, edge, pivot)
                : javaEffect(stage, flags, a, b, ram, animator, transition, padding, edge, pivot);
    }

    public boolean ready(Activity home) {
        ActivityManager manager = (ActivityManager)home.getSystemService(Context.ACTIVITY_SERVICE);
        if (manager == null || plan(DEVICE, manager.isLowRamDevice() ? LOW_RAM : 0,
                manager.getMemoryClass(), Runtime.getRuntime().availableProcessors(),
                0, 0, 0, 0, 0) == 0) return false;
        ActivityManager.MemoryInfo memory = new ActivityManager.MemoryInfo();
        manager.getMemoryInfo(memory);
        power = (PowerManager)home.getApplicationContext().getSystemService(Context.POWER_SERVICE);
        int flags = (power != null ? POWER_SERVICE : 0) | (memory.lowMemory ? LOW_MEMORY : 0);
        return plan(MEMORY, flags, 0, 0, memory.totalMem, 0, 0, 0, 0) != 0;
    }

    private int animation(View view, int stage, int edge) {
        if (view == null) return 0;
        int flags = (view.isHardwareAccelerated() ? ACCELERATED : 0) | (view.isShown() ? SHOWN : 0);
        float animator = 0, transition = 0;
        try {
            // Avoid Settings provider calls for hidden views and power saver.
            if (flags == (ACCELERATED | SHOWN)) {
                if (power.isPowerSaveMode()) flags |= SAVING;
                else {
                    android.content.ContentResolver resolver = view.getContext().getContentResolver();
                    animator = Settings.Global.getFloat(resolver, Settings.Global.ANIMATOR_DURATION_SCALE, 1);
                    if (stage == OPEN && animator > 0)
                        transition = Settings.Global.getFloat(resolver, Settings.Global.TRANSITION_ANIMATION_SCALE, 1);
                }
            }
        } catch (RuntimeException unavailable) {
            return 0;
        }
        return plan(stage, flags, view.getWidth(), view.getHeight(), 0, animator, transition,
                view.getPaddingTop(), edge);
    }

    public void reveal(View view, int distance) {
        int duration = animation(view, REVEAL, 0);
        if (duration == 0) return;
        view.animate().cancel();
        view.setTranslationY(distance);
        view.animate().translationY(0).setDuration(duration).setInterpolator(ease).start();
    }

    public void open(Activity home, Intent intent, View source, int edge) {
        if (animation(source, OPEN, edge) != 0) {
            ActivityOptions zoom = ActivityOptions.makeScaleUpAnimation(source, pivot[0], pivot[1], edge, edge);
            home.startActivity(intent, zoom.toBundle());
        } else home.startActivity(intent);
    }
}
