// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.function.IntFunction;

// Android resolves visibility and folds labels once. The picker reuses the
// same storage for each query. Neither adapter crosses JNI while scrolling.
final class ControlCatalog {
    private final ByteBuffer data;
    private final int count;
    private int size;

    ControlCatalog(int count, IntFunction<String> name) {
        this.count = count;
        String[] labels = new String[count];
        int length = 0;
        for (int i = 0; i < count; i++) {
            labels[i] = String.valueOf(name.apply(i));
            length = Math.addExact(length, labels[i].length());
        }
        int bytes = Math.addExact(Math.multiplyExact(8, count), Math.multiplyExact(2, length));
        data = ByteBuffer.allocateDirect(bytes).order(ByteOrder.nativeOrder());
        if (!pack(data, labels)) throw new IllegalStateException("Invalid control catalog");
    }

    private static native boolean pack(ByteBuffer data, String[] labels);
    private static native int scan(ByteBuffer data, int count, String needle, int[] order, int used);

    private static final int[] NO_EXCLUSIONS = {};
    void filter(String query) { filter(query, NO_EXCLUSIONS, 0); }

    void filter(String query, int[] order, int used) {
        size = Math.max(0, scan(data, count, query, order, used));
    }

    void uniquePackages(String self) {
        // A null order selects exact package de-duplication, excluding Home.
        size = Math.max(0, scan(data, count, self, null, 0));
    }

    int size() { return size; }
    int get(int index) {
        if (index < 0 || index >= size) throw new IndexOutOfBoundsException();
        return data.getInt(index * Integer.BYTES);
    }
}
