// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import java.lang.reflect.Method;
import java.util.Random;

// Check the binary packet used by GlassPane. Exact
// float bits matter at half-pixel boundaries, especially after a resize.
final class PaneTest {
    public static void main(String[] args) throws Exception {
        System.loadLibrary("glassyass");
        Method plan = GlassOptions.class.getDeclaredMethod("planPane", int[].class, boolean.class,
            boolean.class, int[].class, int.class, int.class, float.class, int.class, int.class, int.class,
            int.class, int.class, int.class, int.class, int.class, int.class, float.class);
        plan.setAccessible(true);
        Random random = new Random(0x9ffbf16);
        Random geometry = new Random(685);
        int[] state = new int[63], out = new int[38], tile = new int[4];
        for (int i=0; i<65536; i++) {
            boolean blur = (i & 256) != 0, backdrop = (i & 512) != 0;
            int offset = 6 + 19 * (!blur ? 1 : backdrop ? 2 : 0), flags = i & 31;
            int w = random.nextInt(4096) + 2, h = random.nextInt(4096) + 2;
            float d = (random.nextInt(25) + 3) * .25f;
            int fill = random.nextInt();
            int min = (i & 32) == 0 ? 0 : ((i & 2048) == 0 ? 168 : 194);
            int tint = random.nextInt(101), diffusion = random.nextInt(102) - 1;
            boolean launcher = (i & 64) != 0, reduce = (i & 128) != 0;
            boolean source = (flags & 4) != 0, nav = (flags & 8) != 0;
            boolean cell = (flags & 1) != 0, folder = (flags & 2) != 0;
            state[offset] = launcher ? 7 : 2;
            state[offset+2] = diffusion;
            state[offset+13] = tint;
            state[offset+18] = reduce ? 1 : 0;
            int x = geometry.nextInt(8192) - 4096, y = geometry.nextInt(8192) - 4096;
            int fullW = 1 + geometry.nextInt(4096), fullH = 1 + geometry.nextInt(4096);
            int iw = source ? 0 : 1 + geometry.nextInt(2048), ih = source ? 0 : 1 + geometry.nextInt(2048);
            float radius = geometry.nextFloat() * 256;
            boolean moving = (i & 1024) != 0;
            GlassOptions.planRim(tile, w, h, radius, d, moving);
            float scale = (float)Math.min(1, Math.sqrt((moving ? 150000.0 : 350000.0) / w / h));
            assert tile[0] == Math.max(1, Math.round(w * scale));
            assert tile[1] == Math.max(1, Math.round(h * scale));
            assert tile[2] == Float.floatToIntBits(radius * scale);
            assert tile[3] == Float.floatToIntBits(d * scale);
            boolean ok = (boolean)plan.invoke(null, state, blur, backdrop, out, w, h, d, flags, fill, min,
                x, y, fullW, fullH, iw, ih, radius);
            assert ok == (cell || !reduce || h > Math.round(70*d));
            if (!ok) continue;
            float k = Math.min(.65f, (float)Math.sqrt(82000.0 / w / h));
            if (cell) diffusion = -1;
            else if (launcher && diffusion > 0)
                diffusion = !source && !folder ? 0 : Math.max(1, Math.round(15*k));
            for (int j=0; j<19; j++) assert out[j] == (j == 2 ? diffusion : state[offset+j]);
            assert out[19] == Math.max(3, Math.round(k*w));
            assert out[20] == Math.max(3, Math.round(k*h));
            assert out[21] == Math.max(3, Math.round(9*d*k));
            assert out[22] == Float.floatToIntBits(k);
            assert out[23] == Float.floatToIntBits(k*d);
            assert out[24] == Float.floatToIntBits(nav && !launcher ? 15*k : 0);
            assert out[25] == (source && !nav && !launcher ? 1 : 0);
            // Menus and confirmations must cover the sharp Home layer. The
            // separate tint below still lets the filtered wallpaper show.
            boolean translucent = min == 0 && !source && (flags & 16) == 0 && !folder;
            assert out[26] == (translucent ? 200 : 255);
            int alpha = Math.max(min, Math.min(245, (fill >>> 24)*tint/45));
            assert out[27] == ((fill & 0xffffff) | (alpha << 24));
            assert out[28] == out[19] + 2 * out[21];
            assert out[29] == out[20] + 2 * out[21];
            assert out[30] == (fill | 0xff000000);
            assert out[31] == Float.floatToIntBits(out[21] - k * x);
            assert out[32] == Float.floatToIntBits(out[21] - k * y);
            assert out[33] == Float.floatToIntBits(source ? k : k * fullW / iw);
            assert out[34] == Float.floatToIntBits(source ? k : k * fullH / ih);
            assert out[35] == Float.floatToIntBits(k * radius);
            assert out[36] == Float.floatToIntBits((float)w / out[19]);
            assert out[37] == Float.floatToIntBits((float)h / out[20]);
        }
        System.out.println("65,536 glass sampling and composition packets passed");
    }
}
