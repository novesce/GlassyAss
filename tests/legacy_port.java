// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher.legacy;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.*;

// Exercise the exact Workspace JNI entry points and the direct buffer writer.
// The original Java algorithms below operate on strings, without Android UI.
public final class legacy_port {
    private static final Random random = new Random(20261217);
    private static int queries, docks, apps, edits, projections, imports;
    private static void check(boolean ok) {
        if (!ok) throw new AssertionError();
    }

    private static int pixels;
    private static void pixels(float density, int width, int height, int heap) {
        int[] plan = new int[Workspace.PIXEL_WORDS + 1];
        Arrays.fill(plan, 0x5a5a5a5a);
        int[] expected = plan.clone();
        int sizes = Workspace.javaPixels(width, height, density, heap, expected);
        if (sizes != Workspace.legacyPixels(width, height, density, heap, plan)
                || !Arrays.equals(plan, expected))
            throw new AssertionError(density + " " + Arrays.toString(plan) + " vs " + Arrays.toString(expected));
        int edge = (sizes >> 8) & 255;
        check(plan[Workspace.TILE_RADIUS] == Float.floatToIntBits(edge * .23f));
        check(plan[Workspace.TILE_END] == edge - edge / 10);
        ++pixels;
    }

    private static void displayPixels() {
        Random rng = new Random(908122);
        for (int i = 0; i < 50000; ++i) {
            float density = .5f + rng.nextFloat() * 15.5f;
            pixels(density, rng.nextInt(850), rng.nextInt(960), rng.nextInt(100));
        }
        // The adjacent float below a half may multiply back to the half
        // in binary32. Rounding in fixed point or double is not equivalent.
        for (int n : new int[]{1,2,4,6,8,14,15,16,18,20,23,24,28,32,36,40,46,50,52,54,256,288,360})
            for (int i = n/2; i < 16*n; ++i) {
                float density = (i + .5f) / n;
                if (density > .5f) pixels(Math.nextDown(density), 288, 360, 23);
                pixels(density, 287, 360, 24);
                pixels(Math.nextUp(density), 288, 359, 64);
            }
        pixels(16, 720, 480, 64);
        int[] invalid = new int[Workspace.PIXEL_WORDS];
        for (float density : new float[]{0, -1, Math.nextDown(.5f), Math.nextUp(16f),
                Float.NaN, Float.POSITIVE_INFINITY}) {
            check(Workspace.legacyPixels(320, 480, density, 32, invalid) == 0);
            check(Arrays.equals(invalid, new int[invalid.length]));
        }
        check(Workspace.legacyPixels(320, 480, 1, 32, null) == 0);
        check(Workspace.legacyPixels(320, 480, 1, 32, new int[invalid.length - 1]) == 0);
        System.out.println("Matched " + pixels + " full-precision display and tile plans.");
    }

    private static void layout(int[] inputs, boolean initial, int i) {
        int first = i % 49, count = i % 37;
        int state = (i & 1) == 0 ? Workspace.LABELS : 0;
        if ((i & 2) != 0) state |= Workspace.LIBRARY | Workspace.WAS_LIBRARY;
        if (count > 0) state |= Workspace.HAS_APPS;
        int[] m = inputs.clone(), expected = inputs.clone();
        int[] plan = new int[Workspace.FRAME_WORDS+1];
        plan[Workspace.FRAME_WORDS] = Integer.MIN_VALUE;
        int[] javaPlan = plan.clone();
        Workspace.javaLayout(expected, initial, javaPlan, first, count, state, 3);
        check(Workspace.legacyLayout(m, initial, plan, first, count, state, 3));
        check(Arrays.equals(m, expected) && Arrays.equals(plan, javaPlan));
        check(m[11] == inputs[11] + m[2] && plan[Workspace.FIRST] == first);
        check(plan[Workspace.HEIGHT] == m[(state & Workspace.LIBRARY) != 0 ? 6 : 4]);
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
            int[] surface = Arrays.copyOf(v, 24);
            surface[6] = Math.round(52 * density);
            surface[17] = Math.round(h * density);
            surface[18] = Math.round(288 * density);
            surface[19] = Math.round(360 * density);
            surface[20] = 1 + i % 36;
            surface[21] = (i / 36) & 1;
            surface[22] = 20 + i % 61;
            surface[23] = 0x7fffffff;
            layout(surface, true, i);
            layout(v, false, i);
            int[] initial = surface.clone();
            Workspace.javaSurface(initial);
            if (!Workspace.legacySurface(surface) || !Arrays.equals(surface, initial))
                throw new AssertionError(Arrays.toString(surface) + " vs " + Arrays.toString(initial));
            check(surface[3] == surface[1] && surface[4] == surface[6]);
            check(surface[8] == (surface[17] < surface[19] || v[4] < surface[18]
                    ? v[15] : Math.round(52 * density)));
            int[] expected = v.clone();
            Workspace.javaGeometry(expected);
            if (!Workspace.geometry(v) || !Arrays.equals(v, expected))
                throw new AssertionError(Arrays.toString(v) + " vs " + Arrays.toString(expected));
        }
        int[] measurements = {3, 4, 100, 4, 320, 480, 52, 1, 4, 6, 16, 20, 24, 28, 32, 36, 50};
        int[] original = measurements.clone(), plan = new int[Workspace.FRAME_WORDS];
        check(!Workspace.legacyLayout(null, false, plan, 0, 1, 0, 2));
        check(!Workspace.legacyLayout(measurements, false, null, 0, 1, 0, 2));
        check(!Workspace.legacyLayout(measurements, true, plan, 0, 1, 0, 2));
        check(!Workspace.legacyLayout(measurements, false, plan, -1, 1, 0, 2));
        check(!Workspace.legacyLayout(measurements, false, plan, 0, -1, 0, 2));
        check(!Workspace.legacyLayout(plan, true, plan, 0, 1, 0, 2));
        check(Arrays.equals(measurements, original) && Arrays.equals(plan, new int[plan.length]));
        check(!Workspace.legacySurface(null));
        check(!Workspace.legacySurface(new int[22]));
        int[] bad = new int[23];
        bad[6] = 52;
        check(!Workspace.legacySurface(bad) && bad[6] == 52);
        for (int action = -1; action <= 5; ++action) for (int choice = -1; choice <= 6; ++choice)
            for (boolean labels : new boolean[]{true, false})
                check(Workspace.legacyStyle(action, choice, labels) == Workspace.javaStyle(action, choice, labels));
        check(Workspace.legacyStyle(1, 0, false) == 0 && Workspace.legacyStyle(1, 3, false) == 5);
        check(Workspace.legacyStyle(2, 2, true) == 100 && Workspace.legacyStyle(3, -1, true) == 0);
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
        int[] slots = {0, 0, 0, 0, -1, 0x12345678};
        int[] orderIds = Workspace.legacyDock(b.data, saved, slots);
        check(orderIds != null && slots[5] == 0x12345678);
        check(pins.size() > 4 ? orderIds != slots && orderIds.length == pins.size() && slots[4] == -1
                : orderIds == slots && slots[4] == pins.size());
        for (int i = 0; i < pins.size(); ++i) check(orderIds[i] == keys.indexOf(pins.get(i)));
        int shown = 0;
        for (int i = 0; i < keys.size(); ++i)
            if (!pins.contains(keys.get(i))) check(b.result(5 + shown++) == i);
        check(shown == b.result(4));
        int count = Workspace.select(b.data, saved, true);
        check(count == (pins.size() > 4 ? -1 : pins.size()));
        if (count < 0) {
            int[] imported = Workspace.legacyImportedPins(b.data, saved);
            check(imported != null && imported.length == pins.size());
            for (int i = 0; i < imported.length; ++i) check(imported[i] == keys.indexOf(pins.get(i)));
            int[] before = imported.clone();
            for (int i = 0; i < Math.min(12, keys.size()); ++i) {
                List<String> expected = new ArrayList<>(pins);
                boolean removed = expected.remove(keys.get(i));
                String result = Workspace.legacyWritePins(b.data, imported, imported.length, i);
                check(removed ? String.join("\n", expected).equals(result) : result == null);
                check(Arrays.equals(before, imported));
                ++imports;
            }
            int remaining = 0;
            for (int i = 0; i < keys.size(); ++i)
                if (!pins.contains(keys.get(i))) check(b.result(5 + remaining++) == i);
            check(b.result(4) == remaining);
            return;
        }
        for (int i = 0; i < count; ++i) check(b.result(i) == keys.indexOf(pins.get(i)));
        int desktop = 0;
        for (int i = 0; i < keys.size(); ++i)
            if (!pins.contains(keys.get(i))) check(b.result(5 + desktop++) == i);
        check(b.result(4) == desktop);
        // A search may overwrite the result area between resolving and
        // long pressing a pin. The independent order must survive it.
        int[] order = new int[4];
        for (int i = 0; i < count; ++i) order[i] = b.result(i);
        check(Workspace.select(b.data, "", false) == keys.size());
        check(String.join("\n", pins).equals(Workspace.legacyPinText(b.data, order, count)));
        for (int target = 0; target < Math.min(8, keys.size()); ++target) {
            for (boolean library : new boolean[]{false, true}) {
                int[] updated = order.clone();
                List<String> expected = new ArrayList<>(pins);
                boolean remove = expected.remove(keys.get(target));
                int flags = Workspace.editDock(b.data, updated, count, target, library);
                int[] plan = Arrays.copyOf(order, 6);
                plan[4] = -1;
                plan[5] = 0x7fffffff;
                int before = b.result(4);
                String savedEdit = Workspace.legacyToggle(b.data, plan, count, target, library);
                check(plan[4] == flags && plan[5] == 0x7fffffff);
                if (!remove && count == 4) {
                    check(flags == Workspace.DOCK_FULL && Arrays.equals(updated, order));
                    check(savedEdit == null && Arrays.equals(Arrays.copyOf(plan, 4), order)
                            && b.result(4) == before);
                } else {
                    if (!remove) expected.add(keys.get(target));
                    int feedback = library ? (remove ? Workspace.UNPINNED : Workspace.PINNED)
                            : Workspace.REVEAL_DOCK;
                    check(flags == (feedback | expected.size()));
                    check(String.join("\n", expected).equals(savedEdit));
                    for (int i = 0; i < expected.size(); ++i)
                        check(plan[i] == keys.indexOf(expected.get(i)) && b.result(i) == plan[i]);
                    int visible = 0;
                    for (int i = 0; i < keys.size(); ++i)
                        if (!expected.contains(keys.get(i))) check(b.result(5 + visible++) == i);
                    check(b.result(4) == visible);
                    check(String.join("\n", expected).equals(
                            Workspace.legacyPinText(b.data, updated, expected.size())));
                    for (int i = 0; i < expected.size(); ++i)
                        check(expected.get(i).equals(keys.get(updated[i])));
                }
                ++edits;
            }
        }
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
        ArrayList<Integer> moved = new ArrayList<>(Arrays.asList(sorted));
        b.reorder(moved);
        Arrays.sort(sorted, (a, z) -> search[a].compareTo(search[z]));
        check(moved.equals(Arrays.asList(sorted)));
        List<String> ordered = new ArrayList<>();
        for (int i = 0; i < n; ++i) {
            check(sorted[i] == b.original(i));
            check(b.label(i).equals(search[sorted[i]]));
            ordered.add(keys[sorted[i]]);
        }
        apps += n;
        // Home and search share a catalog. Typing a prefix, deleting text,
        // changing scripts and replacing the dock must preserve both views.
        ArrayList<Integer> ids = new ArrayList<>(Arrays.asList(sorted));
        Workspace.Rows<Integer> results = new Workspace.Rows<>(ids, b, true);
        Workspace.Rows<Integer> standalone = new Workspace.Rows<>(ids, b, true);
        String previous = null;
        int[] pageRows = new int[n];
        int lastCount = 0;
        for (String saved : new String[]{null, "", n == 0 ? "gone" : keys[0]}) {
            int pins = Workspace.select(b.data, saved, true);
            check(pins >= 0);
            List<Integer> home = new ArrayList<>();
            for (int id : ids) {
                boolean pinned = false;
                for (int i = 0; i < pins; ++i)
                    if (keys[id].equals(ordered.get(b.result(i)))) pinned = true;
                if (!pinned) home.add(id);
            }
            Workspace.Rows<Integer> desktop = new Workspace.Rows<>(ids, b, false);
            for (String term : new String[]{"a", "al", "ala", "alarm", "alarms", "alarmsx",
                    "a", "b", "ba", "baba", "東", "東京", "i", "i\u0307", "\ud800",
                    "foo\0", "", String.join("", Collections.nCopies(65, "x")), "京"}) {
                int[] plan = new int[Workspace.FRAME_WORDS+1];
                plan[0] = n;
                plan[1] = n / 2;
                plan[2] = 12;
                plan[4] = Workspace.LIBRARY | (projections & Workspace.WAS_LIBRARY)
                        | (n > 0 ? Workspace.HAS_APPS : 0);
                plan[5] = projections % 6;
                plan[6] = 7;
                plan[7] = 150;
                plan[8] = 8;
                plan[9] = 173;
                plan[10] = 9;
                plan[Workspace.FRAME_WORDS] = 0x1a2b3c4d;
                int[] expected = plan.clone();
                int prior = previous != null && term.startsWith(previous) ? lastCount : -1;
                int[] measured = {plan[5], 0, 0, plan[2], plan[7], plan[8], plan[9], plan[10]};
                int[] page = plan.clone();
                page[0] = plan[1];
                page[Workspace.TITLE] = -1;
                int changes = Workspace.legacyPage(measured, page, plan[0], 0, plan[4], plan[6],
                        b.data, term, pageRows, prior);
                check(changes == 31);
                check(results.search(term, previous, plan));
                check(standalone.search(term, previous) && results.equals(standalone));
                previous = term;
                int matches = 0;
                for (int id : ids) if (search[id].contains(term)) check(results.get(matches++) == id);
                check(results.size() == matches && page[Workspace.COUNT] == matches);
                for (int i = 0; i < matches; ++i) check(pageRows[i] == results.index(i));
                lastCount = matches;
                expected[3] = matches;
                Workspace.javaFrame(expected);
                check(Arrays.equals(plan, expected));
                for (int i = 0; i < Workspace.BACKGROUND; ++i) check(page[i] == expected[i]);
                check(page[Workspace.SCROLL] == 1 && page[Workspace.FRAME_WORDS] == 0x1a2b3c4d);
                check(home.equals(desktop));
                ++projections;
            }
        }
        dock(b, ordered, null);
        dock(b, ordered, "");
        dock(b, ordered, "\ngone/.NotInstalled\n\n");
        if (n > 0) {
            String key = keys[0];
            dock(b, ordered, key + "\n\n" + keys[n - 1] + "\nremoved/.Main\n" + key + "\n");
            dock(b, ordered, key + "\n" + key + "\n" + key + "\n" + key + "\n" + key);
            dock(b, ordered, "gone\n" + key + "\ngone\n" + key + "\ngone\n" + key + "\ngone");
            dock(b, ordered, "\nmissing/.Gone\n" + String.join("\n", ordered.subList(0, Math.min(n, 13)))
                    + "\n\n" + key + "\n");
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

    private static void cycles() {
        // Adjacent swaps maximize the number of leaders, followed by a
        // long cycle, a fixed point and the identity permutation.
        for (String labels : new String[]{"badcfehgjilk", "bcdefghijak", "abcdefghij"}) {
            Workspace.Batch batch = new Workspace.Batch(labels.length(), labels.length() * 4);
            ArrayList<Integer> ids = new ArrayList<>();
            for (int i = 0; i < labels.length(); ++i) {
                ids.add(i);
                batch.append("p/c", labels.substring(i, i + 1));
            }
            check(batch.finish());
            batch.reorder(ids);
            for (int i = 0; i < ids.size(); ++i) check(labels.charAt(ids.get(i)) == 'a' + i);
        }
    }

    private static void pinLengths() {
        for (int n : new int[]{4, 255, 256, 511, 512, 513, 1024}) {
            char[] units = new char[n];
            Arrays.fill(units, '\ud800');
            units[0] = 'p';
            units[1] = '/';
            units[2] = 0;
            String key = new String(units);
            Workspace.Batch b = new Workspace.Batch(1, n);
            b.append(key, "");
            check(b.finish());
            int[] order = new int[4];
            int[] plan = new int[5];
            check(key.equals(Workspace.legacyToggle(b.data, plan, 0, 0, true)));
            check(plan[4] == (Workspace.PINNED | 1) && b.result(4) == 0);
            check("".equals(Workspace.legacyToggle(b.data, plan, 1, 0, false)));
            check(plan[4] == Workspace.REVEAL_DOCK && b.result(4) == 1 && b.result(5) == 0);
            for (int i = 1; i <= 4; ++i) {
                String saved = String.join("\n", Collections.nCopies(i, key));
                String result = Workspace.legacyPinText(b.data, order, i);
                check(saved.length() > 512 ? result == null : saved.equals(result));
                check(saved.equals(Workspace.legacyWritePins(b.data, order, i, -1)));
                check(String.join("\n", Collections.nCopies(i - 1, key)).equals(
                        Workspace.legacyWritePins(b.data, order, i, 0)));
            }
        }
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
        check(Workspace.legacyDock(null, "", new int[5]) == null);
        check(Workspace.legacyDock(b.data, "", new int[4]) == null);
        check(Workspace.legacyDock(b.data, null, null) == null);
        check(Workspace.legacyImportedPins(null, "") == null);
        check(Workspace.legacyImportedPins(b.data, null) == null);
        check(Workspace.legacyImportedPins(b.data, "p/c") == null);
        check(Workspace.legacyPinText(null, new int[4], 0) == null);
        check(Workspace.legacyPinText(b.data, null, 0) == null);
        check(Workspace.legacyPinText(b.data, new int[4], -1) == null);
        check(Workspace.legacyPinText(b.data, new int[5], 5) == null);
        check(Workspace.legacyPinText(b.data, new int[1], 2) == null);
        check(Workspace.legacyPinText(b.data, new int[]{1}, 1) == null);
        check(Workspace.legacyWritePins(null, new int[1], 1, 0) == null);
        check(Workspace.legacyWritePins(b.data, null, 1, 0) == null);
        check(Workspace.legacyWritePins(b.data, new int[1], 2, 0) == null);
        check(Workspace.legacyWritePins(b.data, new int[]{0, -1}, 2, 0) == null);
        check(Workspace.legacyWritePins(b.data, new int[1], 1, 1) == null);
        check(Workspace.legacyWritePins(b.data, new int[1], 1, -2) == null);
        check(Workspace.legacySearch(null, "x", new int[1], -1) == -1);
        check(Workspace.legacySearch(b.data, null, new int[1], -1) == -1);
        check(Workspace.legacySearch(b.data, "x", null, -1) == -1);
        check(Workspace.legacySearch(b.data, "x", new int[0], -1) == -1);
        check(Workspace.legacySearch(b.data, "x", new int[1], -2) == -1);
        check(Workspace.legacySearch(b.data, "x", new int[1], 2) == -1);
        check(Workspace.legacySearch(b.data, "x", new int[]{1}, 1) == -1);
        int[] frame = new int[Workspace.FRAME_WORDS];
        frame[2] = 4;
        int[] rows = {123};
        check(Workspace.legacyLibrary(b.data, "x", rows, -1, null) == -1);
        check(Workspace.legacyLibrary(b.data, "x", rows, -1, new int[frame.length-1]) == -1);
        check(Workspace.legacyLibrary(b.data, "x", rows, -1, frame) == -1);
        frame[4] = Workspace.LIBRARY | Workspace.STAGE;
        check(Workspace.legacyLibrary(b.data, "x", rows, -1, frame) == -1);
        frame[4] = Workspace.LIBRARY;
        check(Workspace.legacyLibrary(b.data, "x", frame, -1, frame) == -1);
        check(Workspace.legacyLibrary(b.data, "x", null, -1, frame) == -1);
        check(Workspace.legacyLibrary(b.data, "x", rows, 1, frame) == -1);
        frame[5] = 9;
        check(Workspace.legacyLibrary(b.data, "x", rows, -1, frame) == -1);
        check(rows[0] == 123 && frame[5] == 9);
        int[] m = {0, 4, 52, 12, 150, 8, 173, 9};
        int[] copy = frame.clone();
        check(Workspace.legacyPage(m, frame, 0, 0, 1, 2, b.data, "x", frame, -1) == -1);
        check(Workspace.legacyPage(m, frame, 0, 0, 1, 2, b.data, "x", m, -1) == -1);
        check(Workspace.legacyPage(m, frame, 0, 0, 0, 2, b.data, "x", rows, -1) == -1);
        check(Workspace.legacyPage(m, frame, 0, 0, 1, 2, b.data, "x", rows, 1) == -1);
        check(Workspace.legacyPage(frame, frame, 0, 0, 0, 2, null, null, null, -1) == -1);
        check(Workspace.legacyPage(m, m, 0, 0, 0, 2, null, null, null, -1) == -1);
        m[3] = 0;
        check(Workspace.legacyPage(m, frame, 0, 0, 1, 2, b.data, "x", rows, -1) == -1);
        check(rows[0] == 123 && Arrays.equals(frame, copy));
        check(Workspace.editDock(null, new int[4], 0, 0, true) == -1);
        check(Workspace.editDock(b.data, null, 0, 0, true) == -1);
        check(Workspace.editDock(b.data, new int[3], 0, 0, true) == -1);
        check(Workspace.editDock(b.data, new int[4], 0, -1, true) == -1);
        check(Workspace.editDock(b.data, new int[4], 5, 0, true) == -1);
        int[] badOrder = {0, 1, 0, 0, -1};
        Workspace.Batch delimited = new Workspace.Batch(1, 4);
        delimited.append("p/\nc", "");
        check(delimited.finish());
        check(Workspace.legacyToggle(delimited.data, badOrder, 0, 0, false) == null);
        check(Workspace.legacyToggle(null, badOrder, 0, 0, false) == null);
        check(Workspace.legacyToggle(b.data, null, 0, 0, false) == null);
        check(Workspace.legacyToggle(b.data, new int[4], 0, 0, false) == null);
        check(Workspace.legacyToggle(b.data, badOrder, 0, 1, false) == null);
        check(Workspace.legacyToggle(b.data, badOrder, 2, 0, false) == null);
        check(Workspace.legacyToggle(b.data, badOrder, 5, 0, true) == null);
        check(Workspace.legacyToggle(b.data, badOrder, -1, 0, true) == null);
        check(Arrays.equals(badOrder, new int[]{0, 1, 0, 0, -1}));
        int[] stale = {0, 1, 0, 0};
        check(Workspace.editDock(b.data, stale, 2, 0, false) == -1 && stale[1] == 1);
        b.data.putInt(16, 1); // invalid order
        check(Workspace.select(b.data, "x", false) == -1);
        b.data.putInt(8, -1); // key length beyond payload
        check(!Workspace.arrange(b.data));
        check(Workspace.select(b.data, "", true) == -1);
    }

    private static int inputs, frames, effects;
    private static long input(int action, int state, int first, int size, float x, float y, float h, float v) {
        long expected = Workspace.javaInput(action, state, first, size, x, y, h, v);
        long actual = Workspace.input(action, state, first, size, x, y, h, v);
        if (actual != expected)
            throw new AssertionError("action " + action + " state " + state + " delta " + x + "," + y
                    + " limits " + h + "," + v + " returned " + actual + " expected " + expected);
        ++inputs;
        return actual;
    }

    private static void navigation() {
        int[] actions = {0, 1, 2, 3, 5, 6, 261, 262, 7, 8, 9, 10, Workspace.PREV, Workspace.NEXT,
                Workspace.CENTER, Workspace.HOME, Workspace.BACK, Workspace.TEXT};
        float[] deltas = {-0f, 0f, -32f, Math.nextDown(-32f), Math.nextUp(32f), 32f, -36f,
                Math.nextDown(-36f), 36f, -85.25f, 85.25f, Float.MIN_VALUE, Float.MAX_VALUE,
                Float.NaN, Float.NEGATIVE_INFINITY, Float.POSITIVE_INFINITY};
        for (int action : actions) for (int state=0; state<32; ++state)
            for (float x : deltas) for (float y : deltas)
                input(action, state, 24, 12, x, y, 32, 36);
        Random rng = new Random(73811);
        for (int i=0; i<40000; ++i)
            input(i%2+1, 0, rng.nextInt(), rng.nextInt(), Float.intBitsToFloat(rng.nextInt()),
                    Float.intBitsToFloat(rng.nextInt()), rng.nextInt(128), rng.nextInt(128));

        // Down clears the cancellation latch. A recognized swipe cancels
        // GridView exactly once, then consumes even the following UP.
        check(input(0, 2, 16, 16, 0, 0, 32, 36) == Workspace.TRACK);
        check(input(2, 0, 16, 16, -32, 0, 32, 36) == 0);
        check(input(2, 0, 16, 16, -70, -70, 32, 36) == 0);
        long swipe = input(2, 0, 16, 16, -70, -69, 32, 36);
        check((swipe >> 32) == 32 && (int)swipe == (Workspace.EAT | Workspace.CANCEL_GRID | Workspace.SHOW));
        check(input(1, 2, 32, 16, -90, 0, 32, 36) == Workspace.EAT);
        check(input(1, 1, 0, 16, 0, -90, 32, 36) == 0);
        check(input(1, 0, 16, 16, 0, -90, 32, 36) ==
                (Workspace.EAT | Workspace.CANCEL_GRID | Workspace.SHOW | Workspace.VERTICAL));
        check(input(Workspace.BACK, 0, 0, 16, 0, 0, 32, 36) == 0);
        check(input(Workspace.BACK, 13, 0, 16, 0, 0, 32, 36) ==
                (Workspace.HIDE_IME | Workspace.CLEAR_TEXT | Workspace.CLEAR_FOCUS
                        | Workspace.FOCUS_HOME | Workspace.SHOW));
        check(input(Workspace.TEXT, 16, 0, 16, 0, 0, 32, 36) == 0);
        check(input(Workspace.CENTER, 0, 0, 16, 0, 0, 32, 36) ==
                (Workspace.SHOW | Workspace.VERTICAL | Workspace.FOCUS));
    }

    private static int[] frame(int offset, int old, int size, int count, int state, int palette) {
        int[] v = {offset, old, size, count, state, palette, 5, 153, 19, 140, 12,
                -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1, 0x12345678};
        int[] expected = v.clone();
        Workspace.javaFrame(expected);
        if (!Workspace.frame(v) || !Arrays.equals(v, expected))
            throw new AssertionError(Arrays.toString(v) + " expected " + Arrays.toString(expected));
        ++frames;
        return v;
    }

    private static String caption(int[] p) {
        return p[Workspace.TITLE] == 2 ? "Back to Home" : p[Workspace.TITLE] == 0 ? "Search" :
                p[Workspace.NUMBER] + " / " + p[Workspace.TOTAL] + "   ·   Search";
    }

    private static void pageChanges() {
        Random r = new Random(12345);
        int[] plan = new int[Workspace.FRAME_WORDS + 1];
        plan[Workspace.FRAME_WORDS] = 777;
        boolean vertical = false;
        int unchanged = 0;
        for (int i = 0; i < 1000; ++i) {
            int[] m = {i % 6, 4, 100, 4, 320, 480, 52, i & 1, 4, 6, 16, 20, 24, 28, 32, 36, 50};
            int labels = m[7] * Workspace.LABELS;
            int mode = vertical ? Workspace.LIBRARY | Workspace.WAS_LIBRARY : 0;
            check(Workspace.legacyLayout(m, false, plan, plan[0], i, mode | labels, 2));
            plan[Workspace.TITLE] = -1;
            for (int k = 0; k < 20; ++k) {
                int state = labels | (vertical ? Workspace.WAS_LIBRARY : 0);
                vertical = r.nextBoolean();
                if (vertical) state |= Workspace.LIBRARY;
                int count = k % 5 == 0 ? 0 : r.nextInt(150), offset = r.nextInt(220) - 20;
                if (count > 0 || r.nextBoolean()) state |= Workspace.HAS_APPS;
                int[] expected = plan.clone();
                int[] inputs = {offset,plan[0],m[3],count,state,m[0],2,m[4],m[5],m[6],m[7]};
                System.arraycopy(inputs, 0, expected, 0, inputs.length);
                Workspace.javaFrame(expected);
                int flags = caption(expected).equals(caption(plan)) ? 0 : Workspace.CAPTION;
                if (plan[Workspace.EMPTY] != expected[Workspace.EMPTY]) flags |= Workspace.PLACEHOLDER;
                if (plan[Workspace.PREVIOUS] != expected[Workspace.PREVIOUS]) flags |= Workspace.STEP_BACK;
                if (plan[Workspace.FOLLOWING] != expected[Workspace.FOLLOWING]) flags |= Workspace.STEP_FORWARD;
                if (plan[Workspace.SCROLL] != expected[Workspace.SCROLL]) flags |= Workspace.SCROLLBAR;
                if (k == 0) flags = 31;
                int changes = Workspace.legacyPage(m, plan, offset, count, state, 2, null, null, null, -1);
                check(changes == flags && Arrays.equals(plan, expected));
                if (changes == 0) ++unchanged;
            }
        }
        check(unchanged > 0);
        System.out.println("Matched 20000 page transitions, " + unchanged + " with unchanged controls.");
    }

    private static void render() {
        check(!Workspace.frame(null));
        check(!Workspace.frame(new int[Workspace.FRAME_WORDS-1]));
        check(!Workspace.frame(new int[Workspace.FRAME_WORDS]));
        int[] bad = new int[Workspace.FRAME_WORDS];
        bad[2] = 4;
        bad[5] = 6;
        check(!Workspace.frame(bad) && bad[2] == 4);
        for (int palette=0; palette<6; ++palette) for (int state=0; state<32; ++state)
            for (int size : new int[]{2, 4, 21, 56, 120}) {
                for (int count : new int[]{0, 1, size-1, size, size+1, 2*size, 2*size+1, 4097})
                    for (int offset : new int[]{Integer.MIN_VALUE, -1, 0, size-1, size, count, Integer.MAX_VALUE})
                        frame(offset, Math.min(count, 3), size, count, state, palette);
            }
        // The adapter sees new rows before a posted layout reanchors the
        // page. Never report a negative count if the catalog also shrank.
        check(frame(48, 48, 15, 30, Workspace.STAGE, 0)[Workspace.COUNT] == 0);
        check(frame(12, 12, 15, 30, Workspace.STAGE, 0)[Workspace.FIRST] == 12);
        check(frame(12, 12, 15, 30, 0, 0)[Workspace.FIRST] == 0);
        int[] last = frame(60, 60, 12, 25, Workspace.HAS_APPS, 5);
        check(last[Workspace.FIRST] == 24 && last[Workspace.NUMBER] == 3 && last[Workspace.COUNT] == 1
                && last[Workspace.REVEAL] == 1 && last[Workspace.FOLLOWING] == 4);
        int[] library = frame(24, 24, 12, 0, Workspace.LIBRARY | Workspace.HAS_APPS, 0);
        check(library[Workspace.HEADER] == 0 && library[Workspace.TRAY] == 8 && library[Workspace.INK] == -1
                && library[Workspace.REVEAL] == 2 && library[Workspace.EMPTY] == 1);
        check(frame(Integer.MAX_VALUE, 0, 2, Integer.MAX_VALUE, 0, 0)[Workspace.COUNT] == 1);
    }

    private static int effect(int stage, int flags, int a, int b, long ram, float animator,
            float transition, int top, int edge, int[] xy) {
        int[] expected = xy == null ? null : xy.clone();
        int result = MotionEffects.javaEffect(stage, flags, a, b, ram, animator, transition, top, edge, expected);
        int actual = Workspace.effect(stage, flags, a, b, ram, animator, transition, top, edge, xy);
        if (result != actual || !Arrays.equals(xy, expected))
            throw new AssertionError("effect " + stage + " flags " + flags + " size " + a + "," + b);
        ++effects;
        return actual;
    }

    private static void animation() {
        float[] scales = {Float.NaN, Float.NEGATIVE_INFINITY, -1, -0f, 0, Float.MIN_VALUE,
                0.5f, 1, Float.POSITIVE_INFINITY};
        int[] xy = {7, 9, 11};
        for (int flags=0; flags<64; ++flags) {
            for (int heap : new int[]{32,95,96,128}) for (int cores : new int[]{0,1,2,8})
                effect(0, flags, heap, cores, 0, 0, 0, 0, 0, null);
            for (long bytes : new long[]{0, (1L<<30)-1, 1L<<30, (1L<<30)+1, 4L<<30})
                effect(1, flags, 0, 0, bytes, 0, 0, 0, 0, null);
            for (float animator : scales) for (float transition : scales) {
                effect(2, flags, 0, 0, 0, animator, transition, 0, 0, null);
                for (int w : new int[]{51,52,53,87}) for (int h : new int[]{51,52,57,100})
                    effect(3, flags, w, h, 0, animator, transition, 8, 52, xy);
            }
        }
        check(effect(2, 24, 0, 0, 0, 1, 0, 0, 0, null) == 145);
        check(effect(3, 24, 87, 57, 0, 1, 1, 8, 52, xy) == 1 && Arrays.equals(xy, new int[]{17,5,11}));
        check(effect(3, 24, 87, 57, 0, 1, 1, 8, 52, new int[1]) == 0);
        check(effect(3, 24, 87, 57, 0, 1, 1, 8, 52, null) == 0);
        effect(3, 24, Integer.MAX_VALUE, Integer.MAX_VALUE, 0, 1, 1, 8, Integer.MIN_VALUE, xy);
    }

    public static void main(String[] args) {
        // Exercise the fallback before linking any native symbols.
        int[] early = new int[Workspace.FRAME_WORDS];
        early[2] = 4;
        early[3] = 5;
        early[4] = Workspace.HAS_APPS;
        Workspace.javaFrame(early);
        check(early[Workspace.COUNT] == 4 && early[Workspace.TOTAL] == 2
                && early[Workspace.INK] == 0 && early[Workspace.BAKED] == 1);
        check(Workspace.javaInput(1, 0, 0, 4, -33, 1, 32, 36) >> 32 == 4);
        int[] tiny = {0, 0, 100, 3, 240, 0, 52, 1, 4, 6, 16, 20, 24, 28, 32, 36, 50,
                320, 288, 360, 1, 1, 36};
        Workspace.javaLayout(tiny, true, early, 0, 0, Workspace.LABELS, 2);
        check(tiny[11] == 56 && early[Workspace.HEIGHT] == 68 && early[Workspace.INK] == -1);
        check(tiny[2] == 36 && tiny[3] == 3 && tiny[4] == 68 && tiny[5] == 6 && tiny[10] == 0);
        check(Workspace.javaStyle(2, 3, true) == 110);
        int[] fallback = new int[Workspace.PIXEL_WORDS];
        check(Workspace.javaPixels(240, 320, 1, 12, fallback) == Workspace.javaPlan(240, 320, 256, 12));
        check(fallback[Workspace.STROKE] == 1 && fallback[Workspace.SEARCH_RADIUS] == 18
                && fallback[Workspace.STEP_WIDTH] == 52 && fallback[Workspace.STYLE_WIDTH] == 54
                && fallback[Workspace.TILE_END] == 33);
        System.load(args[0]);
        displayPixels();
        navigation();
        render();
        pageChanges();
        animation();
        System.out.println("Legacy JNI matched Java for " + inputs + " inputs, " + frames
                + " frames and " + effects + " motion plans.");
        geometry();
        cycles();
        pinLengths();
        malformed();
        for (int n = 0; n < 160; ++n) catalog(n, n % 2 == 0 ? Locale.US : new Locale("tr"));
        catalog(4097, Locale.US);
        System.out.println("Matched " + projections + " paired Home/search views and "
                + imports + " imported pin edits.");
        System.out.println("Legacy JNI matched Java for 50000 initial and measured grids with staged frames, style choices, " + apps + " apps, " +
                queries + " queries, " + docks + " docks and " + edits + " edits. Invalid batches rejected.");
    }
}
