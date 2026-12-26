// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.graphics.*;
import android.util.LruCache;

// Android bitmap adapter. launcher_glass.c paints the entire RGBA layer.
// Only the geometry and color of a pane are cached, never its contents.
final class LauncherRim {
    private static final LruCache<String, Bitmap> cache = new LruCache<String, Bitmap>(3 << 20) {
        @Override protected int sizeOf(String key, Bitmap value) { return value.getAllocationByteCount(); }
    };
    static void trim() { cache.evictAll(); }
    // Share the existing byte budget across Home and Control Center. Only
    // the neutral tile artwork belongs here, never a dialog or its contents.
    static Bitmap findTile(String key) { return cache.get(key); }
    static void keepTile(String key, Bitmap tile) {
        if (tile.getAllocationByteCount() <= cache.maxSize()) cache.put(key, tile);
    }

    // Shared by synchronous UI draws. No bitmap or shader is bound to this paint.
    private static final Paint paint = new Paint(Paint.FILTER_BITMAP_FLAG);
    private final boolean moving;
    private static final int[] plan = new int[4]; // columns, rows, scaled radius and density
    private Bitmap image;
    private float radius, density;
    private int color, width, height;

    LauncherRim() { this(false); }
    LauncherRim(boolean moving) { this.moving = moving; }

    static int wallpaper(Home h) {
        return h.night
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
                    GlassOptions.planRim(plan, w, h, r, d, moving);
                    int cols = plan[0], rows = plan[1];
                    next = moving && image != null && image.getWidth() == cols && image.getHeight() == rows
                        ? image : Bitmap.createBitmap(cols, rows, Bitmap.Config.ARGB_8888);
                    if (!Home.rim(next, Float.intBitsToFloat(plan[2]), Float.intBitsToFloat(plan[3]), argb, false))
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
