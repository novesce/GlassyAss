// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;
import android.view.*;

// Android velocity samples include coalesced moves. Thresholds, distance,
// reversal and release timing are shared with the home screen's native pager.
final class Swipe {
    private final int slop, maximum;
    private final float density;
    final boolean tablet;
    private VelocityTracker tracker;
    private int pointer, start, raw;
    private float x0, y0, last, residue, travel;
    boolean active;
    Swipe(Home h) {
        ViewConfiguration config = ViewConfiguration.get(h);
        density = h.density;
        tablet = h.surface.tabletMotion;
        slop = config.getScaledPagingTouchSlop();
        maximum = config.getScaledMaximumFlingVelocity();
    }
    void begin(MotionEvent event, int page, int scroll, boolean settling) {
        close();
        tracker = VelocityTracker.obtain();
        tracker.addMovement(event);
        pointer = event.getPointerId(0);
        start = page;
        raw = scroll;
        last = x0 = event.getX();
        y0 = event.getY();
        residue = travel = 0;
        active = settling;
    }
    int move(MotionEvent event, int width, int count, boolean rightOnly) {
        if (tracker == null)
            return raw;
        tracker.addMovement(event);
        int i = event.findPointerIndex(pointer);
        if (i < 0)
            return raw;
        float x = event.getX(i);
        if (!active) {
            float dx = x - x0;
            if ((int) Math.abs(dx) > slop && (!rightOnly || (dx > 0 && dx > Math.abs(event.getY(i) - y0)))) {
                active = true;
                last = x;
                travel = Math.abs(dx);
            }
        } else {
            float delta = last + residue - x;
            travel += Math.abs(delta);
            if (Math.abs(delta) >= 1) {
                raw += (int) delta;
                residue = delta - (int) delta;
                last = x;
            }
        }
        return Home.folderPixel(raw, width, count);
    }
    int[] finish(MotionEvent e, int width, int count) {
        int i = e.findPointerIndex(pointer);
        if (i < 0 || tracker == null || !active || e.getActionMasked() != MotionEvent.ACTION_UP) {
            close();
            return new int[] {start, 270};
        }
        tracker.addMovement(e);
        tracker.computeCurrentVelocity(1000, maximum);
        int speed = (int) tracker.getXVelocity(pointer);
        float x = e.getX(i);
        int[] result = Home.releasePage(start, count, width, raw, x - x0,
            travel + Math.abs(last + residue - x), speed, density, slop, tablet);
        close();
        return result;
    }
    void close() {
        if (tracker != null) {
            tracker.recycle();
            tracker = null;
        }
        active = false;
    }
}
