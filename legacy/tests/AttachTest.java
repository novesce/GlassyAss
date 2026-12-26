// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher.legacy;

import java.util.Arrays;
import java.util.Random;

// Host-only. Compare every published word, including the inputs kept for
// subsequent style changes. A rejected request must leave all arrays intact.
public final class AttachTest {
    private static void check(boolean ok) {
        if (!ok) throw new AssertionError();
    }

    private static int[] buffer(int size) {
        int[] words = new int[size + 1];
        Arrays.fill(words, 0x5a5a5a5a);
        return words;
    }

    private static void rejected(int[] px, int[] measured, int[] frame, float density, int expected) {
        int[] a = px.clone(), b = measured.clone(), c = frame.clone();
        check(Workspace.legacyAttach(px, measured, frame, 320, 480, density, 24, 480,
                36, true, 0, 0, 0) == expected);
        check(Arrays.equals(a, px) && Arrays.equals(b, measured) && Arrays.equals(c, frame));
    }

    public static void main(String[] args) {
        // API 1/2 path must work before loading any library.
        int[] small = new int[Workspace.PIXEL_WORDS], grid = new int[23], plan = new int[Workspace.FRAME_WORDS];
        small[2] = 100;
        small[4] = 240;
        small[7] = 1;
        Workspace.javaAttach(small, grid, plan, 240, 320, 1, 12, 320, 1, true, 0, 0, Workspace.LABELS);
        check(grid[1] == 3 && grid[2] == 36 && grid[10] == 0 && grid[Workspace.TRAY_HEIGHT] == 56);
        check(grid[Workspace.BITMAP_EDGE] == 36 && grid[Workspace.CACHE_LIMIT] == 16);

        System.load(args[0]);
        Random random = new Random(685);
        int[] widths = {240, 287, 288, 459, 460, 539, 540, 639, 640, 719, 720};
        for (int i = 0; i < 10000; ++i) {
            float d = i == 0 ? .5f : i == 1 ? 16 : .5f + random.nextFloat() * 15.5f;
            int width = Math.round(widths[i % widths.length] * d) + random.nextInt(3) - 1;
            int height = Math.round(360 * d) + random.nextInt(3) - 1;
            int w = Math.round(width / d), h = Math.round(height / d);
            int heap = random.nextInt(100), sdk = i % 36 + 1;
            boolean animate = (i & 4) != 0;
            int state = random.nextInt(16), first = i % 47, count = i % 37;
            int[] px = buffer(Workspace.PIXEL_WORDS), m = buffer(23), v = buffer(Workspace.FRAME_WORDS);
            px[0] = i % 10 - 2;
            px[1] = i % 9;
            px[2] = 80 + 10 * (i % 4);
            px[4] = width;
            px[5] = 0;
            px[7] = (state & Workspace.LABELS) == 0 ? 0 : 1;
            int[] a = px.clone(), b = m.clone(), c = v.clone();
            Workspace.javaAttach(a, b, c, w, h, d, heap, height, sdk, animate, first, count, state);
            check(Workspace.legacyAttach(px, m, v, w, h, d, heap, height, sdk, animate, first, count, state) == 1);
            if (!Arrays.equals(a, px) || !Arrays.equals(b, m) || !Arrays.equals(c, v))
                throw new AssertionError("Mismatch at case " + i + ", density " + d);
            int sizes = Workspace.javaPlan(w, h, Math.round(256 * d), heap);
            check(px[3] == (sizes & 255) && px[6] == m[8] && m[Workspace.BITMAP_EDGE] == ((sizes >> 8) & 255)
                    && m[Workspace.CACHE_LIMIT] == sizes >> 16 && v[Workspace.FIRST] == first);

            // Remeasure using the retained, unscaled icon and a new style.
            px[2] = a[2] = 110;
            System.arraycopy(px, 0, m, 0, 17);
            System.arraycopy(a, 0, b, 0, 17);
            m[5] = b[5] = height;
            Workspace.javaLayout(b, false, c, first, count, state, a[Workspace.CELL_INSET]);
            check(Workspace.legacyLayout(m, false, v, first, count, state, px[Workspace.CELL_INSET]));
            check(Arrays.equals(b, m) && Arrays.equals(c, v));
        }
        rejected(small, grid, plan, Float.NaN, 0);
        rejected(small, grid, plan, .25f, 0);
        rejected(small, grid, plan, 17, 0);
        rejected(small, grid, grid, 1, 0);
        rejected(small, small, plan, 1, 0);
        rejected(small, grid, small, 1, 0);
        rejected(new int[small.length - 1], grid, plan, 1, 0);
        rejected(small, new int[22], plan, 1, 0);
        rejected(small, grid, new int[plan.length - 1], 1, 0);
        small[2] = 1001;
        rejected(small, grid, plan, 1, -1);
        System.out.println("Matched 10000 initial display, cache, grid and frame plans. Rejections preserved inputs.");
    }
}
