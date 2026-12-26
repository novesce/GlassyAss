// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher.legacy;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.*;

// Exercise the exact Workspace JNI entry points and the direct buffer writer.
// The original Java algorithms below operate on strings, without Android UI.
public final class legacy_port {
    private static final Random random = new Random(20261217);
    private static int queries, docks, apps;
    private static void check(boolean ok) {
        if (!ok) throw new AssertionError();
    }

    private static void geometry() {
        int[] dimensions = {4, 6, 16, 20, 24, 28, 32, 36, 50};
        int[] widths = {36, 100, 240, 287, 288, 459, 460, 539, 540, 639, 640, 719, 720, 1800};
        for (int i = 0; i < 50000; ++i) {
            float density = (64 + random.nextInt(1985)) / 256f;
            int w = widths[random.nextInt(widths.length)];
            int h = random.nextInt(1300);
            int[] v = new int[17];
            v[0] = random.nextInt(12) - 3;
            v[1] = random.nextInt(10) - 2;
            v[2] = 80 + random.nextInt(4) * 10;
            v[3] = Workspace.javaPlan(w, h, Math.round(density * 256), 32) & 255;
            v[4] = Math.round(w * density);
            v[5] = Math.round(h * density);
            v[6] = Math.round((h < 360 || w < 288 ? 36 : 52) * density);
            v[7] = i & 1;
            for (int d = 0; d < dimensions.length; ++d) v[8 + d] = Math.round(density * dimensions[d]);
            int[] expected = v.clone();
            Workspace.javaGeometry(expected);
            if (!Workspace.geometry(v) || !Arrays.equals(v, expected))
                throw new AssertionError(Arrays.toString(v) + " vs " + Arrays.toString(expected));
        }
        check(!Workspace.geometry(null));
        check(!Workspace.geometry(new int[16]));
        check(!Workspace.geometry(new int[17]));
        for (int api : new int[]{1, 2, 3, 20, 21, 26, 29, 34, 35, 36})
            check(Workspace.platform(api) == api);
    }

    private static void dock(Workspace.Batch b, List<String> keys, String saved) {
        List<String> pins = new ArrayList<>();
        if (saved == null) {
            for (String role : new String[]{"dialer", "messaging", "browser", "camera"})
                for (String key : keys) {
                    String pkg = key.substring(0, key.indexOf('/'));
                    if ((pkg.endsWith("." + role) || (role.equals("messaging") && pkg.endsWith(".mms"))
                            || (role.equals("browser") && pkg.endsWith(".chrome"))
                            || (role.equals("camera") && pkg.endsWith(".camera2"))) && !pins.contains(key)) {
                        pins.add(key);
                        break;
                    }
                }
        } else {
            for (String key : saved.split("\n")) if (keys.contains(key)) pins.add(key);
        }
        int count = Workspace.select(b.data, saved, true);
        check(count == (pins.size() > 4 ? -1 : pins.size()));
        if (count < 0) return;
        for (int i = 0; i < count; ++i) check(b.result(i) == keys.indexOf(pins.get(i)));
        int desktop = 0;
        for (int i = 0; i < keys.size(); ++i)
            if (!pins.contains(keys.get(i))) check(b.result(5 + desktop++) == i);
        check(b.result(4) == desktop);
        ++docks;
    }

    private static void catalog(int n, Locale locale) {
        String[] suffixes = {"dialer", "messaging", "mms", "browser", "chrome", "camera", "camera2",
                "launcher", "notbrowser", "Camera", "camera2x"};
        String[] names = {"İCON", "Alarm", "ß", "東京", "Aa", "", "foo\0bar", "ALARM",
                "🍊", "\ud800", "\udc00", "Ångström", "Σίγμα", "i", "ababa", "foo"};
        String[] keys = new String[n], search = new String[n];
        Integer[] sorted = new Integer[n];
        int units = 0;
        for (int i = 0; i < n; ++i) {
            sorted[i] = i;
            keys[i] = "org." + suffixes[random.nextInt(suffixes.length)] + "/.Main" + (i % 7);
            search[i] = names[random.nextInt(names.length)].toLowerCase(locale);
            units += keys[i].length() + search[i].length();
        }
        Workspace.Batch b = new Workspace.Batch(n, units);
        for (int i = 0; i < n; ++i) b.append(keys[i], search[i]);
        check(b.finish());
        Arrays.sort(sorted, (a, z) -> search[a].compareTo(search[z]));
        List<String> ordered = new ArrayList<>();
        for (int i = 0; i < n; ++i) {
            check(sorted[i] == b.original(i));
            ordered.add(keys[sorted[i]]);
        }
        apps += n;
        dock(b, ordered, null);
        dock(b, ordered, "");
        dock(b, ordered, "\ngone/.NotInstalled\n\n");
        if (n > 0) {
            String key = keys[0];
            dock(b, ordered, key + "\n\n" + keys[n - 1] + "\nremoved/.Main\n" + key + "\n");
            dock(b, ordered, key + "\n" + key + "\n" + key + "\n" + key + "\n" + key);
        }
        for (String word : new String[]{"", " A ", "bar", "\0b", "o\0", "İ", "京", "🍊",
                "\ud800", "\udc00", "aba", "absent", "ALARM", "Σ"}) {
            String q = word.trim().toLowerCase(locale);
            int count = Workspace.select(b.data, q, false), matches = 0;
            for (int i = 0; i < n; ++i)
                if (search[sorted[i]].indexOf(q) >= 0) check(b.result(matches++) == i);
            check(matches == count);
            ++queries;
        }
        dock(b, ordered, null); // scratch reuse after searches
    }

    private static void malformed() {
        check(!Workspace.arrange(null));
        check(!Workspace.arrange(ByteBuffer.allocate(128)));
        for (int capacity = 0; capacity < 28; ++capacity)
            check(!Workspace.arrange(ByteBuffer.allocateDirect(capacity)));
        ByteBuffer data = ByteBuffer.allocateDirect(64).order(ByteOrder.nativeOrder());
        data.putInt(0, Integer.MAX_VALUE);
        check(!Workspace.arrange(data));
        Workspace.Batch b = new Workspace.Batch(1, 4);
        b.append("p/c", "x");
        check(b.finish());
        b.data.putInt(16, 1); // invalid order
        check(Workspace.select(b.data, "x", false) == -1);
        b.data.putInt(8, -1); // key length beyond payload
        check(!Workspace.arrange(b.data));
        check(Workspace.select(b.data, "", true) == -1);
    }

    public static void main(String[] args) {
        System.load(args[0]);
        geometry();
        malformed();
        for (int n = 0; n < 160; ++n) catalog(n, n % 2 == 0 ? Locale.US : new Locale("tr"));
        catalog(4097, Locale.US);
        System.out.println("Legacy JNI matched Java for 50000 geometries, " + apps + " apps, " +
                queries + " queries and " + docks + " docks. Invalid batches rejected.");
    }
}
