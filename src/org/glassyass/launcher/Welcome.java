// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.Dialog;
import android.graphics.Color;
import android.graphics.drawable.ColorDrawable;
import android.graphics.drawable.GradientDrawable;
import android.os.Build;
import android.view.*;
import android.widget.*;

// The live launcher is the illustration. No screenshots, second inventory,
// mock apps or separately rendered copies of the user's wallpaper.
final class Welcome {
    private static final String[] TITLES = {
        "Welcome to GlassyAss", "App Library", "Find an app", "Control Center", "Your Home screen"
    };
    private static final String[] NOTES = {
        "Hold an empty spot to move apps or add widgets. Open Liquid Ass in Settings to tune the glass.",
        "Swipe left past your last Home page. Tap a group of small icons to see the rest of that category.",
        "Swipe down in the middle of Home or tap Search. Type the first letters of an app’s name to open it.",
        "Set up the edge swipe for brightness, volume and music.",
        "Choose GlassyAss as your Home app to see this layout whenever you go Home."
    };
    private final Home h;
    private final Dialog dialog;
    private final FrameLayout root;
    private final TextView title, note, action, next, skip;
    private final ScrollView scroll;
    private final View[] progress = new View[TITLES.length];
    private final boolean isHome;
    private View controls;
    private int page;

    static void show(Home h) {
        h.close();
        new Welcome(h);
    }

    private TextView label(String value, int size) {
        TextView t = h.title(value, size);
        t.setTextColor(Color.WHITE);
        t.setGravity(Gravity.CENTER);
        return t;
    }

    private TextView button(String value) {
        TextView v = label(value, 16);
        v.setMinHeight(h.dp(48));
        v.setPadding(h.dp(16), 0, h.dp(16), 0);
        v.setTypeface(h.art.bold);
        v.setBackground(h.rounded(0xe623242b, 26));
        v.setAccessibilityDelegate(new View.AccessibilityDelegate() {
            @Override public void onInitializeAccessibilityNodeInfo(View view,
                    android.view.accessibility.AccessibilityNodeInfo info) {
                super.onInitializeAccessibilityNodeInfo(view, info);
                info.setClassName(Button.class.getName());
            }
        });
        return v;
    }

    private Welcome(Home home) {
        h = home;
        isHome = new SettingsHub(h).isDefaultHome();
        dialog = new Dialog(h.owner(), android.R.style.Theme_Material_NoActionBar) {
            @Override public void onBackPressed() {
                if (page > 0) select(page - 1);
                else cancel();
            }
        };
        h.popup = dialog;
        Window window = dialog.getWindow();
        window.setWindowAnimations(0);
        window.clearFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND);
        window.setBackgroundDrawable(new ColorDrawable(Color.TRANSPARENT));
        window.setStatusBarColor(Color.TRANSPARENT);
        window.setNavigationBarColor(Color.TRANSPARENT);
        if (Build.VERSION.SDK_INT >= 30) window.setDecorFitsSystemWindows(false);
        root = new FrameLayout(h) {
            private float x, y;
            private boolean dragging;
            @Override public boolean onInterceptTouchEvent(MotionEvent event) {
                switch (event.getActionMasked()) {
                    case MotionEvent.ACTION_DOWN:
                        x = event.getX();
                        y = event.getY();
                        dragging = false;
                        break;
                    case MotionEvent.ACTION_MOVE:
                        float dx = Math.abs(event.getX() - x);
                        dragging = dx > h.dp(12) && dx > Math.abs(event.getY() - y);
                        break;
                    case MotionEvent.ACTION_POINTER_DOWN:
                        dragging = false;
                        break;
                }
                return dragging;
            }
            @Override public boolean onTouchEvent(MotionEvent event) {
                if (event.getActionMasked() == MotionEvent.ACTION_UP && dragging) {
                    float dx = event.getX() - x;
                    if (Math.abs(dx) >= h.dp(42)) select(page + (dx < 0 ? 1 : -1));
                }
                return true;
            }
        };
        View shade = new View(h);
        GradientDrawable scrim = new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
            new int[] {0x40000000, 0x18000000, 0x2603050a, 0x6003050a,
                0xe0060710, 0xfa060710, 0xff060710});
        shade.setBackground(scrim);
        root.addView(shade, -1, -1);
        LinearLayout layout = h.column();
        if (Build.VERSION.SDK_INT >= 30) layout.setOnApplyWindowInsetsListener((v, in) -> {
            android.graphics.Insets bars = in.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
            v.setPadding(bars.left, bars.top, bars.right, bars.bottom);
            return in;
        });
        root.addView(layout, -1, -1);
        skip = button("Skip");
        skip.setOnClickListener(v -> dialog.dismiss());
        LinearLayout.LayoutParams top = new LinearLayout.LayoutParams(-2, -2);
        top.gravity = Gravity.END;
        top.setMargins(h.dp(12), h.dp(10), h.dp(12), 0);
        layout.addView(skip, top);
        scroll = new ScrollView(h);
        scroll.setFillViewport(true);
        scroll.setVerticalScrollBarEnabled(false);
        layout.addView(scroll, new LinearLayout.LayoutParams(-1, 0, 1));
        LinearLayout box = h.column();
        box.setGravity(Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL);
        box.setPadding(h.dp(24), h.dp(10), h.dp(24), h.dp(24));
        scroll.addView(box, -1, -2);
        title = label("", 30);
        title.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);
        if (Build.VERSION.SDK_INT >= 28) title.setAccessibilityHeading(true);
        box.addView(title);
        note = label("", 16);
        note.setMaxWidth(h.dp(420));
        note.setLineSpacing(h.dp(2), 1);
        note.setPadding(0, h.dp(8), 0, h.dp(18));
        box.addView(note);
        LinearLayout rail = new LinearLayout(h);
        for (int i = 0; i < progress.length; i++) {
            progress[i] = new View(h);
            LinearLayout.LayoutParams slot = new LinearLayout.LayoutParams(h.dp(23), h.dp(4));
            slot.setMarginStart(h.dp(4));
            rail.addView(progress[i], slot);
        }
        box.addView(rail, -2, h.dp(24));
        action = button("");
        action.setOnClickListener(v -> {
            int index = page;
            dialog.dismiss();
            if (index == 3) ControlSettings.setup(h);
            else h.chooseDefault();
        });
        box.addView(action);
        next = button("Continue");
        next.setTextColor(0xff101116);
        next.setBackground(h.rounded(Color.WHITE, 28));
        next.setOnClickListener(v -> {
            if (page == TITLES.length - 1) dialog.dismiss();
            else select(page + 1);
        });
        LinearLayout.LayoutParams bottom = new LinearLayout.LayoutParams(h.dp(248), -2);
        bottom.topMargin = h.dp(10);
        box.addView(next, bottom);
        dialog.setOnDismissListener(d -> {
            if (h.popup == dialog) {
                h.popup = null;
                if (!h.isDestroyed() && h.ptr != 0) h.panels.reset();
            }
        });
        dialog.setContentView(root);
        dialog.show();
        window.setLayout(-1, -1);
        h.prefs.edit().putBoolean("guide_seen", true).apply();
        select(0);
    }

    private void select(int index) {
        if (index < 0 || index >= TITLES.length) return;
        page = index;
        boolean last = page == TITLES.length - 1;
        h.panels.preview(index == 1 ? PanelHost.LIBRARY : index == 2 ? PanelHost.SEARCH : 0);
        if (page == 3 && controls == null) {
            controls = new ControlPanel(h).preview();
            root.addView(controls, 0, new FrameLayout.LayoutParams(-1, -1));
        }
        if (controls != null) controls.setVisibility(page == 3 ? View.VISIBLE : View.GONE);
        title.setText(TITLES[page]);
        title.setContentDescription(TITLES[page] + ", " + (page + 1) + " of " + TITLES.length);
        if (page == 3 && ControlPosition.enabled(h)) note.setText(ControlPosition.hint(h));
        else note.setText(last && isHome ? "GlassyAss is your Home app. Find this guide again in Settings Launcher." : NOTES[page]);
        action.setVisibility(page == 3 || (last && !isHome) ? View.VISIBLE : View.GONE);
        action.setText(page == 3 ? "Set up Control Center" : "Set as default");
        next.setText(last ? "Done" : "Continue");
        skip.setVisibility(last ? View.INVISIBLE : View.VISIBLE);
        for (int i = 0; i < progress.length; ++i)
            progress[i].setBackground(h.rounded(i == page ? Color.WHITE : 0x60ffffff, 2));
        scroll.post(() -> scroll.scrollTo(0, 0));
        if (!h.reduced) {
            title.setAlpha(.25f);
            title.animate().alpha(1).setDuration(180).start();
        }
    }
}
