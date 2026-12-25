// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.graphics.drawable.GradientDrawable;

// A single gradient plus a hairline. Adjacent middle stops make the
// reflection sharp even on Android 8, which spaces the stops uniformly.
final class LiteFinish {
    private static final int[] SKY = {
        0xb5e5fcff, 0x918adcf9, 0x8661c2f5, 0x8646a8e1, 0x81358dca,
        0xb20c5088, 0xb013609e, 0x9c117ab6, 0x8934cfe0, 0xa88effef
    };
    private static final int[] PEARL = {
        0xfaffffff, 0xf2ecfbff, 0xf0ddf5ff, 0xf0d0efff, 0xf0c6eaff,
        0xf09ed6fa, 0xf0a8ddfb, 0xf0b3e6ff, 0xf0c3f6ff, 0xf0e5fffe
    };

    static void coat(GradientDrawable pane, boolean light, float density) {
        pane.setOrientation(GradientDrawable.Orientation.TOP_BOTTOM);
        pane.setColors(light ? PEARL : SKY);
        pane.setStroke(Math.max(1, Math.round(.7f * density)), light ? 0xd9ffffff : 0x93d7faff);
    }
}
