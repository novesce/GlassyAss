// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.view.View;
import android.view.ViewGroup;
import java.nio.FloatBuffer;
import java.util.concurrent.ThreadLocalRandom;

// Shared by the painted tile and its optional hosted widget. The slot supplies
// stable timing variation without retaining any per-item animation state.
final class EditMotion {
    private EditMotion() {}

    // Keep the original bridge declarations for the shared launcher library.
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
            button.animate().scaleX(target).scaleY(target).setDuration(plan[DURATION]).setInterpolator(SpringMotion.TIMING)
                .withEndAction(i == bar.getChildCount() - 1 ? finished : null).start();
        }
    }

    private static native float[] glyphPlan();
    static final int WIDGET = 5, GRID = 6, WALLPAPER = 7;

    // Loaded only on first menu draw. Both menus replay the same immutable
    // batch with their own Canvas transform and one Paint per menu.
    private static final class Glyphs {
        static final float[] data = glyphPlan();
    }

    static void drawGlyph(Canvas c, Paint pen, int symbol, int ink) {
        float[] a = Glyphs.data;
        int i = (int)a[symbol];
        pen.setColor(ink);
        pen.setStrokeCap(Paint.Cap.ROUND);
        for (;;) {
            switch ((int)a[i++]) {
                case 0: return;
                case 1: c.drawRoundRect(a[i++], a[i++], a[i++], a[i++], a[i++], a[i++], pen); break;
                case 2: c.drawCircle(a[i++], a[i++], a[i++], pen); break;
                case 3: c.drawLine(a[i++], a[i++], a[i++], a[i++], pen); break;
                case 4: c.drawPoint(a[i++], a[i++], pen); break;
                case 5: c.rotate(a[i++]); break;
                case 6: pen.setStyle(Paint.Style.FILL); break;
                case 7: pen.setStyle(Paint.Style.STROKE); pen.setStrokeWidth(a[i++]); break;
            }
        }
    }

    static int seed() {
        return sessionSeed;
    }

    // The home grid and folder page both supply batched Canvas poses.
    static void begin(Canvas c, FloatBuffer plan, int pose) {
        c.save();
        c.translate(plan.get(pose), plan.get(pose + 1));
        c.rotate(plan.get(pose + 2), plan.get(pose + 3), plan.get(pose + 4));
    }

    static void begin(Canvas c, float[] plan, int pose, int geometry) {
        c.save();
        c.translate(plan[pose], plan[pose + 1]);
        c.rotate(plan[pose + 2], plan[geometry], plan[geometry + 1]);
    }
}
