// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.animation.*;
import android.content.Intent;
import android.content.res.ColorStateList;
import android.graphics.*;
import android.graphics.drawable.RippleDrawable;
import android.net.Uri;
import android.provider.Settings;
import android.text.TextUtils;
import android.util.TypedValue;
import android.view.*;
import android.view.animation.AccelerateDecelerateInterpolator;
import android.widget.*;

// Stay inside the Home window so the pointer that opened this menu can
// continue into a drag. Only the next DOWN belongs to the menu.
final class ShortcutMenu extends FrameLayout {
    private static native void place(int[] rect, float density);
    private final Home h;
    final Home.Item item;
    private final boolean dark, modern;
    private final LinearLayout rows;
    private final ScrollView card;
    private final Rect reveal = new Rect();
    private final int[] box = new int[10];
    private ValueAnimator animator;
    private float shown;
    private boolean leaving;

    ShortcutMenu(Home home, Home.Item selected, int[] bounds) {
        super(home);
        h = home;
        item = selected;
        dark = h.look.darkSurface(Look.MENU,SettingsHub.isDark(h));
        modern = h.glass.active();
        rows = h.column();
        rows.setPadding(0, h.dp(4), 0, h.dp(4));
        card = new ScrollView(h);
        card.addView(rows, -1, -2);
        int radius = h.dp(modern ? 24 : 14);
        card.setBackground(GlassPane.wallpaper(h, card, dark ? 0xf21c1c1e : 0xf2fbf9f9, radius, .2f));
        card.setOutlineProvider(new ViewOutlineProvider() {
            @Override public void getOutline(View view, Outline out) {
                if (!reveal.isEmpty()) out.setRoundRect(reveal, radius);
                else out.setEmpty();
            }
        });
        card.setClipToOutline(true);
        card.setElevation(h.dp(9));
        card.setVerticalScrollBarEnabled(false);
        setOnClickListener(v -> dismiss(true));
        setFocusableInTouchMode(true);
        if (!item.folder()) {
            option("App info", 0, () -> h.safe(new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
                Uri.fromParts("package", item.component.getPackageName(), null))));
            option("Rename", 1, () -> h.catalog.renameApp(item));
        } else {
            option("Rename", 1, () -> h.menu(item));
        }
        option("Edit Home Screen", 2, () -> h.edit(true));
        option(item.folder() ? "Remove Folder" : "Remove App", 3, () -> h.catalog.removeFromHome(item));
        option("More", 4, () -> h.menu(item));
        Surface s = h.surface;
        int w = Math.max(1, s.getWidth() - s.left - s.right);
        int ht = Math.max(1, s.getHeight() - s.top - s.bottom);
        int width = Math.min(w, h.dp(modern ? 200 : 184));
        card.measure(MeasureSpec.makeMeasureSpec(width, MeasureSpec.EXACTLY),
                     MeasureSpec.makeMeasureSpec(ht, MeasureSpec.AT_MOST));
        System.arraycopy(bounds, 0, box, 0, 4);
        box[4] = s.left;
        box[5] = s.top;
        box[6] = s.left + w;
        box[7] = s.top + ht;
        box[8] = width;
        box[9] = card.getMeasuredHeight();
        place(box, h.density);
        LayoutParams lp = new LayoutParams(box[2], box[3], Gravity.TOP | Gravity.LEFT);
        lp.leftMargin = box[0];
        lp.topMargin = box[1];
        addView(card, lp);
    }

    private void option(String title, int symbol, Runnable run) {
        int ink = symbol == 3 ? (dark ? 0xffff6961 : 0xffc62521) : dark ? Color.WHITE : 0xff161618;
        TextView text = new TextView(h) {
            final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
            @Override protected void onDraw(Canvas c) {
                super.onDraw(c);
                c.save();
                boolean left = modern != (getLayoutDirection() == LAYOUT_DIRECTION_RTL);
                c.translate(left ? h.dp(18) : getWidth() - h.dp(18), getHeight() * .5f);
                c.scale(h.density, h.density);
                p.setColor(ink);
                p.setStrokeCap(Paint.Cap.ROUND);
                p.setStrokeWidth(1.45f);
                p.setStyle(Paint.Style.STROKE);
                switch (symbol) {
                case 0:
                    c.drawCircle(0, 0, 8, p);
                    c.drawLine(0, 0, 0, 4, p);
                    c.drawPoint(0, -4, p);
                    break;
                case 1:
                    c.rotate(45);
                    c.drawRoundRect(-2,-8,2,6,1,1,p);
                    c.drawLine(-2,-5,2,-5,p);
                    c.drawLine(-2,6,0,9,p);
                    c.drawLine(2,6,0,9,p);
                    break;
                case 2:
                    for (int x = -8; x <= 2; x += 10)
                        for (int y = -8; y <= 2; y += 10) c.drawRoundRect(x,y,x+6,y+6,1.5f,1.5f,p);
                    break;
                case 3:
                    c.drawCircle(0, 0, 8, p);
                    c.drawLine(-4, 0, 4, 0, p);
                    break;
                default:
                    p.setStyle(Paint.Style.FILL);
                    for (int i = -6; i <= 6; i += 6) c.drawCircle(i, 0, 1.5f, p);
                }
                c.restore();
            }
        };
        text.setTypeface(h.art.font);
        text.setText(title);
        text.setTextColor(ink);
        text.setTextSize(TypedValue.COMPLEX_UNIT_DIP, 14);
        text.setSingleLine();
        text.setEllipsize(TextUtils.TruncateAt.END);
        text.setGravity(Gravity.START | Gravity.CENTER_VERTICAL);
        text.setPaddingRelative(h.dp(modern ? 36 : 12), 0, h.dp(modern ? 8 : 36), 0);
        text.setBackground(new RippleDrawable(ColorStateList.valueOf(0x20000000), null,
            h.rounded(Color.WHITE, modern ? 16 : 0)));
        text.setOnClickListener(v -> {
            if (leaving) return;
            dismiss(false);
            if (h.items.contains(item)) run.run();
        });
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, h.dp(modern ? 38 : 42));
        if (modern) lp.setMargins(h.dp(8), h.dp(2), h.dp(8), h.dp(2));
        rows.addView(text, lp);
    }

    void open() {
        h.panels.addView(this, -1, -1);
        h.slots.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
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
    private void frame(float p) {
        shown = p;
        setAlpha(p);
        reveal.set((int)(box[4]*(1-p)), (int)(box[5]*(1-p)),
                   (int)(box[4]+(box[2]-box[4])*p), (int)(box[5]+(box[3]-box[5])*p));
        card.invalidateOutline();
    }
    private void detach() {
        stop();
        if (h.shortcuts == this) {
            h.shortcuts = null;
            h.slots.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_AUTO);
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
        if (h.reduced || target == shown) {
            if (target == 0) detach();
            else frame(1);
            return;
        }
        frame(shown);
        animator = ValueAnimator.ofFloat(shown, target);
        animator.setDuration(280);
        animator.setInterpolator(new AccelerateDecelerateInterpolator());
        float start = shown;
        animator.addUpdateListener(a -> frame(a.getAnimatedFraction() * (target - start) + start));
        animator.addListener(new AnimatorListenerAdapter() {
            @Override public void onAnimationEnd(Animator animation) {
                animator = null;
                if (leaving) detach();
            }
        });
        animator.start();
    }
}
