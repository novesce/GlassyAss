// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher.legacy;

import java.util.ArrayList;
import java.util.Arrays;

// Exercise the shared catalog through the real page JNI boundary. Compare
// against both scan-time String matching and a separate full-width index.
public final class LegacyBatchTest {
    private static void check(boolean ok) {
        if (!ok) throw new AssertionError();
    }

    private static void catalog(int n) {
        String[] samples = {"zz", "a\0", "\ud800a", "ab", "aa", "ab", "東京"};
        String[] labels = new String[n];
        Integer[] sorted = new Integer[n];
        ArrayList<Integer> moved = new ArrayList<>();
        Workspace.Batch b = new Workspace.Batch(n, n * 5);
        for (int i = 0; i < n; ++i) {
            sorted[i] = i;
            moved.add(i);
            labels[i] = samples[i % samples.length];
            b.append(i == 0 ? "a/b" : "c/d", labels[i]);
        }
        check(b.finish());
        b.reorder(moved);
        Arrays.sort(sorted, (x, y) -> labels[x].compareTo(labels[y]));
        check(moved.equals(Arrays.asList(sorted)));

        int[] grid = {0, 4, 52, 12, 150, 8, 173, 9};
        int[] page = new int[Workspace.FRAME_WORDS], full = page.clone();
        int[] ids = new int[n], pins = new int[5];
        int state = Workspace.LIBRARY | Workspace.HAS_APPS;
        Workspace.Rows<Integer> rows = new Workspace.Rows<>(moved, b, true);
        if (n > 65536) {
            check(Workspace.legacyPage(grid, page, 0, 0, state | Workspace.PACKED_SEARCH,
                    2, b.data, "", null, -1) == -1);
            check(Arrays.equals(page, new int[page.length]));
        }
        String last = null;
        int count = 0;
        for (String query : new String[]{"", "a", "ab", "abc", "abcd", "z", "zz", "\0", "\ud800", "京", ""}) {
            int previous = last != null && query.startsWith(last) ? count : -1;
            int changes = Workspace.legacyPage(grid, full, 0, count, state, 2, b.data, query, ids, previous);
            check(changes >= 0);
            int result = rows.page(grid, page, 0, state, 2, query, last);
            check(result == changes && Arrays.equals(page, full));

            check(Workspace.legacyDock(b.data, "a/b", pins) == pins);
            check(pins[4] == (n == 0 ? 0 : 1));
            int home = 0;
            count = 0;
            for (int i = 0; i < n; ++i) {
                int original = sorted[i];
                check(original == b.original(i));
                if (original == 0) check(pins[0] == i);
                else check(b.result(5 + home++) == i);
                if (labels[original].contains(query)) {
                    check(ids[count] == i && rows.index(count) == i && rows.get(count) == original);
                    ++count;
                }
            }
            check(home == b.result(4) && count == full[Workspace.COUNT] && count == rows.size());
            if (n != 0) check(b.label(n - 1).equals(labels[sorted[n - 1]]));
            state |= Workspace.WAS_LIBRARY;
            last = query;
        }
    }

    public static void main(String[] args) {
        System.load(args[0]);
        for (int n : new int[]{0, 1, 127, 128, 129, 65535, 65536, 65537}) catalog(n);
        System.out.println("Legacy catalog permutations, shared search, page and dock projections matched.");
    }
}
