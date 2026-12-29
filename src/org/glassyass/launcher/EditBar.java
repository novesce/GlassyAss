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
    private static native void barPlan(int[] out, float density, int width, int height,
        int left, int right, int fallbackWidth, int fallbackHeight, int smallestDp, int widthDp,
        boolean landscape, boolean hinge, boolean dark, boolean launcher);
    private static final int LEFT = 0, TOP = 1, RIGHT = 2, WIDTH = 3, HEIGHT = 4,
        PAD_X = 5, PAD_Y = 6, FILL = 7, RADIUS = 8, STROKE = 9, INK = 10,
        MENU_FILL = 11, MENU_WIDTH = 12, MENU_PAD = 13, MENU_RADIUS = 14, GAP = 15,
        MARGIN = 16, ICON = 17, ELEVATION = 18;
    private final int[] plan = new int[19];
    private PopupWindow options;
    private boolean finishing;

    static View build(Home h) {
        return new EditBar(h);
    }

    private EditBar(Home home) {
        super(home);
        h = home;
        Configuration config = getResources().getConfiguration();
        boolean dark = h.look.darkSurface(Look.MENU, h.night);
        boolean landscape = config.orientation == Configuration.ORIENTATION_LANDSCAPE;
        boolean hinge = !landscape && config.smallestScreenWidthDp >= 600
            && h.getPackageManager().hasSystemFeature("android.hardware.sensor.hinge_angle");
        android.util.DisplayMetrics fallback = getResources().getDisplayMetrics();
        Surface s = h.surface;
        barPlan(plan, h.density, s.getWidth(), s.getHeight(), s.left, s.right,
            fallback.widthPixels, fallback.heightPixels, config.smallestScreenWidthDp,
            config.screenWidthDp, landscape, hinge, dark, dark && h.glass.launcher());
        setPadding(plan[LEFT], plan[TOP], plan[RIGHT], 0);
        control("Edit", Gravity.START, this::showOptions);
        control("Done", Gravity.END, v -> {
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

    private void control(String title, int side, OnClickListener listener) {
        TextView button = h.title(h.tr(title), 14);
        button.setTypeface(h.art.bold);
        button.setGravity(Gravity.CENTER);
        button.setIncludeFontPadding(false);
        button.setSingleLine();
        button.setTextColor(plan[INK]);
        button.setMinWidth(plan[WIDTH]);
        button.setMinHeight(plan[HEIGHT]);
        button.setPadding(plan[PAD_X], plan[PAD_Y], plan[PAD_X], plan[PAD_Y]);
        GradientDrawable fill = GlassPane.frost(h, button, plan[FILL], plan[RADIUS]);
        fill.setStroke(plan[STROKE], 0x70ffffff);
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
        menu.setPadding(0, plan[MENU_PAD], 0, plan[MENU_PAD]);
        menu.setBackground(GlassPane.menu(h, menu, plan[MENU_FILL], plan[MENU_RADIUS]));
        menu.setClipToOutline(true);
        PopupWindow popup = new PopupWindow(menu, plan[MENU_WIDTH], LayoutParams.WRAP_CONTENT, true);
        options = popup;
        popup.setBackgroundDrawable(new ColorDrawable(Color.TRANSPARENT));
        popup.setElevation(h.glass.active() ? 0 : plan[ELEVATION]);
        popup.setOutsideTouchable(true);
        popup.setAnimationStyle(0);
        // An outside tap closes the menu without reaching an icon beneath it.
        popup.setOnDismissListener(() -> {
            if (options == popup)
                options = null;
        });
        Paint pen = new Paint(Paint.ANTI_ALIAS_FLAG);
        option(menu, pen, "Add Widget", EditMotion.WIDGET, this::widgetSlots);
        option(menu, pen, "Customize", EditMotion.GRID, () -> new Customize(h).show());
        option(menu, pen, "Mini Apps", EditMotion.GRID, () -> new SettingsHub(h).miniApps());
        option(menu, pen, "Edit Wallpaper", EditMotion.WALLPAPER, h::appearance);
        if (Mini.motion(h)) {
            popup.setExitTransition(new android.transition.Visibility() {
                @Override
                public Animator onDisappear(ViewGroup root, View view, TransitionValues start,
                    TransitionValues end) {
                    return ObjectAnimator.ofPropertyValuesHolder(view,
                        PropertyValuesHolder.ofFloat(View.SCALE_X, .8f),
                        PropertyValuesHolder.ofFloat(View.SCALE_Y, .8f),
                        PropertyValuesHolder.ofFloat(View.ALPHA, 0f)).setDuration(200);
                }
            }.setInterpolator(SpringMotion.TIMING));
            menu.setClipBounds(new Rect());
            menu.post(() -> {
                if (!popup.isShowing())
                    return;
                Rect clip = new Rect(0, 0, menu.getWidth(), 0);
                ValueAnimator reveal = ValueAnimator.ofInt(0, menu.getHeight());
                reveal.setDuration(200);
                reveal.setInterpolator(SpringMotion.TIMING);
                reveal.addUpdateListener(a -> {
                    clip.bottom = (int) a.getAnimatedValue();
                    menu.setClipBounds(clip);
                });
                reveal.start();
            });
        }
        popup.showAsDropDown(anchor, 0, plan[GAP], Gravity.START);
    }

    private void option(LinearLayout menu, Paint pen, String label, int icon, Runnable action) {
        LinearLayout row = new LinearLayout(h);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setBackground(new RippleDrawable(ColorStateList.valueOf(0x1a000000),
            h.rounded(Color.TRANSPARENT, 16), h.rounded(Color.WHITE, 16)));
        int ink = plan[INK];
        View symbol = new View(h) {
            @Override
            protected void onDraw(Canvas c) {
                c.scale(getWidth() / 20f, getHeight() / 20f);
                EditMotion.drawGlyph(c, pen, icon, ink);
            }
        };
        LinearLayout.LayoutParams image = new LinearLayout.LayoutParams(plan[ICON], plan[ICON]);
        image.setMarginStart(plan[GAP]);
        row.addView(symbol, image);
        row.setMinimumHeight(h.dp(44));
        TextView text = h.title(h.tr(label), 15);
        text.setTextSize(TypedValue.COMPLEX_UNIT_DIP, 15);
        text.setTextColor(ink);
        text.setSingleLine();
        text.setEllipsize(android.text.TextUtils.TruncateAt.END);
        text.setPadding(plan[GAP], plan[GAP], plan[GAP], plan[GAP]);
        row.addView(text, new LinearLayout.LayoutParams(0, -2, 1));
        row.setOnClickListener(v -> {
            dismissOptions();
            action.run();
        });
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, -2);
        lp.setMargins(plan[GAP], plan[MARGIN], plan[GAP], plan[MARGIN]);
        menu.addView(row, lp);
    }

    private void widgetSlots() {
        if (h.getPackageManager().isSafeMode()) {
            Toast.makeText(h, "Widgets are unavailable in safe mode", Toast.LENGTH_SHORT).show();
            return;
        }
        h.slots.addWidget();
    }
}
