// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.content.res.Configuration;
import android.graphics.*;
import android.util.LruCache;

// Android bitmap adapter. launcher_glass.c paints the entire RGBA layer.
// Only the geometry and color of a pane are cached, never its contents.
final class LauncherRim {
    private static final LruCache<String, Bitmap> cache = new LruCache<String, Bitmap>(3 << 20) {
        @Override protected int sizeOf(String key, Bitmap value) { return value.getAllocationByteCount(); }
    };
    static void trim() { cache.evictAll(); }

    private final Paint paint = new Paint(Paint.FILTER_BITMAP_FLAG);
    private final boolean moving;
    private Bitmap image;
    private float radius, density;
    private int color, width, height;

    LauncherRim() { this(false); }
    LauncherRim(boolean moving) { this.moving = moving; }

    static int wallpaper(Home h) {
        int mode = h.getResources().getConfiguration().uiMode;
        return (mode & Configuration.UI_MODE_NIGHT_MASK) == Configuration.UI_MODE_NIGHT_YES
            ? 0x40555555 : 0x33efefef;
    }

    void draw(Canvas c, RectF bounds, float r, float d, int argb) {
        int w = Math.round(bounds.width()), h = Math.round(bounds.height());
        if (w < 1 || h < 1)
            return;
        if (image == null || w != width || h != height || r != radius || d != density || argb != color) {
            try {
                String key = moving ? null : w + ":" + h + ":" + r + ":" + d + ":" + argb;
                Bitmap next = moving ? null : cache.get(key);
                if (next == null) {
                    float k = (float) Math.min(1, Math.sqrt((moving ? 150000.0 : 350000.0) / w / h));
                    int cols = Math.max(1, Math.round(w * k)), rows = Math.max(1, Math.round(h * k));
                    next = moving && image != null && image.getWidth() == cols && image.getHeight() == rows
                        ? image : Bitmap.createBitmap(cols, rows, Bitmap.Config.ARGB_8888);
                    if (!Home.rim(next, r * k, d * k, argb, false))
                        return;
                    if (!moving)
                        cache.put(key, next);
                }
                image = next;
                width = w;
                height = h;
                radius = r;
                density = d;
                color = argb;
            } catch (OutOfMemoryError lowMemory) {
                cache.evictAll();
                image = null;
                return;
            }
        }
        c.drawBitmap(image, null, bounds, paint);
    }
}
