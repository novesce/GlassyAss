// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.graphics.*;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.IntBuffer;
import java.util.Random;

// Run against the actual APK on a disposable emulator. Compare the old eager
// Android Canvas sequence with first use, retention and pressure recovery.
public final class ShelfRound {
    private static Bitmap pixels(int w, int h, Random rng) {
        int[] rgb = new int[w * h];
        for (int i = 0; i < rgb.length; ++i) rgb[i] = rng.nextInt() | 0xff000000;
        return Bitmap.createBitmap(rgb, w, h, Bitmap.Config.ARGB_8888);
    }

    private static Method glass(String name) {
        for (Method m : LibraryGlass.class.getDeclaredMethods())
            if (m.getName().equals(name)) {
                m.setAccessible(true);
                return m;
            }
        throw new AssertionError(name);
    }

    // Compare the complete software Canvas output with and without coverage.
    // Use nonintegral icon scaling, alpha holes and cropped mesh bands.
    private static void timing(Bitmap target, Paint fill, float[] vertices, float[] coords,
                               int floats, short[] full, int n, short[] reduced, int used) {
        // Same Android raster pipeline and identical mesh. Time just the
        // glass submission, alternating order to limit warmup bias.
        Canvas canvas = new Canvas(target);
        long[][] cpu = new long[2][61];
        for (int i = -12; i < cpu[0].length; ++i) {
            for (int j = 0; j < 2; ++j) {
                int k = (i + j) & 1;
                target.eraseColor(0xff413257);
                long start = android.os.Debug.threadCpuTimeNanos();
                canvas.drawVertices(Canvas.VertexMode.TRIANGLES, floats, vertices, 0, coords, 0,
                    null, 0, k == 0 ? full : reduced, 0, k == 0 ? n : used, fill);
                long elapsed = android.os.Debug.threadCpuTimeNanos() - start;
                if (i >= 0) cpu[k][i] = elapsed;
            }
        }
        for (long[] times : cpu) java.util.Arrays.sort(times);
        System.out.println("Android card " + n + " -> " + used + " indices, median CPU ns "
            + cpu[0][30] + " -> " + cpu[1][30]);
    }

    private static void buffers() throws Exception {
        if (android.os.Looper.getMainLooper() == null) android.os.Looper.prepareMainLooper();
        Class.forName("org.glassyass.launcher.Home");
        ByteBuffer frame = Surface.frameStorage();
        if (frame.capacity() != 30720 || frame.order() != ByteOrder.nativeOrder() ||
                Surface.frameOffset(ByteBuffer.allocate(31000)) != -1 ||
                Surface.frameOffset(ByteBuffer.allocateDirect(30719)) != -1)
            throw new AssertionError("frame storage");
        ByteBuffer mesh = ByteBuffer.allocateDirect((int)glass("meshBytes").invoke(null));
        int[] style = {2,72,65,50,16,28,3,2,22,0,9,4,4,45,50,0,63,0,0};
        IntBuffer positions = ByteBuffer.allocateDirect(16).order(ByteOrder.nativeOrder()).asIntBuffer();
        IntBuffer boxes = ByteBuffer.allocateDirect(64).order(ByteOrder.nativeOrder()).asIntBuffer();
        ByteBuffer masks = ByteBuffer.allocateDirect(48);
        float[] vertices = new float[338], coords = new float[338];
        short[] full = new short[864], reduced = new short[864], fused = new short[864];
        ByteBuffer view = ByteBuffer.allocateDirect((int)glass("frameBytes").invoke(null))
            .order(ByteOrder.nativeOrder());
        Bitmap a = Bitmap.createBitmap(320, 320, Bitmap.Config.ARGB_8888);
        Bitmap b = Bitmap.createBitmap(320, 320, Bitmap.Config.ARGB_8888);
        Bitmap[] images = {Bitmap.createBitmap(151, 151, Bitmap.Config.ARGB_8888), null, null, null};
        RectF dst = new RectF(18, 18, 142, 142);
        boxes.put(new int[]{18, 18, 142, 142});
        Paint fill = new Paint(Paint.FILTER_BITMAP_FLAG | Paint.ANTI_ALIAS_FLAG);
        Paint art = new Paint(Paint.FILTER_BITMAP_FLAG | Paint.ANTI_ALIAS_FLAG);
        Bitmap texture = pixels(320, 320, new Random(34));
        fill.setShader(new BitmapShader(texture, Shader.TileMode.CLAMP, Shader.TileMode.CLAMP));
        fill.setAlpha(200);
        int trials = 0;
        for (int mode : new int[]{2, 7}) {
            style[0] = mode;
            long plan = (long)glass("mesh").invoke(null, mesh, 320, 48f, 2f, style,
                0x6dfafafa, 45, mode == 7);
            if ((int)(plan >> 32) != 0x6dfafafa || (int)plan != (mode == 7 ? 511 : 200))
                throw new AssertionError("card material");
            for (int alpha : new int[]{0, 127, 254, 255, -1}) {
                images[0].eraseColor(0xff008866);
                if (alpha < 0) {
                    // Only one half of an interior quad contains this hole.
                    images[0].setPixel(83, 111, 0);
                } else {
                    for (int y = 45; y < 84; ++y)
                        for (int x = 50; x < 73; ++x) images[0].setPixel(x, y, alpha << 24);
                }
                if (!LibraryGlass.coverage(mesh, images, boxes, masks)) throw new AssertionError("uncovered");
                for (int top : new int[]{0, -15, -43}) {
                    long packed = (long)glass("batch").invoke(null, mesh, positions, 0, 0, top,
                        320, 320, vertices, coords, full);
                    int n = (int)(packed >>> 16) & 65535, used = LibraryGlass.exposed(mesh, masks, reduced);
                    if (alpha < 0 && (used % 6 != 3)) throw new AssertionError("half quad");
                    if (mesh.get(0) != 1 || mesh.get(1) != 0) throw new AssertionError("coverage slots");
                    if (used < 0 || used >= n || LibraryGlass.exposed(mesh, masks, new short[1]) != -1)
                        throw new AssertionError("indices " + n + " / " + used);
                    // A first fill must match the old full mesh followed by
                    // exposure. Losing a binding must restore the full array.
                    glass("layoutBatch").invoke(null, view, positions, 320, 320, mesh, 0, false);
                    long actual = (long)glass("paintFrame").invoke(null, view, mesh, positions,
                        vertices, coords, fused, 320, 320, 320, 320, 0, top, 0, 0, 0, 320, 1f, 0f, 0f, masks, -1);
                    if (actual != packed || view.getInt(60) != used || mesh.get(0) != 1)
                        throw new AssertionError("fused coverage plan");
                    for (int i = 0; i < used; ++i)
                        if (fused[i] != reduced[i]) throw new AssertionError("index order");
                    if (LibraryGlass.exposed(mesh, null, fused) != n || mesh.get(0) != 0)
                        throw new AssertionError("restore after rebinding");
                    for (int i = 0; i < n; ++i)
                        if (fused[i] != full[i]) throw new AssertionError("restored topology");
                    for (float shift : new float[]{0, -12.75f, -.5f, -.125f, .125f, .5f, 11.875f}) {
                        for (Bitmap target : new Bitmap[]{a, b}) {
                            target.eraseColor(0xff413257);
                            Canvas c = new Canvas(target);
                            c.translate(0, top + shift);
                            c.drawVertices(Canvas.VertexMode.TRIANGLES, (int)packed & 65535, vertices, 0,
                                coords, 0, null, 0, target == a ? full : reduced, 0, target == a ? n : used, fill);
                            c.drawBitmap(images[0], null, dst, art);
                        }
                        if (!a.sameAs(b)) throw new AssertionError("visible glass changed at " + shift);
                        ++trials;
                    }
                    // Follow the same partial card across several seams,
                    // then reverse. Check the retained indices as well as
                    // first publication against the fully drawn card.
                    int previous = -1;
                    for (float x : new float[]{0, .25f, 16.25f, 122.75f, 243.25f, 319, 182, 0, -84.5f, -250, 0}) {
                        int dx = Math.round(x);
                        actual = (long)glass("paintFrame").invoke(null, view, mesh, positions,
                            vertices, coords, fused, 320, 320, 320, 320, 0, top, dx, 0, 0, 320, 1f,
                            x - dx, 0f, masks, previous);
                        previous = view.getInt(60);
                        if (actual != packed || previous < 0 || previous > used || (x == 0 && previous != used))
                            throw new AssertionError("unrestored slide at " + x);
                        for (Bitmap target : new Bitmap[]{a,b}) {
                            target.eraseColor(0xff413257);
                            Canvas c = new Canvas(target);
                            c.translate(x, top);
                            c.drawVertices(Canvas.VertexMode.TRIANGLES, (int)packed & 65535, vertices, 0,
                                coords, 0, null, 0, target == a ? full : fused, 0, target == a ? n : previous, fill);
                            c.drawBitmap(images[0], null, dst, art);
                        }
                        if (!a.sameAs(b)) throw new AssertionError("visible glass changed at x=" + x);
                        ++trials;
                    }
                    if (alpha == 255 && top == 0)
                        timing(a, fill, vertices, coords, (int)packed & 65535, full, n, reduced, used);
                }
            }
        }
        // Reproduce the launcher's direct-buffer aliasing. Check empty cards
        // between populated ones and repeat after rotating the occupied slots.
        Bitmap[] many = new Bitmap[32];
        ByteBuffer scratch = ByteBuffer.allocateDirect(16 * many.length).order(ByteOrder.nativeOrder());
        IntBuffer input = scratch.asIntBuffer();
        scratch.limit(48 * many.length / 4);
        ByteBuffer packedMasks = scratch.slice(), separate = ByteBuffer.allocateDirect(scratch.limit());
        for (int round = 0; round < 8; round++) {
            input.clear();
            for (int i = 0; i < many.length; i++) {
                many[i] = (i + round) % 5 == 0 ? images[0] : null;
                int x = 18 + 150 * (i & 1), y = 18 + 150 * ((i / 2) & 1);
                input.put(x).put(y).put(x + 124).put(y + 124);
            }
            if (!LibraryGlass.coverage(mesh, many, input, separate)
                    || !LibraryGlass.coverage(mesh, many, input, packedMasks)
                    || !packedMasks.equals(separate)) throw new AssertionError("packed card masks");
        }
        images[0].eraseColor(0xfe000000);
        if (!LibraryGlass.coverage(mesh, images, boxes, masks))
            throw new AssertionError("missing transparent mask");
        for (int i = 0; i < masks.capacity(); ++i)
            if (masks.get(i) != 0) throw new AssertionError("false opacity");
        if (LibraryGlass.coverage(mesh, images, boxes, ByteBuffer.allocateDirect(47)))
            throw new AssertionError("accepted undersized mask");
        System.out.println(trials + " byte-identical covered Android frames");
    }

    // Use the same dim filter and software cache as PanelHost. An opaque
    // sample must replace every destination pixel, even under a tight clip.
    private static void backdrop() {
        Random r = new Random(714);
        Paint copy = new Paint();
        copy.setXfermode(new PorterDuffXfermode(PorterDuff.Mode.SRC));
        Paint dim = new Paint(Paint.FILTER_BITMAP_FLAG);
        dim.setColorFilter(new PorterDuffColorFilter(0x66000000, PorterDuff.Mode.SRC_ATOP));
        for (int i = 0; i < 24; ++i) {
            int w = 64 + r.nextInt(277), h = 64 + r.nextInt(437);
            Bitmap src = pixels(1 + r.nextInt(w), 1 + r.nextInt(h), r);
            src.setHasAlpha(false);
            Bitmap cache = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888);
            new Canvas(cache).drawBitmap(src, null, new Rect(0,0,w,h), dim);
            Bitmap a = pixels(w, h, r).copy(Bitmap.Config.ARGB_8888, true);
            Bitmap b = a.copy(Bitmap.Config.ARGB_8888, true);
            Canvas ca = new Canvas(a), cb = new Canvas(b);
            if ((i & 1) != 0) {
                ca.clipRect(1, 27, w-3, h-8);
                cb.clipRect(1, 27, w-3, h-8);
            }
            ca.drawBitmap(cache, 0, 0, null);
            cb.drawBitmap(cache, 0, 0, copy);
            if (!a.sameAs(b)) throw new AssertionError("Backdrop alpha changed " + i);
        }
        System.out.println("24 byte-identical opaque backdrop copies");
    }

    private static void rims() {
        int[] style = {2,72,65,50,16,28,3,2,22,0,9,4,4,45,50,0,63,0,0};
        Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.FILTER_BITMAP_FLAG);
        Bitmap a = Bitmap.createBitmap(300, 300, Bitmap.Config.ARGB_8888);
        Bitmap b = Bitmap.createBitmap(300, 300, Bitmap.Config.ARGB_8888);
        Random rng = new Random(804);
        int trials = 0, clipped = 0;
        for (int mode : new int[]{2, 7}) for (int edge : new int[]{44, 79, 80, 93, 110, 138, 165, 225}) {
            style[0] = mode;
            Bitmap image = Bitmap.createBitmap(edge, edge, Bitmap.Config.ARGB_8888);
            int inset = Home.iconRim(image, 2f, style);
            if (inset < 0) throw new AssertionError("Rim bake failed");
            if (inset > 0) ++clipped;
            Surface.Rim rim = new Surface.Rim(image, inset);
            for (int i = 0; i < 64; ++i) {
                int bg = rng.nextInt() | 0xff000000;
                a.eraseColor(bg);
                b.eraseColor(bg);
                Canvas ca = new Canvas(a), cb = new Canvas(b);
                float x = rng.nextInt(200) - 35 + (i % 8) * .125f;
                float y = rng.nextInt(200) - 35 - (i / 8) * .125f;
                ca.translate(x,y);
                cb.translate(x,y);
                int size = i % 4 == 0 ? 63 : edge;
                RectF dst = new RectF(0,0,size,size);
                ca.drawBitmap(image, null, dst, paint);
                rim.draw(cb, dst, paint, true);
                if (!a.sameAs(b) || cb.getSaveCount() != ca.getSaveCount())
                    throw new AssertionError("Rim changed at " + mode + "/" + edge + "/" + i);
                ++trials;
            }
        }
        if (clipped == 0) throw new AssertionError("No rim clipping");
        System.out.println(trials + " exact Android rim comparisons");
    }

    public static void main(String[] args) throws Exception {
        buffers();
        rims();
        backdrop();
        Field result = LibraryGlass.Texture.class.getDeclaredField("ready");
        result.setAccessible(true);
        Random rng = new Random(187);
        Bitmap bg = pixels(720, 1280, rng), control = pixels(144, 256, rng);
        int n = 0;
        for (int i = 0; i < 24; ++i) {
            int w = i < 4 ? 520 : 1 + rng.nextInt(180);
            int h = i < 4 ? 924 : 1 + rng.nextInt(360);
            int[] mix = {i % 4 == 0 ? 0 : i % 4 == 1 ? 255 : rng.nextInt(256), rng.nextInt(), 200};
            Bitmap expected = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888);
            Canvas canvas = new Canvas(expected);
            Paint sample = new Paint(Paint.FILTER_BITMAP_FLAG);
            Rect dest = new Rect(0, 0, w, h);
            canvas.drawBitmap(bg, null, dest, sample);
            if (mix[0] > 0) {
                sample.setAlpha(mix[0]);
                canvas.drawBitmap(control, null, dest, sample);
            }
            canvas.drawColor(mix[1]);
            LibraryGlass.Texture layer = new LibraryGlass.Texture(bg, control, w, h, mix, true);
            for (int pass = 0; pass < 2; ++pass) {
                if (result.get(layer) != null) throw new AssertionError("Allocated before use");
                Thread worker = new Thread(layer);
                worker.start();
                if (pass == 1) layer.run();
                worker.join();
                Bitmap ready = (Bitmap) result.get(layer);
                if (!expected.sameAs(ready)) throw new AssertionError("Mixed pixels " + i);
                layer.run();
                if (result.get(layer) != ready) throw new AssertionError("Recomputed on scroll");
                layer.trim();
                if (result.get(layer) != null || ready.isRecycled())
                    throw new AssertionError("Unsafe trim");
                ready.recycle();
                ++n;
            }
            expected.recycle();
        }
        System.out.println(n + " exact shelf textures including trim and worker handoff");
    }
}
