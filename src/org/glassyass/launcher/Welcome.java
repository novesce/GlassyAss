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
    // One plan for this dialog. The role is a snapshot, while the control
    // position and its hint must still be read when entering that page.
    private static final int PREVIOUS = 0, NEXT = 1, PANEL = 2, FLAGS = 3, NUMBER = 4, RAIL = 5;
    private static final int CONTROLS = 1, HOME_NOTE = 2, ACTION = 4;
    private static final int WORDS = RAIL + TITLES.length;
    private final int[] guide = new int[WORDS * TITLES.length];
    private static native void planGuide(int[] out, boolean isHome, int library, int search);
    private int state(int field) { return guide[page * WORDS + field]; }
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
        planGuide(guide, new SettingsHub(h).isDefaultHome(), PanelHost.LIBRARY, PanelHost.SEARCH);
        dialog = new Dialog(h.owner(), android.R.style.Theme_Material_NoActionBar) {
            @Override public void onBackPressed() {
                int previous = state(PREVIOUS);
                if (previous >= 0) select(previous);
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
                    if (Math.abs(dx) >= h.dp(42)) select(state(dx < 0 ? NEXT : PREVIOUS));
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
            boolean setup = (state(FLAGS) & CONTROLS) != 0;
            dialog.dismiss();
            if (setup) ControlSettings.setup(h);
            else h.chooseDefault();
        });
        box.addView(action);
        next = button("Continue");
        next.setTextColor(0xff101116);
        next.setBackground(h.rounded(Color.WHITE, 28));
        next.setOnClickListener(v -> {
            int target = state(NEXT);
            if (target < 0) dialog.dismiss();
            else select(target);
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
        int flags = state(FLAGS);
        boolean last = state(NEXT) < 0, setup = (flags & CONTROLS) != 0;
        h.panels.preview(state(PANEL));
        if (setup && controls == null) {
            controls = new ControlPanel(h).preview();
            root.addView(controls, 0, new FrameLayout.LayoutParams(-1, -1));
        }
        if (controls != null) controls.setVisibility(setup ? View.VISIBLE : View.GONE);
        title.setText(TITLES[page]);
        title.setContentDescription(TITLES[page] + ", " + state(NUMBER) + " of " + TITLES.length);
        if (setup && ControlPosition.enabled(h)) note.setText(ControlPosition.hint(h));
        else note.setText((flags & HOME_NOTE) != 0
            ? "GlassyAss is your Home app. Find this guide again in Settings Launcher." : NOTES[page]);
        action.setVisibility((flags & ACTION) != 0 ? View.VISIBLE : View.GONE);
        action.setText(setup ? "Set up Control Center" : "Set as default");
        next.setText(last ? "Done" : "Continue");
        skip.setVisibility(last ? View.INVISIBLE : View.VISIBLE);
        for (int i = 0; i < progress.length; ++i)
            progress[i].setBackground(h.rounded(state(RAIL + i), 2));
        scroll.post(() -> scroll.scrollTo(0, 0));
        if (!h.reduced) {
            title.setAlpha(.25f);
            title.animate().alpha(1).setDuration(180).start();
        }
    }
}
