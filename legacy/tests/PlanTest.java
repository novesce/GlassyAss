// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher.legacy;

// Host test. Pass the absolute path to a host build of libfast.so.
public final class PlanTest {
    public static void main(String[] args) {
        System.load(args[0]);
        int cases = 0;
        int[] widths = {240, 287, 288, 320, 390, 430, 459, 460, 539, 540, 639, 640, 719, 720, 1024};
        int[] heaps = {8, 15, 16, 23, 24, 31, 32, 63, 64, 128};
        for (int w : widths) for (int h : new int[]{359, 360, 480})
            for (int heap : heaps) for (int scale = 32; scale <= 2112; scale += 8) {
                int plan = Workspace.plan(w, h, scale, heap);
                int px = (plan >> 8) & 255, count = plan >> 16;
                int kb = heap < 16 ? 128 : heap < 32 ? 256 : heap < 64 ? 512 : 1024;
                if (Workspace.javaPlan(w, h, scale, heap) != plan || (plan & 255) < 3
                        || (w >= 288 && w < 460 && (plan & 255) != 4)
                        || (plan & 255) > 8 || count < 1 || count > 96
                        || px < 20 || px > 80 || 4 * px * px * count > kb * 1024)
                    throw new AssertionError("Invalid plan " + plan);
                cases++;
            }
        System.out.println(cases + " native and Java plans matched within budget");
    }
}
