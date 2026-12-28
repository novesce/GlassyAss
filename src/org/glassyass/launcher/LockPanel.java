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
    private static native byte[] markPlan(float[] palette, byte[][] bindings, byte[] indicators);
    private static native void rowPlan(byte[] plan, int previous, int count);
    private static native int screenPlan(byte[] sections, int[] order, String[] packages, boolean locked,
        int[] layout, int line, int[] screen, int[] selection, int page, boolean category, int first, boolean preserve,
        boolean rtl, boolean reduced);
    private static native int[] commandPlan(int[] plan, int[] order, byte[] sections, int shown, int n,
                                            boolean locked, int page, boolean all, boolean category);
    private static native void selectionPlan(int[] plan, int page, int count, int row, boolean locked);
    private static native void overlayPlan(int[] plan, float density, boolean rtl, int width, int height);
    // lock_plan.h. Integer dp values, theme pairs and current list summary.
    private static final int DP_COUNT=119, SEGMENTS=DP_COUNT, PILL=120, STROKE=121, GLASS=122, EDGE=123,
            CONFIRM_FILL=124, CONFIRM_EDGE=125, PILL_TINT=126, BUTTON=127, LABEL_END=129,
            ROW_FILL=131, DIM=133, PROMPT_GAP=135, PROMPT_RADIUS=137, TAB_INK=139,
            TAB_FILL=141, SUMMARY=143, STATUS=144, FILTER_ON=145, FILTER_OFF=146,
            ON_FILL=147, OFF_FILL=148, CHANGE_ON=150, CHANGE_OFF=151;
    private static final int MENU_SCALE=152, TAB_SCALE=153, SEARCH_SCALE=154, CLEAR_SCALE=155,
            LOCK_SCALE=156, PICK_SCALE=157, TOTAL=158, PRESELECTED=159,
            MARK_BOX=160, BOX_WORDS=4, PILL_RADIUS=MARK_BOX + 6*BOX_WORDS;
    private static final byte REQUIRED=1, EXCLUDED=2, CHECKED=32;
    private static final int HEADER=0, TITLE=1, GAP=2, PROFILE=3, DIVIDER=4, BOLD=5;
    private static final byte[][] BINDINGS = new byte[6][32];
    // Selection presentation shares the overlay scratch space until prompt measurement.
    private static final int VERB=0, COUNT=1, ENABLED=2, ALPHA=3, QUOTED=5,
            FEEDBACK_ONE=8, FORMAT=9, ROW=10, CHOSEN=11, COMMIT=12, ALL_TITLE=13;
    private static final int KEEP=1, REFRESH=2, PICKED=3, FEEDBACK=4;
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
    private final ArrayList<Home.Item> apps = new ArrayList<>();
    private final int[] order;
    private ControlCatalog labels;
    private final FrameLayout root;
    private final LinearLayout body;
    private Page page;
    private boolean locked = true;
    private String category;
    private int shown, selected;
    private ListView list;
    private TextView action, count;
    private TextView feedback;
    private Rows rows;
    // lock_screen_plan emits the view order and indexes this text and color palette.
    private static final int DISMISS_BACK=0, DRAFT=1, SELECT=2, NAV=3, SCROLL=4, SHIFT=5,
            DURATION=6, MORE=7, MORE_ALPHA=8, BLOCKS=9;
    private static final int HEADING=1, SUMMARY_BAR=2, FILTERS=3, CATEGORY=4, COUNTER=5, SEARCH_BAR=6,
            CARD=7, PICKER=8, CENTER=9, SPACE=10, BUTTON_ROW=11, LIST=12, FOOTER=13;
    private static final int CHOOSE=3, SECURITY=11, DONE=12;
    private static final String[] TEXT = {
        "App Lock", "Settings", "Lock your first app", "Choose Apps", "Choose Apps to Lock",
        "Device unlock applies to launches from GlassyAss only. Notifications, Recents and other launchers are unaffected.",
        "No apps in this list", "Set a screen lock first", "Unlock Method",
        "Set up a screen lock in Android settings, then reopen App Lock.",
        "Android verifies your device unlock each time you open a locked app.",
        "Security settings", "Done", "Not Now", "Cancel", "No apps found", "Check the spelling or try another name."
    };
    private final int[] screen = new int[BLOCKS + 40], colors;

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
        colors = new int[]{ink, MUTED, secondary};
        root = new FrameLayout(h);
        body = h.column();
        root.addView(body, -1, -1);
        page = Page.SETUP;
        if (verified) {
            ArrayList<Home.Item> visible = new ArrayList<>();
            for (Home.Item item : h.apps)
                if (item.component != null && h.visible(item)) visible.add(item);
            ControlCatalog packages = new ControlCatalog(visible.size(), i -> pkg(visible.get(i)));
            packages.uniquePackages(h.getPackageName());
            for (int i = 0; i < packages.size(); ++i) apps.add(visible.get(packages.get(i)));
            page = !h.prefs.contains("guard") && !apps.isEmpty() ? Page.PICK : Page.HOME;
        }
        order = new int[apps.size()];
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
        else if (screen[DISMISS_BACK] != 0)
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
    private GradientDrawable rounded(int color, int radiusDp) {
        GradientDrawable shape = new GradientDrawable();
        shape.setColor(color);
        shape.setCornerRadius(dp(radiusDp));
        return shape;
    }
    private void tap(View v, Drawable background, Runnable run) {
        v.setBackground(new RippleDrawable(ColorStateList.valueOf(0x26787880), background,
                                           background == null ? rounded(Color.WHITE, 18) : null));
        v.setOnClickListener(x -> run.run());
        v.setFocusable(true);
    }
    private TextView button(String s, boolean primary, Runnable run) {
        TextView v = text(s, 14, primary ? Color.WHITE : secondary, false);
        v.setMinHeight(dp(44));
        v.setGravity(Gravity.CENTER);
        tap(v, rounded(layout[primary ? BUTTON + 1 : BUTTON], 24), run);
        return v;
    }
    private void glass(View v) {
        GradientDrawable shape = rounded(layout[GLASS], 48);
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
        page = next;
        body.removeAllViews();
        String[] packages = page == Page.PICK ? new String[apps.size()] : null;
        if (packages != null || page == Page.HOME || page == Page.SELECT) {
            for (int i = 0; i < apps.size(); ++i) {
                Home.Item app = apps.get(i);
                boolean required = guard.requires(app);
                sections[i] = required ? REQUIRED : 0;
                if (packages != null)
                    packages[i] = pkg(app);
                else if (category != null && required == locked && !category.equals(h.catalog.category(app)))
                    sections[i] |= EXCLUDED;
            }
        }
        shown = screenPlan(sections, order, packages, locked, layout, line, screen, overlay, page.ordinal(),
            category != null, first, preserveScroll, h.language.direction == View.LAYOUT_DIRECTION_RTL, h.reduced);
        selected = layout[PRESELECTED];
        if (screen[DURATION] >= 0) body.animate().cancel();
        if (screen[DURATION] > 0) {
            body.setTranslationX(dp(26) * screen[SHIFT]);
            body.animate().translationX(0).setDuration(screen[DURATION]).setInterpolator(SpringMotion.TIMING).start();
        }
        count = action = null;
        LinearLayout head = h.column(), box = head;
        for (int i = BLOCKS; screen[i] != 0;) {
            switch (screen[i++]) {
            case HEADING: title(TEXT[screen[i++]]); break;
            case SUMMARY_BAR: summary(head, layout[TOTAL]); break;
            case FILTERS: filters(head); break;
            case CATEGORY:
                head.addView(button(category + "   ×", false, () -> {
                    category = null;
                    display(Page.HOME);
                }));
                break;
            case COUNTER:
                count = text("", 14, MUTED, false);
                count.setPadding(dp(12), 0, 0, dp(8));
                head.addView(count);
                break;
            case SEARCH_BAR: box = search(); break;
            case CARD:
                if (page == Page.HOME) {
                    box = h.column();
                    head.addView(box);
                }
                box.setGravity(Gravity.CENTER_HORIZONTAL);
                box.setBackground(rounded(card, 24));
                box.setPadding(dp(16), dp(24), dp(16), dp(screen[i++]));
                box.addView(mark("Lock", BLUE, LOCK_SCALE));
                break;
            case PICKER:
                head.setGravity(Gravity.CENTER_HORIZONTAL);
                head.addView(mark("Lock", BLUE, PICK_SCALE));
                break;
            case CENTER: center(box, TEXT[screen[i++]], screen[i++], colors[screen[i++]], screen[i++]); break;
            case SPACE: gap(box, screen[i++]); break;
            case BUTTON_ROW:
                int id = screen[i++];
                box.addView(button(TEXT[id], screen[i++] != 0, () -> press(id)), -1, -2);
                break;
            case LIST: attachList(head, screen[i++], offset); break;
            case FOOTER:
                box = h.column();
                box.setPadding(dp(16), dp(8), dp(16), dp(screen[i++]));
                action = button("", true, () -> confirmGroup(false));
                box.addView(action);
                body.addView(box);
                break;
            default: throw new AssertionError();
            }
        }
        if (action != null) updateAction();
        if (list == null) {
            ScrollView scroll = new SpringScroll(h);
            scroll.setPadding(dp(16), dp(24), dp(16), dp(24));
            scroll.addView(head);
            attach(scroll);
        }
    }

    private void press(int id) {
        if (id == SECURITY || id == DONE) {
            dismiss();
            if (id == SECURITY) h.safe(new Intent(android.provider.Settings.ACTION_SECURITY_SETTINGS));
        } else {
            if (id == CHOOSE) locked = false;
            display(Page.HOME);
        }
    }

    private void attachList(LinearLayout head, int top, int offset) {
        rows = new Rows();
        list = new ListView(h);
        SpringScroll.tune(list);
        list.setDivider(null);
        list.setSelector(new ColorDrawable(0));
        list.setVerticalScrollBarEnabled(false);
        list.setClipToPadding(false);
        list.setPadding(dp(16), dp(top), dp(16), dp(24));
        list.setDescendantFocusability(ViewGroup.FOCUS_AFTER_DESCENDANTS);
        list.setItemsCanFocus(true);
        if (head.getChildCount() > 0)
            list.addHeaderView(head, null, false);
        list.setAdapter(rows);
        if (screen[SCROLL] >= 0) list.setSelectionFromTop(screen[SCROLL], offset);
        attach(list);
    }

    private void attach(ViewGroup content) {
        if (screen[NAV] != 0) navigation(content);
        else body.addView(content, new LinearLayout.LayoutParams(-1, 0, 1));
    }

    private void title(String label) {
        TextView v = text(label, 28, ink, true);
        v.setGravity(Gravity.BOTTOM | Gravity.START);
        v.setPadding(dp(16), 0, dp(16), 0);
        body.addView(v, -1, dp(78));
    }
    private void summary(LinearLayout head, int n) {
        LinearLayout bar = horizontal();
        bar.setBackground(rounded(card, 24));
        bar.setPadding(dp(12), dp(12), dp(16), dp(12));
        bar.addView(mark("Lock", BLUE, LOCK_SCALE));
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
        scope.setBackground(rounded(0x14007aff, 18));
        bar.addView(scope);
        if (page == Page.HOME)
            tap(bar, bar.getBackground(), () -> display(Page.SETTINGS));
        head.addView(bar);
    }
    private void filter(LinearLayout segments, boolean on, int state, int fill, int change) {
        TextView v = text(on ? "Locked" : "Not locked", 14, ink, false);
        v.setGravity(Gravity.CENTER);
        v.setMinHeight(dp(38));
        v.setSelected(layout[state] != 0);
        tap(v, rounded(layout[fill], 24), () -> {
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
        more.setEnabled(screen[MORE] != 0);
        more.setAlpha(Float.intBitsToFloat(screen[MORE_ALPHA]));
        bar.addView(more);
        head.addView(bar);
    }

    private void updateAction() {
        int n = selected;
        if (count != null)
            count.setText("Selected (" + n + ")");
        String verb = overlay[VERB] != 0 ? "Lock" : "Unlock";
        action.setText(verb + (overlay[COUNT] == 0 ? " Apps" : " " + n + (overlay[COUNT] == 1 ? " App" : " Apps")));
        action.setEnabled(overlay[ENABLED] != 0);
        action.setAlpha(Float.intBitsToFloat(overlay[ALPHA]));
    }

    private void filterSearch(String query) {
        labels.filter(query);
        int matches = labels.size();
        if (matches != shown && matches > 0) rowPlan(sections, shown, matches);
        shown = matches;
    }

    private LinearLayout search() {
        if (labels == null)
            labels = new ControlCatalog(apps.size(), i -> fold(apps.get(i).name));
        filterSearch("");
        LinearLayout bar = horizontal(), field = horizontal();
        bar.setPadding(dp(16), 0, dp(16), 0);
        glass(field);
        field.setPadding(dp(12), 0, dp(8), 0);
        field.addView(mark("Search", ink, SEARCH_SCALE));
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
        field.addView(clear);
        bar.addView(field, wide());
        bar.addView(new Space(h), dp(8), 1);
        bar.addView(tool("Close", 40, v -> onBackPressed()));
        body.addView(bar);
        LinearLayout none = h.column();
        none.setVisibility(View.GONE);
        body.addView(none);
        input.addTextChangedListener(new TextWatcher() {
            public void beforeTextChanged(CharSequence s, int start, int count, int after) {}
            public void onTextChanged(CharSequence s, int start, int before, int count) {}
            public void afterTextChanged(Editable s) {
                if (page != Page.SEARCH)
                    return;
                clear.setVisibility(s.length() == 0 ? View.GONE : View.VISIBLE);
                filterSearch(fold(s.toString().trim()));
                none.setVisibility(shown == 0 ? View.VISIBLE : View.GONE);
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
        return none;
    }

    private final class Rows extends BaseAdapter {
        public int getCount() {
            return shown;
        }
        private int appIndex(int i) {
            return page == Page.SEARCH ? labels.get(i) : order[i];
        }
        public Home.Item getItem(int i) {
            return apps.get(appIndex(i));
        }
        public long getItemId(int i) {
            return i;
        }
        public View getView(int i, View recycled, ViewGroup parent) {
            Row view = recycled == null ? new Row() : (Row)recycled;
            view.bind(appIndex(i), i);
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
        final GradientDrawable shape = rounded(card, 0);
        final View target;
        boolean checked;

        Row() {
            super(LockPanel.this.h);
            setOrientation(VERTICAL);
            addView(header);
            addView(bar, -1, dp(50));
            bar.setPadding(dp(12), 0, dp(12), 0);
            bar.setClipToOutline(true);
            boolean select = screen[SELECT] != 0;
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
        void bind(int id, int index) {
            Home.Item app = apps.get(id);
            int key = sections[index] & (CHECKED - 1);
            header.setVisibility(BINDINGS[HEADER][key]);
            header.setText(HEADERS[BINDINGS[TITLE][key]]);
            header.setPadding(dp(12), dp(BINDINGS[GAP][key]), 0, dp(8));
            shape.setCornerRadii(corners[BINDINGS[PROFILE][key]]);
            rule.setVisibility(BINDINGS[DIVIDER][key]);
            icon.item = app;
            icon.invalidate();
            label.setText(app.name);
            boolean draft = screen[DRAFT] != 0;
            boolean on = draft ? (sections[index] & CHECKED) != 0 : guard.requires(app);
            indicate(app, on, false);
            tap(target, target == bar ? shape : null, () -> {
                if (draft) {
                    selectionPlan(overlay, page.ordinal(), selected, sections[index], locked);
                    sections[index] = (byte)overlay[ROW];
                    selected = overlay[CHOSEN];
                    indicate(app, (sections[index] & CHECKED) != 0, true);
                    updateAction();
                } else {
                    selectionPlan(overlay, page.ordinal(), 1, -1, guard.requires(app));
                    confirm(new int[]{id}, false);
                }
            });
        }
        void indicate(Home.Item app, boolean on, boolean animate) {
            checked = on;
            if (screen[SELECT] != 0)
                shape.setColor(layout[on ? ROW_FILL + 1 : ROW_FILL]);
            toggle.bind(screen[SELECT] != 0, on, animate);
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
        if (shown == 0)
            return;
        LinearLayout box = h.column();
        box.setPadding(dp(8), dp(8), dp(8), dp(8));
        menuItem(box, "Select", "Select App", secondary, () -> display(Page.SELECT, true));
        menuItem(box, locked ? "Unlock" : "Secure", locked ? "Unlock All Apps" : "Lock All Apps", BLUE,
            () -> confirmGroup(true));
        menuItem(box, "Categories", "Categories", secondary, this::categories);

        // An in-window popover, end-aligned 52 dp below the top of More.
        FrameLayout shade = modal(0);
        Rect at = new Rect();
        anchor.getDrawingRect(at);
        root.offsetDescendantRectToMyCoords(anchor, at);
        at.offset(-root.getPaddingLeft(), -root.getPaddingTop());
        measureOverlay(at);
        ScrollView panel = new SpringScroll(h);
        GradientDrawable surface = rounded(card, 24);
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
        row.addView(mark(icon, tint, MENU_SCALE));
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
    private void confirmGroup(boolean all) {
        int[] targets = commandPlan(overlay, order, sections, shown, all ? shown : selected,
                                    locked, page.ordinal(), all, category != null);
        if (targets != null)
            confirm(targets, all);
    }
    private void confirm(int[] items, boolean all) {
        int n = items.length, commit = overlay[COMMIT];
        boolean lock = overlay[VERB] != 0, single = overlay[FEEDBACK_ONE] != 0;
        String verb = lock ? "Lock" : "Unlock";
        String who = overlay[QUOTED] != 0 ? "“" + apps.get(items[0]).name + "”" : n + " Apps";
        String title = verb + " " + (overlay[ALL_TITLE] != 0 ? "All Apps" : who) + "?";
        String subject;
        switch (overlay[FORMAT]) {
        case APP: subject = n + " app"; break;
        case APPS: subject = n + " apps"; break;
        case ONE: subject = apps.get(items[0]).name; break;
        case TWO: subject = apps.get(items[0]).name + " and " + apps.get(items[1]).name; break;
        case THREE: subject = apps.get(items[0]).name + ", " + apps.get(items[1]).name + " and " + apps.get(items[2]).name; break;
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
            for (int id : items) {
                Home.Item item = apps.get(id);
                if (!h.visible(item))
                    continue;
                if (lock)
                    guard.locked.add(pkg(item));
                else
                    guard.locked.remove(pkg(item));
            }
            guard.store();
            closePrompt();
            if (commit == REFRESH) {
                // Search keeps both lock states. Update only the attached result, since a
                // full rebind would cancel its spring. Offscreen rows read Guard on bind.
                String changed = pkg(apps.get(items[0]));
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
                if (commit == PICKED) locked = true;
                display(Page.HOME, commit == KEEP);
                if (commit == FEEDBACK) showFeedback(n, lock, single);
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
        feedback.setBackground(rounded(0xff434343, 24));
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
        SpringMotion.enter(panel,0,0,.94f,SpringMotion.SHEET);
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
        ScrollView scroll = new SpringScroll(h);
        measureOverlay(null);
        GradientDrawable surface = rounded(card, layout[confirm ? PROMPT_RADIUS + 1 : PROMPT_RADIUS]);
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
            tab.addView(mark(name, tint, TAB_SCALE));
            center(tab, name, 10, tint, 4);
            tab.setSelected(current);
            tap(tab, rounded(layout[current ? TAB_FILL + 1 : TAB_FILL], 32), () -> display(p));
            tabs.addView(tab, new LinearLayout.LayoutParams(0, dp(46), 1));
        }
        FrameLayout.LayoutParams pill =
            new FrameLayout.LayoutParams(layout[PILL], dp(54), Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL);
        pill.bottomMargin = dp(16);
        stack.addView(tabs, pill);
        body.addView(stack, new LinearLayout.LayoutParams(-1, 0, 1));
        if (h.glass.enabled && h.glass.controls() && h.blur()) {
            int tint = layout[PILL_TINT];
            tabs.setBackground(GlassPane.overContent(h, tabs, content, tint, Float.intBitsToFloat(layout[PILL_RADIUS])));
            content.setOnScrollChangeListener((v, x, y, oldX, oldY) -> tabs.invalidate());
        } else {
            tabs.setBackground(rounded(card, 27));
        }
        tabs.setElevation(dp(6));
    }
    // A single native stream for all ten glyphs. Resolve names once when
    // creating a View. Canvas still performs the original ordered primitives.
    private static final List<String> MARKS = Arrays.asList("Search", "Close", "More", "Select",
            "Secure", "Unlock", "Categories", "Lock", "Home", "Settings");
    private static final float[] VALUES = new float[40];
    private static final byte[] INDICATORS = new byte[48];
    private static final byte[] ART = markPlan(VALUES, BINDINGS, INDICATORS);
    private static final int LINE=0, CIRCLE=1, RECT=2, ARC=3, ROTATE=4,
            TINT_FILL=5, WHITE_STROKE=6, WHITE_FILL=7, END=8, SHADOW=9, KNOB=10;

    // Each glyph uses one tint style. Only the Lock artwork switches to white.
    // Keep paints immutable during replay, including when a view is redrawn.
    static Paint fillPaint(int color) {
        Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        paint.setColor(color);
        return paint;
    }
    static Paint markPaint(int color, Paint.Style style) {
        Paint paint = fillPaint(color);
        paint.setStrokeWidth(2);
        paint.setStrokeCap(Paint.Cap.ROUND);
        paint.setStyle(style);
        return paint;
    }
    private static final Paint whiteStroke = markPaint(Color.WHITE, Paint.Style.STROKE);
    private static final Paint whiteFill = markPaint(Color.WHITE, Paint.Style.FILL);
    private static final Paint shadow = fillPaint(0x18000000), knob = fillPaint(Color.WHITE);
    private final android.util.LongSparseArray<Paint> tints = new android.util.LongSparseArray<>(6);

    private Paint tint(int color, boolean fill) {
        long key = ((long)color << 1) | (fill ? 1 : 0);
        Paint paint = tints.get(key);
        if (paint == null) {
            paint = markPaint(color, fill ? Paint.Style.FILL : Paint.Style.STROKE);
            tints.put(key, paint);
        }
        return paint;
    }

    private View mark(String kind, int color, int scaleIndex) {
        int box = scaleIndex == 0 ? 0 : MARK_BOX + (scaleIndex - MENU_SCALE) * BOX_WORDS;
        int start = ART[MARKS.indexOf(kind)] & 255;
        Paint tint = tint(color, ART[start] == TINT_FILL);
        View view = new View(h) {
            float cx, cy;
            float scale = box == 0 ? 0 : Float.intBitsToFloat(layout[scaleIndex]);
            @Override
            protected void onSizeChanged(int w, int height, int oldW, int oldH) {
                // Toolbar buttons are minimum-sized. Respect actual bounds if a
                // parent also lays out a fixed mark at a different size.
                if (box != 0 && w == layout[box] && height == layout[box + 1]) {
                    cx = Float.intBitsToFloat(layout[box + 2]);
                    cy = Float.intBitsToFloat(layout[box + 3]);
                    return;
                }
                cx = w * .5f;
                cy = height * .5f;
                if (box == 0)
                    scale = h.density * Math.min(1, Math.min(w, height) / h.density / 24);
            }
            @Override
            protected void onDraw(Canvas c) {
                c.translate(cx, cy);
                c.scale(scale, scale);
                replay(c, ART, start, tint, 0, 0);
            }
        };
        if (box != 0)
            view.setLayoutParams(new LinearLayout.LayoutParams(layout[box], layout[box + 1]));
        return view;
    }

    static void drawIndicator(Canvas c, int id, Paint paint, float left, float right) {
        replay(c, INDICATORS, INDICATORS[id], paint, left, right);
    }

    private static void replay(Canvas c, byte[] code, int i, Paint tint, float left, float right) {
        Paint p = tint;
        for (;;) {
            int op = code[i++];
            switch (op) {
            case END: return;
            case LINE:
                c.drawLine(VALUES[code[i++]], VALUES[code[i++]], VALUES[code[i++]], VALUES[code[i++]], p);
                break;
            case CIRCLE:
                c.drawCircle(VALUES[code[i++]], VALUES[code[i++]], VALUES[code[i++]], p);
                break;
            case RECT:
                c.drawRoundRect(VALUES[code[i++]], VALUES[code[i++]], VALUES[code[i++]],
                                VALUES[code[i++]], VALUES[code[i++]], VALUES[code[i++]], p);
                break;
            case ARC:
                c.drawArc(VALUES[code[i++]], VALUES[code[i++]], VALUES[code[i++]],
                          VALUES[code[i++]], VALUES[code[i++]], VALUES[code[i++]], false, p);
                break;
            case ROTATE: c.rotate(VALUES[code[i++]]); break;
            case SHADOW: case KNOB:
                float top = VALUES[code[i++]], bottom = VALUES[code[i++]], radius = VALUES[code[i++]];
                c.drawRoundRect(left, top, right, bottom, radius, radius, op == SHADOW ? shadow : knob);
                break;
            case TINT_FILL: p = tint; break;
            case WHITE_STROKE: p = whiteStroke; break;
            case WHITE_FILL: p = whiteFill; break;
            }
        }
    }
}
