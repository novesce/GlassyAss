// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.graphics.drawable.GradientDrawable;

// A single gradient plus a hairline. Adjacent middle stops make the
// reflection sharp even on Android 8, which spaces the stops uniformly.
final class LiteFinish {
    private static final int[] SKY = new int[10], PEARL = new int[10], STROKE = new int[3];
    private static float prepared = Float.NaN;
    private static native void palette(float density, int[] sky, int[] pearl, int[] stroke);

    static void coat(GradientDrawable pane, boolean light, float density) {
        if (density != prepared) {
            palette(density, SKY, PEARL, STROKE);
            prepared = density;
        }
        pane.setOrientation(GradientDrawable.Orientation.TOP_BOTTOM);
        pane.setColors(light ? PEARL : SKY);
        pane.setStroke(STROKE[0], STROKE[light ? 2 : 1]);
    }
}
