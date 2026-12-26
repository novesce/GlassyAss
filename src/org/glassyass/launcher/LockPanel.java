// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.*;
import android.content.Intent;
import android.content.res.ColorStateList;
import android.graphics.*;
import android.graphics.drawable.*;
import android.os.Build;
import android.os.Bundle;
import android.text.*;
import android.view.*;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputMethodManager;
import android.widget.*;
import java.text.Collator;
import java.util.*;
import static org.glassyass.launcher.LockIndicator.BLUE;

// A single secure launcher window. No app list is populated on the setup-only path.
final class LockPanel extends Dialog implements Application.ActivityLifecycleCallbacks {
    private enum Page { SETUP, PICK, HOME, SELECT, SEARCH, SETTINGS }
    private static native int[] layoutPlan(float density, boolean dark, int card, int ink, int line,
                                           float[][] corners);
    private static native byte[] markPlan(float[] palette, byte[][] bindings);
    private static native void rowPlan(byte[] plan, int count, int split, boolean picker,
                                       int[] layout, int protectedCount, boolean locked, int line);
    private static native void selectionPlan(int[] plan, int count, boolean locked, boolean picker, boolean all);
    private static native void overlayPlan(int[] plan, float density, boolean rtl, int width, int height);
    // lock_plan.h. Integer dp values, theme pairs and current list summary.
    private static final int DP_COUNT=119, SEGMENTS=DP_COUNT, PILL=120, STROKE=121, GLASS=122, EDGE=123,
            CONFIRM_FILL=124, CONFIRM_EDGE=125, PILL_TINT=126, BUTTON=127, LABEL_END=129,
            ROW_FILL=131, DIM=133, PROMPT_GAP=135, PROMPT_RADIUS=137, TAB_INK=139,
            TAB_FILL=141, SUMMARY=143, STATUS=144, FILTER_ON=145, FILTER_OFF=146,
            ON_FILL=147, OFF_FILL=148, EMPTY=149, CHANGE_ON=150, CHANGE_OFF=151;
    private static final int MENU_SCALE=152, TAB_SCALE=153, SEARCH_SCALE=154, CLEAR_SCALE=155,
            LOCK_SCALE=156, PICK_SCALE=157;
    private static final int HEADER=0, TITLE=1, GAP=2, PROFILE=3, DIVIDER=4, BOLD=5;
    private static final byte[][] BINDINGS = new byte[6][32];
    // Selection presentation shares the overlay scratch space until prompt measurement.
    private static final int VERB=0, COUNT=1, ENABLED=2, ALPHA=3, SKIP=4, QUOTED=5,
            KEEP=7, FEEDBACK_ONE=8, FORMAT=9;
    private static final int APP=0, APPS=1, ONE=2, TWO=3, THREE=4;
    private static final String[] HEADERS = {"Other Apps", "Recommended"};
    private final int[] layout;
    // Five inset-relative anchor inputs followed by measure and placement outputs.
    private static final int MAX_WIDTH=5, MAX_HEIGHT=6, MIN_WIDTH=7, CONFIRM_WIDTH=8,
            MENU_STROKE=9, CONFIRM_STROKE=10, MARGIN_X=11, MARGIN_Y=12, PIVOT_X=13, PIVOT_Y=14;
    private final int[] overlay = new int[15];
    private final byte[] sections;
    private final float[][] corners = new float[4][8];
    private final Guard guard;
    private final Home h;
    private final Activity host;
    private final boolean dark;
    private final int bg, card, ink, secondary, line;
    private static final int MUTED = 0xff8b8b8b;
    private final ArrayList<Home.Item> apps = new ArrayList<>(), shown = new ArrayList<>();
    private final HashSet<String> selected = new HashSet<>();
    private final ControlCatalog labels;
    private final FrameLayout root;
    private final LinearLayout body;
    private Page page;
    private boolean locked = true;
    private String category;
    private int split;
    private ListView list;
    private TextView action, count;
    private TextView feedback;
    private Rows rows;
    private static final String SCOPE = "Device unlock applies to launches from GlassyAss only. "
                                        + "Notifications, Recents and other launchers are unaffected.";

    LockPanel(Guard g, boolean verified) {
        super(g.h.owner(), android.R.style.Theme_Material_NoActionBar);
        guard = g;
        h = g.h;
        host = h.owner();
        int[] theme = new int[18];
        dark = SettingsHub.readMode(h,theme);
        ink = theme[0];
        bg = theme[1];
        card = theme[2];
        secondary = theme[12];
        line = theme[4];
        root = new FrameLayout(h);
        body = h.column();
        root.addView(body, -1, -1);
        page = Page.SETUP;
        if (verified) {
            HashSet<String> seen = new HashSet<>();
            for (Home.Item item : h.apps) {
                if (item.component == null || !h.visible(item) || pkg(item).equals(h.getPackageName()) ||
                    !seen.add(pkg(item)))
                    continue;
                apps.add(item);
            }
            page = !h.prefs.contains("guard") && !apps.isEmpty() ? Page.PICK : Page.HOME;
        }
        labels = verified ? new ControlCatalog(apps.size(), i -> fold(apps.get(i).name)) : null;
        sections = new byte[apps.size()];
        layout = layoutPlan(h.density, dark, card, ink, line, corners);
    }

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        Window w = getWindow();
        w.addFlags(WindowManager.LayoutParams.FLAG_SECURE);
        w.setBackgroundDrawable(new ColorDrawable(bg));
        w.setStatusBarColor(bg);
        w.setNavigationBarColor(bg);
        w.setWindowAnimations(0);
        w.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);
        w.getDecorView().setSystemUiVisibility(
            dark ? 0 : View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR | View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR);
        if (Build.VERSION.SDK_INT >= 30) {
            w.setDecorFitsSystemWindows(false);
            root.setOnApplyWindowInsetsListener((v, i) -> {
                Insets in = i.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout() |
                                        WindowInsets.Type.ime());
                v.setPadding(in.left, in.top, in.right, in.bottom);
                return i;
            });
        }
        setContentView(root);
        w.setLayout(-1, -1);
        display(page);
    }

    @Override
    protected void onStart() {
        super.onStart();
        h.popup = this;
        h.getApplication().registerActivityLifecycleCallbacks(this);
    }
    @Override
    protected void onStop() {
        h.getApplication().unregisterActivityLifecycleCallbacks(this);
        if (h.popup == this)
            h.popup = null;
        clearFeedback();
        super.onStop();
    }
    public void onActivityPaused(Activity a) {
        if (a == host)
            dismiss();
    }
    public void onActivityStopped(Activity a) {
        if (a == host)
            dismiss();
    }
    public void onActivityDestroyed(Activity a) {
        if (a == host)
            dismiss();
    }
    public void onActivityCreated(Activity a, Bundle b) {}
    public void onActivityStarted(Activity a) {}
    public void onActivityResumed(Activity a) {}
    public void onActivitySaveInstanceState(Activity a, Bundle b) {}

    @Override
    public void onBackPressed() {
        if (root.getChildCount() > 1)
            closePrompt();
        else if (page == Page.HOME || page == Page.SETUP)
            dismiss();
        else
            display(Page.HOME);
    }

    private static String pkg(Home.Item app) {
        return app.component.getPackageName();
    }
    private static final java.util.regex.Pattern MARKS_TO_FOLD = java.util.regex.Pattern.compile("\\p{Mn}+");
    private static String fold(String s) {
        return MARKS_TO_FOLD.matcher(java.text.Normalizer.normalize(s, java.text.Normalizer.Form.NFD))
            .replaceAll("")
            .toLowerCase(Locale.ROOT)
            .replace('đ', 'd');
    }
    private int dp(int value) {
        return layout[value];
    }
    private LinearLayout horizontal() {
        LinearLayout box = new LinearLayout(h);
        box.setGravity(Gravity.CENTER_VERTICAL);
        return box;
    }
    private LinearLayout.LayoutParams wide() {
        return new LinearLayout.LayoutParams(0, -2, 1);
    }
    private TextView text(String s, int size, int color, boolean bold) {
        TextView v = h.title(s, size);
        v.setTypeface(bold ? h.art.bold : h.art.font);
        v.setTextColor(color);
        v.setIncludeFontPadding(false);
        v.setLetterSpacing(0);
        v.setLineSpacing(0, 1.1f);
        return v;
    }
    private void gap(LinearLayout parent, int height) {
        parent.addView(new Space(h), 1, dp(height));
    }
    private void center(LinearLayout parent, String message, int size, int color, int top) {
        TextView v = text(message, size, color, BINDINGS[BOLD][size] != 0);
        v.setGravity(Gravity.CENTER);
        v.setPadding(dp(12), dp(top), dp(12), 0);
        parent.addView(v, -1, -2);
    }
    private void tap(View v, Drawable background, Runnable run) {
        v.setBackground(new RippleDrawable(ColorStateList.valueOf(0x26787880), background,
                                           background == null ? h.rounded(Color.WHITE, 18) : null));
        v.setOnClickListener(x -> run.run());
        v.setFocusable(true);
    }
    private TextView button(String s, boolean primary, Runnable run) {
        TextView v = text(s, 14, primary ? Color.WHITE : secondary, false);
        v.setMinHeight(dp(44));
        v.setGravity(Gravity.CENTER);
        tap(v, h.rounded(layout[primary ? BUTTON + 1 : BUTTON], 24), run);
        return v;
    }
    private void glass(View v) {
        GradientDrawable shape = h.rounded(layout[GLASS], 48);
        shape.setStroke(layout[STROKE], layout[EDGE]);
        v.setBackground(shape);
        v.setElevation(dp(3));
    }
    private View tool(String name, int size, View.OnClickListener listener) {
        View v = mark(name, ink, 0);
        v.setContentDescription(name);
        v.setMinimumWidth(dp(size));
        v.setMinimumHeight(dp(size));
        glass(v);
        tap(v, v.getBackground(), () -> listener.onClick(v));
        return v;
    }

    private void display(Page next) {
        display(next, false);
    }

    private void display(Page next, boolean preserveScroll) {
        clearFeedback();
        int first = 0, offset = 0;
        if (preserveScroll && list != null && list.getChildCount() > 0) {
            first = list.getFirstVisiblePosition();
            offset = list.getChildAt(0).getTop() - list.getPaddingTop();
        }
        if (page == Page.SEARCH)
            h.getSystemService(InputMethodManager.class).hideSoftInputFromWindow(root.getWindowToken(), 0);
        if (list != null) {
            list.setAdapter(null);
            list = null;
        }
        rows = new Rows();
        page = next;
        body.removeAllViews();
        selected.clear();
        shown.clear();
        split = 0;
        count = action = null;
        if (page == Page.SETUP || page == Page.SETTINGS) {
            settings();
            return;
        }
        LinearLayout head = h.column();
        if (page == Page.SEARCH) {
            search();
            shown.addAll(apps);
        } else if (page == Page.PICK) {
            picker(head);
        } else {
            title("App Lock");
            int n = 0;
            for (Home.Item app : apps) {
                boolean required = guard.requires(app);
                if (required) n++;
                if (required == locked && (category == null || category.equals(h.catalog.category(app))))
                    shown.add(app);
            }
            rowPlan(sections, shown.size(), split, false, layout, n, locked, line);
            summary(head, n);
            if (page == Page.SELECT) {
                count = text("", 14, MUTED, false);
                count.setPadding(dp(12), 0, 0, dp(8));
                head.addView(count);
            } else {
                filters(head);
                if (shown.isEmpty())
                    empty(head);
            }
        }
        if (page == Page.SEARCH || page == Page.PICK)
            rowPlan(sections, shown.size(), split, page == Page.PICK, null, 0, false, 0);
        list = new ListView(h);
        list.setDivider(null);
        list.setSelector(new ColorDrawable(0));
        list.setVerticalScrollBarEnabled(false);
        list.setClipToPadding(false);
        list.setPadding(dp(16), dp(page == Page.PICK ? 32 : 24), dp(16), dp(24));
        list.setDescendantFocusability(ViewGroup.FOCUS_AFTER_DESCENDANTS);
        list.setItemsCanFocus(true);
        if (head.getChildCount() > 0)
            list.addHeaderView(head, null, false);
        list.setAdapter(rows);
        if (preserveScroll && !shown.isEmpty())
            list.setSelectionFromTop(Math.min(first, list.getCount() - 1), offset);
        if (page == Page.HOME)
            navigation(list);
        else
            body.addView(list, new LinearLayout.LayoutParams(-1, 0, 1));
        if (page == Page.SELECT || page == Page.PICK)
            actions();
    }

    private void title(String label) {
        TextView v = text(label, 28, ink, true);
        v.setGravity(Gravity.BOTTOM | Gravity.START);
        v.setPadding(dp(16), 0, dp(16), 0);
        body.addView(v, -1, dp(78));
    }
    private void summary(LinearLayout head, int n) {
        LinearLayout bar = horizontal();
        bar.setBackground(h.rounded(card, 24));
        bar.setPadding(dp(12), dp(12), dp(16), dp(12));
        bar.addView(mark("Lock", BLUE, LOCK_SCALE), dp(52), dp(52));
        LinearLayout info = h.column();
        info.setPadding(dp(12), 0, dp(8), 0);
        info.addView(text(layout[SUMMARY] != 0 ? "App Lock" : "Protection is on", 14, ink, true));
        gap(info, 2);
        TextView status = text(layout[STATUS] == 0 ? "No apps locked yet"
                               : n + (layout[STATUS] == 1 ? " app locked" : " apps locked"), 12, MUTED, false);
        info.addView(status);
        bar.addView(info, wide());
        TextView scope = text("GlassyAss only", 12, BLUE, false);
        scope.setPadding(dp(8), dp(6), dp(8), dp(6));
        scope.setBackground(h.rounded(0x14007aff, 18));
        bar.addView(scope);
        if (page == Page.HOME)
            tap(bar, bar.getBackground(), () -> display(Page.SETTINGS));
        head.addView(bar);
        gap(head, 24);
    }
    private void filter(LinearLayout segments, boolean on, int state, int fill, int change) {
        TextView v = text(on ? "Locked" : "Not locked", 14, ink, false);
        v.setGravity(Gravity.CENTER);
        v.setMinHeight(dp(38));
        v.setSelected(layout[state] != 0);
        tap(v, h.rounded(layout[fill], 24), () -> {
            if (layout[change] != 0) {
                locked = on;
                display(Page.HOME, true);
            }
        });
        segments.addView(v, wide());
    }
    private void filters(LinearLayout head) {
        LinearLayout bar = horizontal(), segments = horizontal();
        glass(segments);
        segments.setPadding(dp(4), dp(4), dp(4), dp(4));
        filter(segments, true, FILTER_ON, ON_FILL, CHANGE_ON);
        filter(segments, false, FILTER_OFF, OFF_FILL, CHANGE_OFF);
        FrameLayout slot = new FrameLayout(h);
        slot.addView(segments, layout[SEGMENTS], -2);
        slot.addOnLayoutChangeListener((v, l, t, r, b, ol, ot, or, ob) -> {
            int width = Math.min(layout[SEGMENTS], r - l);
            if (segments.getLayoutParams().width != width)
                segments.setLayoutParams(new FrameLayout.LayoutParams(width, -2));
        });
        bar.addView(slot, wide());
        bar.addView(tool("Search", 44, v -> display(Page.SEARCH)));
        bar.addView(new Space(h), dp(8), 1);
        View more = tool("More", 44, this::menu);
        more.setEnabled(!shown.isEmpty());
        more.setAlpha(more.isEnabled() ? 1 : .4f);
        bar.addView(more);
        head.addView(bar);
        gap(head, 16);
        if (category != null) {
            head.addView(button(category + "   ×", false, () -> {
                category = null;
                display(Page.HOME);
            }));
            gap(head, 12);
        }
    }
    private void empty(LinearLayout head) {
        if (layout[EMPTY] != 0 || category != null) {
            center(head, "No apps in this list", 16, ink, 32);
            return;
        }
        LinearLayout box = h.column();
        box.setGravity(Gravity.CENTER_HORIZONTAL);
        box.setBackground(h.rounded(card, 24));
        box.setPadding(dp(16), dp(24), dp(16), dp(24));
        box.addView(mark("Lock", BLUE, LOCK_SCALE), dp(52), dp(52));
        center(box, "Lock your first app", 16, ink, 16);
        center(box, SCOPE, 12, MUTED, 4);
        gap(box, 16);
        box.addView(button("Choose Apps", true, () -> {
            locked = false;
            display(Page.HOME);
        }), -1, -2);
        head.addView(box);
    }
    private void picker(LinearLayout head) {
        head.setGravity(Gravity.CENTER_HORIZONTAL);
        head.addView(mark("Lock", BLUE, PICK_SCALE), dp(72), dp(72));
        center(head, "Choose Apps to Lock", 20, ink, 32);
        center(head, SCOPE, 14, MUTED, 8);
        gap(head, 32);
        // Priority among available launchable packages only. No usage or package query.
        String[] priority = {"com.facebook.katana",
                             "com.facebook.orca",
                             "com.instagram.android",
                             "org.telegram.messenger",
                             "com.whatsapp",
                             "com.zing.zalo",
                             "com.zhiliaoapp.musically",
                             "com.ss.android.ugc.trill",
                             "com.google.android.apps.photos",
                             "com.google.android.apps.messaging",
                             "com.snapchat.android",
                             "com.viber.voip",
                             "jp.naver.line.android",
                             "com.twitter.android",
                             "com.discord",
                             "com.google.android.gm"};
        for (String id : priority) {
            for (Home.Item item : apps)
                if (id.equals(pkg(item)) && !guard.requires(item)) {
                    shown.add(item);
                    if (shown.size() <= 3)
                        selected.add(id);
                }
            if (shown.size() == 4)
                break;
        }
        split = shown.size();
        for (Home.Item item : apps)
            if (!guard.requires(item) && !shown.contains(item))
                shown.add(item);
    }
    private void actions() {
        LinearLayout footer = h.column();
        footer.setPadding(dp(16), dp(8), dp(16), dp(page == Page.SELECT ? 24 : 16));
        action = button("", true, () -> {
            ArrayList<Home.Item> targets = new ArrayList<>();
            for (Home.Item app : shown)
                if (selected.contains(pkg(app)))
                    targets.add(app);
            confirm(targets, page == Page.PICK || !locked, false);
        });
        footer.addView(action);
        gap(footer, 8);
        footer.addView(button(page == Page.PICK ? "Not Now" : "Cancel", false, () -> display(Page.HOME)));
        body.addView(footer);
        updateAction();
    }
    private void updateAction() {
        int n = selected.size();
        if (count != null)
            count.setText("Selected (" + n + ")");
        selectionPlan(overlay, n, locked, page == Page.PICK, false);
        String verb = overlay[VERB] != 0 ? "Lock" : "Unlock";
        action.setText(verb + (overlay[COUNT] == 0 ? " Apps" : " " + n + (overlay[COUNT] == 1 ? " App" : " Apps")));
        action.setEnabled(overlay[ENABLED] != 0);
        action.setAlpha(Float.intBitsToFloat(overlay[ALPHA]));
    }

    private void search() {
        LinearLayout bar = horizontal(), field = horizontal();
        bar.setPadding(dp(16), 0, dp(16), 0);
        glass(field);
        field.setPadding(dp(12), 0, dp(8), 0);
        field.addView(mark("Search", ink, SEARCH_SCALE), dp(24), dp(24));
        EditText input = new EditText(h);
        input.setBackground(null);
        input.setTypeface(h.art.font);
        input.setTextSize(14);
        input.setSingleLine();
        input.setTextColor(ink);
        input.setHintTextColor(MUTED);
        input.setHint("Search apps");
        input.setPadding(dp(8), 0, 0, 0);
        input.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        input.setImeOptions(EditorInfo.IME_ACTION_SEARCH | EditorInfo.IME_FLAG_NO_PERSONALIZED_LEARNING);
        input.setImportantForAutofill(View.IMPORTANT_FOR_AUTOFILL_NO);
        input.setSaveEnabled(false);
        field.addView(input, new LinearLayout.LayoutParams(0, dp(44), 1));
        View clear = mark("Close", MUTED, CLEAR_SCALE);
        clear.setContentDescription("Clear text");
        clear.setVisibility(View.GONE);
        tap(clear, null, () -> input.setText(""));
        field.addView(clear, dp(32), dp(40));
        bar.addView(field, wide());
        bar.addView(new Space(h), dp(8), 1);
        bar.addView(tool("Close", 40, v -> onBackPressed()));
        body.addView(bar);
        LinearLayout none = h.column();
        center(none, "No apps found", 16, ink, 92);
        center(none, "Check the spelling or try another name.", 12, MUTED, 4);
        none.setVisibility(View.GONE);
        body.addView(none);
        input.addTextChangedListener(new TextWatcher() {
            public void beforeTextChanged(CharSequence s, int start, int count, int after) {}
            public void onTextChanged(CharSequence s, int start, int before, int count) {}
            public void afterTextChanged(Editable s) {
                if (page != Page.SEARCH)
                    return;
                clear.setVisibility(s.length() == 0 ? View.GONE : View.VISIBLE);
                String query = fold(s.toString().trim());
                shown.clear();
                labels.filter(query);
                for (int i = 0; i < labels.size(); ++i)
                    shown.add(apps.get(labels.get(i)));
                none.setVisibility(shown.isEmpty() ? View.VISIBLE : View.GONE);
                rowPlan(sections, shown.size(), 0, false, null, 0, false, 0);
                rows.notifyDataSetChanged();
                list.setSelection(0);
            }
        });
        input.requestFocus();
        input.post(() -> {
            if (input.isAttachedToWindow())
                h.getSystemService(InputMethodManager.class)
                    .showSoftInput(input, InputMethodManager.SHOW_IMPLICIT);
        });
    }

    private final class Rows extends BaseAdapter {
        public int getCount() {
            return shown.size();
        }
        public Home.Item getItem(int i) {
            return shown.get(i);
        }
        public long getItemId(int i) {
            return i;
        }
        public View getView(int i, View recycled, ViewGroup parent) {
            Row view = recycled == null ? new Row() : (Row)recycled;
            view.bind(getItem(i), i);
            return view;
        }
    }

    private final class Row extends LinearLayout {
        final TextView header = text("", 14, MUTED, false);
        final TextView label = text("", 14, ink, false);
        final Home.Tile icon = h.new Tile();
        final LockIndicator toggle = new LockIndicator(h, dark);
        final LinearLayout bar = horizontal();
        final View rule = new View(h);
        final GradientDrawable shape = h.rounded(card, 0);
        final View target;
        boolean checked;

        Row() {
            super(LockPanel.this.h);
            setOrientation(VERTICAL);
            addView(header);
            addView(bar, -1, dp(50));
            bar.setPadding(dp(12), 0, dp(12), 0);
            bar.setClipToOutline(true);
            boolean select = page == Page.SELECT;
            if (select)
                bar.addView(toggle, dp(24), dp(24));
            LinearLayout.LayoutParams image = new LinearLayout.LayoutParams(dp(28), dp(28));
            if (select)
                image.setMarginStart(dp(12));
            bar.addView(icon, image);
            FrameLayout detail = new FrameLayout(h);
            label.setSingleLine();
            label.setEllipsize(TextUtils.TruncateAt.END);
            label.setPaddingRelative(0, 0, layout[select ? LABEL_END + 1 : LABEL_END], 0);
            label.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
            detail.addView(label, -1, -1);
            if (select) {
                target = bar;
            } else {
                // Only Select mode uses a row-wide target. Give the trailing switch
                // the row height for touch without stretching its 60 × 26 dp drawing.
                detail.addView(toggle, new FrameLayout.LayoutParams(dp(60), -1, Gravity.END));
                target = toggle;
                target.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_YES);
                bar.setBackground(shape);
            }
            target.setAccessibilityDelegate(new View.AccessibilityDelegate() {
                @Override
                public void onInitializeAccessibilityNodeInfo(View host,
                    android.view.accessibility.AccessibilityNodeInfo info) {
                    super.onInitializeAccessibilityNodeInfo(host, info);
                    info.setClassName(select ? CheckBox.class.getName() : Switch.class.getName());
                    info.setCheckable(true);
                    info.setChecked(checked);
                }
            });
            rule.setBackgroundColor(line);
            detail.addView(rule, new FrameLayout.LayoutParams(-1, dp(1), Gravity.BOTTOM));
            LinearLayout.LayoutParams rest = new LinearLayout.LayoutParams(0, -1, 1);
            rest.setMarginStart(dp(16));
            bar.addView(detail, rest);
        }
        void bind(Home.Item app, int index) {
            int key = sections[index];
            header.setVisibility(BINDINGS[HEADER][key]);
            header.setText(HEADERS[BINDINGS[TITLE][key]]);
            header.setPadding(dp(12), dp(BINDINGS[GAP][key]), 0, dp(8));
            shape.setCornerRadii(corners[BINDINGS[PROFILE][key]]);
            rule.setVisibility(BINDINGS[DIVIDER][key]);
            icon.item = app;
            icon.invalidate();
            label.setText(app.name);
            boolean draft = page == Page.PICK || page == Page.SELECT;
            boolean on = draft ? selected.contains(pkg(app)) : guard.requires(app);
            indicate(app, on, false);
            tap(target, target == bar ? shape : null, () -> {
                if (draft) {
                    if (!selected.remove(pkg(app)))
                        selected.add(pkg(app));
                    indicate(app, selected.contains(pkg(app)), true);
                    updateAction();
                } else {
                    confirm(Collections.singletonList(app), !guard.requires(app), false);
                }
            });
        }
        void indicate(Home.Item app, boolean on, boolean animate) {
            checked = on;
            if (page == Page.SELECT)
                shape.setColor(layout[on ? ROW_FILL + 1 : ROW_FILL]);
            toggle.bind(page == Page.SELECT, on, animate);
            target.setContentDescription(app.name);
            if (animate)
                target.sendAccessibilityEvent(android.view.accessibility.AccessibilityEvent.TYPE_WINDOW_CONTENT_CHANGED);
        }
    }

    private void measureOverlay(Rect anchor) {
        overlay[0] = root.getWidth() - root.getPaddingLeft() - root.getPaddingRight();
        overlay[1] = root.getHeight() - root.getPaddingTop() - root.getPaddingBottom();
        overlay[2] = anchor == null ? 0 : anchor.left;
        overlay[3] = anchor == null ? 0 : anchor.right;
        overlay[4] = anchor == null ? 0 : anchor.top;
        overlayPlan(overlay, h.density, false, 0, 0);
    }

    private void menu(View anchor) {
        if (shown.isEmpty())
            return;
        LinearLayout box = h.column();
        box.setPadding(dp(8), dp(8), dp(8), dp(8));
        menuItem(box, "Select", "Select App", secondary, () -> display(Page.SELECT, true));
        menuItem(box, locked ? "Unlock" : "Secure", locked ? "Unlock All Apps" : "Lock All Apps", BLUE,
            () -> confirm(new ArrayList<>(shown), !locked, true));
        menuItem(box, "Categories", "Categories", secondary, this::categories);

        // An in-window popover, end-aligned 52 dp below the top of More.
        FrameLayout shade = modal(0);
        Rect at = new Rect();
        anchor.getDrawingRect(at);
        root.offsetDescendantRectToMyCoords(anchor, at);
        at.offset(-root.getPaddingLeft(), -root.getPaddingTop());
        measureOverlay(at);
        ScrollView panel = new ScrollView(h);
        GradientDrawable surface = h.rounded(card, 24);
        surface.setStroke(overlay[MENU_STROKE], layout[EDGE]);
        panel.setBackground(surface);
        panel.setElevation(dp(8));
        panel.setClipToOutline(true);
        panel.addView(box);
        panel.setMinimumWidth(overlay[MIN_WIDTH]);
        panel.measure(View.MeasureSpec.makeMeasureSpec(overlay[MAX_WIDTH], View.MeasureSpec.AT_MOST),
            View.MeasureSpec.makeMeasureSpec(overlay[MAX_HEIGHT], View.MeasureSpec.AT_MOST));
        int w = panel.getMeasuredWidth(), tall = panel.getMeasuredHeight();
        overlayPlan(overlay, h.density, anchor.getLayoutDirection() == View.LAYOUT_DIRECTION_RTL, w, tall);
        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(w, tall, Gravity.LEFT | Gravity.TOP);
        lp.leftMargin = overlay[MARGIN_X];
        lp.topMargin = overlay[MARGIN_Y];
        shade.addView(panel, lp);
        panel.setPivotX(overlay[PIVOT_X]);
        panel.setPivotY(overlay[PIVOT_Y]);
        reveal(panel);
        shade.announceForAccessibility("More");
    }

    private void menuItem(LinearLayout box, String icon, String label, int tint, Runnable run) {
        if (box.getChildCount() != 0) {
            View divider = new View(h);
            divider.setBackgroundColor(line);
            box.addView(divider, -1, dp(1));
        }
        LinearLayout row = horizontal();
        row.setPadding(dp(8), dp(8), dp(8), dp(8));
        row.addView(mark(icon, tint, MENU_SCALE), dp(20), dp(20));
        row.addView(new Space(h), dp(8), 1);
        TextView caption = text(label, 14, tint, false);
        caption.setSingleLine();
        caption.setEllipsize(TextUtils.TruncateAt.END);
        row.addView(caption, -2, -2);
        tap(row, null, () -> {
            closePrompt();
            run.run();
        });
        box.addView(row, -1, -2);
    }

    private void categories() {
        LinearLayout box = prompt("Categories", null);
        TreeSet<String> names = new TreeSet<>(Collator.getInstance());
        for (Home.Item app : apps)
            names.add(h.catalog.category(app));
        option(box, "All Apps", () -> {
            category = null;
            display(Page.HOME);
        });
        for (String name : names)
            option(box, name, () -> {
                category = name;
                display(Page.HOME);
            });
    }
    private void confirm(List<Home.Item> items, boolean lock, boolean all) {
        int n = items.size();
        selectionPlan(overlay, n, locked, page == Page.PICK, all);
        if (overlay[SKIP] != 0) return;
        boolean keepScroll = overlay[KEEP] != 0, single = overlay[FEEDBACK_ONE] != 0;
        String verb = lock ? "Lock" : "Unlock";
        String who = overlay[QUOTED] != 0 ? "“" + items.get(0).name + "”" : n + " Apps";
        String title = verb + " " + (all && category == null ? "All Apps" : who) + "?";
        String subject;
        switch (overlay[FORMAT]) {
        case APP: subject = n + " app"; break;
        case APPS: subject = n + " apps"; break;
        case ONE: subject = items.get(0).name; break;
        case TWO: subject = items.get(0).name + " and " + items.get(1).name; break;
        case THREE: subject = items.get(0).name + ", " + items.get(1).name + " and " + items.get(2).name; break;
        default: throw new AssertionError();
        }
        LinearLayout box =
            prompt(title, subject + (lock ? " will require device unlock when opened from GlassyAss."
                                          : " will open from GlassyAss without device unlock."));
        box.addView(button(verb + (all ? " All" : " Now"), true, () -> {
            if (!isShowing() || !guard.km.isDeviceSecure()) {
                dismiss();
                return;
            }
            for (Home.Item item : items) {
                if (!h.visible(item))
                    continue;
                if (lock)
                    guard.locked.add(pkg(item));
                else
                    guard.locked.remove(pkg(item));
            }
            guard.store();
            closePrompt();
            if (page == Page.SEARCH) {
                // Search keeps both lock states. Update only the attached result, since a
                // full rebind would cancel its spring. Offscreen rows read Guard on bind.
                String changed = pkg(items.get(0));
                for (int i = 0; i < list.getChildCount(); i++) {
                    View child = list.getChildAt(i);
                    if (!(child instanceof Row))
                        continue;
                    Row row = (Row)child;
                    Home.Item bound = row.icon.item;
                    if (bound != null && changed.equals(pkg(bound))) {
                        row.indicate(bound, guard.requires(bound), true);
                        break;
                    }
                }
            } else {
                boolean batch = all || page == Page.SELECT;
                boolean keep = page == Page.HOME && keepScroll;
                if (page == Page.PICK)
                    locked = true;
                display(Page.HOME, keep);
                if (batch)
                    showFeedback(n, lock, single);
            }
        }));
        gap(box, 8);
        box.addView(button("Cancel", false, this::closePrompt));
    }

    private final Runnable removeFeedback = this::clearFeedback;

    private void clearFeedback() {
        if (feedback == null)
            return;
        feedback.removeCallbacks(removeFeedback);
        if (feedback.getParent() instanceof ViewGroup)
            ((ViewGroup)feedback.getParent()).removeView(feedback);
        feedback = null;
    }

    private void showFeedback(int n, boolean lock, boolean single) {
        // In-panel count only. No app name is sent to a system toast.
        feedback = text(n + (single ? " app " : " apps ") + (lock ? "locked" : "unlocked"),
                        14, Color.WHITE, false);
        feedback.setGravity(Gravity.CENTER);
        feedback.setPadding(dp(16), dp(10), dp(16), dp(10));
        feedback.setBackground(h.rounded(0xff434343, 24));
        feedback.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);
        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(-2, -2, Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL);
        lp.bottomMargin = dp(96);
        ((FrameLayout)list.getParent()).addView(feedback, lp);
        feedback.postDelayed(removeFeedback, 2500);
    }

    private void option(LinearLayout box, String name, Runnable run) {
        TextView v = text(name, 14, BLUE, false);
        v.setGravity(Gravity.CENTER);
        v.setMinHeight(dp(46));
        tap(v, null, () -> {
            closePrompt();
            run.run();
        });
        box.addView(v, -1, -2);
    }
    private FrameLayout modal(int dim) {
        clearFeedback();
        FrameLayout shade = new FrameLayout(h);
        shade.setBackgroundColor(dim);
        shade.setOnClickListener(v -> closePrompt());
        body.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
        body.setDescendantFocusability(ViewGroup.FOCUS_BLOCK_DESCENDANTS);
        root.addView(shade, -1, -1);
        return shade;
    }

    private void reveal(View panel) {
        if (h.reduced)
            return;
        panel.setAlpha(0);
        panel.setScaleX(.95f);
        panel.setScaleY(.95f);
        panel.animate().alpha(1).scaleX(1).scaleY(1).setDuration(150).start();
    }

    private LinearLayout prompt(String title, String explanation) {
        boolean confirm = explanation != null;
        FrameLayout shade = modal(layout[confirm ? DIM + 1 : DIM]);
        shade.setPadding(dp(8), dp(8), dp(8), dp(8));
        LinearLayout box = h.column();
        box.setPadding(dp(16), dp(24), dp(16), dp(16));
        box.setClickable(true);
        TextView heading = text(title, 16, ink, true);
        heading.setGravity(Gravity.CENTER);
        box.addView(heading, -1, -2);
        if (confirm) {
            gap(box, 6);
            TextView detail = text(explanation, 14, secondary, false);
            detail.setGravity(Gravity.CENTER);
            box.addView(detail, -1, -2);
        }
        gap(box, layout[confirm ? PROMPT_GAP + 1 : PROMPT_GAP]);
        ScrollView scroll = new ScrollView(h);
        measureOverlay(null);
        GradientDrawable surface = h.rounded(card, layout[confirm ? PROMPT_RADIUS + 1 : PROMPT_RADIUS]);
        if (confirm) {
            surface.setColor(layout[CONFIRM_FILL]);
            surface.setStroke(overlay[CONFIRM_STROKE], layout[CONFIRM_EDGE]);
        }
        scroll.setBackground(surface);
        scroll.setClipToOutline(true);
        scroll.addView(box);
        int width = confirm ? overlay[CONFIRM_WIDTH] : overlay[MAX_WIDTH];
        shade.addView(scroll, new FrameLayout.LayoutParams(width, -2, Gravity.CENTER));
        reveal(scroll);
        shade.announceForAccessibility(title);
        return box;
    }
    private void closePrompt() {
        if (root.getChildCount() > 1)
            root.removeViewAt(1);
        body.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_AUTO);
        body.setDescendantFocusability(ViewGroup.FOCUS_BEFORE_DESCENDANTS);
    }
    // Only the local Home list or Settings scroll view backs the pill. Its host
    // and the separate prompt layer are never descendants of the sampled view.
    private void navigation(ViewGroup content) {
        FrameLayout stack = new FrameLayout(h);
        content.setClipToPadding(false);
        content.setPadding(dp(16), dp(24), dp(16), dp(118));
        content.setBackgroundColor(bg);
        stack.addView(content, -1, -1);
        LinearLayout tabs = horizontal();
        tabs.setClickable(true);
        tabs.setPadding(dp(4), dp(4), dp(4), dp(4));
        for (Page p : new Page[] {Page.HOME, Page.SETTINGS}) {
            LinearLayout tab = h.column();
            tab.setGravity(Gravity.CENTER);
            boolean current = p == page;
            int tint = layout[current ? TAB_INK + 1 : TAB_INK];
            String name = p == Page.HOME ? "Home" : "Settings";
            tab.addView(mark(name, tint, TAB_SCALE), dp(22), dp(22));
            center(tab, name, 10, tint, 4);
            tab.setSelected(current);
            tap(tab, h.rounded(layout[current ? TAB_FILL + 1 : TAB_FILL], 32), () -> display(p));
            tabs.addView(tab, new LinearLayout.LayoutParams(0, dp(46), 1));
        }
        FrameLayout.LayoutParams pill =
            new FrameLayout.LayoutParams(layout[PILL], dp(54), Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL);
        pill.bottomMargin = dp(16);
        stack.addView(tabs, pill);
        body.addView(stack, new LinearLayout.LayoutParams(-1, 0, 1));
        if (h.glass.enabled && h.glass.controls() && h.blur()) {
            int tint = layout[PILL_TINT];
            tabs.setBackground(GlassPane.overContent(h, tabs, content, tint, pill.height * .5f));
            content.setOnScrollChangeListener((v, x, y, oldX, oldY) -> tabs.invalidate());
        } else {
            tabs.setBackground(h.rounded(card, 27));
        }
        tabs.setElevation(dp(6));
    }
    private void settings() {
        boolean setup = page == Page.SETUP;
        title(setup ? "App Lock" : "Settings");
        ScrollView scroll = new ScrollView(h);
        scroll.setPadding(dp(16), dp(24), dp(16), dp(24));
        LinearLayout box = h.column();
        box.setGravity(Gravity.CENTER_HORIZONTAL);
        box.setPadding(dp(16), dp(24), dp(16), dp(16));
        box.setBackground(h.rounded(card, 24));
        box.addView(mark("Lock", BLUE, LOCK_SCALE), dp(52), dp(52));
        center(box, setup ? "Set a screen lock first" : "Unlock Method", 16, ink, 16);
        center(box,
               setup ? "Set up a screen lock in Android settings, then reopen App Lock."
                     : "Android verifies your device unlock each time you open a locked app.",
               14, secondary, 8);
        center(box, SCOPE, 12, MUTED, 12);
        gap(box, 16);
        box.addView(button("Security settings", true, () -> {
                        dismiss();
                        h.safe(new Intent(android.provider.Settings.ACTION_SECURITY_SETTINGS));
                    }), -1, -2);
        gap(box, 8);
        box.addView(button("Done", false, this::dismiss), -1, -2);
        scroll.addView(box);
        if (setup)
            body.addView(scroll, new LinearLayout.LayoutParams(-1, 0, 1));
        else
            navigation(scroll);
    }

    // A single native stream for all ten glyphs. Resolve names once when
    // creating a View. Canvas still performs the original ordered primitives.
    private static final List<String> MARKS = Arrays.asList("Search", "Close", "More", "Select",
            "Secure", "Unlock", "Categories", "Lock", "Home", "Settings");
    private static final float[] VALUES = new float[32];
    private static final byte[] ART = markPlan(VALUES, BINDINGS);
    private static final int LINE=0, CIRCLE=1, RECT=2, ARC=3, ROTATE=4,
            TINT_FILL=5, WHITE_STROKE=6, WHITE_FILL=7, END=8;

    private View mark(String kind, int color, int scaleIndex) {
        int start = ART[MARKS.indexOf(kind)] & 255;
        return new View(h) {
            final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
            {
                p.setStrokeWidth(2);
                p.setStrokeCap(Paint.Cap.ROUND);
            }
            float cx, cy, scale;
            @Override
            protected void onSizeChanged(int w, int height, int oldW, int oldH) {
                cx = w * .5f;
                cy = height * .5f;
                // Toolbar buttons have a minimum size, not a fixed layout size.
                scale = scaleIndex == 0 ? h.density * Math.min(1, Math.min(w, height) / h.density / 24)
                                        : Float.intBitsToFloat(layout[scaleIndex]);
            }
            @Override
            protected void onDraw(Canvas c) {
                c.translate(cx, cy);
                c.scale(scale, scale);
                p.setColor(color);
                p.setStyle(Paint.Style.STROKE);
                for (int i = start;;) {
                    switch (ART[i++]) {
                    case END: return;
                    case LINE:
                        c.drawLine(VALUES[ART[i++]], VALUES[ART[i++]], VALUES[ART[i++]], VALUES[ART[i++]], p);
                        break;
                    case CIRCLE:
                        c.drawCircle(VALUES[ART[i++]], VALUES[ART[i++]], VALUES[ART[i++]], p);
                        break;
                    case RECT:
                        c.drawRoundRect(VALUES[ART[i++]], VALUES[ART[i++]], VALUES[ART[i++]],
                                        VALUES[ART[i++]], VALUES[ART[i++]], VALUES[ART[i++]], p);
                        break;
                    case ARC:
                        c.drawArc(VALUES[ART[i++]], VALUES[ART[i++]], VALUES[ART[i++]],
                                  VALUES[ART[i++]], VALUES[ART[i++]], VALUES[ART[i++]], false, p);
                        break;
                    case ROTATE: c.rotate(VALUES[ART[i++]]); break;
                    case TINT_FILL: p.setStyle(Paint.Style.FILL); p.setColor(color); break;
                    case WHITE_STROKE: p.setStyle(Paint.Style.STROKE); p.setColor(Color.WHITE); break;
                    case WHITE_FILL: p.setStyle(Paint.Style.FILL); p.setColor(Color.WHITE); break;
                    }
                }
            }
        };
    }
}
