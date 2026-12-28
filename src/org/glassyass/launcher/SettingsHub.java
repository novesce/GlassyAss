// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;
import android.app.Dialog;
import android.app.role.RoleManager;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.content.pm.ResolveInfo;
import android.app.TimePickerDialog;
import android.content.res.ColorStateList;
import android.content.res.Configuration;
import android.graphics.Canvas;
import android.graphics.Bitmap;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.drawable.*;
import android.os.Build;
import android.os.Bundle;
import android.text.TextUtils;
import android.view.*;
import android.widget.*;
import java.util.Calendar;
import java.util.Locale;

// Measurements are in density-independent pixels. Type remains FreeSans.
final class SettingsHub {
    final Home h;
    private boolean dark, functionsSelected;
    private int ink, fill, background, muted, rule;
    LinearLayout stack, block;
    private int position, toolsPosition, functionColumn;
    private FrameLayout toolbar;
    private Bundle sizeOrigin;
    private static final int INITIAL = -1, AUTO = 3;

    private static final int LIGHT_START = 420, DARK_START = 1080;
    private static final int FADE = 5, TINT = 6, PANE = 7, STROKE = 8, SELECTED = 9,
        TRACK_ON = 10, TRACK_OFF = 11, DETAIL = 12, BADGE = 13, PREVIEW = 14, TABS = 15,
        TAB = 16, MANUAL_MODE = 17, PREVIEW_INK = 18;
    static final int MARGIN = 0, FUNCTION_WIDTH = 1, GRID_WIDTH = 2, GRID_HEIGHT = 3,
        PITCH = 4, SHORT_EDGE = 5, COMPACT = 6, PIN_TRANSITION = 7, NAV_WIDTH = 8;
    // Welcome and Home also construct a hub solely to query the launcher role.
    private int[] theme, layout, plan, px;
    private static final int ROW_PAD = 0, ROW_HEIGHT = 1, SWITCH_GAP = 2, TRACK_WIDTH = 3,
        TRACK_HEIGHT = 4, THUMB_WIDTH = 5, THUMB_HEIGHT = 6, THUMB_INSET = 7, TRACK_RADIUS = 8,
        THUMB_RADIUS = 9, TITLE_PAD = 10, BAR_BUTTON_SIZE = 11, BACK_LIFT = 12, BAR_HEIGHT = 13,
        SHADE_HEIGHT = 14, FADE_HEIGHT = 15, NAV_LIFT = 16, NAV_ICON = 17, NAV_LABEL = 18,
        HAIRLINE = 19, FUNCTION_HEIGHT = 20, FUNCTION_INSET = 21, HEADING_TOP = 22,
        SECTION_GAP = 23, INNER_GAP = 24, DETAIL_PAD = 25, BADGE_X = 26, BADGE_Y = 27,
        MINI_HEIGHT = 28, MINI_ICON = 29, ACTION_MARGIN = 30, SLIDER_TOP = 31, CAPTION_TOP = 32,
        SAMPLE_EXTRA = 33, PICKER_BOTTOM = 34, PICKER_MARK = 35, POSITION_HEIGHT = 36,
        TAB_PAD = 37, TAB_MIN = 38, GEAR_TEETH = 45;
    static final int CARD_RADIUS = 39, PREVIEW_RADIUS = 40, GRID_START = 41, GRID_END = 42,
        GRID_INK = 43, WALL_SHADE = 44, DOCK_ART = 47;
    private static final int BACK_ART = 0, GEAR_ART = 7, LAYERS_ART = 15, STRIPES_ART = 23,
        PICK_ART = 36, CHECK_POINTS = 6, CHECK_ROW = 2 * CHECK_POINTS;
    private static native void planDrawing(int[] pixels, float[] shapes, float density);
    private static native void planChecks(float[] out, int[] sizes, float density);

    // Shared by the dialog, its previews and GlassOptions. Only density-dependent
    // geometry and fixed paint values are cached. Theme colors stay live.
    static final class Drawing {
        final float density;
        final int[] px = new int[GEAR_TEETH + 1];
        final float[] art = new float[DOCK_ART + 6];
        Drawing(float density) {
            this.density = density;
            planDrawing(px, art, density);
        }
    }
    private static Drawing cachedDrawing;
    static Drawing drawing(float density) {
        Drawing d = cachedDrawing;
        if (d == null || d.density != density) cachedDrawing = d = new Drawing(density);
        return d;
    }
    private static void drawPair(Canvas c, Paint pen, float[] points, int i) {
        c.drawLine(points[i], points[i+1], points[i+2], points[i+3], pen);
        c.drawLine(points[i+2], points[i+3], points[i+4], points[i+5], pen);
    }
    private android.util.ArrayMap<String, Bitmap> menuIcons, largeIcons;
    private static native void paintMenu(Bitmap[] images, String[] names);
    private enum Entry {
        PROMPT, CUSTOMIZE, GUIDE, DEFAULT, LABELS, OPTIONS, CHANGE, HOME_STYLE, SCREEN_GRID, EFFECTS, HIDDEN,
        SHORTCUTS, LIBRARY, RENAME, COLORS, FIND, CONTROLS, LOCK, GLASS, RELEASES, MOTION, RELOAD, RESTORE
    }
    private static final int NORMAL = 36, HERO = 42, FONT_MIN = 48, FONT_RANGE = 49;
    private static native int planRows(int[] out, boolean home, boolean themed, boolean seen, int ready);
    private static native void planEffects(int[] out, int saved, int requested, float density);
    // One batch per dialog. Capture values needed by deferred callbacks locally.
    private static final int ROOT = 0, BACK_ANIMATIONS = 1, TOP = 2, BOTTOM = 3, SAVED = 4,
        NAV_PAD = 5, NAV_HEIGHT = 6, NAV_STROKE = 7, TITLE_INSET = 8, PIN = 9,
        EFFECT_WIDTH = 10, EFFECT_HEIGHT = 11, EFFECT_TOP = 12, EFFECT_BOTTOM = 13,
        CHANGE_ICON = 14, CALCULATOR_SECOND = 15, TEXT_HEIGHT = 20, ICON_EDGE = 22,
        SIZE_RANGE = 23, SIZE_MIN = 24, ICON_INSET = 31, TEXT_INSET = 32, APP_PAD = 33, APP_GAP = 34, APP_HEIGHT = 35;
    private static native int restorePage(int page, boolean themed, boolean profile);
    private static native void planPage(int[] out, int page, float density, boolean pinned,
        boolean functions, int settings, int tools, boolean themed);
    private static native void planTab(int[] out, boolean home, int settings, int tools);
    private static native int shortcutChanges(byte[] states, float[] alpha);
    private static native int gridOptions(int[] out, int[] tabs, int columns);
    private static final int RESIZE_SAMPLE = 1, HIDE_LABEL = 2, ICON_VALUE = 4, FONT_VALUE = 8,
        SAVE_ICON = 16, SAVE_FONT = 32;
    private static native int sizePreview(int[] out, int edge, int pitch, float density, boolean compact,
        int progress, int font, boolean fixed, boolean hidden, int saved, int savedFont, boolean live,
        boolean user, boolean tracking, boolean release, int width, int height, int displayed, int displayedFont);
    private static native void planChoices(int[] out, boolean style, boolean dark, boolean first, int mode, float density,
        int light, int night);
    private static native boolean resolveMode(int mode, boolean systemDark, int now, int light,
        int night, int[] theme);
    private static native boolean resolvePalette(int mode, boolean systemDark, int now, int light,
        int night, int[] theme, int[] look);
    private static native int scheduleTime(int hour, int minute, int other);
    private static native void measurePage(int[] out, int width, int height, int horizontalInsets,
        int verticalInsets, float density, int pitch, int smallestDp, int widthDp);

    SettingsHub(Home home) {
        h = home;
    }
    static boolean isDark(Home h) {
        return readMode(h, null);
    }
    static boolean readMode(Home h, int[] theme) {
        int mode = h.prefs.getInt("settingsMode", INITIAL);
        int now = 0, light = LIGHT_START, night = DARK_START;
        if (mode == AUTO) {
            Calendar c = Calendar.getInstance();
            now = c.get(Calendar.HOUR_OF_DAY) * 60 + c.get(Calendar.MINUTE);
            light = h.prefs.getInt("settingsLight", light);
            night = h.prefs.getInt("settingsDark", night);
        }
        boolean systemDark = (h.getResources().getConfiguration().uiMode & Configuration.UI_MODE_NIGHT_MASK)
            == Configuration.UI_MODE_NIGHT_YES;
        return theme == null ? resolveMode(mode, systemDark, now, light, night, null)
            : resolvePalette(mode, systemDark, now, light, night, theme, h.look.v);
    }
    private void preparePage() {
        toolbar = null;
        block = null;
        if (theme == null) {
            theme = new int[19];
            layout = new int[9];
            plan = new int[FONT_RANGE + 1];
        }
        px = drawing(h.density).px;
        dark = readMode(h, theme);
        ink = theme[0];
        background = theme[1];
        fill = theme[2];
        muted = theme[3];
        rule = theme[4];
        measureLayout(h, layout);
    }
    static void measureLayout(Home h, int[] layout) {
        Configuration c = h.getResources().getConfiguration();
        measurePage(layout, h.surface.getWidth(), h.surface.getHeight(), h.surface.left + h.surface.right,
            h.surface.top + h.surface.bottom, h.density, h.surface.cellWidth, c.smallestScreenWidthDp,
            c.screenWidthDp);
    }
    int dp(float n) {
        return h.dp(n);
    }
    TextView text(String title, int size, boolean bold) {
        TextView v = h.title(h.tr(title), size);
        v.setTextColor(ink);
        v.setTextSize(android.util.TypedValue.COMPLEX_UNIT_DIP, size);
        v.setTypeface(bold ? h.art.bold : h.art.font);
        return v;
    }
    // Save only navigation, never the dialog, its Home, or a gated panel.
    private enum Page {
        ROOT, MINI, UPDATES, ICON, NAME, GENERAL, STYLE, SEARCH, APPEARANCE,
        GRID, ANIMATIONS, TRANSITION, ANIMATION_TRANSITION, TEXT_SIZE
    }
    private final class PageDialog extends Dialog {
        final Page page;
        final ScrollView scroll = new SpringScroll(h);
        PageDialog(Page page) {
            super(h.owner(), android.R.style.Theme_Material_NoActionBar);
            this.page = page;
        }
        Bundle snapshot() {
            Bundle state = new Bundle();
            state.putString("page", page.name());
            if (page == Page.TEXT_SIZE) state.putBundle("origin", sizeOrigin);
            state.putBoolean("functions", functionsSelected);
            state.putInt("settingsY", position);
            state.putInt("toolsY", toolsPosition);
            state.putInt("toolsX", functionColumn);
            state.putInt("pageY", scroll.getScrollY());
            return state;
        }
    }
    static Bundle save(Dialog dialog) {
        return dialog instanceof PageDialog && dialog.isShowing() ? ((PageDialog) dialog).snapshot() : null;
    }
    void restore(Bundle state) {
        functionsSelected = h.fromFunctions = state.getBoolean("functions");
        position = state.getInt("settingsY");
        toolsPosition = state.getInt("toolsY");
        functionColumn = state.getInt("toolsX");
        Page page;
        try {
            page = Page.valueOf(state.getString("page", "ROOT"));
        } catch (IllegalArgumentException ignored) {
            page = Page.ROOT;
        }
        Page target = restorePage(page.ordinal(), h.themed, h.surface.screenProfile != null)
            == page.ordinal() ? page : Page.ROOT;
        switch (target) {
        case MINI: miniApps(); break;
        case UPDATES: updates(); break;
        case ICON: choose(true); break;
        case NAME: choose(false); break;
        case GENERAL: general(); break;
        case TEXT_SIZE: sizeOrigin = state.getBundle("origin"); textSize(); break;
        case STYLE: style(); break;
        case SEARCH: search(); break;
        case APPEARANCE: appearance(); break;
        case GRID: grid(); break;
        case ANIMATIONS: animations(); break;
        case TRANSITION: case ANIMATION_TRANSITION: transitions(page); break;
        default: show();
        }
        if (h.popup instanceof PageDialog && ((PageDialog) h.popup).page == page && page != Page.ROOT) {
            ScrollView scroll = ((PageDialog) h.popup).scroll;
            scroll.post(() -> scroll.scrollTo(0, state.getInt("pageY")));
        }
    }
    private void open(String name, Page page) {
        h.close();
        preparePage();
        planPage(plan, page.ordinal(), h.density, layout[PIN_TRANSITION] != 0, functionsSelected,
            position, toolsPosition, h.themed);
        boolean root = plan[ROOT] != 0;
        Bundle origin = page == Page.TEXT_SIZE ? sizeOrigin : null;
        Runnable backAction = origin != null ? () -> restore(origin)
            : plan[BACK_ANIMATIONS] != 0 ? this::animations : this::show;
        PageDialog dialog = new PageDialog(page);
        h.popup = dialog;
        Window w = dialog.getWindow();
        w.setBackgroundDrawable(new ColorDrawable(background));
        w.setStatusBarColor(background);
        w.setNavigationBarColor(background);
        w.setWindowAnimations(0);
        int flags =
            dark ? 0 : View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR | View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR;
        w.getDecorView().setSystemUiVisibility(flags);
        LinearLayout content = h.column();
        if (Build.VERSION.SDK_INT >= 30) {
            w.setDecorFitsSystemWindows(false);
            content.setOnApplyWindowInsetsListener((v, i) -> {
                android.graphics.Insets safe =
                    i.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout());
                v.setPadding(safe.left, safe.top, safe.right, safe.bottom);
                return i;
            });
        }
        if (!root) {
            FrameLayout nav = toolbar = new FrameLayout(h);
            TextView title = text(name, 16, true);
            title.setSingleLine();
            title.setEllipsize(TextUtils.TruncateAt.END);
            title.setPadding(px[TITLE_PAD], 0, px[TITLE_PAD], 0);
            title.setGravity(Gravity.CENTER);
            nav.addView(title, -1, -1);
            float[] art = drawing(h.density).art;
            View back = new View(h) {
                final Paint pen = new Paint(Paint.ANTI_ALIAS_FLAG);
                @Override protected void onDraw(Canvas canvas) {
                    canvas.translate(getWidth() / 2f, getHeight() / 2f);
                    canvas.scale(getLayoutDirection() == LAYOUT_DIRECTION_RTL ? -h.density : h.density, h.density);
                    pen.setStrokeWidth(art[BACK_ART]);
                    pen.setStrokeCap(Paint.Cap.ROUND);
                    pen.setColor(ink);
                    drawPair(canvas, pen, art, BACK_ART + 1);
                }
            };
            back.setBackground(new RippleDrawable(ColorStateList.valueOf(0x337f7f85), h.rounded(fill, 20), null));
            back.setElevation(px[BACK_LIFT]);
            back.setFocusable(true);
            back.setContentDescription("Back");
            back.setOnClickListener(v -> backAction.run());
            FrameLayout.LayoutParams leading = new FrameLayout.LayoutParams(px[BAR_BUTTON_SIZE], px[BAR_BUTTON_SIZE],
                Gravity.CENTER_VERTICAL | Gravity.START);
            leading.setMarginStart(px[ROW_PAD]);
            nav.addView(back, leading);
            content.addView(nav, -1, px[BAR_HEIGHT]);
            dialog.setOnKeyListener((d, key, e) -> {
                if (key != KeyEvent.KEYCODE_BACK)
                    return false;
                if (e.getAction() == KeyEvent.ACTION_UP && !e.isCanceled())
                    backAction.run();
                return true;
            });
            dialog.setOnCancelListener(d -> {
                if (h.popup == dialog && !h.isFinishing() && !h.isDestroyed())
                    backAction.run();
            });
        }
        ScrollView scroll = dialog.scroll;
        scroll.setClipToPadding(false);
        scroll.setVerticalScrollBarEnabled(false);
        int margin = layout[MARGIN];
        scroll.setPadding(margin, plan[TOP], margin, plan[BOTTOM]);
        stack = h.column();
        scroll.addView(stack);
        if (root)
            navigation(content, scroll);
        else
            content.addView(scroll, -1, -1);
        content.setLayoutDirection(h.language.direction);
        int direction=h.language.direction==View.LAYOUT_DIRECTION_RTL ? -1 : 1;
        SpringMotion.enter(content,root ? 0 : direction*dp(44),root ? dp(18) : 0,1,SpringMotion.CRISP);
        dialog.setContentView(content);
        dialog.show();
        w.setLayout(-1, -1);
        if (root) {
            int saved = plan[SAVED];
            scroll.post(() -> scroll.scrollTo(0, saved));
        }
        dialog.setOnDismissListener(d -> {
            if (h.popup == dialog)
                h.popup = null;
        });
    }

    private void navigation(LinearLayout content, ScrollView scroll) {
        FrameLayout frame = new FrameLayout(h);
        content.addView(frame, -1, -1);
        // Capture the whole viewport, including the list's scroll transform
        // and toolbar fades. The lens itself must never be in its own input.
        FrameLayout backdrop = new FrameLayout(h);
        backdrop.setBackgroundColor(background);
        frame.addView(backdrop, -1, -1);
        backdrop.addView(scroll, -1, -1);
        View shade = new View(h);
        shade.setBackground(new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
            new int[] {background, theme[FADE]}));
        backdrop.addView(shade, -1, px[SHADE_HEIGHT]);
        TextView compact = text(functionsSelected ? "Functions" : "Settings", 14, true);
        compact.setGravity(Gravity.CENTER);
        compact.setAlpha(0);
        compact.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
        backdrop.addView(compact, -1, px[SHADE_HEIGHT]);
        View fade = new View(h);
        fade.setBackground(new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
            new int[] {theme[FADE], background}));
        backdrop.addView(fade, new FrameLayout.LayoutParams(-1, px[FADE_HEIGHT], Gravity.BOTTOM));

        LinearLayout nav = new LinearLayout(h);
        int pad = plan[NAV_PAD], height = plan[NAV_HEIGHT];
        FrameLayout.LayoutParams dock = new FrameLayout.LayoutParams(layout[NAV_WIDTH], height,
            Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL);
        dock.bottomMargin = px[ROW_PAD];
        nav.setPadding(pad, pad, pad, pad);
        nav.setElevation(px[NAV_LIFT]);
        nav.setClickable(true);
        int tint = theme[TINT];
        boolean glass = h.glass.enabled && h.blur() && h.glass.controls();
        GradientDrawable pane = glass ? GlassPane.navigation(h, nav, backdrop, tint, height / 2f)
                                      : h.rounded(theme[PANE], 32);
        pane.setStroke(plan[NAV_STROKE], theme[STROKE]);
        if (h.aero()) LiteFinish.coat(pane, !dark, h.density);
        nav.setBackground(pane);
        frame.addView(nav, dock);

        LinearLayout pages = stack;
        LinearLayout settings = h.column(), functions = h.column();
        pages.addView(settings, -1, -2);
        pages.addView(functions, -1, -2);
        settings.setVisibility(functionsSelected ? View.GONE : View.VISIBLE);
        functions.setVisibility(functionsSelected ? View.VISIBLE : View.GONE);
        functions(functions);
        stack = settings;

        View main = tab("Settings", true), tools = tab("Functions", false);
        nav.addView(main, new LinearLayout.LayoutParams(0, -1, 1));
        nav.addView(tools, new LinearLayout.LayoutParams(0, -1, 1));
        main.setSelected(!functionsSelected);
        tools.setSelected(functionsSelected);
        int titleInset = plan[TITLE_INSET];
        Runnable updateTitle = () -> {
            View heading = (functionsSelected ? functions : settings).getChildAt(0);
            if (heading == null || heading.getHeight() == 0)
                return;
            boolean visible = scroll.getPaddingTop() + heading.getBottom() - scroll.getScrollY()
                <= shade.getHeight() - titleInset;
            if (visible == compact.isSelected())
                return;
            compact.setSelected(visible);
            SpringMotion.fade(compact, visible ? 1 : 0, 200, null);
        };
        scroll.setOnScrollChangeListener((v, x, y, px, py) -> {
            if (main.isSelected())
                position = y;
            else
                toolsPosition = y;
            updateTitle.run();
        });
        // Page geometry has already been consumed. Only these four scratch
        // words change when switching tabs, and callbacks capture the values.
        int[] tabPlan = plan;
        View.OnClickListener select = v -> {
            if (v.isSelected())
                return;
            boolean home = v == main;
            planTab(tabPlan, home, position, toolsPosition);
            int restore = tabPlan[0], ltr = tabPlan[1], rtl = tabPlan[2];
            functionsSelected = tabPlan[3] != 0;
            h.fromFunctions = functionsSelected;
            compact.setText(h.tr(home ? "Settings" : "Functions"));
            main.setSelected(home);
            tools.setSelected(functionsSelected);
            settings.setVisibility(home ? View.VISIBLE : View.GONE);
            functions.setVisibility(home ? View.GONE : View.VISIBLE);
            pages.getViewTreeObserver().addOnPreDrawListener(new ViewTreeObserver.OnPreDrawListener() {
                public boolean onPreDraw() {
                    pages.getViewTreeObserver().removeOnPreDrawListener(this);
                    if (v.isSelected()) {
                        scroll.scrollTo(0, restore);
                        updateTitle.run();
                        if (!h.reduced) {
                            View entering = home ? settings : functions;
                            entering.animate().cancel();
                            float sign = pages.getLayoutDirection() == View.LAYOUT_DIRECTION_RTL ? rtl : ltr;
                            entering.setTranslationX(sign * scroll.getWidth());
                            entering.animate().translationX(0).setDuration(300)
                                .setUpdateListener(a -> {
                                    if (pane instanceof GlassPane) ((GlassPane) pane).onScrollChanged();
                                })
                                .setInterpolator(SpringMotion.TIMING).start();
                        }
                        if (pane instanceof GlassPane)
                            ((GlassPane) pane).onScrollChanged();
                    }
                    return true;
                }
            });
        };
        SpringMotion.press(main,.05f);
        SpringMotion.press(tools,.05f);
        main.setOnClickListener(select);
        tools.setOnClickListener(select);
    }

    private void functions(LinearLayout page) {
        page.addView(text("Functions", 28, true));
        TextView heading = text("LAUNCHER FUNCTIONS", 14, true);
        heading.setTextColor(muted);
        heading.setPadding(0, px[HEADING_TOP], 0, px[INNER_GAP]);
        page.addView(heading);
        HorizontalScrollView strip = new SpringScroll.Row(h);
        strip.setHorizontalScrollBarEnabled(false);
        LinearLayout columns = new LinearLayout(h);
        strip.addView(columns);
        page.addView(strip, -1, -2);
        strip.setOnScrollChangeListener((v, x, y, oldX, oldY) -> functionColumn = x);
        if (functionsSelected)
            strip.post(() -> strip.scrollTo(functionColumn, 0));
        int width = layout[FUNCTION_WIDTH];
        LinearLayout first = h.column(), second = h.column();
        columns.addView(first, width, -2);
        columns.addView(second, width, -2);
        // miniIcon is the original shortcut-table icon even after a user
        // changes its artwork. First visible match in app order wins.
        android.util.ArrayMap<String, Home.Item> icons = new android.util.ArrayMap<>();
        for (Home.Item app : h.apps) {
            String key = app.mini ? app.miniIcon : app.style;
            if (key != null && !key.isEmpty() && !icons.containsKey(key) && h.visible(app))
                icons.put(key, app);
        }
        function(first, icons, "Control Center", "Control everything easily in one place",
            "ic_control_center", () -> ControlSettings.show(h));
        function(first, icons, "Theme", "Style your screen", "ic_theme_pack", h.glass::panel);
        function(first, icons, "Wallpaper", "Make screens uniquely yours", "ic_appearance", h::appearance);
        function(plan[CALCULATOR_SECOND] != 0 ? second : first, icons, "Calculator", "Easy to use for daily math tasks",
            "calculator_icon", () -> h.safe(new Intent(h, Calculator.class)));
        if (plan[CHANGE_ICON] != 0)
            function(first, icons, "Change App Icon", "Use an image or an icon style",
                "ic_change_app_icon_settings", () -> choose(true));
        function(second, icons, "App Lock", "Use your device lock to protect apps", "ic_app_lock", h.guard::panel);
    }

    private void function(LinearLayout column, android.util.ArrayMap<String, Home.Item> icons,
            String title, String detail, String icon, Runnable open) {
        LinearLayout row = new LinearLayout(h);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setPaddingRelative(0, 0, px[ROW_PAD], 0);
        Home.Item app = icons.get(icon);
        Home.Tile art = app == null ? null : h.new Tile();
        if (art != null) art.item = app;
        row.addView(art != null ? art : image(icon, HERO), plan[HERO+1], plan[HERO+1]);
        LinearLayout labels = h.column();
        labels.setPaddingRelative(px[INNER_GAP], 0, 0, 0);
        TextView name = text(title, 18, true);
        TextView des = text(detail, 13, false);
        des.setTextColor(muted);
        name.setSingleLine();
        des.setSingleLine();
        name.setEllipsize(TextUtils.TruncateAt.END);
        des.setEllipsize(TextUtils.TruncateAt.END);
        labels.addView(name, -1, -2);
        labels.addView(des, -1, -2);
        row.addView(labels, new LinearLayout.LayoutParams(0, -2, 1));
        row.setBackground(new RippleDrawable(ColorStateList.valueOf(0x337f7f85), null,
            h.rounded(Color.WHITE, 14)));
        row.setOnClickListener(v -> open.run());
        SpringMotion.press(row,.04f);
        column.addView(row, -1, px[FUNCTION_HEIGHT]);
        View line = new View(h);
        line.setBackgroundColor(rule);
        LinearLayout.LayoutParams inset = new LinearLayout.LayoutParams(-1, px[HAIRLINE]);
        inset.setMarginStart(px[FUNCTION_INSET]);
        inset.setMarginEnd(px[ROW_PAD]);
        column.addView(line, inset);
    }

    private static Path layerPath(float[] art) {
        Path path = new Path();
        path.moveTo(art[LAYERS_ART], art[LAYERS_ART + 1]);
        for (int i = LAYERS_ART + 2; i < STRIPES_ART; i += 2)
            path.lineTo(art[i], art[i+1]);
        path.close();
        return path;
    }

    private View tab(String label, boolean settings) {
        TextView caption = text(label, 12, false);
        LinearLayout button = new LinearLayout(h) {
            @Override public void setSelected(boolean selected) {
                super.setSelected(selected);
                caption.setTextSize(android.util.TypedValue.COMPLEX_UNIT_DIP, selected ? 14 : 12);
            }
        };
        button.setOrientation(LinearLayout.VERTICAL);
        button.setGravity(Gravity.CENTER);
        button.setFocusable(true);
        button.setContentDescription(label);
        StateListDrawable pill = new StateListDrawable();
        pill.addState(new int[] {android.R.attr.state_selected},
            h.rounded(theme[SELECTED], 28));
        pill.addState(new int[0], new ColorDrawable(Color.TRANSPARENT));
        button.setBackground(pill);
        ColorStateList colors = new ColorStateList(new int[][] {{android.R.attr.state_selected}, {}},
            new int[] {h.look.color(Look.ACCENT), ink});
        int local = h.getResources().getIdentifier(settings ? "local_ic_settings_nav" : "local_ic_function_nav",
            "drawable", h.getPackageName());
        View icon;
        if (local != 0) {
            ImageView image = new ImageView(h);
            image.setImageResource(local);
            image.setImageTintList(colors);
            image.setScaleType(ImageView.ScaleType.FIT_CENTER);
            icon = image;
        } else icon = new View(h) {
            final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
            final float[] art = drawing(h.density).art;
            final Path layers = settings ? null : layerPath(art);
            @Override protected void onDraw(Canvas c) {
                c.translate(getWidth() / 2f, getHeight() / 2f);
                c.scale(h.density, h.density);
                paint.setColor(isSelected() ? h.look.color(Look.ACCENT) : ink);
                if (settings) {
                    paint.setStyle(Paint.Style.STROKE);
                    int k = GEAR_ART;
                    paint.setStrokeWidth(art[k]);
                    c.drawCircle(0, 0, art[k+1], paint);
                    paint.setStyle(Paint.Style.FILL);
                    for (int i = 0; i < px[GEAR_TEETH]; ++i) {
                        c.drawRoundRect(art[k+2], art[k+3], art[k+4], art[k+5], art[k+6], art[k+6], paint);
                        c.rotate(art[k+7]);
                    }
                } else {
                    paint.setStyle(Paint.Style.FILL);
                    c.drawPath(layers, paint);
                    paint.setStrokeWidth(art[STRIPES_ART]);
                    drawPair(c, paint, art, STRIPES_ART + 1);
                    drawPair(c, paint, art, STRIPES_ART + 7);
                }
            }
        };
        button.addView(icon, px[NAV_ICON], px[NAV_ICON]);
        caption.setGravity(Gravity.CENTER);
        caption.setIncludeFontPadding(false);
        caption.setSingleLine();
        caption.setTextColor(colors);
        caption.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
        // Keep a common baseline area so selection never displaces the icons.
        LinearLayout.LayoutParams labelBox = new LinearLayout.LayoutParams(-1, px[NAV_LABEL]);
        labelBox.topMargin = px[HAIRLINE];
        button.addView(caption, labelBox);
        return button;
    }
    private void section(String title) {
        if (title != null) {
            TextView t = text(title, 14, false);
            t.setTextColor(muted);
            t.setPadding(px[ROW_PAD], px[stack.getChildCount() == 0 ? INNER_GAP : SECTION_GAP], 0, px[INNER_GAP]);
            stack.addView(t);
        }
        block = h.column();
        block.setBackground(h.rounded(fill, 24));
        block.setClipToOutline(true);
        stack.addView(block, -1, -2);
    }
    private void divider(boolean icon) {
        if (block.getChildCount() == 0)
            return;
        View line = new View(h);
        line.setBackgroundColor(icon ? 0x3c3c435c : rule);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, 1);
        lp.setMarginStart(plan[icon ? ICON_INSET : TEXT_INSET]);
        block.addView(line, lp);
    }
    private View image(String id, int style) {
        int res = h.getResources().getIdentifier("local_" + id, "drawable", h.getPackageName());
        if (res != 0) {
            ImageView img = new ImageView(h);
            img.setImageResource(res);
            img.setScaleType(ImageView.ScaleType.FIT_CENTER);
            return img;
        }
        if (id.equals("language") || id.equals("label_size")) {
            boolean language = id.equals("language");
            TextView glyph = language ? text("文 A", 12, true) : text("Aa", 18, true);
            glyph.setTextColor(Color.WHITE);
            glyph.setBackground(h.rounded(language ? 0xff3479ec : 0xff5552c5, 8));
            glyph.setGravity(Gravity.CENTER);
            glyph.setLetterSpacing(-.05f);
            return glyph;
        }
        if (id.equals("search")) {
            ImageView lens = new ImageView(h);
            lens.setImageResource(R.drawable.search);
            lens.setColorFilter(Color.WHITE);
            lens.setScaleType(ImageView.ScaleType.CENTER_INSIDE);
            lens.setBackground(h.rounded(h.look.color(Look.ACCENT), 8));
            return lens;
        }
        if (id.equals("icon_logo_rounded")) {
            for (Home.Item item : h.apps)
                if (item.component.getClassName().equals("HomeSettings")) {
                    Home.Tile tile = h.new Tile();
                    tile.item = item;
                    return tile;
                }
        }
        int edge = plan[style+4];
        // Several menu rows use the same generated icon. Only share the
        // pixels within this construction pass, never the drawable or View.
        android.util.ArrayMap<String, Bitmap> batch = style == HERO ? largeIcons : menuIcons;
        Bitmap bitmap = batch.get(id);
        if (bitmap == null) {
            bitmap = Bitmap.createBitmap(edge, edge, Bitmap.Config.ARGB_8888);
            batch.put(id, bitmap);
        }
        ImageView glyph = new ImageView(h);
        GradientDrawable mask = new GradientDrawable();
        mask.setColor(Color.WHITE);
        mask.setCornerRadius(plan[style+5]);
        glyph.setBackground(mask);
        glyph.setClipToOutline(true);
        glyph.setImageBitmap(bitmap);
        glyph.setScaleType(ImageView.ScaleType.FIT_XY);
        return glyph;
    }
    private void paintMenu() {
        int n = menuIcons.size() + largeIcons.size();
        if (n == 0) return;
        String[] names = new String[n];
        Bitmap[] images = new Bitmap[n];
        for (int i = 0; i < n; ++i) {
            boolean large = i >= menuIcons.size();
            android.util.ArrayMap<String, Bitmap> batch = large ? largeIcons : menuIcons;
            int j = large ? i - menuIcons.size() : i;
            names[i] = batch.keyAt(j);
            images[i] = batch.valueAt(j);
        }
        paintMenu(images, names);
    }
    private void item(String title, String icon, Runnable action) {
        item(title, icon, action, NORMAL, false);
    }
    private void item(String title, String icon, Runnable action, int style, boolean badgeVisible) {
        boolean hero = style == HERO;
        divider(icon != null);
        LinearLayout row = new LinearLayout(h);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setPadding(px[ROW_PAD], 0, px[ROW_PAD], 0);
        row.setMinimumHeight(plan[icon == null ? TEXT_HEIGHT : style]);
        row.setBackground(
            new RippleDrawable(ColorStateList.valueOf(0x447f7f85), null, new ColorDrawable(Color.WHITE)));
        if (icon != null) {
            int edge = plan[style+1];
            row.addView(image(icon, style), edge, edge);
            row.addView(new Space(h), plan[style+2], 1);
        }
        LinearLayout labels = h.column();
        TextView name = text(title, plan[style+3], hero);
        if (badgeVisible) {
            LinearLayout line = new LinearLayout(h);
            line.setGravity(Gravity.CENTER_VERTICAL);
            line.addView(name);
            TextView badge = text("New", 10, false);
            badge.setTextColor(Color.WHITE);
            badge.setPadding(px[BADGE_X], px[BADGE_Y], px[BADGE_X], px[BADGE_Y]);
            badge.setBackground(h.rounded(0xffff2121, 12));
            line.addView(new Space(h), px[BADGE_Y], 1);
            line.addView(badge);
            labels.addView(line);
        } else {
            labels.addView(name);
        }
        if (hero) {
            TextView desc = text("Set up your Home screen", 12, false);
            desc.setTextColor(muted);
            labels.addView(desc);
        }
        row.addView(labels, new LinearLayout.LayoutParams(0, -2, 1));
        TextView arrow = text(h.language.direction == View.LAYOUT_DIRECTION_RTL ? "‹" : "›", 24, false);
        arrow.setTextColor(muted);
        arrow.setGravity(Gravity.CENTER);
        row.addView(arrow, px[ROW_PAD], -2);
        row.setOnClickListener(v -> action.run());
        block.addView(row, -1, -2);
    }
    private Switch option(String title, String key, boolean value) {
        divider(false);
        h.toggle(block, title, key, value);
        Switch s = (Switch) block.getChildAt(block.getChildCount() - 1);
        return styleSwitch(s);
    }
    private Switch styleSwitch(Switch s) {
        return bindSwitch(s, theme, px);
    }
    static Switch styleSwitch(Home h, Switch s, int[] theme) {
        return bindSwitch(s, theme, drawing(h.density).px);
    }
    private static Switch bindSwitch(Switch s, int[] theme, int[] px) {
        s.setMinHeight(px[ROW_HEIGHT]);
        s.setTextSize(android.util.TypedValue.COMPLEX_UNIT_DIP, 16);
        s.setTextColor(theme[0]);
        s.setPadding(px[ROW_PAD], 0, px[ROW_PAD], 0);
        s.setSwitchPadding(px[SWITCH_GAP]);
        s.setSplitTrack(false);
        int[][] states = {{android.R.attr.state_checked}, {}};
        GradientDrawable track = new GradientDrawable();
        track.setCornerRadius(px[TRACK_RADIUS]);
        track.setSize(px[TRACK_WIDTH], px[TRACK_HEIGHT]);
        track.setColor(new ColorStateList(states, new int[] {
            theme[TRACK_ON], theme[TRACK_OFF]}));
        GradientDrawable thumb = new GradientDrawable();
        thumb.setColor(Color.WHITE);
        thumb.setCornerRadius(px[THUMB_RADIUS]);
        thumb.setSize(px[THUMB_WIDTH], px[THUMB_HEIGHT]);
        s.setTrackTintList(null);
        s.setThumbTintList(null);
        s.setTrackDrawable(track);
        s.setThumbDrawable(new InsetDrawable(thumb, px[THUMB_INSET]));
        s.setSwitchMinWidth(px[TRACK_WIDTH]);
        return s;
    }
    boolean isDefaultHome() {
        if (Build.VERSION.SDK_INT >= 29) {
            RoleManager roles = h.getSystemService(RoleManager.class);
            if (roles != null && roles.isRoleAvailable(RoleManager.ROLE_HOME)
                    && !roles.isRoleHeld(RoleManager.ROLE_HOME)) return false;
        }
        // Verify the component that actually receives the Home button.
        Intent home = new Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_HOME);
        ResolveInfo info = h.getPackageManager().resolveActivity(home, PackageManager.MATCH_DEFAULT_ONLY);
        return info != null && info.activityInfo != null
            && h.getPackageName().equals(info.activityInfo.packageName)
            && Home.class.getName().equals(info.activityInfo.name);
    }

    private void defaultPrompt(int style) {
        stack.addView(new Space(h), -1, dp(16));
        section(null);
        item("Go To Launcher", "icon_logo_rounded", h::close, style, false);
        stack.addView(new Space(h), -1, dp(24));
        section(null);
        TextView title = text("Select Default Launcher", 16, true);
        title.setPadding(dp(16), dp(16), dp(16), 0);
        block.addView(title);
        TextView description = text("Choose GlassyAss as your Home app to return here from other apps.", 14, false);
        description.setTextColor(theme[DETAIL]);
        description.setPadding(dp(16), 0, dp(16), dp(8));
        block.addView(description);
        divider(false);
        TextView action = text("Set as default", 16, false);
        action.setGravity(Gravity.CENTER);
        action.setPadding(dp(8), dp(8), dp(8), dp(8));
        action.setTextColor(Color.WHITE);
        action.setBackground(new RippleDrawable(ColorStateList.valueOf(0x33ffffff),
            h.rounded(h.look.color(Look.ACCENT), 40), null));
        action.setOnClickListener(v -> h.chooseDefault());
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, -2);
        lp.setMargins(dp(16), dp(16), dp(16), dp(16));
        block.addView(action, lp);
    }

    void restore() {
        functionsSelected = h.fromFunctions;
        show();
    }
    void show() {
        h.fromFunctions = functionsSelected;
        menuIcons = new android.util.ArrayMap<>();
        largeIcons = new android.util.ArrayMap<>();
        try {
            open("Settings", Page.ROOT);
            stack.addView(text("Settings", 28, true));
            Entry[] entries = Entry.values();
            int[] rows = new int[3 * entries.length];
            int count = planRows(rows, isDefaultHome(), h.themed, h.prefs.getBoolean("styleSeen", false),
                Updates.state(h).getInt("ready", 0));
            for (int i = 0; count-- > 0;) {
                Entry entry = entries[rows[i++]];
                switch (rows[i++]) {
                case 1: section("General"); break;
                case 2: section("App Functions Settings"); break;
                case 3: section("Launcher"); break;
                }
                bindEntry(entry, rows[i++]);
            }
            // Both lists have been bound. Fill the shared bitmaps before the
            // first traversal and release the construction maps immediately.
            paintMenu();
        } finally {
            menuIcons = largeIcons = null;
        }
        String version = "GlassyAss";
        try {
            android.content.pm.PackageInfo app = h.getPackageManager().getPackageInfo(h.getPackageName(), 0);
            version += "  ·  App version " + app.versionName + "-" + app.versionCode;
        } catch (PackageManager.NameNotFoundException ignored) {}
        TextView foot = text(version, 14, false);
        foot.setGravity(Gravity.CENTER);
        foot.setTextColor(muted);
        foot.setPadding(0, dp(24), 0, 0);
        stack.addView(foot);
    }
    private void bindEntry(Entry entry, int style) {
        switch (entry) {
        case PROMPT: defaultPrompt(style); break;
        case CUSTOMIZE: item("Customize", "ic_appearance", () -> new Customize(h).show()); break;
        case GUIDE:
            item("Welcome Guide", "icon_logo_rounded", () -> Welcome.show(h), style, false);
            item("Language", "language", () -> Welcome.language(h));
            break;
        case DEFAULT: item("Select Default Launcher", "ic_set_default", h::chooseDefault); break;
        case OPTIONS: item("General", "ic_settings_icon", this::general); break;
        case LABELS: item("Flexible Text Size", "label_size", () -> { sizeOrigin = null; textSize(); }); break;
        case CHANGE: item("Change App Icon", "ic_change_app_icon_settings", () -> choose(true)); break;
        case HOME_STYLE: item("Homescreen Style", "ic_homescreen_style", this::style, NORMAL, style != 0); break;
        case SCREEN_GRID: item("Screen Grid", "ic_green_grid", this::grid); break;
        case EFFECTS: item("Page Transition", "ic_page_transition", this::transitions); break;
        case HIDDEN: item("Hidden Apps", "ic_hidden_apps_settings", h.catalog::privatePanel); break;
        case SHORTCUTS: item("Mini Apps", "ic_app_hub", this::miniApps); break;
        case LIBRARY: item("App Library", "ic_app_library_settings", h.catalog::manage); break;
        case RENAME: item("Change App Name", "ic_change_app_name_settings", () -> choose(false)); break;
        case COLORS: item("Appearance", "ic_appearance", this::appearance); break;
        case FIND: item("Search", "search", this::search); break;
        case CONTROLS: item("Control Center", "ic_control_center", () -> ControlSettings.show(h)); break;
        case LOCK: item("App Lock", "ic_app_lock", h.guard::panel); break;
        case GLASS:
            item("Liquid Glass", "ic_appearance", () -> GlassEditor.open(h, this::restore));
            item("Rendering", "ic_green_grid", h.glass::panel);
            break;
        case RELEASES:
            item(style != 0 ? "Launcher updates · Ready" : "Launcher updates",
                "ic_force_reload_settings", this::updates);
            break;
        case MOTION: item("App Animations", "ic_app_animation_settings", this::animations); break;
        case RELOAD:
            item("Force Reload", "ic_force_reload_settings", () -> {
                h.close();
                h.scan();
            });
            break;
        case RESTORE: item("Restore Home Layout", "ic_homescreen_style", h::restoreLayout); break;
        }
    }
    void miniApps() {
        open("Mini Apps", Page.MINI);
        note("Choose which built-in shortcuts appear on Home, in App Library and in search. Your installed apps stay separate.");
        section("Shortcuts");
        LinearLayout actions = new LinearLayout(h);
        stack.addView(actions, -1, -2);
        TextView hide = bulkAction(actions, "Hide All");
        TextView show = bulkAction(actions, "Show All");
        java.util.ArrayList<Switch> toggles = new java.util.ArrayList<>();
        for (Home.Item app : h.apps) {
            if (!app.mini) continue;
            divider(false);
            Switch s = styleSwitch(new Switch(h));
            s.setTypeface(h.art.font);
            s.setText(app.name);
            s.setMaxLines(2);
            s.setEllipsize(TextUtils.TruncateAt.END);
            s.setMinHeight(px[MINI_HEIGHT]);
            if (app.image != null) {
                BitmapDrawable icon = new BitmapDrawable(h.getResources(), app.image);
                icon.setBounds(0, 0, px[MINI_ICON], px[MINI_ICON]);
                s.setCompoundDrawablesRelative(icon, null, null, null);
                s.setCompoundDrawablePadding(px[DETAIL_PAD]);
            }
            s.setChecked(!app.miniHidden);
            s.setTag(app);
            toggles.add(s);
            block.addView(s, -1, -2);
        }
        byte[] states = new byte[toggles.size()];
        float[] alpha = new float[2];
        Runnable refresh = () -> {
            for (int i = 0; i < states.length; ++i) {
                Switch s = toggles.get(i);
                states[i] = (byte) ((((Home.Item) s.getTag()).miniHidden ? 1 : 0) | (s.isChecked() ? 2 : 0));
            }
            int enabled = shortcutChanges(states, alpha);
            for (int i = 0; i < states.length; ++i)
                if (states[i] != 0) toggles.get(i).setChecked(states[i] > 0);
            hide.setEnabled((enabled & 1) != 0);
            show.setEnabled((enabled & 2) != 0);
            hide.setAlpha(alpha[0]);
            show.setAlpha(alpha[1]);
        };
        CompoundButton.OnCheckedChangeListener changed = (v, checked) -> {
            Home.Item app = (Home.Item) v.getTag();
            if (checked == !app.miniHidden) return; // Already applied by a bulk action.
            h.miniVisible(app, checked);
            refresh.run();
        };
        for (Switch toggle : toggles) toggle.setOnCheckedChangeListener(changed);
        hide.setOnClickListener(v -> { h.miniVisible(null, false); refresh.run(); });
        show.setOnClickListener(v -> { h.miniVisible(null, true); refresh.run(); });
        refresh.run();
        note("To return here even with Settings Launcher hidden, hold a blank area on Home and choose Edit → Mini Apps.");
    }
    private TextView bulkAction(LinearLayout actions, String label) {
        TextView v = text(label, 16, true);
        v.setGravity(Gravity.CENTER);
        v.setBackground(new RippleDrawable(ColorStateList.valueOf(0x337f7f85), h.rounded(fill, 22), null));
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(0, px[ROW_HEIGHT], 1);
        p.topMargin = px[ACTION_MARGIN];
        if (actions.getChildCount() > 0) p.setMarginStart(px[DETAIL_PAD]);
        actions.addView(v, p);
        return v;
    }
    private void updates() {
        open("Launcher updates", Page.UPDATES);
        if (!Updates.official(h)) {
            note("Local build. Update with an APK signed by the same key to keep your layout. "
                + "GitHub releases use a separate key.");
            return;
        }
        section("GitHub releases");
        Switch auto = option("Automatic updates", Updates.AUTO, h.prefs.getBoolean(Updates.AUTO, true));
        auto.setOnCheckedChangeListener((v, on) -> {
            h.prefs.edit().putBoolean(Updates.AUTO, on).apply();
            Updates.schedule(h);
        });
        note("Checks hourly when idle on an unmetered network with enough battery. "
            + "Android may ask you to approve installation.");
        section(null);
        item("Check now", null, () -> Updates.checkNow(h));
        SharedPreferences state = Updates.state(h);
        item("Install update", null, () -> Updates.installNow(h));
        View install = block.getChildAt(block.getChildCount() - 1);
        TextView status = note("");
        status.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);
        status.addOnAttachStateChangeListener(new View.OnAttachStateChangeListener() {
            final SharedPreferences.OnSharedPreferenceChangeListener changed = (p, key) -> {
                status.setText(p.getString("status", "Check now to download the latest build."));
                install.setVisibility(p.getInt("ready", 0) > 0 ? View.VISIBLE : View.GONE);
            };
            public void onViewAttachedToWindow(View v) {
                state.registerOnSharedPreferenceChangeListener(changed);
                changed.onSharedPreferenceChanged(state, null);
            }
            public void onViewDetachedFromWindow(View v) {
                state.unregisterOnSharedPreferenceChangeListener(changed);
            }
        });
    }
    void choose(boolean icons) {
        open(icons ? "Change App Icon" : "Change App Name", icons ? Page.ICON : Page.NAME);
        section("Apps");
        for (Home.Item app : h.apps)
            if (h.visible(app)) {
                divider(false);
                LinearLayout row = new LinearLayout(h);
                row.setGravity(Gravity.CENTER_VERTICAL);
                row.setPadding(plan[APP_PAD], 0, plan[APP_PAD], 0);
                Home.Tile tile = h.new Tile();
                tile.item = app;
                int edge = plan[ICON_EDGE];
                LinearLayout.LayoutParams icon = new LinearLayout.LayoutParams(edge, edge);
                icon.setMarginEnd(plan[APP_GAP]);
                row.addView(tile, icon);
                TextView label = text("", 16, false);
                label.setText(app.name);
                label.setSingleLine();
                label.setEllipsize(TextUtils.TruncateAt.END);
                row.addView(label, new LinearLayout.LayoutParams(0, -2, 1));
                row.setOnClickListener(v -> {
                    if (icons)
                        h.art.choose(h, app);
                    else
                        h.catalog.renameApp(app);
                });
                block.addView(row, -1, plan[APP_HEIGHT]);
            }
    }
    static void applyNavigation(Home h) {
        if (!h.prefs.contains("full_screen_option"))
            return;
        boolean hide = h.prefs.getBoolean("full_screen_option", false);
        Window window = h.getWindow();
        if (Build.VERSION.SDK_INT >= 30) {
            WindowInsetsController bars = window.getInsetsController();
            if (bars != null) {
                if (hide)
                    bars.hide(WindowInsets.Type.navigationBars());
                else
                    bars.show(WindowInsets.Type.navigationBars());
            }
        } else {
            View decor = window.getDecorView();
            int old = decor.getSystemUiVisibility();
            int mask = View.SYSTEM_UI_FLAG_IMMERSIVE | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION;
            decor.setSystemUiVisibility(hide ? old | mask : old & ~mask);
        }
    }

    void general() {
        open("General", Page.GENERAL);
        section("Options");
        Switch nav = option("Hide Navigation", "full_screen_option",
            h.prefs.getBoolean("full_screen_option", false));
        nav.setOnCheckedChangeListener((v, checked) -> {
            h.prefs.edit().putBoolean("full_screen_option", checked).apply();
            applyNavigation(h);
        });
        String rotation = org.glassyass.launcher.legacy.Workspace.ROTATE;
        Switch landscape = option("Allow landscape", rotation, h.prefs.getBoolean(rotation, false));
        landscape.setOnCheckedChangeListener((v, enabled) -> {
            h.prefs.edit().putBoolean(rotation, enabled).apply();
            org.glassyass.launcher.legacy.Workspace.applyOrientation(h.owner());
        });
        option("Auto Arrange Home Screen", "arrange", h.prefs.getBoolean("arrange", false));
        if (h.lite()) item("Rendering", null, h.glass::panel);
        else option("Blur effect", "blur", h.prefs.getBoolean("blur", true));
        sizeControls();
        section("GlassyAss");
        option("Add new apps to Home", "add", h.prefs.getBoolean("add", true));
    }

    private void openSizes() {
        sizeOrigin = save(h.popup);
        textSize();
    }

    private void textSize() {
        open("Flexible Text Size", Page.TEXT_SIZE);
        sizeControls();
    }

    private SeekBar sizeSlider(String name, TextView percent, int range, int position) {
        LinearLayout row = new LinearLayout(h);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setPadding(px[ROW_PAD], px[SLIDER_TOP], px[ROW_PAD], 0);
        row.addView(text(name, 16, false), new LinearLayout.LayoutParams(0, -2, 1));
        percent.setTextColor(muted);
        row.addView(percent);
        block.addView(row, -1, -2);
        SeekBar bar = new SeekBar(h);
        bar.setMax(range);
        bar.setProgress(position);
        bar.setContentDescription(h.tr(name));
        ColorStateList tint = ColorStateList.valueOf(h.look.color(Look.ACCENT));
        bar.setProgressBackgroundTintList(ColorStateList.valueOf(dark ? 0xff545459 : 0xffd1d1d6));
        bar.setProgressTintList(tint);
        bar.setThumbTintList(tint);
        block.addView(bar, -1, px[ROW_HEIGHT]);
        return bar;
    }

    private void sizeControls() {
        section("Change App Size");
        Switch hide = option("Hide app name", "labels", !h.labels);
        Switch flexible = option("Flexible Text Size", "flexible", h.prefs.getBoolean("flexible", true));
        divider(false);

        int pitch = layout[PITCH];
        LinearLayout preview = h.column();
        preview.setGravity(Gravity.CENTER);
        preview.setBackground(h.rounded(theme[PREVIEW], 16));
        LinearLayout.LayoutParams slot = new LinearLayout.LayoutParams(-1, -2);
        slot.topMargin = slot.bottomMargin = slot.leftMargin = slot.rightMargin = px[ROW_PAD];
        preview.setPadding(0, px[DETAIL_PAD], 0, px[DETAIL_PAD]);
        preview.setMinimumHeight(pitch + px[SAMPLE_EXTRA]);
        block.addView(preview, slot);
        Home.Tile sample = h.new Tile();
        for (Home.Item app : h.apps) {
            if (!h.visible(app))
                continue;
            if (sample.item == null || app.style.equals("message_icon"))
                sample.item = app;
            if (app.style.equals("message_icon"))
                break;
        }
        preview.addView(sample);
        TextView caption = text("", 12, false);
        if (sample.item != null) caption.setText(sample.item.name);
        else caption.setText(h.tr("Settings"));
        caption.setSingleLine();
        caption.setEllipsize(TextUtils.TruncateAt.END);
        caption.setGravity(Gravity.CENTER);
        caption.setIncludeFontPadding(false);
        caption.setPadding(0, px[CAPTION_TOP], 0, 0);
        caption.setTextColor(dark ? Color.WHITE : 0xff1c1c1e);
        caption.setTypeface(h.surface.captions.getTypeface());
        preview.addView(caption, pitch, -2);
        int minimum = plan[SIZE_MIN], fontMin = plan[FONT_MIN];
        TextView value = text("", 15, true), textValue = text("", 15, true);
        SeekBar font = sizeSlider("Text size", textValue, plan[FONT_RANGE], h.look.v[Look.FONT] - fontMin);
        SeekBar slider = sizeSlider("Icon size", value, plan[SIZE_RANGE], h.percent - minimum);
        divider(false);
        TextView reset = text("Reset", 16, false);
        reset.setGravity(Gravity.CENTER);
        reset.setTextColor(h.look.color(Look.ACCENT));
        reset.setBackground(new RippleDrawable(ColorStateList.valueOf(0x447f7f85), null, new ColorDrawable(Color.WHITE)));
        block.addView(reset, -1, px[ROW_HEIGHT]);
        note("Flexible text fits the space below each Home icon. Text size also adjusts labels in folders and App Library.");
        boolean compact = layout[COMPACT] != 0;
        int shortEdge = layout[SHORT_EDGE];
        // Touch changes stay local until release. Key and accessibility
        // events commit on change. Never relayout Home on a preview refresh.
        class SizeEditor implements SeekBar.OnSeekBarChangeListener {
            final int[] sizes = new int[4];
            boolean tracking;
            void change(boolean user, boolean release) {
                ViewGroup.LayoutParams params = sample.getLayoutParams();
                int changes = sizePreview(sizes, shortEdge, pitch, h.density, compact,
                    slider.getProgress(), fontMin + font.getProgress(), !flexible.isChecked(), hide.isChecked(),
                    h.percent, h.look.v[Look.FONT], h.ptr != 0, user, tracking, release,
                    params.width, params.height, sizes[2], sizes[3]);
                if ((changes & RESIZE_SAMPLE) != 0) {
                    params.width = params.height = sizes[0];
                    sample.requestLayout();
                }
                caption.setVisibility((changes & HIDE_LABEL) != 0 ? View.GONE : View.VISIBLE);
                caption.setTextSize(android.util.TypedValue.COMPLEX_UNIT_PX, Float.intBitsToFloat(sizes[1]));
                if ((changes & ICON_VALUE) != 0) value.setText(sizes[2] + "%");
                if ((changes & FONT_VALUE) != 0) textValue.setText(sizes[3] + "%");
                if ((changes & (SAVE_ICON | SAVE_FONT)) != 0) {
                    boolean resize = (changes & SAVE_ICON) != 0;
                    SharedPreferences.Editor save = h.prefs.edit();
                    if (resize) {
                        h.percent = sizes[2];
                        save.putInt("size", h.percent);
                    }
                    if ((changes & SAVE_FONT) != 0) {
                        h.look.v[Look.FONT] = sizes[3];
                        save.putString("look", h.look.encode());
                    }
                    save.apply();
                    h.surface.layoutScene(resize);
                }
            }
            public void onStartTrackingTouch(SeekBar b) {
                tracking = true;
            }
            public void onStopTrackingTouch(SeekBar b) {
                tracking = false;
                change(false, true);
            }
            public void onProgressChanged(SeekBar b, int n, boolean user) {
                change(user, false);
            }
        }
        SizeEditor editor = new SizeEditor();
        hide.setOnCheckedChangeListener((v, checked) -> {
            h.labels = !checked;
            h.prefs.edit().putBoolean("labels", h.labels).apply();
            h.surface.layoutScene(true);
            editor.change(false, false);
        });
        flexible.setOnCheckedChangeListener((v, checked) -> {
            h.prefs.edit().putBoolean("flexible", checked).apply();
            h.surface.layoutScene(false);
            editor.change(false, false);
        });
        editor.change(false, false);
        for (SeekBar bar : new SeekBar[]{font, slider}) {
            bar.setOnTouchListener((v, event) -> {
                if (event.getActionMasked() == MotionEvent.ACTION_CANCEL)
                    bar.setProgress(bar == font ? h.look.v[Look.FONT] - fontMin : h.percent - minimum);
                return false;
            });
            bar.setOnSeekBarChangeListener(editor);
        }
        reset.setOnClickListener(v -> {
            font.setProgress(100 - fontMin);
            slider.setProgress(100 - minimum);
            editor.change(true, false);
        });
    }
    private TextView note(String message) {
        TextView detail = text(message, 14, false);
        detail.setTextColor(muted);
        detail.setPadding(px[DETAIL_PAD], px[INNER_GAP], px[DETAIL_PAD], 0);
        stack.addView(detail, -1, -2);
        return detail;
    }

    // Both pickers use two 112:200 cards with the whole column tappable.
    private interface Selection { void accept(boolean first, int mode); }
    private static final int AUTO_MODE = 10, SCHEDULED = 11,
        SYSTEM_MODE = 12, FOLLOW_SYSTEM = 13;
    private int[] picker(boolean style, boolean first, int current, Selection select) {
        float[] art = drawing(h.density).art;
        int[] cards = plan; // The page layout is complete. Only card fields are read below.
        planChoices(cards, style, dark, first, current, h.density,
            current == AUTO ? h.prefs.getInt("settingsLight", LIGHT_START) : LIGHT_START,
            current == AUTO ? h.prefs.getInt("settingsDark", DARK_START) : DARK_START);
        section(null);
        LinearLayout choices = new LinearLayout(h);
        block.addView(choices, -1, -2);
        for (int k = 0; k < AUTO_MODE;) {
            boolean left = k == 0;
            int start = cards[k++], end = cards[k++], color = cards[k++];
            boolean selected = cards[k++] != 0;
            int mode = cards[k++];
            LinearLayout column = h.column();
            column.setGravity(Gravity.CENTER_HORIZONTAL);
            column.setPaddingRelative(start, px[ROW_PAD], end, px[PICKER_BOTTOM]);
            SettingsPreview scene = new SettingsPreview(h, color, 0, false);
            scene.card(style, left);
            column.addView(scene, -1, -2);
            String name = style ? (left ? "OS 26" : "OS 18") : (left ? "Light" : "Dark");
            TextView label = text(name, 14, true);
            label.setPadding(0, px[INNER_GAP], 0, px[INNER_GAP]);
            column.addView(label);
            View tick = new View(h) {
                final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
                @Override protected void onDraw(Canvas canvas) {
                    canvas.scale(h.density, h.density);
                    paint.setStrokeWidth(art[PICK_ART]);
                    paint.setStrokeCap(Paint.Cap.ROUND);
                    paint.setStyle(isSelected() ? Paint.Style.FILL : Paint.Style.STROKE);
                    paint.setColor(isSelected() ? h.look.color(Look.ACCENT) : muted);
                    canvas.drawCircle(art[PICK_ART+1], art[PICK_ART+2], art[PICK_ART+3], paint);
                    if (isSelected()) {
                        paint.setColor(Color.WHITE);
                        paint.setStrokeWidth(art[PICK_ART+4]);
                        drawPair(canvas, paint, art, PICK_ART + 5);
                    }
                }
            };
            column.addView(tick, px[PICKER_MARK], px[PICKER_MARK]);
            column.setSelected(selected);
            column.setFocusable(true);
            column.setOnClickListener(v -> {
                choices.getChildAt(0).setSelected(left);
                choices.getChildAt(1).setSelected(!left);
                select.accept(left, mode);
            });
            choices.addView(column, new LinearLayout.LayoutParams(0, -2, 1));
        }
        return cards;
    }

    void style() {
        open("Homescreen Style", Page.STYLE);
        h.prefs.edit().putBoolean("styleSeen", true).apply();
        if (h.lite()) note("These choices apply in Full mode. Choose Rendering in Settings to change modes.");
        String modern = "Apply the modern OS 26 interface";
        String classic = "Experience the OS 18 visual style";
        TextView description = text(h.glass.enabled ? modern : classic, 14, false);
        picker(true, h.glass.enabled, INITIAL, (enabled, mode) -> {
            description.setText(enabled ? modern : classic);
            // Keep the user's recipe, fine tuning and optional icon pack intact.
            h.glass.setEnabled(enabled, false);
        });
        description.setTextColor(muted);
        description.setPadding(dp(12), dp(8), dp(12), 0);
        stack.addView(description);
        section("Home Screen");
        Switch widgets = option("Home widgets", "widgets", h.widgets);
        widgets.setOnCheckedChangeListener((v, enabled) -> {
            h.widgets = enabled;
            android.content.SharedPreferences.Editor edit = h.prefs.edit().putBoolean("widgets", enabled);
            if (enabled && h.prefs.getInt("widgetMask", 3) == 0)
                edit.putInt("widgetMask", 3);
            edit.apply();
            h.surface.layoutScene(true);
            style();
        });
        if (h.widgets) {
            for (int i = 0; i < 2; i++) {
                int slot = i;
                item(h.slots.slotTitle(i), null,
                    () -> h.slots.change(slot));
            }
        }
        item("Icon Packs", null, () -> InstalledIcons.open(h));
        item("Fonts", null, () -> LauncherFonts.open(h));
        option("Original icon pack", "icons", h.prefs.getBoolean("icons", true));
        item("Wallpaper", null, h::appearance);
        option("Moving wallpaper", "movingWallpaper", h.movingWallpaper);
        item("Liquid Glass", null, () -> GlassEditor.open(h, this::style));
        item("Flexible Text Size", null, this::openSizes);
    }
    void search() {
        open("Search Settings", Page.SEARCH);
        section("General");
        option("App Suggestions", "suggest", h.prefs.getBoolean("suggest", true));
        boolean history = h.prefs.getBoolean("recents", true);
        Switch recents = option("Search history", "recents", history);
        if (history && !"[]".equals(h.prefs.getString("history", "[]"))) {
            TextView clear = text("Clear recent results", 16, false);
            clear.setTextColor(0xffff3b30);
            clear.setGravity(Gravity.CENTER);
            clear.setOnClickListener(v -> {
                h.prefs.edit().remove("history").apply();
                clear.setVisibility(View.GONE);
            });
            stack.addView(clear, -1, dp(48));
            recents.setOnClickListener(v -> {
                if (!recents.isChecked())
                    clear.setVisibility(View.GONE);
            });
        }
        note("Only apps opened from search are remembered here. Search text stays private.");
    }

    private void setMode(int mode) {
        h.prefs.edit().putInt("settingsMode", mode).apply();
        h.refreshMode();
        appearance();
    }

    private void schedule(boolean light, int initialHour, int initialMinute) {
        String key = light ? "settingsLight" : "settingsDark";
        String time = String.format(Locale.getDefault(), "%02d:%02d", initialHour, initialMinute);
        divider(false);
        LinearLayout row = new LinearLayout(h);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setPaddingRelative(dp(16), dp(13), dp(12), dp(13));
        row.addView(text(light ? "Light Mode From" : "Dark Mode From", 14, false),
            new LinearLayout.LayoutParams(0, -2, 1));
        TextView badge = text(time, 14, false);
        badge.setTextColor(theme[DETAIL]);
        badge.setBackground(h.rounded(theme[BADGE], 8));
        badge.setPadding(dp(9), dp(6), dp(9), dp(6));
        row.addView(badge);
        block.addView(row, -1, -2);
        row.setOnClickListener(button -> {
            TimePickerDialog picker = new TimePickerDialog(h.owner(), (v, hour, minute) -> {
                int other = h.prefs.getInt(light ? "settingsDark" : "settingsLight",
                    light ? DARK_START : LIGHT_START);
                int next = scheduleTime(hour, minute, other);
                if (next < 0) {
                    Toast.makeText(h, "Choose different light and dark times", Toast.LENGTH_SHORT).show();
                    return;
                }
                h.prefs.edit().putInt(key, next).apply();
                h.refreshMode();
                appearance();
            }, initialHour, initialMinute, true);
            picker.show();
        });
    }

    private void modeOption(String name, int choice, boolean selected) {
        stack.addView(new Space(h), -1, dp(24));
        section(null);
        Switch toggle = option(name, "settingsMode", selected);
        toggle.setMinHeight(dp(48));
        toggle.setTextSize(android.util.TypedValue.COMPLEX_UNIT_DIP, 14);
        toggle.setOnCheckedChangeListener((v, enabled) -> setMode(enabled ? choice : theme[MANUAL_MODE]));
    }

    void appearance() {
        open("Appearance", Page.APPEARANCE);
        int mode = h.prefs.getInt("settingsMode", INITIAL);
        int[] cards = picker(false, false, mode, (light, choice) -> setMode(choice));
        boolean scheduled = cards[SCHEDULED] != 0;
        modeOption("Auto", cards[AUTO_MODE], scheduled);
        note("Your interface will automatically change according to the time of day.");
        if (scheduled) {
            stack.addView(new Space(h), -1, dp(24));
            section(null);
            schedule(true, cards[14], cards[15]);
            schedule(false, cards[16], cards[17]);
            note("Schedule automatic interface changes.");
        }
        modeOption("System", cards[SYSTEM_MODE], cards[FOLLOW_SYSTEM] != 0);
        note("Your interface will be adjusted according to system settings.");
        section("Home Screen");
        item("Liquid Glass", null, () -> GlassEditor.open(h, this::appearance));
        item("Flexible Text Size", null, this::openSizes);
        item("Surface finishes & colors", null, () -> new Customize(h).materials());
        item("Wallpaper", null, h::appearance);
        option("Moving wallpaper", "movingWallpaper", h.movingWallpaper);
    }

    void grid() {
        if (h.surface.screenProfile == null) return;
        open("Screen Grid", Page.GRID);
        SettingsPreview preview = new SettingsPreview(h, theme[PREVIEW_INK], theme[PREVIEW], false);
        SettingsPreview.Grid selected = preview.new Grid();
        LinearLayout.LayoutParams size = new LinearLayout.LayoutParams(layout[GRID_WIDTH], layout[GRID_HEIGHT]);
        size.gravity = Gravity.CENTER_HORIZONTAL;
        size.topMargin = px[ROW_PAD];
        size.bottomMargin = px[ROW_PAD];
        stack.addView(preview, size);

        LinearLayout rows = gridTabs();
        HorizontalScrollView scroll = new SpringScroll.Row(h);
        scroll.setFillViewport(true);
        scroll.setHorizontalScrollBarEnabled(false);
        scroll.addView(rows, -2, px[ROW_HEIGHT]);
        stack.addView(scroll, -1, px[ROW_HEIGHT]);

        LinearLayout positionBar = new LinearLayout(h);
        positionBar.setGravity(Gravity.CENTER_VERTICAL);
        TextView position = text("Vertical position", 14, false);
        positionBar.addView(position);
        SeekBar offset = new SeekBar(h);
        offset.setContentDescription("Vertical position");
        offset.setMax(100);
        offset.setProgress(selected.offset);
        positionBar.addView(offset, new LinearLayout.LayoutParams(0, px[ROW_HEIGHT], 1));
        stack.addView(positionBar, -1, px[POSITION_HEIGHT]);
        TextView columns = text("Columns", 14, false);
        stack.addView(columns);
        LinearLayout cols = gridTabs();
        stack.addView(cols, -1, px[ROW_HEIGHT]);

        class GridTabs {
            // Each tab carries its stored value, selected state and Auto flag or row number.
            static final int COLUMNS = 4, WORDS = 3;
            final int[] options = new int[(COLUMNS + 10) * WORDS];
            void populate() {
                int count = gridOptions(options, selected.tabs, selected.cols);
                if (cols.getChildCount() == 0) {
                    for (int i = 0; i < COLUMNS && i < count; ++i) {
                        int at = i * WORDS, value = options[at];
                        String name = options[at + 2] != 0 ? "Auto" : String.valueOf(value);
                        gridTab(cols, name, options[at + 1] != 0, () -> {
                            selected.selectColumn(value);
                            populate();
                        });
                    }
                }
                rows.removeAllViews();
                for (int i = COLUMNS; i < count; ++i) {
                    int at = i * WORDS, value = options[at];
                    String name = selected.tabs[1] + " × " + options[at + 2];
                    gridTab(rows, name, options[at + 1] != 0, () -> {
                        selected.rows = value;
                        selected.adjust();
                    });
                }
            }
        }
        new GridTabs().populate();
        offset.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            public void onProgressChanged(SeekBar v, int value, boolean user) {
                selected.offset = value;
                selected.adjust();
            }
            public void onStartTrackingTouch(SeekBar v) {}
            public void onStopTrackingTouch(SeekBar v) {}
        });
        TextView done = text("Done", 14, true);
        done.setBackground(new RippleDrawable(ColorStateList.valueOf(0x33ffffff),
            h.rounded(h.look.color(Look.ACCENT), 20), null));
        done.setTextColor(Color.WHITE);
        done.setPadding(px[DETAIL_PAD], 0, px[DETAIL_PAD], 0);
        done.setGravity(Gravity.CENTER);
        Runnable save = () -> {
            h.columns = selected.cols;
            h.prefs.edit().putInt("columns", selected.cols).putInt("gridRows", selected.rows)
                .putInt("gridOffset", selected.offset).apply();
            h.surface.layoutScene(true);
            show();
        };
        done.setOnClickListener(v -> {
            if (selected.needsConfirmation()) {
                new android.app.AlertDialog.Builder(h.owner(), dark ? android.R.style.Theme_Material_Dialog_Alert
                    : android.R.style.Theme_Material_Light_Dialog_Alert)
                    .setTitle("Change Home Screen grid?")
                    .setMessage("Icons that no longer fit will move to the following pages.")
                    .setNegativeButton("Cancel", null)
                    .setPositiveButton("Confirm", (d, which) -> save.run()).show();
            } else save.run();
        });
        FrameLayout.LayoutParams trailing = new FrameLayout.LayoutParams(-2, px[BAR_BUTTON_SIZE],
            Gravity.END | Gravity.CENTER_VERTICAL);
        trailing.setMarginEnd(px[ACTION_MARGIN]);
        toolbar.addView(done, trailing);
    }
    private LinearLayout gridTabs() {
        LinearLayout tabs = new LinearLayout(h);
        tabs.setBackground(h.rounded(theme[TABS], 24));
        tabs.setPadding(px[TAB_PAD], px[TAB_PAD], px[TAB_PAD], px[TAB_PAD]);
        return tabs;
    }
    private void gridTab(LinearLayout parent, String name, boolean selected, Runnable choose) {
        TextView tab = text(name, 15, false);
        tab.setGravity(Gravity.CENTER);
        tab.setMinWidth(px[TAB_MIN]);
        tab.setSelected(selected);
        StateListDrawable bg = new StateListDrawable();
        bg.addState(new int[] {android.R.attr.state_selected}, h.rounded(theme[TAB], 20));
        bg.addState(new int[0], new ColorDrawable(Color.TRANSPARENT));
        tab.setBackground(bg);
        tab.setOnClickListener(v -> {
            if (v.isSelected()) return;
            for (int j = 0; j < parent.getChildCount(); j++)
                parent.getChildAt(j).setSelected(parent.getChildAt(j) == v);
            choose.run();
        });
        parent.addView(tab, new LinearLayout.LayoutParams(-2, -1, 1));
    }

    void animations() {
        open("App Animations", Page.ANIMATIONS);
        stack.addView(new Space(h), -1, dp(8));
        section(null);
        block.setBackground(h.rounded(fill, 10));
        block.setPadding(0, dp(8), 0, dp(8));
        option("Resume Animation", "unlock_animation", h.prefs.getBoolean("unlock_animation", false));
        option("Open/Close Apps Animation", "remote_animation", h.prefs.getBoolean("remote_animation", true));
        section("Motion");
        if (h.lite()) note("Frost, Aero and Fast reduce motion. Your settings apply again in Full mode.");
        else option("Reduce motion", "reduced", h.prefs.getBoolean("reduced", false));
        item("Page Transition", null, () -> transitions(Page.ANIMATION_TRANSITION));
    }
    private void transitions() {
        transitions(Page.TRANSITION);
    }
    private void transitions(Page page) {
        open("Page Transition", page);
        SettingsPreview preview = new SettingsPreview(h, theme[PREVIEW_INK], theme[PREVIEW], true);
        LinearLayout.LayoutParams size = new LinearLayout.LayoutParams(plan[EFFECT_WIDTH], plan[EFFECT_HEIGHT]);
        size.gravity = Gravity.CENTER_HORIZONTAL;
        size.topMargin = plan[EFFECT_TOP];
        size.bottomMargin = plan[EFFECT_BOTTOM];
        // Keep the preview visible as the effect list scrolls. Short landscape
        // windows need the whole page to scroll so the list remains reachable.
        if (plan[PIN] != 0) {
            LinearLayout content = (LinearLayout) toolbar.getParent();
            content.addView(preview, content.indexOfChild(toolbar) + 1, size);
        } else {
            stack.addView(preview, size);
        }
        section(null);
        String[] effects = {"Default", "Rotation", "Flip", "Zoom In", "Alpha"};
        TextView[] rows = new TextView[effects.length];
        // Resolve both check positions together after Android measures the
        // five labels. Selecting a different effect needs no new geometry.
        int[] marks = new int[10];
        int[] measured = new int[2 * rows.length];
        float[] checks = new float[CHECK_ROW * rows.length];
        block.addOnLayoutChangeListener((v, l, t, r, b, oldL, oldT, oldR, oldB) -> {
            boolean changed = false;
            for (int i = 0; i < rows.length; ++i) {
                int w = rows[i].getWidth(), height = rows[i].getHeight();
                changed |= measured[2*i] != w || measured[2*i+1] != height;
                measured[2*i] = w;
                measured[2*i+1] = height;
            }
            if (changed) planChecks(checks, measured, h.density);
        });
        planEffects(marks, h.prefs.getInt("transition", 1), 0, h.density);
        for (int i = 0; i < effects.length; i++) {
            int effect = i + 1, check = i * CHECK_ROW;
            divider(false);
            TextView row = rows[i] = new TextView(h) {
                final Paint tick = new Paint(Paint.ANTI_ALIAS_FLAG);
                @Override protected void onDraw(Canvas canvas) {
                    super.onDraw(canvas);
                    if (!isSelected())
                        return;
                    int at = getLayoutDirection() == LAYOUT_DIRECTION_RTL ? check + CHECK_POINTS : check;
                    tick.setColor(h.look.color(Look.ACCENT));
                    tick.setStrokeWidth(marks[6]);
                    tick.setStrokeCap(Paint.Cap.ROUND);
                    drawPair(canvas, tick, checks, at);
                }
            };
            row.setTypeface(h.art.font);
            row.setText(effects[i]);
            row.setTextSize(android.util.TypedValue.COMPLEX_UNIT_DIP, 16);
            row.setTextColor(ink);
            row.setPaddingRelative(marks[2], marks[3], marks[4], marks[3]);
            row.setSingleLine();
            row.setEllipsize(TextUtils.TruncateAt.END);
            row.setBackground(new RippleDrawable(ColorStateList.valueOf(0x447f7f85), null,
                new ColorDrawable(Color.WHITE)));
            row.setSelected(marks[0] == i);
            row.setOnClickListener(v -> {
                int previous = marks[0];
                planEffects(marks, h.prefs.getInt("transition", 1), effect, h.density);
                if (previous >= 0 && previous != marks[0]) rows[previous].setSelected(false);
                v.setSelected(true);
                if (marks[1] != 0) {
                    h.prefs.edit().putInt("transition", effect).apply();
                    h.surface.layoutScene(false);
                }
                preview.play(effect);
            });
            block.addView(row, -1, -2);
        }
    }
}
