// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import java.lang.reflect.Method;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Arrays;

public final class LabelsTest {
    public static void main(String[] args) throws Exception {
        Path dir = Files.createTempDirectory("labels");
        try {
            Method lookup = Home.class.getDeclaredMethod("readLabels", String.class, long.class, String[].class);
            Method store = Home.class.getDeclaredMethod("writeLabels", String.class, long.class, String[].class);
            lookup.setAccessible(true);
            store.setAccessible(true);
            String[] keys = {"x/a/1", "", "y/b/3"};
            String[] labels = {"時計", "-", "café 🎨"};
            String path = dir.toString();
            long sig = (long)lookup.invoke(null, path, 7L, keys);
            assert sig > 0;
            store.invoke(null, path, sig, labels);
            assert (long)lookup.invoke(null, path, 8L, keys) > 0;
            assert (long)lookup.invoke(null, path, 7L, new String[]{keys[2], "", keys[0]}) > 0;
            assert (long)lookup.invoke(null, path, 7L, new String[]{keys[0], "", "y/b/4"}) > 0;
            assert (long)lookup.invoke(null, path, 7L, keys) == -1;
            assert Arrays.equals(keys, labels);
            System.out.println("Label cache, UTF-16 and configuration isolation passed.");
        } finally {
            Files.deleteIfExists(dir.resolve("launcher-labels-v1.bin"));
            Files.delete(dir);
        }
    }
}
