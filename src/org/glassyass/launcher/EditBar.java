// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.animation.*;
import android.content.res.ColorStateList;
import android.content.res.Configuration;
import android.graphics.*;
import android.graphics.drawable.*;
import android.transition.TransitionValues;
import android.util.TypedValue;
import android.view.*;
import android.widget.*;

// The parent owns edit mode, its idle timeout and the top safe inset.
// Only the end controls consume taps, leaving the middle to the workspace.
final class EditBar extends FrameLayout {
    private final Home h;
    private final boolean dark;
    private PopupWindow options;
    private boolean finishing;

    static View build(Home h) {
        return new EditBar(h);
    }

    private EditBar(Home home) {
        super(home);
        h = home;
        Configuration config = getResources().getConfiguration();
        dark = (config.uiMode & Configuration.UI_MODE_NIGHT_MASK) == Configuration.UI_MODE_NIGHT_YES;
        boolean tablet = config.smallestScreenWidthDp >= 500 || config.screenWidthDp >= 600;
        boolean spread = config.orientation == Configuration.ORIENTATION_LANDSCAPE
            || (config.smallestScreenWidthDp >= 600
                && h.getPackageManager().hasSystemFeature("android.hardware.sensor.hinge_angle"));
        int shortSide = Math.min(h.surface.getWidth(), h.surface.getHeight());
        if (shortSide <= 0)
            shortSide = Math.min(getResources().getDisplayMetrics().widthPixels,
                getResources().getDisplayMetrics().heightPixels);
        int base = (int) (shortSide * (spread || tablet ? .10f : .153f));
        int width = (int) (base * (tablet ? 1.1f : 1.2f));
        int height = (int) (base * (tablet ? .4f : .5f));
        int margin = h.dp(tablet || spread ? 20 : 28);
        setPadding(h.surface.left + margin, h.dp(12), h.surface.right + margin, 0);
        control("Edit", Gravity.START, width, height, this::showOptions);
        control("Done", Gravity.END, width, height, v -> {
            dismissOptions();
            if (finishing)
                return;
            finishing = true;
            if (h.reduced)
                h.edit(false);
            else
                EditMotion.controls(this, false, () -> {
                    if (isAttachedToWindow())
                        h.edit(false);
                });
        });
    }

    private void control(String title, int side, int width, int height, OnClickListener listener) {
        TextView button = h.title(title, 14);
        button.setTypeface(h.art.bold);
        button.setGravity(Gravity.CENTER);
        button.setIncludeFontPadding(false);
        button.setSingleLine();
        button.setTextColor(dark ? Color.WHITE : Color.BLACK);
        button.setMinWidth(width);
        button.setMinHeight(height);
        button.setPadding(h.dp(10), h.dp(3), h.dp(10), h.dp(3));
        int color = dark ? (h.glass.launcher() ? 0xbf27272c : 0xbf535356) : 0xb8ffffff;
        GradientDrawable fill = GlassPane.frost(h, button, color, h.dp(20));
        fill.setStroke(Math.max(1, h.dp(.5f)), 0x70ffffff);
        button.setBackground(new RippleDrawable(ColorStateList.valueOf(0x1a000000), fill, null));
        button.setOnClickListener(listener);
        addView(button, new LayoutParams(-2, -2, Gravity.TOP | side));
    }

    @Override
    protected void onAttachedToWindow() {
        super.onAttachedToWindow();
        if (!h.reduced)
            EditMotion.controls(this, true, null);
    }

    @Override
    protected void onDetachedFromWindow() {
        dismissOptions();
        for (int i = 0; i < getChildCount(); i++)
            getChildAt(i).animate().cancel();
        super.onDetachedFromWindow();
    }

    private void dismissOptions() {
        if (options != null)
            options.dismiss();
    }

    private void showOptions(View anchor) {
        if (finishing || (options != null && options.isShowing()))
            return;
        LinearLayout menu = h.column();
        menu.setPadding(0, h.dp(6), 0, h.dp(6));
        int color = dark ? 0xf21c1c1e : 0xf2fbf9f9;
        menu.setBackground(GlassPane.wallpaper(h, menu, color, h.dp(24), .2f));
        menu.setClipToOutline(true);
        PopupWindow popup = new PopupWindow(menu, h.dp(200), LayoutParams.WRAP_CONTENT, true);
        options = popup;
        popup.setBackgroundDrawable(new ColorDrawable(Color.TRANSPARENT));
        popup.setElevation(h.dp(10));
        popup.setOutsideTouchable(true);
        popup.setAnimationStyle(0);
        // An outside tap closes the menu without reaching an icon beneath it.
        popup.setOnDismissListener(() -> {
            if (options == popup)
                options = null;
        });
        option(menu, "Add Widget", 0, this::widgetSlots);
        option(menu, "Customize Theme", 1, h::settings);
        option(menu, "Edit Wallpaper", 2, h::appearance);
        if (!h.reduced) {
            popup.setExitTransition(new android.transition.Visibility() {
                @Override
                public Animator onDisappear(ViewGroup root, View view, TransitionValues start,
                    TransitionValues end) {
                    return ObjectAnimator.ofPropertyValuesHolder(view,
                        PropertyValuesHolder.ofFloat(View.SCALE_X, .8f),
                        PropertyValuesHolder.ofFloat(View.SCALE_Y, .8f),
                        PropertyValuesHolder.ofFloat(View.ALPHA, 0f)).setDuration(200);
                }
            });
            menu.setClipBounds(new Rect());
            menu.post(() -> {
                if (!popup.isShowing())
                    return;
                Rect clip = new Rect(0, 0, menu.getWidth(), 0);
                ValueAnimator reveal = ValueAnimator.ofInt(0, menu.getHeight());
                reveal.setDuration(200);
                reveal.addUpdateListener(a -> {
                    clip.bottom = (int) a.getAnimatedValue();
                    menu.setClipBounds(clip);
                });
                reveal.start();
            });
        }
        popup.showAsDropDown(anchor, 0, h.dp(8), Gravity.START);
    }

    private void option(LinearLayout menu, String label, int icon, Runnable action) {
        LinearLayout row = new LinearLayout(h);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setBackground(new RippleDrawable(ColorStateList.valueOf(0x1a000000),
            h.rounded(Color.TRANSPARENT, 16), h.rounded(Color.WHITE, 16)));
        int ink = dark ? Color.WHITE : Color.BLACK;
        View symbol = new View(h) {
            final Paint pen = new Paint(Paint.ANTI_ALIAS_FLAG);
            @Override
            protected void onDraw(Canvas c) {
                c.scale(getWidth() / 20f, getHeight() / 20f);
                pen.setStyle(Paint.Style.STROKE);
                pen.setStrokeWidth(1.5f);
                pen.setStrokeCap(Paint.Cap.ROUND);
                pen.setColor(ink);
                if (icon == 0) {
                    c.drawRoundRect(2, 2, 18, 18, 4, 4, pen);
                    c.drawLine(6, 10, 14, 10, pen);
                    c.drawLine(10, 6, 10, 14, pen);
                } else if (icon == 1) {
                    for (int i = 0; i < 4; i++) {
                        int x = 2 + (i % 2) * 9, y = 2 + (i / 2) * 9;
                        c.drawRoundRect(x, y, x + 7, y + 7, 2, 2, pen);
                    }
                } else {
                    c.drawRoundRect(1, 3, 19, 17, 3, 3, pen);
                    c.drawCircle(6, 8, 1.5f, pen);
                    c.drawLine(5, 16, 12, 9, pen);
                    c.drawLine(12, 9, 18, 15, pen);
                }
            }
        };
        LinearLayout.LayoutParams image = new LinearLayout.LayoutParams(h.dp(20), h.dp(20));
        image.setMarginStart(h.dp(8));
        row.addView(symbol, image);
        TextView text = h.title(label, 14);
        text.setTextSize(TypedValue.COMPLEX_UNIT_DIP, 14);
        text.setTextColor(ink);
        text.setSingleLine();
        text.setEllipsize(android.text.TextUtils.TruncateAt.END);
        text.setPadding(h.dp(8), h.dp(8), h.dp(8), h.dp(8));
        row.addView(text, new LinearLayout.LayoutParams(0, -2, 1));
        row.setOnClickListener(v -> {
            dismissOptions();
            action.run();
        });
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, -2);
        lp.setMargins(h.dp(8), h.dp(2), h.dp(8), h.dp(2));
        menu.addView(row, lp);
    }

    private void widgetSlots() {
        if (h.getPackageManager().isSafeMode()) {
            Toast.makeText(h, "Widgets are unavailable in safe mode", Toast.LENGTH_SHORT).show();
            return;
        }
        LinearLayout box = h.column();
        h.header(box, "Add Widget", null, null);
        if (!h.widgets)
            box.addView(h.title("Choosing a slot will show widgets on Home.", 14));
        for (int i = 0; i < 2; i++) {
            int slot = i;
            boolean removed = (h.prefs.getInt("widgetMask", 3) & (1 << i)) == 0;
            String label = (removed ? "Restore " : "") + h.slots.label(i);
            h.row(box, (i == 0 ? "Left" : "Right") + "   ·   " + label, () -> {
                if (!h.widgets && !removed) {
                    h.widgets = true;
                    h.prefs.edit().putBoolean("widgets", true).apply();
                    h.surface.layoutScene(true);
                }
                h.slots.change(slot);
            });
        }
        h.sheet(box, false, null);
    }
}
