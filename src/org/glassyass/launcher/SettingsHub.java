// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;
import android.app.Dialog;
import android.app.TimePickerDialog;
import android.content.res.ColorStateList;
import android.content.res.Configuration;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.drawable.*;
import android.os.Build;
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
    private int position, toolsPosition;
    private FrameLayout toolbar;
    private static final int SYSTEM = 0, LIGHT = 1, DARK = 2, AUTO = 3;

    SettingsHub(Home home) {
        h = home;
    }
    private boolean isDark() {
        int mode = h.prefs.getInt("settingsMode", SYSTEM);
        if (mode == LIGHT || mode == DARK)
            return mode == DARK;
        if (mode == AUTO) {
            Calendar c = Calendar.getInstance();
            int now = c.get(Calendar.HOUR_OF_DAY) * 60 + c.get(Calendar.MINUTE);
            int light = h.prefs.getInt("settingsLight", 420);
            int night = h.prefs.getInt("settingsDark", 1080);
            return light < night ? now < light || now >= night : now >= night && now < light;
        }
        return (h.getResources().getConfiguration().uiMode & Configuration.UI_MODE_NIGHT_MASK)
            == Configuration.UI_MODE_NIGHT_YES;
    }
    private void colors() {
        dark = isDark();
        ink = dark ? 0xfffbf9f9 : Color.BLACK;
        background = dark ? 0xff0e0e0e : 0xfff2f2f7;
        fill = dark ? 0xff202020 : Color.WHITE;
        muted = dark ? 0xffb1b1b6 : 0xff6d6d72;
        rule = dark ? 0x66545458 : 0x453c3c43;
    }
    int dp(float n) {
        return h.dp(n);
    }
    TextView text(String title, int size, boolean bold) {
        TextView v = h.title(title, size);
        v.setTextColor(ink);
        v.setTextSize(android.util.TypedValue.COMPLEX_UNIT_DIP, size);
        v.setTypeface(bold ? h.art.bold : h.art.font);
        return v;
    }
    private void open(String name, boolean root) {
        open(name, root, this::show);
    }
    private void open(String name, boolean root, Runnable backAction) {
        h.close();
        colors();
        Dialog dialog = new Dialog(h, android.R.style.Theme_Material_NoActionBar);
        h.popup = dialog;
        Window w = dialog.getWindow();
        w.setBackgroundDrawable(new ColorDrawable(background));
        w.setStatusBarColor(background);
        w.setNavigationBarColor(background);
        if (h.reduced)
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
            title.setPadding(dp(54), 0, dp(54), 0);
            title.setGravity(Gravity.CENTER);
            nav.addView(title, -1, -1);
            TextView back = text("‹", 34, false);
            back.setGravity(Gravity.CENTER);
            back.setTextColor(0xff007aff);
            back.setContentDescription("Back");
            back.setOnClickListener(v -> backAction.run());
            nav.addView(back, dp(52), -1);
            content.addView(nav, -1, dp(44));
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
        ScrollView scroll = new ScrollView(h);
        scroll.setClipToPadding(false);
        scroll.setVerticalScrollBarEnabled(false);
        int margin =
            Math.max(dp(16), (h.surface.getWidth() - h.surface.left - h.surface.right - dp(640)) / 2);
        scroll.setPadding(margin, root ? dp(44) : dp(8), margin, dp(root ? 96 : 36));
        stack = h.column();
        scroll.addView(stack);
        if (root)
            navigation(content, scroll);
        else
            content.addView(scroll, -1, -1);
        dialog.setContentView(content);
        dialog.show();
        w.setLayout(-1, -1);
        if (root) {
            int saved = functionsSelected ? toolsPosition : position;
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
        frame.addView(scroll, -1, -1);
        View shade = new View(h);
        shade.setBackground(new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
            new int[] {background, dark ? 0 : 0x00ffffff}));
        frame.addView(shade, -1, dp(44));
        TextView compact = text(functionsSelected ? "Functions" : "Settings", 14, true);
        compact.setGravity(Gravity.CENTER);
        compact.setAlpha(0);
        compact.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
        frame.addView(compact, -1, dp(44));
        View fade = new View(h);
        fade.setBackground(new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
            new int[] {dark ? 0 : 0x00ffffff, background}));
        frame.addView(fade, new FrameLayout.LayoutParams(-1, dp(56), Gravity.BOTTOM));

        LinearLayout nav = new LinearLayout(h);
        int pad = dp(4), height = dp(56) + 2 * pad;
        FrameLayout.LayoutParams dock = new FrameLayout.LayoutParams(dp(219) + 2 * pad, height,
            Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL);
        dock.bottomMargin = dp(16);
        nav.setPadding(pad, pad, pad, pad);
        nav.setElevation(dp(8));
        nav.setClickable(true);
        int tint = dark ? 0x99212121 : 0x99ffffff;
        boolean glass = h.glass.enabled && h.prefs.getBoolean("blur", true) && h.glass.controls();
        GradientDrawable pane = glass ? GlassPane.overContent(h, nav, scroll, tint, height / 2f)
                                      : h.rounded(dark ? 0xff1d1d1d : 0xfffbf9f9, 32);
        pane.setStroke(Math.max(1, dp(.5f)), dark ? 0x38ffffff : 0x99ffffff);
        nav.setBackground(pane);
        frame.addView(nav, dock);

        LinearLayout pages = stack;
        LinearLayout settings = h.column(), functions = h.column();
        pages.addView(settings, -1, -2);
        pages.addView(functions, -1, -2);
        settings.setVisibility(functionsSelected ? View.GONE : View.VISIBLE);
        functions.setVisibility(functionsSelected ? View.VISIBLE : View.GONE);
        stack = functions;
        TextView title = text("Functions", 28, true);
        stack.addView(title);
        section("Launcher Functions");
        item("Control Center", "ic_settings_icon", h::controls);
        item("Wallpaper", "ic_appearance", h::appearance);
        if (h.art.local)
            item("Change App Icon", "ic_change_app_icon_settings", () -> choose(true));
        item("Calculator", "ic_green_grid", () -> Calculator.show(h));
        item("App Lock", "ic_hidden_apps_settings", h.guard::panel);
        stack = settings;

        View main = tab("Settings", true), tools = tab("Functions", false);
        nav.addView(main, new LinearLayout.LayoutParams(0, -1, 1));
        nav.addView(tools, new LinearLayout.LayoutParams(0, -1, 1));
        main.setSelected(!functionsSelected);
        tools.setSelected(functionsSelected);
        Runnable updateTitle = () -> {
            View heading = (functionsSelected ? functions : settings).getChildAt(0);
            if (heading == null || heading.getHeight() == 0)
                return;
            boolean visible = scroll.getPaddingTop() + heading.getBottom() - scroll.getScrollY()
                <= shade.getHeight() - dp(16);
            if (visible == compact.isSelected())
                return;
            compact.setSelected(visible);
            compact.animate().cancel();
            compact.animate().alpha(visible ? 1 : 0).setDuration(h.reduced ? 0 : 200).start();
        };
        scroll.setOnScrollChangeListener((v, x, y, px, py) -> {
            if (main.isSelected())
                position = y;
            else
                toolsPosition = y;
            updateTitle.run();
        });
        View.OnClickListener select = v -> {
            if (v.isSelected())
                return;
            boolean home = v == main;
            int restore = home ? position : toolsPosition;
            functionsSelected = !home;
            compact.setText(home ? "Settings" : "Functions");
            main.setSelected(home);
            tools.setSelected(!home);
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
                            float sign = home ? -1 : 1;
                            if (pages.getLayoutDirection() == View.LAYOUT_DIRECTION_RTL)
                                sign = -sign;
                            entering.setTranslationX(sign * scroll.getWidth());
                            entering.animate().translationX(0).setDuration(300)
                                .setInterpolator(new android.view.animation.DecelerateInterpolator()).start();
                        }
                        if (pane instanceof GlassPane)
                            ((GlassPane) pane).onScrollChanged();
                    }
                    return true;
                }
            });
        };
        main.setOnClickListener(select);
        tools.setOnClickListener(select);
    }

    private View tab(String label, boolean settings) {
        LinearLayout button = h.column();
        button.setGravity(Gravity.CENTER);
        button.setFocusable(true);
        button.setContentDescription(label);
        StateListDrawable pill = new StateListDrawable();
        pill.addState(new int[] {android.R.attr.state_selected},
            h.rounded(dark ? 0x0effffff : 0x0d000000, 28));
        pill.addState(new int[0], new ColorDrawable(Color.TRANSPARENT));
        button.setBackground(pill);
        View icon = new View(h) {
            final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
            final Path layers = new Path();
            @Override protected void onDraw(Canvas c) {
                c.translate(getWidth() / 2f, getHeight() / 2f);
                c.scale(h.density, h.density);
                paint.setColor(isSelected() ? 0xff007aff : ink);
                if (settings) {
                    paint.setStyle(Paint.Style.STROKE);
                    paint.setStrokeWidth(4);
                    c.drawCircle(0, 0, 5.4f, paint);
                    paint.setStyle(Paint.Style.FILL);
                    for (int i = 0; i < 8; i++) {
                        c.drawRoundRect(-1.6f, -9.5f, 1.6f, -6, 1, 1, paint);
                        c.rotate(45);
                    }
                } else {
                    layers.rewind();
                    layers.moveTo(-8, -4);
                    layers.lineTo(0, -9);
                    layers.lineTo(8, -4);
                    layers.lineTo(0, 1);
                    layers.close();
                    paint.setStyle(Paint.Style.FILL);
                    c.drawPath(layers, paint);
                    paint.setStrokeWidth(2);
                    for (int y = 0; y <= 4; y += 4) {
                        c.drawLine(-8, y, 0, y + 5, paint);
                        c.drawLine(0, y + 5, 8, y, paint);
                    }
                }
            }
        };
        button.addView(icon, dp(24), dp(24));
        TextView text = text(label, 12, false);
        text.setTextColor(new ColorStateList(new int[][] {{android.R.attr.state_selected}, {}},
            new int[] {0xff007aff, ink}));
        text.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
        button.addView(text);
        return button;
    }
    private void section(String title) {
        if (title != null) {
            TextView t = text(title, 14, false);
            t.setTextColor(muted);
            t.setPadding(dp(16), dp(24), 0, dp(8));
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
        line.setBackgroundColor(rule);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, 1);
        lp.setMarginStart(dp(icon ? 70 : 16));
        block.addView(line, lp);
    }
    private View image(String id, String label, int side) {
        int res = h.getResources().getIdentifier("local_" + id, "drawable", h.getPackageName());
        if (res != 0) {
            ImageView img = new ImageView(h);
            img.setImageResource(res);
            img.setScaleType(ImageView.ScaleType.FIT_CENTER);
            return img;
        }
        if (id.equals("search")) {
            ImageView lens = new ImageView(h);
            lens.setImageResource(R.drawable.search);
            lens.setColorFilter(Color.WHITE);
            lens.setScaleType(ImageView.ScaleType.CENTER_INSIDE);
            lens.setBackground(h.rounded(0xff007aff, 8));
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
        TextView mark = text(label.substring(0, 1), side / 2, true);
        mark.setGravity(Gravity.CENTER);
        mark.setTextColor(Color.WHITE);
        int[] colors = {0xff007aff, 0xff30b560, 0xffef8a17, 0xff6458cc, 0xffed445c};
        mark.setBackground(h.rounded(colors[Math.floorMod(label.hashCode(), colors.length)], side * .23f));
        return mark;
    }
    private void item(String title, String icon, Runnable action) {
        boolean hero = "icon_logo_rounded".equals(icon);
        divider(icon != null);
        LinearLayout row = new LinearLayout(h);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setPadding(dp(16), 0, dp(16), 0);
        row.setMinimumHeight(dp(hero ? 80 : icon == null ? 48 : 58));
        row.setBackground(
            new RippleDrawable(ColorStateList.valueOf(0x447f7f85), null, new ColorDrawable(Color.WHITE)));
        if (icon != null) {
            int side = hero ? 56 : 34;
            row.addView(image(icon, title, side), dp(side), dp(side));
            row.addView(new Space(h), dp(hero ? 12 : 20), 1);
        }
        LinearLayout labels = h.column();
        labels.addView(text(title, hero ? 18 : 16, hero));
        if (hero) {
            TextView desc = text("Explore your OS interface", 12, false);
            desc.setTextColor(muted);
            labels.addView(desc);
        }
        row.addView(labels, new LinearLayout.LayoutParams(0, -2, 1));
        TextView arrow = text("›", 24, false);
        arrow.setTextColor(muted);
        arrow.setGravity(Gravity.CENTER);
        row.addView(arrow, dp(16), -2);
        row.setOnClickListener(v -> action.run());
        block.addView(row, -1, -2);
    }
    private Switch option(String title, String key, boolean value) {
        divider(false);
        h.toggle(block, title, key, value);
        Switch s = (Switch) block.getChildAt(block.getChildCount() - 1);
        s.setMinHeight(dp(44));
        s.setTextSize(android.util.TypedValue.COMPLEX_UNIT_DIP, 16);
        s.setTextColor(ink);
        s.setPadding(dp(16), 0, dp(16), 0);
        int[][] states = {{android.R.attr.state_checked}, {}};
        s.setTrackTintList(
            new ColorStateList(states, new int[] {0xff34c759, dark ? 0xff46464a : 0xffd5d5db}));
        s.setThumbTintList(ColorStateList.valueOf(Color.WHITE));
        return s;
    }
    void show() {
        open("Settings", true);
        TextView title = text("Settings", 28, true);
        stack.addView(title);
        stack.addView(new Space(h), -1, dp(16));
        section(null);
        item("Go To Launcher", "icon_logo_rounded", h::close);
        section("General");
        item("Select Default Launcher", "ic_set_default", h::chooseDefault);
        item("General", "ic_settings_icon", this::general);
        item("Homescreen Style", "ic_homescreen_style", this::style);
        item("Screen Grid", "ic_green_grid", this::grid);
        item("Page Transition", "ic_page_transition", this::transitions);
        item("Hidden Apps", "ic_hidden_apps_settings", h.catalog::privatePanel);
        item("App Library", "ic_app_library_settings", h.catalog::manage);
        if (h.art.local)
            item("Change App Icon", "ic_change_app_icon_settings", () -> choose(true));
        item("Change App Name", "ic_change_app_name_settings", () -> choose(false));
        item("App Animations", "ic_app_animation_settings", this::animations);
        item("Appearance", "ic_appearance", this::appearance);
        section("App Functions Settings");
        item("Search", "search", this::search);
        item("Control Center", "ic_settings_icon", h::controls);
        item("App Lock", "ic_hidden_apps_settings", h.guard::panel);
        item("Liquid Ass", "ic_appearance", h.glass::panel);
        section("Launcher");
        item("Force Reload", "ic_force_reload_settings", () -> {
            h.close();
            h.scan();
        });
        item("Restore Home Layout", "ic_homescreen_style", h::restoreLayout);
        TextView foot = text("GlassyAss", 14, false);
        foot.setGravity(Gravity.CENTER);
        foot.setTextColor(muted);
        foot.setPadding(0, dp(24), 0, 0);
        stack.addView(foot);
    }
    private void choose(boolean icons) {
        open(icons ? "Change App Icon" : "Change App Name", false);
        section("Apps");
        for (Home.Item app : h.apps)
            if (h.visible(app) && (!icons || !app.component.getPackageName().equals(h.getPackageName()))) {
                divider(false);
                LinearLayout row = new LinearLayout(h);
                row.setGravity(Gravity.CENTER_VERTICAL);
                row.setPadding(dp(14), 0, dp(14), 0);
                Home.Tile tile = h.new Tile();
                tile.item = app;
                row.addView(tile, dp(34), dp(34));
                row.addView(new Space(h), dp(12), 1);
                TextView label = text(app.name, 16, false);
                label.setSingleLine();
                label.setEllipsize(TextUtils.TruncateAt.END);
                row.addView(label, new LinearLayout.LayoutParams(0, -2, 1));
                row.setOnClickListener(v -> {
                    if (icons)
                        h.art.choose(h, app);
                    else
                        h.catalog.renameApp(app);
                });
                block.addView(row, -1, dp(52));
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

    private void general() {
        open("General", false);
        section("Options");
        Switch nav = option("Hide Navigation", "full_screen_option",
            h.prefs.getBoolean("full_screen_option", false));
        nav.setOnCheckedChangeListener((v, checked) -> {
            h.prefs.edit().putBoolean("full_screen_option", checked).apply();
            applyNavigation(h);
        });
        option("Auto Arrange Home Screen", "arrange", h.prefs.getBoolean("arrange", false));
        option("Blur effect", "blur", h.prefs.getBoolean("blur", true));
        option("Add new apps to Home", "add", h.prefs.getBoolean("add", true));
        section("Change App Size");
        Switch hide = option("Hide app name", "labels", !h.labels);
        Switch flexible = option("Flexible Text Size", "flexible", h.prefs.getBoolean("flexible", true));
        divider(false);

        int pitch = h.surface.cellWidth > 0 ? h.surface.cellWidth : dp(86);
        FrameLayout preview = new FrameLayout(h);
        preview.setBackground(h.rounded(dark ? 0xff434343 : 0xffe8e8e8, 16));
        LinearLayout.LayoutParams slot = new LinearLayout.LayoutParams(pitch, pitch);
        slot.gravity = Gravity.CENTER_HORIZONTAL;
        slot.topMargin = slot.bottomMargin = dp(20);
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
        preview.addView(sample, new FrameLayout.LayoutParams(-2, -2, Gravity.CENTER));
        TextView caption = text(sample.item == null ? "" : sample.item.name, 12, false);
        caption.setSingleLine();
        caption.setEllipsize(TextUtils.TruncateAt.END);
        caption.setGravity(Gravity.CENTER);
        caption.setIncludeFontPadding(false);
        preview.addView(caption, new FrameLayout.LayoutParams(-1, -2, Gravity.BOTTOM));
        TextView value = text(h.percent + "%", 16, false);
        value.setGravity(Gravity.CENTER);
        block.addView(value, -1, dp(44));
        SeekBar slider = new SeekBar(h);
        slider.setMax(40);
        slider.setProgress(h.percent - 80);
        slider.setContentDescription("Icon size");
        slider.setProgressTintList(ColorStateList.valueOf(0xff007aff));
        block.addView(slider, -1, dp(48));
        Configuration config = h.getResources().getConfiguration();
        boolean compact = config.smallestScreenWidthDp < 500 && config.screenWidthDp < 600
            && config.orientation != Configuration.ORIENTATION_LANDSCAPE;
        int base = (int) (Math.min(h.surface.getWidth(), h.surface.getHeight()) * (compact ? .153f : .10f));
        Runnable update = () -> {
            int percent = 80 + slider.getProgress();
            int edge = (int) (base * (percent / 100f));
            sample.getLayoutParams().width = sample.getLayoutParams().height = edge;
            sample.requestLayout();
            caption.setVisibility(hide.isChecked() ? View.GONE : View.VISIBLE);
            float gap = (pitch - (flexible.isChecked() ? edge : base)) * .5f;
            caption.setTextSize(android.util.TypedValue.COMPLEX_UNIT_PX,
                Math.max(1, (int) (gap * (compact ? .7f : .5f))));
            value.setText(percent + "%");
        };
        hide.setOnCheckedChangeListener((v, checked) -> {
            h.labels = !checked;
            h.prefs.edit().putBoolean("labels", h.labels).apply();
            h.surface.layoutScene(true);
            update.run();
        });
        flexible.setOnCheckedChangeListener((v, checked) -> {
            h.prefs.edit().putBoolean("flexible", checked).apply();
            h.surface.layoutScene(false);
            update.run();
        });
        update.run();
        // Touch changes stay in the preview until release. Key and accessibility
        // actions have no drag lifecycle and commit immediately.
        slider.setOnTouchListener((v, event) -> {
            if (event.getActionMasked() == MotionEvent.ACTION_CANCEL)
                slider.setProgress(h.percent - 80);
            return false;
        });
        slider.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
            boolean tracking;
            public void onStartTrackingTouch(SeekBar b) {
                tracking = true;
            }
            public void onStopTrackingTouch(SeekBar b) {
                tracking = false;
                commit();
            }
            public void onProgressChanged(SeekBar b, int n, boolean user) {
                update.run();
                if (user && !tracking)
                    commit();
            }
            private void commit() {
                int percent = slider.getProgress() + 80;
                if (h.ptr == 0 || percent == h.percent)
                    return;
                h.percent = percent;
                h.prefs.edit().putInt("size", percent).apply();
                h.surface.layoutScene(true);
            }
        });
    }
    private void style() {
        open("Homescreen Style", false);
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
                String name = (h.slots.mask() & (1 << i)) == 0 ? "Add" : h.slots.label(i);
                item((i == 0 ? "Left widget   ·   " : "Right widget   ·   ") + name, null,
                    () -> h.slots.change(slot));
            }
        }
        if (h.art.local)
            option("Original icon pack", "icons", h.themed);
        item("Wallpaper", null, h::appearance);
        item("Liquid Glass", null, h.glass::panel);
    }
    private void search() {
        open("Search Settings", false);
        section(null);
        option("App Suggestion", "suggest", h.prefs.getBoolean("suggest", true));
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
        TextView note = text("Only apps opened from search are remembered here. Search text stays private.", 14, false);
        note.setTextColor(muted);
        note.setPadding(dp(16), dp(8), dp(16), 0);
        stack.addView(note);
    }

    private void setMode(int mode) {
        h.prefs.edit().putInt("settingsMode", mode).apply();
        appearance();
    }

    private void schedule(boolean light) {
        String key = light ? "settingsLight" : "settingsDark";
        int minutes = h.prefs.getInt(key, light ? 420 : 1080);
        String time = String.format(Locale.getDefault(), "%02d:%02d", minutes / 60, minutes % 60);
        item((light ? "Light Mode From    " : "Dark Mode From    ") + time, null, () -> {
            TimePickerDialog picker = new TimePickerDialog(h, (v, hour, minute) -> {
                int next = hour * 60 + minute;
                if (next == h.prefs.getInt(light ? "settingsDark" : "settingsLight", light ? 1080 : 420)) {
                    Toast.makeText(h, "Choose different light and dark times", Toast.LENGTH_SHORT).show();
                    return;
                }
                h.prefs.edit().putInt(key, next).apply();
                appearance();
            }, minutes / 60, minutes % 60, true);
            picker.show();
        });
    }

    private void appearance() {
        open("Appearance", false);
        int mode = h.prefs.getInt("settingsMode", SYSTEM);
        section(null);
        LinearLayout choices = new LinearLayout(h);
        choices.setPadding(0, dp(16), 0, dp(18));
        block.addView(choices, -1, -2);
        int width = Math.min(dp(132), (int) (Math.max(dp(200), h.surface.getWidth()
            - h.surface.left - h.surface.right - dp(32)) * .35f));
        for (int choice : new int[] {LIGHT, DARK}) {
            boolean night = choice == DARK;
            LinearLayout column = h.column();
            column.setGravity(Gravity.CENTER_HORIZONTAL);
            column.addView(new SettingsPreview(h, night, false), width, width * 200 / 112);
            TextView label = text(night ? "Dark" : "Light", 16, false);
            label.setPadding(0, dp(8), 0, dp(8));
            column.addView(label);
            RadioButton radio = new RadioButton(h);
            radio.setChecked(dark == night);
            radio.setClickable(false);
            radio.setFocusable(false);
            radio.setButtonTintList(ColorStateList.valueOf(radio.isChecked() ? 0xff007aff : muted));
            column.addView(radio, dp(32), dp(28));
            column.setSelected(radio.isChecked());
            column.setOnClickListener(v -> setMode(choice));
            choices.addView(column, new LinearLayout.LayoutParams(0, -2, 1));
        }
        stack.addView(new Space(h), -1, dp(24));
        section(null);
        option("Auto", "settingsMode", mode == AUTO).setOnCheckedChangeListener(
            (v, enabled) -> setMode(enabled ? AUTO : dark ? DARK : LIGHT));
        if (mode == AUTO) {
            stack.addView(new Space(h), -1, dp(24));
            section(null);
            schedule(true);
            schedule(false);
        }
        stack.addView(new Space(h), -1, dp(24));
        section(null);
        option("System", "settingsMode", mode == SYSTEM).setOnCheckedChangeListener(
            (v, enabled) -> setMode(enabled ? SYSTEM : dark ? DARK : LIGHT));
        section("Home Screen");
        item("Wallpaper", null, h::appearance);
    }

    private void grid() {
        open("Screen Grid", false);
        int[] selection = {h.columns};
        SettingsPreview preview = new SettingsPreview(h, dark, false);
        int height = Math.max(dp(230), Math.min(dp(480), h.surface.getHeight()
            - h.surface.top - h.surface.bottom - dp(228)));
        LinearLayout.LayoutParams size = new LinearLayout.LayoutParams(height * 112 / 200, height);
        size.gravity = Gravity.CENTER_HORIZONTAL;
        size.topMargin = dp(40);
        size.bottomMargin = dp(38);
        stack.addView(preview, size);

        LinearLayout tabs = new LinearLayout(h);
        tabs.setBackground(h.rounded(dark ? 0xff303034 : 0x1f767680, 24));
        tabs.setPadding(dp(4), dp(4), dp(4), dp(4));
        stack.addView(tabs, -1, dp(48));
        int[] columns = {0, 4, 5, 6};
        Runnable update = () -> {
            preview.columns(selection[0]);
            for (int i = 0; i < tabs.getChildCount(); i++)
                tabs.getChildAt(i).setSelected(columns[i] == selection[0]);
        };
        for (int count : columns) {
            TextView tab = text(count == 0 ? "Auto" : String.valueOf(count), 16, false);
            tab.setGravity(Gravity.CENTER);
            StateListDrawable bg = new StateListDrawable();
            bg.addState(new int[] {android.R.attr.state_selected}, h.rounded(dark ? 0xff58585c : Color.WHITE, 20));
            bg.addState(new int[0], new ColorDrawable(Color.TRANSPARENT));
            tab.setBackground(bg);
            tab.setOnClickListener(v -> {
                selection[0] = count;
                update.run();
            });
            tabs.addView(tab, new LinearLayout.LayoutParams(0, -1, 1));
        }
        update.run();
        TextView done = text("Done", 16, true);
        done.setTextColor(0xff007aff);
        done.setGravity(Gravity.CENTER);
        done.setOnClickListener(v -> {
            if (h.columns != selection[0]) {
                h.columns = selection[0];
                h.prefs.edit().putInt("columns", h.columns).apply();
                h.surface.layoutScene(true);
            }
            show();
        });
        toolbar.addView(done, new FrameLayout.LayoutParams(dp(58), -1, Gravity.END));
    }
    private void animations() {
        open("App Animations", false);
        section(null);
        option("Resume Animation", "unlock_animation", h.prefs.getBoolean("unlock_animation", false));
        option("Open/Close Apps Animation", "remote_animation", h.prefs.getBoolean("remote_animation", true));
        section("Motion");
        option("Reduce motion", "reduced", h.prefs.getBoolean("reduced", false));
        item("Page Transition", null, () -> transitions(this::animations));
    }
    private void transitions() {
        transitions(this::show);
    }
    private void transitions(Runnable back) {
        open("Page Transition", false, back);
        SettingsPreview preview = new SettingsPreview(h, dark, true);
        LinearLayout.LayoutParams size = new LinearLayout.LayoutParams(dp(120), dp(120 * 200f / 112));
        size.gravity = Gravity.CENTER_HORIZONTAL;
        size.topMargin = dp(16);
        size.bottomMargin = dp(24);
        stack.addView(preview, size);
        section(null);
        String[] effects = {"Default", "Rotation", "Flip", "Zoom In", "Alpha"};
        TextView[] rows = new TextView[effects.length];
        int current = h.prefs.getInt("transition", 1);
        for (int i = 0; i < effects.length; i++) {
            int effect = i + 1;
            divider(false);
            TextView row = rows[i] = new TextView(h) {
                final Paint tick = new Paint(Paint.ANTI_ALIAS_FLAG);
                @Override protected void onDraw(Canvas canvas) {
                    super.onDraw(canvas);
                    if (!isSelected())
                        return;
                    float x = getLayoutDirection() == LAYOUT_DIRECTION_RTL ? dp(16) : getWidth() - dp(32);
                    float y = getHeight() * .5f;
                    tick.setColor(0xff007aff);
                    tick.setStrokeWidth(dp(1.75f));
                    tick.setStrokeCap(Paint.Cap.ROUND);
                    canvas.drawLine(x + dp(1), y, x + dp(6), y + dp(6), tick);
                    canvas.drawLine(x + dp(6), y + dp(6), x + dp(15), y - dp(6), tick);
                }
            };
            row.setTypeface(h.art.font);
            row.setText(effects[i]);
            row.setTextSize(android.util.TypedValue.COMPLEX_UNIT_DIP, 16);
            row.setTextColor(ink);
            row.setPaddingRelative(dp(16), dp(17), dp(40), dp(17));
            row.setSingleLine();
            row.setEllipsize(TextUtils.TruncateAt.END);
            row.setBackground(new RippleDrawable(ColorStateList.valueOf(0x447f7f85), null,
                new ColorDrawable(Color.WHITE)));
            row.setSelected(current == effect);
            row.setOnClickListener(v -> {
                for (TextView choice : rows)
                    choice.setSelected(choice == v);
                if (h.prefs.getInt("transition", 1) != effect) {
                    h.prefs.edit().putInt("transition", effect).apply();
                    h.surface.layoutScene(false);
                }
                preview.play(effect);
            });
            block.addView(row, -1, -2);
        }
    }
}
