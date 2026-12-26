// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.os.Looper;
import java.util.ArrayList;
import java.util.Arrays;

// app_process loads the APK's actual DEX and SO. Each fresh VM measures
// index construction once, then times whole searches including the results.
public final class SearchRound {
    public static void main(String[] args) {
        if (Looper.getMainLooper() == null) Looper.prepareMainLooper();
        Home home = new Home();
        ArrayList<Home.Item> items = new ArrayList<>(512);
        String[] names = {"Maps", "Photos", "Camera", "Notes", "Clock", "Files", "Gallery", "Games"};
        for (int i = 0; i < 512; ++i)
            items.add(new Home.Item(null, names[i % names.length] + " " + i, null, null));
        ArrayList<Home.Item> found = new ArrayList<>(512);
        String[] keys = {"ma", "photos", "cl", "gam", "no match", "fil", "cam", "gal"};
        long[] ns = new long[1024];
        long start = System.nanoTime();
        Catalog.SearchIndex index = home.catalog.new SearchIndex(items, false);
        long build = System.nanoTime() - start;
        for (int i = -128; i < ns.length; ++i) {
            String key = keys[i & 7];
            long begin = System.nanoTime();
            index.find(key, found);
            long elapsed = System.nanoTime() - begin;
            if (found.size() != (key.equals("no match") ? 0 : 64))
                throw new AssertionError(key + " matched " + found.size());
            if (i >= 0) ns[i] = elapsed;
        }
        Arrays.sort(ns);
        System.out.println("cold_index_ms=" + build / 1e6 + " search_p99_us=" + ns[1013] / 1e3);
    }
}
