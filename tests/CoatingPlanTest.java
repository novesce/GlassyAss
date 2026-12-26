// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import java.lang.reflect.Method;
import java.util.Random;

// Host JNI parity with the size-dependent math in Coating and the integer
// coverage of the original Textures.lines metal loop. No Android UI objects.
final class CoatingPlanTest {
    private static void check(float actual, float expected) {
        assert Float.floatToIntBits(actual) == Float.floatToIntBits(expected) : actual + " != " + expected;
    }

    public static void main(String[] args) throws Exception {
        System.loadLibrary("glassyass");
        Method layout = Coating.class.getDeclaredMethod("layoutGradient", float[].class, int.class,
            float.class, float.class, float.class, float.class, float.class);
        Method compile = Coating.class.getDeclaredMethod("compile", int[].class, int.class,
            float.class, int[].class, float[].class);
        Method tile = Textures.class.getDeclaredMethod("tile", int.class, int.class);
        layout.setAccessible(true);
        compile.setAccessible(true);
        tile.setAccessible(true);
        int[] values = new int[Look.OFFSET + Look.STRIDE * Look.surfaces.length], plan = new int[30];
        float[] dim = new float[22];
        values[Look.OFFSET + Look.MODE] = Look.CLAY;
        values[Look.OFFSET + Look.SHINE] = 50;
        compile.invoke(null, values, Look.ALL, 2.75f, plan, dim);
        assert plan[0] == Look.CLAY && plan[12] == 3;
        check(dim[6], 5.5f);
        Random random = new Random(685);
        for (int i = 0; i < 32768; ++i) {
            float w = .125f + random.nextFloat() * 4096, h = .125f + random.nextFloat() * 1024;
            float x = random.nextFloat() * 2 - 1, y = random.nextFloat() * 2 - 1;
            layout.invoke(null, dim, Look.GRADIENT, w, h, x, y, 0f);
            float span = (w * Math.abs(x) + h * Math.abs(y)) * .5f;
            check(dim[8], w * .5f - x * span);
            check(dim[9], h * .5f - y * span);
            check(dim[10], w * .5f + x * span);
            check(dim[11], h * .5f + y * span);
            layout.invoke(null, dim, Look.CLAY, w, h, x, y, dim[6]);
            check(dim[6], 5.5f);
            check(dim[8], 0);
            check(dim[9], 0);
            check(dim[10], w * .25f);
            check(dim[11], h);
            float step = Math.min(dim[6], Math.min(w, h) / 12f);
            check(dim[12], step);
            for (int j = 0; j < 3; ++j) {
                float pad = (j + .5f) * step;
                check(dim[13 + j*3], pad);
                check(dim[14 + j*3], w - pad);
                check(dim[15 + j*3], h - pad);
            }
        }
        for (int px = 3; px <= 96; ++px) {
            int[] pixels = (int[])tile.invoke(null, 0, px);
            assert pixels.length == px * px;
            for (int y = 0; y < px; ++y) {
                int color = y % 2 != 0 ? 0 : y % 6 == 0 ? 0x26ffffff : 0x14000000;
                for (int x = 0; x < px; ++x) assert pixels[y * px + x] == color;
            }
        }
        assert tile.invoke(null, 0, 97) == null;
        assert tile.invoke(null, 1, 63) == null;
        System.out.println("65,536 gradient and bevel plans and all 94 metal sizes passed");
    }
}
