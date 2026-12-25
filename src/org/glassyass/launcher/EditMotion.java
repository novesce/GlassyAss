// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.graphics.Canvas;
import android.view.View;
import android.view.ViewGroup;
import java.nio.FloatBuffer;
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
        pose(slot ^ sessionSeed, widget, elapsedMs, transform);
        c.save();
        c.translate(transform[0], transform[1]);
        c.rotate(transform[2], x + w * .5f, y + h * .5f);
    }

    static int seed() {
        return sessionSeed;
    }

    // Surface batches the home grid. FolderPages still draws individual views
    // through the single-slot entry point above.
    static void begin(Canvas c, FloatBuffer plan, int pose) {
        c.save();
        c.translate(plan.get(pose), plan.get(pose + 1));
        c.rotate(plan.get(pose + 2), plan.get(pose + 3), plan.get(pose + 4));
    }

    static void place(View child, FloatBuffer plan, int pose) {
        child.setTranslationX(plan.get(pose));
        child.setTranslationY(plan.get(pose + 1));
        child.setRotation(plan.get(pose + 2));
    }
}
