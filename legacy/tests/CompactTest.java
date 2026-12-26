// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher.legacy;

import java.util.ArrayList;
import java.util.Arrays;
import static org.glassyass.launcher.legacy.Workspace.*;

// Compare the live adapter window to the separate frame and projection
// contracts, including the transition back to Home after a packed search.
public final class CompactTest {
    private static void check(boolean ok) {
        if (!ok) throw new AssertionError();
    }

    private static void catalog(int n) {
        Batch b = new Batch(n, 5*n);
        ArrayList<Integer> all = new ArrayList<>();
        for (int i = 0; i < n; ++i) {
            b.append(i % 7 == 0 ? "p/a" : "p/b", i % 3 == 0 ? "ab" : "ac");
            all.add(i);
        }
        check(b.finish());
        b.reorder(all);
        int[] pins = new int[5], grid = {2, 8, 52, 56, 120, 6, 118, 3};
        int[] live = new int[LIVE_WORDS + 1], ref = new int[FRAME_WORDS];
        Arrays.fill(live, 12345);
        Arrays.fill(ref, 12345);
        Rows<Integer> search = new Rows<>(all, b, true);
        String last = null;
        int state = HAS_APPS;
        for (String saved : new String[]{"p/a", "", "p/b"}) {
            check(legacyDock(b.data, saved, pins) == pins);
            Rows<Integer> home = new Rows<>(all, b, false);
            int homeCount = home.size();
            for (int step = 0; step < 9; ++step) {
                boolean vertical = step >= 3 && step < 8;
                Rows<Integer> rows = vertical ? search : home;
                String query = step == 3 ? "a" : step == 5 ? "ab" : step == 6 ? "abc" : null;
                grid[3] = step == 2 ? 80 : 56;
                System.arraycopy(grid, 0, live, FRAME_WORDS, 8);
                int offset = step == 1 ? Integer.MAX_VALUE : step * 40;
                if (vertical) state |= LIBRARY;
                int flags = rows.page(null, live, offset, state | LIVE_PAGE, 3, query, last);
                if (query != null) last = query;
                int expected = legacyPage(grid, ref, offset, rows.size(), state, 3, null, null, null, -1);
                check(flags >= 0 && (flags & 31) == expected && home.size() == homeCount);
                check(Arrays.equals(ref, Arrays.copyOf(live, FRAME_WORDS)));
                int cached = vertical && n > 65536 ? 0 : Math.min(56, ref[COUNT]);
                check((flags >> 5) == cached && live[LIVE_WORDS] == 12345);
                for (int i = 0; i < cached; ++i)
                    check(live[ROW_START+i] == rows.index(ref[FIRST]+i));
                state = HAS_APPS | (vertical ? WAS_LIBRARY : 0);
            }
        }
        int[] before = live.clone();
        if (n > 0) {
            // The first Home ID is out of range. Never publish a partial frame.
            b.data.putInt(8 + 12*n + 20, n);
            check(legacyPage(null, live, 0, 1, LIVE_PAGE, 0, b.data, null, null, -1) == -1);
            check(Arrays.equals(live, before));
        }
        check(legacyPage(null, live, 0, n, LIVE_PAGE, 0, b.data, "x", null, -1) == -1);
        check(Arrays.equals(live, before));
        check(legacyPage(null, ref, 0, n, LIVE_PAGE, 0, b.data, null, null, -1) == -1);
    }

    public static void main(String[] args) {
        System.load(args[0]);
        for (int n : new int[]{0, 1, 55, 56, 57, 401, 65536, 65537}) catalog(n);
        System.out.println("Live page flags, geometry and projected row IDs matched.");
    }
}
