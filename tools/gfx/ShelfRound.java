// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.graphics.*;
import java.lang.reflect.Field;
import java.util.Random;

// Run against the actual APK on a disposable emulator. Compare the old eager
// Android Canvas sequence with first use, retention and pressure recovery.
public final class ShelfRound {
    private static Bitmap pixels(int w, int h, Random rng) {
        int[] rgb = new int[w * h];
        for (int i = 0; i < rgb.length; ++i) rgb[i] = rng.nextInt() | 0xff000000;
        return Bitmap.createBitmap(rgb, w, h, Bitmap.Config.ARGB_8888);
    }

    public static void main(String[] args) throws Exception {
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
