// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.animation.*;
import android.content.Intent;
import android.content.res.ColorStateList;
import android.graphics.*;
import android.graphics.drawable.RippleDrawable;
import android.net.Uri;
import android.provider.Settings;
import android.view.*;
import android.widget.*;

// Stay inside the Home window so the pointer that opened this menu can
// continue into a drag. Only the next DOWN belongs to the menu.
final class ShortcutMenu extends FrameLayout {
    private static native void place(int[] rect, float density);
    private static native void menuPlan(int[] box, float density, int width, int height,
        int left, int top, int right, int bottom, boolean dark, boolean modern, boolean folder);
    private static native int transitionPlan(int[] box, float shown, float target, boolean reduced);
    private static native float revealFrame(int[] box, int width, int height, int x, int y,
        float start, float target, float fraction);
    // Words 0..9 are shared with the existing shortcut_rect placement API.
    private static final int WIDTH = 8, HEIGHT = 9, LIMIT = 10, PADDING = 11, RADIUS = 12,
        COLOR = 13, ELEVATION = 14, PAD_START = 15, PAD_END = 16, ROW = 17,
        MARGIN_X = 18, MARGIN_Y = 19, LTR_LEFT = 20, ICON_INSET = 21, MASK_DP = 22,
        COUNT = 23, ROWS = 24, ROW_WORDS = 2;
    private static final int APP_INFO = 0, RENAME_APP = 1, EDIT_HOME = 2, REMOVE_APP = 3,
        MORE = 4, RENAME_FOLDER = 5, REMOVE_FOLDER = 6;
    private final Home h;
    final Home.Item item;
    private final Paint pen = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final ScrollView card;
    private final Rect reveal = new Rect();
    private final int[] box = new int[ROWS + 5 * ROW_WORDS];
    private ValueAnimator animator;
    private float shown;
    private boolean leaving;

    ShortcutMenu(Home home, Home.Item selected, int[] bounds) {
        super(home);
        h = home;
        item = selected;
        Surface s = h.surface;
        System.arraycopy(bounds, 0, box, 0, 4);
        boolean dark = h.look.darkSurface(Look.MENU, SettingsHub.isDark(h));
        menuPlan(box, h.density, s.getWidth(), s.getHeight(), s.left, s.top, s.right, s.bottom,
            dark, h.glass.active(), item.folder());
        LinearLayout rows = h.column();
        rows.setPadding(0, box[PADDING], 0, box[PADDING]);
        card = new SpringScroll(h);
        card.addView(rows, -1, -2);
        int radius = box[RADIUS];
        card.setBackground(GlassPane.menu(h, card, box[COLOR], radius));
        card.setOutlineProvider(new ViewOutlineProvider() {
            @Override public void getOutline(View view, Outline out) {
                if (!reveal.isEmpty()) out.setRoundRect(reveal, radius);
                else out.setEmpty();
            }
        });
        card.setClipToOutline(true);
        card.setElevation(box[ELEVATION]);
        card.setVerticalScrollBarEnabled(false);
        setOnClickListener(v -> dismiss(true));
        setFocusableInTouchMode(true);
        for (int i = 0, at = ROWS; i < box[COUNT]; i++) {
            LinearLayout.LayoutParams row = new LinearLayout.LayoutParams(-1, LayoutParams.WRAP_CONTENT);
            row.setMargins(box[MARGIN_X], box[MARGIN_Y], box[MARGIN_X], box[MARGIN_Y]);
            rows.addView(new Option(box[at++], box[at++], i == 0 ? 0 : dark ? 0x32ffffff : 0x2a3c3c43), row);
        }
        card.measure(MeasureSpec.makeMeasureSpec(box[WIDTH], MeasureSpec.EXACTLY),
                     MeasureSpec.makeMeasureSpec(box[LIMIT], MeasureSpec.AT_MOST));
        box[HEIGHT] = card.getMeasuredHeight();
        place(box, h.density);
        LayoutParams lp = new LayoutParams(box[2], box[3], Gravity.TOP | Gravity.LEFT);
        lp.leftMargin = box[0];
        lp.topMargin = box[1];
        addView(card, lp);
    }

    private final class Option extends TextView implements OnClickListener {
        private final int symbol, action, ink, divider;

        Option(int command, int color, int rule) {
            super(ShortcutMenu.this.h);
            symbol = command & 255;
            action = command >>> 8;
            ink = color;
            divider = rule;
            setTypeface(h.art.font);
            switch (action) {
                case APP_INFO: setText(h.tr("App info")); break;
                case RENAME_APP:
                case RENAME_FOLDER: setText(h.tr("Rename")); break;
                case EDIT_HOME: setText(h.tr("Edit Home Screen")); break;
                case REMOVE_APP: setText(h.tr("Remove App")); break;
                case REMOVE_FOLDER: setText(h.tr("Remove Folder")); break;
                case MORE: setText(h.tr("More")); break;
            }
            setTextColor(ink);
            setTextSize(15);
            setMinHeight(box[ROW]);
            setIncludeFontPadding(false);
            setFocusable(true);
            setHorizontallyScrolling(false);
            setGravity(Gravity.START | Gravity.CENTER_VERTICAL);
            int gap = box[PADDING];
            setPaddingRelative(box[PAD_START], gap, box[PAD_END], gap);
            setBackground(new RippleDrawable(ColorStateList.valueOf(0x507f7f85), null,
                h.rounded(Color.WHITE, box[MASK_DP])));
            setOnClickListener(this);
        }

        @Override protected void onDraw(Canvas c) {
            super.onDraw(c);
            if (divider != 0) {
                pen.setStyle(Paint.Style.FILL);
                pen.setColor(divider);
                c.drawRect(getPaddingLeft(), 0, getWidth() - getPaddingRight(), 1, pen);
            }
            c.save();
            boolean left = (box[LTR_LEFT] != 0) != (getLayoutDirection() == LAYOUT_DIRECTION_RTL);
            int inset = box[ICON_INSET];
            c.translate(left ? inset : getWidth() - inset, getHeight() * .5f);
            c.scale(h.density, h.density);
            EditMotion.drawGlyph(c, pen, symbol, ink);
            c.restore();
        }

        @Override public void onClick(View v) {
            if (leaving) return;
            dismiss(false);
            if (!h.items.contains(item)) return;
            switch (action) {
                case APP_INFO:
                    h.safe(new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
                        Uri.fromParts("package", item.component.getPackageName(), null)));
                    break;
                case RENAME_APP: h.catalog.renameApp(item); break;
                case EDIT_HOME: h.edit(true); break;
                case REMOVE_APP:
                case REMOVE_FOLDER: h.catalog.removeFromHome(item); break;
                case RENAME_FOLDER:
                case MORE: h.menu(item); break;
            }
        }
    }

    void open() {
        h.panels.addView(this, -1, -1);
        h.slots.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
        h.surface.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
        requestFocus();
        if (android.os.Build.VERSION.SDK_INT >= 28) setAccessibilityPaneTitle(item.name);
        transition(1);
    }
    void dismiss(boolean animate) {
        if (leaving && animate) return;
        leaving = true;
        if (animate) transition(0);
        else detach();
    }
    private void frame(float start, float target, float fraction) {
        applyFrame(revealFrame(box, box[2], box[3], box[4], box[5], start, target, fraction));
    }
    private void applyFrame(float alpha) {
        shown = alpha;
        setAlpha(shown);
        reveal.set(box[6], box[7], box[8], box[9]);
        card.invalidateOutline();
    }
    private void detach() {
        stop();
        if (h.shortcuts == this) {
            h.shortcuts = null;
            h.slots.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_AUTO);
            h.surface.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_YES);
            h.panels.removeView(this);
        }
    }
    private void stop() {
        if (animator == null) return;
        animator.removeAllListeners();
        animator.cancel();
        animator = null;
    }
    private void transition(float target) {
        stop();
        float start = shown;
        int duration = transitionPlan(box, start, target, h.reduced);
        switch (duration) {
            case -1: detach(); return;
            case 0: applyFrame(1); return;
        }
        applyFrame(start);
        animator = ValueAnimator.ofFloat(start, target);
        animator.setDuration(duration);
        animator.setInterpolator(SpringMotion.TIMING);
        animator.addUpdateListener(a -> frame(start, target, a.getAnimatedFraction()));
        animator.addListener(new AnimatorListenerAdapter() {
            @Override public void onAnimationEnd(Animator animation) {
                animator = null;
                if (leaving) detach();
            }
        });
        animator.start();
    }
}
