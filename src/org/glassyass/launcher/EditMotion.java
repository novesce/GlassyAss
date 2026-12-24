// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.graphics.Canvas;
import android.view.View;
import android.view.ViewGroup;
import java.util.concurrent.ThreadLocalRandom;

// Shared by the painted tile and its optional hosted widget. The slot supplies
// stable timing variation without retaining any per-item animation state.
final class EditMotion {
    private EditMotion() {}

    // Reused on the Android UI thread. No array or object per tile.
    private static final float[] transform = new float[3];
    private static int sessionSeed;
    private static native void pose(int slot, boolean widget, long elapsedMs, float[] out);

    // Edit and Done scale independently around their own centers.
    static void controls(ViewGroup bar, boolean opening, Runnable finished) {
        // Draw fresh periods and offsets on each entry. Painted and hosted
        // versions of a widget must still share the same pose for the frame.
        if (opening)
            sessionSeed = ThreadLocalRandom.current().nextInt();
        float target = opening ? 1 : 0;
        for (int i = 0; i < bar.getChildCount(); i++) {
            View button = bar.getChildAt(i);
            button.animate().cancel();
            if (opening) {
                button.setScaleX(0);
                button.setScaleY(0);
            }
            button.setEnabled(opening);
            button.animate().scaleX(target).scaleY(target).setDuration(100)
                .withEndAction(i == bar.getChildCount() - 1 ? finished : null).start();
        }
    }

    static void begin(Canvas c, int slot, float x, float y, float w, float h,
        boolean widget, long elapsedMs) {
        c.save();
        apply(c, null, slot, x + w * .5f, y + h * .5f, widget, elapsedMs);
    }

    static void place(View child, int slot, long elapsedMs) {
        apply(null, child, slot, 0, 0, true, elapsedMs);
    }

    private static void apply(Canvas canvas, View child, int slot, float cx, float cy,
        boolean widget, long elapsedMs) {
        pose(slot ^ sessionSeed, widget, elapsedMs, transform);
        float dx = transform[0], dy = transform[1], angle = transform[2];
        if (canvas != null) {
            canvas.translate(dx, dy);
            canvas.rotate(angle, cx, cy);
        } else {
            child.setTranslationX(dx);
            child.setTranslationY(dy);
            child.setRotation(angle);
        }
    }
}
