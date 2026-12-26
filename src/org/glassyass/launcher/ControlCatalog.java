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
        StringBuilder text = new StringBuilder();
        int[] ends = new int[count];
        for (int i = 0; i < count; i++) {
            text.append(name.apply(i));
            ends[i] = text.length();
        }
        // Output indices, exclusive label ends, then unmodified UTF-16 units.
        int bytes = Math.addExact(Math.multiplyExact(8, count), Math.multiplyExact(2, text.length()));
        data = ByteBuffer.allocateDirect(bytes).order(ByteOrder.nativeOrder());
        data.position(count * 4);
        data.asIntBuffer().put(ends);
        data.position(count * 8);
        data.asCharBuffer().append(text);
        data.rewind();
    }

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
