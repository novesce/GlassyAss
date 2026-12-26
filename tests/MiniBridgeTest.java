// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import java.util.ArrayList;
import java.util.Arrays;
import java.util.Objects;
import java.util.Random;

final class MiniBridgeTest {
    public static void main(String[] args) throws Exception {
        int[] bounds = {1, 2, 4, 6};
        assert Mini.photoMatches("ababab", bounds, 2, "ab") == 1 && bounds[0] == 1;
        assert Mini.photoDecode(1025, 300, 128, true)[0] == 8;
        float[] view = new float[10];
        Mini.photoEvent(view, 0, 0, 0, 0, 100, 100);
        assert view[0] == 1;
        assert Mini.taskPlan(false, 2, true, 1, 0, false, 0, -1) == 0;
        assert Arrays.equals(Mini.cityOrder(new long[]{1, 2, 3}, 2, -1), new int[]{-1, -1, 0, 2});
        double[] raw = new double[166];
        for (int i = 129; i < raw.length; i += 4) raw[i] = 7;
        String[] report = Mini.weatherReport(raw, false, 0, 0, new int[175], false);
        assert report.length == 38 && report[4].equals("Now") && report[29].equals("Sun");
        assert report[1].equals("H:0° L:0°");

        // The old single-key path is an independent oracle for clear-key
        // selection, frame formatting and the state saved after every tap.
        var init = Calculator.class.getDeclaredMethod("newState");
        var press = Calculator.class.getDeclaredMethod("press", byte[].class, char.class);
        init.setAccessible(true);
        press.setAccessible(true);
        byte[] original = (byte[])init.invoke(null);
        byte[] state = original.clone(), ring = Mini.historyBuffer(null);
        String frame = "C\n0";
        ArrayList<String> history = new ArrayList<>();
        Random rnd = new Random(14);
        String keys = "0123456789+*-/.C<=%~ZZ===";
        for (int i = 0; i < 30_000; i++) {
            char key = keys.charAt(rnd.nextInt(keys.length()));
            String expected = (String)press.invoke(null, original, key == 'C' ? frame.charAt(0) : key);
            String next = Mini.calculate(state, ring, key);
            assert Objects.equals(next, expected) && Arrays.equals(original, state) : i + " " + key;
            if (next == null) continue;
            frame = next;
            if (key == '=' && frame.contains("=") && !frame.endsWith("Error")) {
                if (history.size() == 50) history.remove(0);
                history.add(frame);
            }
        }
        byte[][] saved = new byte[50][];
        assert history.size() == saved.length;
        assert history.equals(Arrays.asList(Mini.historyRows(ring, saved)));
        assert history.equals(Arrays.asList(Mini.historyRows(Mini.historyBuffer(saved), saved)));
        System.out.println("Mini Apps bridge and 30,000 calculator key comparisons passed");
    }
}
