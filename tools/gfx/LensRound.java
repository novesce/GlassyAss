// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.graphics.Bitmap;
import android.os.Debug;
import android.os.Looper;
import java.util.Arrays;

// Test-only entry point for app_process. Reuse buffers to isolate the real
// Android lens call, excluding allocation, UI scheduling and VM startup.
public final class LensRound {
    private static void measure(int w, int h, int pad, float radius, int[] options) {
        int[] pixels = new int[w*h];
        for (int i = 0; i < pixels.length; ++i)
            pixels[i] = 0xff000000 | (i * 0x768309db ^ (i >>> 2));
        Bitmap src = Bitmap.createBitmap(pixels, w, h, Bitmap.Config.ARGB_8888);
        Bitmap dst = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888);
        long[] cpu = new long[31];
        for (int i = -5; i < cpu.length; ++i) {
            long t = Debug.threadCpuTimeNanos();
            if (!Home.lens(src, dst, pad, radius, .2f, 1.875f, options, 0))
                throw new AssertionError("lens failed");
            if (i >= 0) cpu[i] = Debug.threadCpuTimeNanos() - t;
        }
        dst.getPixels(pixels, 0, w, 0, 0, w, h);
        Arrays.sort(cpu);
        System.out.println(w + "x" + h + " mode=" + options[0] + " hash=" + Arrays.hashCode(pixels)
            + " median_us=" + cpu[15]/1000 + " p95_us=" + cpu[29]/1000);
        src.recycle();
        dst.recycle();
    }
    public static void main(String[] args) {
        if (Looper.getMainLooper() == null) Looper.prepareMainLooper();
        int[] style = {2,72,65,50,16,28,3,2,22,0,9,4,4,45,50,0,63,0,0};
        measure(516,142,14,57,style);
        style[0] = 7;
        style[2] = 10;
        measure(516,142,14,57,style);
        measure(319,329,13,30.3f,new int[]{2,92,8,50,77,71,42,78,65,60,72,68,35,45,68,0,63,0,0});
        style[0] = 2;
        style[2] = -1;
        measure(313,341,11,31.9f,style);
    }
}
