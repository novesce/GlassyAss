// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import java.lang.reflect.Method;
import java.util.Arrays;

final class HomeMenuTest {
    public static void main(String[] args) throws Exception {
        System.loadLibrary("glassyass");
        Method menu = Home.class.getDeclaredMethod("itemMenu", int.class, int.class,
            boolean.class, boolean.class, boolean.class, boolean.class, boolean.class,
            boolean.class, boolean.class, int[].class, String[].class);
        menu.setAccessible(true);
        int[] rows = new int[21];
        String[] labels = new String[21];
        int plan = (int) menu.invoke(null, 5, 4, true, false, false, false, true, false, true, rows, labels);
        int[] expected = {5, 5, 6, 9, 11, 12, 13, 14, 16, 17, 18, 19, 7};
        assert Arrays.equals(Arrays.copyOf(rows, plan & 255), expected);
        assert labels[13] == null && "Remove app lock".equals(labels[20]);
        assert "Move out of ".equals(labels[4]);
        int folder = (int) menu.invoke(null, 1, 4, true, false, true, false, true, false, false, rows, null);
        assert (folder >>> 8) == (plan >>> 8);
        assert Arrays.equals(Arrays.copyOf(rows, folder & 255), new int[]{1,0,1,15,17,18,19,3,2});
        assert "Rename".equals(labels[rows[1]]);
        assert (int) menu.invoke(null, -1, 4, false, false, true, false, false, false, false,
            new int[20], labels) == 0;
        Method options = Home.class.getDeclaredMethod("optionRows", int.class, int.class, int.class, int[].class);
        options.setAccessible(true);
        int[] values = new int[14];
        options.invoke(null, 90, 0, 2, values);
        assert Arrays.equals(values, new int[]{0,1,~2,3,4,80,~90,100,110,120,~0,4,5,6});
        System.out.println("Home menu rebinding and wallpaper, size and grid selections passed");
    }
}
