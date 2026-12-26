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
    private static final float[] transform = new float[5];
    private static int sessionSeed;
    private static native void pose(int slot, boolean widget, long elapsedMs, float[] out);

    private static native void tilePose(int slot, int seed, boolean widget, long elapsedMs,
        float x, float y, float width, float height, float[] out);
    private static native void controlPlan(boolean opening, int[] out);
    static final int SCALE = 0, DURATION = 1, IDLE = 2, EVENT = 3;

    private static int[] plan(boolean opening) {
        int[] data = new int[4];
        controlPlan(opening, data);
        return data;
    }
    // Surface also calls seed() outside editing. Initialize only on entry.
    static final class Controls {
        static final int[] OPEN = plan(true), CLOSE = plan(false);
    }

    // Edit and Done scale independently around their own centers.
    static void controls(ViewGroup bar, boolean opening, Runnable finished) {
        // Draw fresh periods and offsets on each entry. Painted and hosted
        // versions of a widget must still share the same pose for the frame.
        if (opening)
            sessionSeed = ThreadLocalRandom.current().nextInt();
        int[] plan = opening ? Controls.OPEN : Controls.CLOSE;
        float target = plan[SCALE];
        for (int i = 0; i < bar.getChildCount(); i++) {
            View button = bar.getChildAt(i);
            button.animate().cancel();
            if (opening) {
                button.setScaleX(0);
                button.setScaleY(0);
            }
            button.setEnabled(opening);
            button.animate().scaleX(target).scaleY(target).setDuration(plan[DURATION])
                .withEndAction(i == bar.getChildCount() - 1 ? finished : null).start();
        }
    }

    static void begin(Canvas c, int slot, float x, float y, float w, float h,
        boolean widget, long elapsedMs) {
        tilePose(slot, sessionSeed, widget, elapsedMs, x, y, w, h, transform);
        c.save();
        c.translate(transform[0], transform[1]);
        c.rotate(transform[2], transform[3], transform[4]);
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
