// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher.legacy;

import java.util.Arrays;
import static org.glassyass.launcher.legacy.Workspace.*;

// Exercise the scan writer and native readers against full Java strings.
public final class SmallTest {
    private static void check(boolean value) {
        if (!value) throw new AssertionError();
    }

    public static void main(String[] args) {
        System.load(args[0]);
        char[] longKey = new char[257];
        Arrays.fill(longKey, 'x');
        String[] keys = {"org.dialer/a", "é/ÿ\0", "a/東", "p/\ud800", "p/a",
                new String(longKey, 0, 255), new String(longKey, 0, 256), new String(longKey), "p/a"};
        String[] labels = {"z", "a", "a", "\ud800", "b", "東京", "", "a\0b", "ab"};
        int n = keys.length, units = 0, saved = 0;
        Integer[] sorted = new Integer[n];
        for (int i = 0; i < n; ++i) {
            sorted[i] = i;
            units += keys[i].length() + labels[i].length();
            boolean latin = keys[i].length() <= 256;
            for (int j = 0; j < keys[i].length(); ++j) latin &= keys[i].charAt(j) <= 255;
            if (latin) saved += keys[i].length() & ~1;
        }
        Arrays.sort(sorted, (a, b) -> labels[a].compareTo(labels[b]));
        Batch batch = new Batch(n, units);
        for (int i = 0; i < n; ++i) batch.append(keys[i], labels[i]);
        check(batch.finish());
        check(batch.data.capacity() == 28 + 16 * n + 2 * units - saved);
        int[] pins = new int[5];
        check(legacyDock(batch.data, null, pins) == pins && pins[4] == 1 && sorted[pins[0]] == 0);
        for (int i = 0; i < n; ++i) {
            int id = sorted[i];
            check(batch.original(i) == id && batch.label(i).equals(labels[id]));
            check(keys[id].equals(legacyWritePins(batch.data, new int[]{i}, 1, -1)));
            check(legacyDock(batch.data, keys[id], pins) == pins && pins[4] == 1);
            int home = 0;
            for (int j = 0; j < n; ++j) {
                if (keys[sorted[j]].equals(keys[id])) check(pins[0] <= j);
                else check(batch.result(5 + home++) == j);
            }
            check(batch.result(4) == home && keys[sorted[pins[0]]].equals(keys[id]));
        }
        String savedText = String.join("\n", keys);
        int[] imported = legacyDock(batch.data, savedText, pins);
        check(savedText.equals(legacyWritePins(batch.data, imported, n, -1)));
        batch.data.putInt(8, 0x40000001); // Padding without byte encoding.
        check(!arrange(batch.data));
        for (int length : new int[]{0, 2, 4, Integer.MAX_VALUE}) {
            Batch wrong = new Batch(1, length);
            wrong.append("p/a", "");
            check(!wrong.finish());
        }
        System.out.println("Mixed key catalog matched Java and saved " + saved + " bytes.");
    }
}
