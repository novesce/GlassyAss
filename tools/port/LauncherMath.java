// SPDX-License-Identifier: GPL-3.0-only
// Host-only reference expressions extracted from Android callbacks. The APK
// uses their generated GNU23 equivalents, inlined into the owning state machines.
final class LauncherMath {
    // ControlPanel.Pager
    static boolean vertical(float dx, float dy, int slop) {
        return Math.abs(dy) > slop && Math.abs(dy) * .5f > Math.abs(dx);
    }
    static boolean dismiss(int height, float dy, int speed, int threshold) {
        return dy < -height * .12f || speed < -threshold;
    }
    static float pull(float dy) { return (dy < 0 ? dy : 0f) / 3f; }
    static boolean visible(int index, float page) { return Math.abs(index - page) < 1; }
    static float shift(int distance, int width, int height, float overscroll) {
        return (distance * 1f / Math.max(1, width)) * height + overscroll;
    }
    static float quintic(float t) { return 1 + (t-1)*(t-1)*(t-1)*(t-1)*(t-1); }
    static float cubic(float t) { return 1 + (t-1)*(t-1)*(t-1); }
    static int interpolate(int from, int target, float t) { return from + Math.round((target-from)*t); }
    static float settlePull(float over, float t) { return over * (1 - t); }
    static int pageTime(float remaining) { return (int)((1f + Math.abs(remaining)) * 100f); }
    static int pullTime(float over) { return Math.min(730, Math.max(150, (int)(Math.abs(over)*730/700))); }

    // ZeroPage widget panel
    static int cell(int width, int pitch) { return Math.max(1, Math.min(width / 4, pitch > 0 ? pitch : width / 4)); }
    static int row(int height, int cell) { return height > 0 ? height : cell; }
    static int icon(int row, int cell, int size, int fallback) {
        return Math.min(Math.min(row, cell), size > 0 ? size : fallback);
    }
    static int base(int width, int height, boolean phone, boolean landscape) {
        return (int)(Math.min(width, height > 0 ? height : width) * (phone && !landscape ? .153f : .10f));
    }
    static int buttonWidth(int base, boolean phone) { return (int)(base * (phone ? 1.2f : 1.1f)); }
    static int buttonHeight(int base, boolean phone) { return (int)(base * (phone ? .5f : .4f)); }
    static int barTop(int minimum, int gap, int height, int inset) { return Math.max(minimum, gap + height - inset); }
    static int tail(int top, int row, int icon) { return (top + (row - icon) / 2) / 2; }
    static int columns(int count) { return count == 0 || count == 2 || count == 4 ? count : 4; }
    static int dp(float units, float density) { return Math.round(units * density); }
}
