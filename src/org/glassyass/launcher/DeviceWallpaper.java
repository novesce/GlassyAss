// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.WallpaperColors;
import android.app.WallpaperManager;
import android.graphics.*;
import android.graphics.drawable.ColorDrawable;
import android.os.Build;
import android.view.*;

import static android.view.WindowManager.LayoutParams.FLAG_SHOW_WALLPAPER;

// Let the compositor display the actual static or live wallpaper. No screen
// capture, storage access or copy of the system image is needed.
final class DeviceWallpaper {
    private final Home h;
    private final WallpaperManager service;
    private float last = -1;
    private Colors colors;

    DeviceWallpaper(Home home) {
        h = home;
        service = WallpaperManager.getInstance(h);
        Window window = h.getWindow();
        window.setBackgroundDrawable(new ColorDrawable(Color.TRANSPARENT));
        window.setFormat(PixelFormat.TRANSLUCENT);
        window.addFlags(FLAG_SHOW_WALLPAPER);
        if (Build.VERSION.SDK_INT >= 27) colors = new Colors();
    }

    void stop() {
        if (colors != null) colors.stop();
        Window window = h.getWindow();
        window.clearFlags(FLAG_SHOW_WALLPAPER);
        window.setBackgroundDrawable(h.powerBudget.direct ? null : new ColorDrawable(0xff121a39));
        window.setFormat(PixelFormat.OPAQUE);
    }

    // Reuse the native frame's clamped travel, including reduced motion.
    // No requests while stationary, including clock-only frames.
    void pan(float left, float extra) {
        float offset = extra > 0 ? -left / extra : .5f;
        if (last == offset || h.surface.getWindowToken() == null) return;
        last = offset;
        try { service.setWallpaperOffsets(h.surface.getWindowToken(), offset, .5f); }
        catch (RuntimeException ignored) { /* Window token already detached. */ }
    }

    private final class Colors implements WallpaperManager.OnColorsChangedListener {
        private boolean registered;
        Colors() {
            try {
                service.addOnColorsChangedListener(this, h.ui);
                registered = true;
            } catch (RuntimeException ignored) { return; }
            h.optics.execute(() -> {
                try {
                    WallpaperColors initial = service.getWallpaperColors(WallpaperManager.FLAG_SYSTEM);
                    h.ui.post(() -> onColorsChanged(initial, WallpaperManager.FLAG_SYSTEM));
                } catch (RuntimeException ignored) {}
            });
        }
        void stop() {
            if (!registered) return;
            registered = false;
            service.removeOnColorsChangedListener(this);
        }
        @Override public void onColorsChanged(WallpaperColors colors, int which) {
            if (!registered || colors == null || h.ptr == 0 || (which & WallpaperManager.FLAG_SYSTEM) == 0) return;
            h.surface.photoContrast(Build.VERSION.SDK_INT >= 31
                ? (colors.getColorHints() & WallpaperColors.HINT_SUPPORTS_DARK_TEXT) != 0
                : colors.getPrimaryColor().luminance() > .35f);
        }
    }
}
