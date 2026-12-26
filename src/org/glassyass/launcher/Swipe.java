// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;
import android.view.*;
import java.nio.ByteBuffer;

// Let Android track coalesced velocity samples. Native paging owns the
// displacement, fractional pixels, overscroll and release decision.
final class Swipe {
    private static native int stateBytes();
    private static native void startSwipe(ByteBuffer state, int page, int scroll, int slop,
                                          float x, float y, boolean settling);
    private static native boolean moveSwipe(ByteBuffer state, int[] pixels, float x, float y,
                                            int width, int count, boolean rightOnly);
    private static native void endSwipe(ByteBuffer state, int[] result, int width, int count,
                                        float x, int speed, float density, boolean tablet, boolean up);
    private static native void fling(ByteBuffer state, int[] result, int width, int count,
                                     float x, float velocity, float density, boolean tablet);
    private final ByteBuffer state = ByteBuffer.allocateDirect(stateBytes());
    private final int[] pixels = new int[2]; // raw, displayed
    private final int slop, maximum;
    private final float density;
    final boolean tablet;
    private VelocityTracker tracker;
    private int pointer;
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
        pixels[0] = scroll;
        startSwipe(state, page, scroll, slop, event.getX(), event.getY(), settling);
        active = settling;
    }
    private static native void switchPointer(ByteBuffer state, float x, float y);
    void lift(MotionEvent event) {
        if (tracker == null) return;
        int i = event.getActionIndex();
        if (event.getPointerId(i) == pointer) {
            int other = i == 0 ? 1 : 0;
            pointer = event.getPointerId(other);
            switchPointer(state, event.getX(other), event.getY(other));
        }
        tracker.clear();
    }
    int move(MotionEvent event, int width, int count, boolean rightOnly) {
        if (tracker == null)
            return pixels[0];
        tracker.addMovement(event);
        int i = event.findPointerIndex(pointer);
        if (i < 0)
            return pixels[0];
        active = moveSwipe(state, pixels, event.getX(i), event.getY(i), width, count, rightOnly);
        return pixels[1];
    }
    int[] finish(MotionEvent e, int width, int count) {
        int i = e.findPointerIndex(pointer);
        boolean up = i >= 0 && tracker != null && active && e.getActionMasked() == MotionEvent.ACTION_UP;
        int[] result = new int[2];
        if (up) {
            tracker.addMovement(e);
            tracker.computeCurrentVelocity(1000, maximum);
            fling(state, result, width, count, e.getX(i), tracker.getXVelocity(pointer), density, tablet);
        } else {
            endSwipe(state, result, width, count, 0, 0, density, tablet, false);
        }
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
