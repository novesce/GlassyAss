// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.animation.ValueAnimator;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import android.app.Dialog;
import android.content.Intent;
import android.content.ComponentName;
import android.net.Uri;
import android.os.PowerManager;
import android.provider.Settings;
import android.content.pm.ActivityInfo;
import android.content.pm.PackageManager;
import android.content.res.ColorStateList;
import android.content.res.Configuration;
import android.graphics.*;
import android.graphics.drawable.*;
import android.os.Build;
import android.text.TextUtils;
import android.view.*;
import android.view.accessibility.AccessibilityNodeInfo;
import android.widget.*;

import java.util.ArrayList;
import java.util.HashSet;
import java.util.Locale;

final class ControlSettings {
    private final Home h;
    private final boolean dark;
    private final int ink, background, fill, blue, rule;
    private final Words words;
    private static final int MUTED = 0xff8b8b8b;

    static void show(Home h) {
        new ControlSettings(h).main();
    }

    static void recorder(Home h) {
        new ControlSettings(h).chooseRecorder();
    }

    // The returned column already has 16 dp side margins and scrolls beneath
    // the fixed navigation bar. Back gestures and the arrow use the same path.
    static LinearLayout page(Home h, String title, Runnable back) {
        return new ControlSettings(h).scroll(title, back, null);
    }

    static void option(Home h, LinearLayout block, String label, String key, boolean initial, Runnable after) {
        new ControlSettings(h).toggle(block, null, label, key, initial, after);
    }

    private ControlSettings(Home home) {
        h = home;
        dark = h.night;
        ink = dark ? 0xfffbf9f9 : Color.BLACK;
        background = dark ? Color.BLACK : 0xfff2f2f7;
        fill = dark ? 0xff282828 : Color.WHITE;
        blue = dark ? 0xff0a84ff : 0xff007aff;
        rule = dark ? 0x0dffffff : 0x0d000000;
        words = Words.current(h);
    }

    private int dp(float v) { return h.dp(v); }

    private TextView text(String label, int size, int color) {
        TextView t = h.title(label, size);
        t.setTextColor(color);
        t.setTextLocale(words.locale);
        t.setLetterSpacing(0);
        return t;
    }

    private void heading(TextView t) {
        if (Build.VERSION.SDK_INT >= 28)
            t.setAccessibilityHeading(true);
    }

    private void tap(View v, Runnable action) {
        v.setForeground(new RippleDrawable(ColorStateList.valueOf(dark ? 0x33ffffff : 0x33000000),
            null, h.rounded(Color.WHITE, 12)));
        v.setOnClickListener(view -> action.run());
        v.setFocusable(true);
    }

    private LinearLayout screen(String title, Runnable back, View trailing) {
        h.close();
        Dialog dialog = new Dialog(h, android.R.style.Theme_Material_NoActionBar);
        h.popup = dialog;
        Window window = dialog.getWindow();
        window.setBackgroundDrawable(new ColorDrawable(background));
        window.setStatusBarColor(background);
        window.setNavigationBarColor(background);
        if (h.reduced)
            window.setWindowAnimations(0);
        window.getDecorView().setSystemUiVisibility(dark ? 0 :
            View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR | View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR);
        LinearLayout root = h.column();
        if (Build.VERSION.SDK_INT >= 30) {
            window.setDecorFitsSystemWindows(false);
            root.setOnApplyWindowInsetsListener((v, insets) -> {
                Insets safe = insets.getInsets(WindowInsets.Type.systemBars() |
                    WindowInsets.Type.displayCutout() | WindowInsets.Type.ime());
                v.setPadding(safe.left, safe.top, safe.right, safe.bottom);
                return insets;
            });
        }
        FrameLayout bar = new FrameLayout(h);
        root.addView(bar, -1, dp(title == null ? 44 : 50));
        if (title != null) {
            TextView caption = text(title, 14, ink);
            caption.setTypeface(h.art.bold);
            caption.setGravity(Gravity.CENTER);
            caption.setSingleLine();
            caption.setEllipsize(TextUtils.TruncateAt.END);
            caption.setPadding(dp(72), 0, dp(72), 0);
            heading(caption);
            bar.addView(caption, -1, -1);
        }
        View arrow = new Mark(Icon.BACK);
        arrow.setContentDescription(words.back);
        GradientDrawable circle = h.rounded(fill, 20);
        circle.setStroke(Math.max(1, dp(.75f)), dark ? 0x44ffffff : 0xbfffffff);
        arrow.setBackground(circle);
        arrow.setElevation(dp(2));
        arrow.setClipToOutline(true);
        tap(arrow, dialog::cancel);
        FrameLayout.LayoutParams at = new FrameLayout.LayoutParams(dp(40), dp(40),
            Gravity.START | Gravity.CENTER_VERTICAL);
        at.setMarginStart(dp(16));
        bar.addView(arrow, at);
        if (trailing != null) {
            FrameLayout.LayoutParams end = new FrameLayout.LayoutParams(-2, dp(40),
                Gravity.END | Gravity.CENTER_VERTICAL);
            end.setMarginEnd(dp(16));
            bar.addView(trailing, end);
        }
        dialog.setOnCancelListener(d -> {
            if (back != null && h.popup == dialog && !h.isFinishing() && !h.isDestroyed())
                back.run();
        });
        dialog.setOnDismissListener(d -> {
            if (h.controlSetup == dialog)
                h.controlSetup = null;
            if (h.popup == dialog)
                h.popup = null;
        });
        dialog.setContentView(root);
        dialog.show();
        window.setLayout(-1, -1);
        return root;
    }

    private LinearLayout scroll(String title, Runnable back, View trailing) {
        LinearLayout root = screen(title, back, trailing);
        ScrollView scroll = new ScrollView(h);
        scroll.setVerticalScrollBarEnabled(false);
        root.addView(scroll, new LinearLayout.LayoutParams(-1, 0, 1));
        LinearLayout content = h.column();
        content.setPadding(dp(16), title == null ? 0 : dp(10), dp(16), dp(32));
        scroll.addView(content, -1, -2);
        return content;
    }

    private LinearLayout group(LinearLayout parent, String name) {
        if (name != null) {
            TextView label = text(name, 14, MUTED);
            label.setPaddingRelative(dp(12), dp(24), 0, dp(8));
            heading(label);
            parent.addView(label, -1, -2);
        }
        LinearLayout block = h.column();
        block.setBackground(h.rounded(fill, 24));
        block.setClipToOutline(true);
        parent.addView(block, -1, -2);
        return block;
    }

    private void divider(LinearLayout block, int start) {
        if (block.getChildCount() == 0)
            return;
        View line = new View(h);
        line.setBackgroundColor(rule);
        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(-1, Math.max(1, dp(1)));
        params.setMarginStart(dp(start));
        block.addView(line, params);
    }

    private LinearLayout row(LinearLayout block, Icon icon, String name) {
        divider(block, icon == null ? 16 : 64);
        LinearLayout row = new LinearLayout(h);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setPaddingRelative(dp(16), 0, dp(icon == null ? 12 : 16), 0);
        row.setMinimumHeight(dp(icon == null ? 42 : 40));
        if (icon != null)
            row.addView(new Mark(icon), dp(30), dp(30));
        TextView label = text(name, 14, ink);
        label.setPaddingRelative(icon == null ? 0 : dp(18), dp(5), dp(6), dp(5));
        row.addView(label, new LinearLayout.LayoutParams(0, -2, 1));
        block.addView(row, -1, -2);
        return row;
    }

    private void link(LinearLayout group, Icon icon, String name, Runnable open) {
        LinearLayout row = row(group, icon, name);
        if (icon == Icon.LANGUAGE) {
            TextView value = text(words.displayName(), 14, MUTED);
            value.setSingleLine();
            value.setEllipsize(TextUtils.TruncateAt.END);
            value.setMaxWidth(dp(112));
            value.setPaddingRelative(0, 0, dp(4), 0);
            row.addView(value, -2, -2);
        }
        row.addView(new Mark(Icon.NEXT), dp(25), dp(25));
        tap(row, open);
    }

    private void toggle(LinearLayout parent, Icon icon, String title, String key, boolean initial, Runnable after) {
        LinearLayout row = row(parent, icon, title);
        Slide slide = addSwitch(row, h.prefs.getBoolean(key, initial), title);
        tap(row, () -> {
            slide.flip();
            h.prefs.edit().putBoolean(key, slide.on).apply();
            if (after != null)
                after.run();
            if (key.equals("cc_vibration") && slide.on)
                row.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
        });
    }

    private Slide addSwitch(LinearLayout row, boolean checked, String title) {
        Slide slide = new Slide(checked);
        row.addView(slide, dp(60), dp(26));
        row.setContentDescription(title);
        row.setAccessibilityDelegate(new View.AccessibilityDelegate() {
            @Override public void onInitializeAccessibilityNodeInfo(View host, AccessibilityNodeInfo info) {
                super.onInitializeAccessibilityNodeInfo(host, info);
                info.setClassName(Switch.class.getName());
                info.setCheckable(true);
                info.setChecked(slide.on);
            }
        });
        return slide;
    }

    private void main() {
        TextView preview = text(words.preview, 14, blue);
        preview.setPadding(dp(8), 0, dp(8), 0);
        tap(preview, h::previewControls);
        LinearLayout content = scroll(null, () -> new SettingsHub(h).restore(), preview);
        TextView title = text(words.title, 28, ink);
        heading(title);
        title.setPadding(0, 0, 0, dp(32));
        content.addView(title, -1, -2);
        LinearLayout access = group(content, null);
        boolean enabled = h.prefs.getBoolean("cc_enabled", false);
        LinearLayout enable = row(access, null, words.enable);
        Slide master = addSwitch(enable, enabled, words.enable);
        tap(enable, () -> {
            if (!master.on) {
                permissions(true, false);
                return;
            }
            h.prefs.edit().putBoolean("cc_enabled", false).apply();
            master.flip();
            h.panels.updateControlEdge();
        });
        link(access, null, "Permissions", () -> permissions(false, false));
        LinearLayout customize = group(content, words.customize);
        link(customize, Icon.BACKGROUND, words.background, () -> ControlBackground.show(h));
        link(customize, Icon.POSITION, words.position, () -> ControlPosition.show(h));
        link(customize, Icon.EDITOR, words.editor, () -> ControlEditor.show(h));
        LinearLayout other = group(content, words.other);
        link(other, Icon.RECORD, words.record, this::chooseRecorder);
        link(other, Icon.LANGUAGE, words.language, this::languages);
        Intent auto = autoStart();
        if (auto != null)
            link(other, Icon.START, words.auto, () -> {
                Runnable open = () -> h.safe(auto);
                if (h.guard.locked.contains(auto.getComponent().getPackageName()))
                    h.guard.authenticate(open);
                else
                    open.run();
            });
        toggle(other, Icon.VIBRATE, words.vibration, "cc_vibration", false, null);
    }

    static void setup(Home h) {
        new ControlSettings(h).permissions(true, true);
    }

    private Runnable restoreSetup;
    private void permissions(boolean enable, boolean fromHome) {
        permissions(enable, fromHome, h.prefs.getBoolean("cc_overlay", false) && Settings.canDrawOverlays(h));
    }

    private void permissions(boolean enable, boolean fromHome, boolean wantOverlay) {
        TextView done = text("Done", 16, blue);
        done.setTypeface(h.art.bold);
        done.setGravity(Gravity.CENTER);
        done.setMinWidth(dp(60));
        LinearLayout content = scroll(words.title, fromHome ? null : this::main, done);
        h.controlSetup = h.popup;
        TextView title = text("Permissions", 28, ink);
        heading(title);
        content.addView(title, -1, -2);
        TextView caption = text("Use Control Center on Home with no extra permissions. Choose what else you want to control.", 15, ink);
        caption.setPadding(0, dp(6), 0, dp(20));
        content.addView(caption);
        LinearLayout group = group(content, null);
        Uri pkg = Uri.parse("package:" + h.getPackageName());
        boolean[] overlay = {wantOverlay};
        restoreSetup = () -> permissions(enable, fromHome, overlay[0]);
        ArrayList<Runnable> checks = new ArrayList<>();
        access(group, "Display over other apps", "Swipe from the same edge inside other apps. Android may ask you to find GlassyAss in a list.",
            () -> overlay[0] && Settings.canDrawOverlays(h), () -> {
                if (Settings.canDrawOverlays(h)) {
                    overlay[0] = !overlay[0];
                } else {
                    overlay[0] = true;
                    manage(new Intent(Settings.ACTION_MANAGE_OVERLAY_PERMISSION, pkg),
                        new Intent(Settings.ACTION_MANAGE_OVERLAY_PERMISSION));
                }
            }, checks);
        access(group, "Unrestricted battery use", "Only needed if Android stops the edge handle. Leaving optimization on saves power.",
            () -> h.getSystemService(PowerManager.class).isIgnoringBatteryOptimizations(h.getPackageName()),
            () -> manage(new Intent(Settings.ACTION_IGNORE_BATTERY_OPTIMIZATION_SETTINGS),
                new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, pkg)), checks);
        access(group, "Notification access", "Show the current song and player controls. Android grants broad access. GlassyAss uses media sessions and ignores notification contents.",
            () -> ControlMusic.granted(h), () -> {
                Intent list = new Intent(Settings.ACTION_NOTIFICATION_LISTENER_SETTINGS);
                Intent page = Build.VERSION.SDK_INT >= 30
                    ? new Intent(Settings.ACTION_NOTIFICATION_LISTENER_DETAIL_SETTINGS)
                        .putExtra(Settings.EXTRA_NOTIFICATION_LISTENER_COMPONENT_NAME,
                            new ComponentName(h, ControlMusic.class).flattenToString()) : list;
                manage(page, list);
            }, checks);
        access(group, "Modify system settings", "Change brightness, rotation lock and screen timeout outside the panel.",
            () -> Settings.System.canWrite(h),
            () -> manage(new Intent(Settings.ACTION_MANAGE_WRITE_SETTINGS, pkg),
                new Intent(Settings.ACTION_MANAGE_WRITE_SETTINGS)), checks);
        Intent auto = autoStart();
        if (auto != null)
            link(group, Icon.START, words.auto, () -> manage(auto, new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, pkg)));
        TextView edge = text("", 15, dark ? 0xffbebec5 : 0xff595961);
        edge.setGravity(Gravity.CENTER);
        edge.setMinHeight(dp(48));
        String[] swipes = {"", "down from the top right", "up from the bottom right",
            "right from the left edge", "left from the right edge"};
        int side = h.prefs.getInt("cc_side", 1);
        edge.setText(enable || h.prefs.getBoolean("cc_enabled", false)
            ? "Swipe " + swipes[side >= 1 && side <= 4 ? side : 1] + " on Home."
            : "Turn on " + words.enable + " to use the edge swipe.");
        content.addView(edge, -1, -2);
        // Settings grants special access out of process. Recheck when the
        // dialog regains focus, also after denial or returning via Back.
        content.getViewTreeObserver().addOnWindowFocusChangeListener(focus -> {
            if (focus) for (Runnable check : checks) check.run();
        });
        tap(done, () -> {
            h.prefs.edit().putBoolean("cc_enabled", enable || h.prefs.getBoolean("cc_enabled", false))
                .putBoolean("cc_overlay", overlay[0] && Settings.canDrawOverlays(h))
                .putBoolean("cc_setup_done", true).apply();
            h.panels.updateControlEdge();
            if (fromHome) h.controls();
            else main();
        });
    }

    private void access(LinearLayout parent, String title, String detail,
            java.util.function.BooleanSupplier granted, Runnable action, ArrayList<Runnable> checks) {
        divider(parent, 16);
        LinearLayout row = new LinearLayout(h);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setPaddingRelative(dp(16), dp(14), dp(12), dp(14));
        LinearLayout labels = h.column();
        TextView name = text(title, 16, ink);
        name.setTypeface(h.art.bold);
        labels.addView(name);
        TextView note = text(detail, 13, dark ? 0xffbebec5 : 0xff595961);
        note.setPadding(0, dp(4), dp(12), 0);
        labels.addView(note);
        row.addView(labels, new LinearLayout.LayoutParams(0, -2, 1));
        Slide slide = addSwitch(row, granted.getAsBoolean(), title + ". " + detail);
        Runnable check = () -> {
            if (granted.getAsBoolean() != slide.on) slide.flip();
        };
        checks.add(check);
        tap(row, () -> { action.run(); check.run(); });
        parent.addView(row, -1, -2);
    }

    private void manage(Intent page, Intent fallback) {
        Runnable open = () -> {
            try {
                h.startActivity(page);
            } catch (android.content.ActivityNotFoundException | SecurityException unavailable) {
                h.safe(fallback);
            }
        };
        if (h.guard.locked.contains("com.android.settings")
                || (page.getComponent() != null && h.guard.locked.contains(page.getComponent().getPackageName()))) {
            h.guard.authenticate(() -> {
                restoreSetup.run();
                open.run();
            });
        } else open.run();
    }

    // Only show OEM settings that are exported and actually accessible.
    private Intent autoStart() {
        PackageManager pm = h.getPackageManager();
        String[] pages = {
            "com.miui.securitycenter/com.miui.permcenter.autostart.AutoStartManagementActivity",
            "com.huawei.systemmanager/.startupmgr.ui.StartupNormalAppListActivity",
            "com.huawei.systemmanager/.optimize.process.ProtectActivity",
            "com.coloros.safecenter/.permission.startup.StartupAppListActivity",
            "com.coloros.safecenter/.startupapp.StartupAppListActivity",
            "com.oppo.safe/.permission.startup.StartupAppListActivity",
            "com.vivo.permissionmanager/.activity.BgStartUpManagerActivity",
            "com.iqoo.secure/.ui.phoneoptimize.BgStartUpManager",
            "com.samsung.android.lool/com.samsung.android.sm.ui.battery.BatteryActivity"
        };
        for (String page : pages) {
            Intent intent = new Intent().setComponent(android.content.ComponentName.unflattenFromString(page));
            ActivityInfo info;
            try {
                info = intent.resolveActivityInfo(pm, 0);
            } catch (SecurityException unavailable) {
                continue;
            }
            if (info != null && info.exported && info.enabled &&
                (info.permission == null || h.checkSelfPermission(info.permission) == PackageManager.PERMISSION_GRANTED))
                return intent;
        }
        return null;
    }

    private static native int switchFrame(ByteBuffer out, int width, int height, float density,
        boolean dark, boolean rtl, float start, boolean on, float fraction);

    private final class Slide extends View {
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final ByteBuffer frame = ByteBuffer.allocateDirect(20).order(ByteOrder.nativeOrder());
        private ValueAnimator motion;
        private boolean on;
        private float start, fraction = 1;

        Slide(boolean initial) {
            super(h);
            on = initial;
            frame.putFloat(0, on ? 1 : 0);
            setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
        }

        void flip() {
            if (motion != null)
                motion.cancel();
            start = frame.getFloat(0);
            on = !on;
            if (h.reduced) {
                fraction = 1;
                invalidate();
                return;
            }
            if (motion == null) {
                motion = ValueAnimator.ofFloat(0, 1).setDuration(300);
                motion.addUpdateListener(a -> {
                    fraction = a.getAnimatedFraction();
                    invalidate();
                });
            }
            fraction = 0;
            motion.start();
        }

        @Override protected void onDetachedFromWindow() {
            if (motion != null)
                motion.cancel();
            fraction = 1;
            super.onDetachedFromWindow();
        }

        @Override protected void onDraw(Canvas c) {
            int width = getWidth(), height = getHeight();
            paint.setColor(switchFrame(frame, width, height, h.density, dark,
                getLayoutDirection() == LAYOUT_DIRECTION_RTL, start, on, fraction));
            c.drawRoundRect(0, 0, width, height, height, height, paint);
            paint.setColor(Color.WHITE);
            c.drawRoundRect(frame.getFloat(4), frame.getFloat(8), frame.getFloat(12), frame.getFloat(16), height, height, paint);
        }
    }

    private final class AppRow extends LinearLayout {
        final Home.Tile image = h.new Tile();
        final TextView label = text("", 14, ink);
        final View check = new Mark(Icon.CHECK);

        AppRow(int tick) {
            super(h);
            setGravity(Gravity.CENTER_VERTICAL);
            setPadding(dp(12), dp(12), dp(12), dp(12));
            image.setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
            addView(image, dp(30), dp(30));
            label.setSingleLine();
            label.setEllipsize(TextUtils.TruncateAt.END);
            label.setPaddingRelative(dp(12), 0, tick, 0);
            addView(label, new LinearLayout.LayoutParams(0, -2, 1));
            addView(check, tick, tick);
        }

        void bind(Home.Item app, String selected) {
            image.item = app;
            image.invalidate();
            label.setText(app.name);
            check.setVisibility(selected.equals(app.component.getPackageName()) ? VISIBLE : GONE);
        }

        @Override public void onInitializeAccessibilityNodeInfo(AccessibilityNodeInfo info) {
            super.onInitializeAccessibilityNodeInfo(info);
            info.setClassName(RadioButton.class.getName());
            info.setCheckable(true);
            info.setChecked(check.getVisibility() == VISIBLE);
        }
    }

    private void chooseRecorder() {
        // Use the launcher's existing icon cache. Never expose concealed entries,
        // launcher shortcuts or duplicate activities from the same package.
        ArrayList<Home.Item> apps = new ArrayList<>();
        HashSet<String> seen = new HashSet<>();
        for (Home.Item app : h.apps) {
            if (app.component == null || !h.visible(app))
                continue;
            String pkg = app.component.getPackageName();
            if (!pkg.equals(h.getPackageName()) && seen.add(pkg))
                apps.add(app);
        }
        LinearLayout root = screen(words.recorder, this::main, null);
        if (apps.isEmpty()) {
            TextView empty = text(words.empty, 14, MUTED);
            empty.setGravity(Gravity.CENTER);
            root.addView(empty, -1, -1);
            return;
        }
        String selected = h.prefs.getString("cc_recorder", "");
        int tick = h.getResources().getDisplayMetrics().widthPixels * 4 / 100;
        ListView list = new ListView(h);
        list.setBackground(h.rounded(fill, 24));
        list.setClipToOutline(true);
        boolean rtl = h.getResources().getConfiguration().getLayoutDirection() == View.LAYOUT_DIRECTION_RTL;
        list.setDivider(new InsetDrawable(new ColorDrawable(rule), rtl ? 0 : dp(60), 0, rtl ? dp(60) : 0, 0));
        list.setDividerHeight(Math.max(1, dp(1)));
        list.setAdapter(new BaseAdapter() {
            @Override public int getCount() { return apps.size(); }
            @Override public Home.Item getItem(int i) { return apps.get(i); }
            @Override public long getItemId(int i) { return i; }
            @Override public View getView(int i, View recycled, ViewGroup parent) {
                AppRow row = recycled == null ? new AppRow(tick) : (AppRow)recycled;
                row.bind(getItem(i), selected);
                return row;
            }
        });
        list.setOnItemClickListener((parent, view, i, id) -> {
            Home.Item app = apps.get(i);
            if (!h.visible(app))
                return;
            h.prefs.edit().putString("cc_recorder", app.component.getPackageName()).apply();
            Toast.makeText(h, words.recorder + " · " + app.name, Toast.LENGTH_SHORT).show();
            main();
        });
        LinearLayout.LayoutParams area = new LinearLayout.LayoutParams(-1, 0, 1);
        area.setMargins(dp(16), dp(20), dp(16), dp(32));
        root.addView(list, area);
    }

    private void languages() {
        // Stage the choice until the check button is pressed. Back discards it.
        TextView apply = text("✓", 20, Color.WHITE);
        apply.setGravity(Gravity.CENTER);
        apply.setMinWidth(dp(52));
        apply.setBackground(h.rounded(blue, 20));
        apply.setContentDescription(h.getString(android.R.string.ok));
        LinearLayout block = group(scroll(words.language, this::main, apply), null);
        RadioGroup radios = new RadioGroup(h);
        radios.setOrientation(RadioGroup.VERTICAL);
        block.addView(radios, -1, -2);
        Words[] choices = Words.values();
        for (Words lang : choices) {
            divider(radios, 60);
            RadioButton choice = new RadioButton(h);
            choice.setId(View.generateViewId());
            choice.setTag(lang);
            choice.setButtonDrawable((Drawable)null);
            choice.setTextLocale(lang.locale);
            choice.setTextColor(ink);
            choice.setTypeface(h.art.font);
            choice.setTextSize(14);
            choice.setGravity(Gravity.CENTER_VERTICAL);
            choice.setMinHeight(dp(56));
            choice.setPaddingRelative(dp(12), 0, dp(14), 0);
            choice.setText(lang.flag() + "    " + lang.displayName());
            choice.setOnCheckedChangeListener((button, checked) ->
                choice.setCompoundDrawablesRelativeWithIntrinsicBounds(null, null,
                    checked ? checkmark() : null, null));
            radios.addView(choice, -1, -2);
            if (lang == words)
                radios.check(choice.getId());
        }
        tap(apply, () -> {
            View choice = radios.findViewById(radios.getCheckedRadioButtonId());
            if (choice != null) {
                Words picked = (Words)choice.getTag();
                h.prefs.edit().putString("cc_language", picked.locale.toLanguageTag()).apply();
                show(h);
            }
        });
    }

    private Drawable checkmark() {
        ShapeDrawable mark = new ShapeDrawable(new android.graphics.drawable.shapes.Shape() {
            @Override public void draw(Canvas c, Paint p) {
                p.setColor(blue);
                p.setStrokeCap(Paint.Cap.ROUND);
                p.setStrokeWidth(dp(2));
                c.drawLine(dp(3), dp(10), dp(8), dp(15), p);
                c.drawLine(dp(8), dp(15), dp(18), dp(5), p);
            }
        });
        mark.setIntrinsicWidth(dp(20));
        mark.setIntrinsicHeight(dp(20));
        return mark;
    }

    private enum Icon {
        BACK, NEXT, CHECK, BACKGROUND, POSITION, EDITOR, RECORD, LANGUAGE, START, VIBRATE
    }

    // Original line drawings in a 30-unit square.
    private final class Mark extends View {
        final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        final Icon icon;
        Mark(Icon icon) {
            super(h);
            this.icon = icon;
            if (h.themed) {
                String name;
                switch (icon) {
                case BACKGROUND: name = "ic_bg_control_center"; break;
                case POSITION: name = "ic_postion_control_center"; break;
                case EDITOR: name = "ic_icon_custom"; break;
                case RECORD: name = "ic_rec"; break;
                case LANGUAGE: name = "ic_lang"; break;
                case START: name = "ic_auto_start"; break;
                case VIBRATE: name = "ic_vibra"; break;
                default: name = null;
                }
                if (name != null) {
                    int res = getResources().getIdentifier("local_"+name,"drawable",h.getPackageName());
                    if (res != 0) {
                        setBackgroundResource(res);
                        setWillNotDraw(true);
                        return;
                    }
                }
            }
            p.setStrokeCap(Paint.Cap.ROUND);
            p.setStrokeJoin(Paint.Join.ROUND);
            int top, bottom;
            switch (icon) {
            case BACKGROUND: top = 0xff52d7fb; bottom = 0xff12aeed; break;
            case POSITION: top = 0xff76b5ff; bottom = 0xff375bef; break;
            case EDITOR: top = 0xffffbd62; bottom = 0xffef9028; break;
            case RECORD: top = 0xffef7364; bottom = 0xffeb4d3d; break;
            case LANGUAGE: top = 0xff5e99f5; bottom = 0xff3377f6; break;
            case START: top = bottom = 0xff007aff; break;
            case VIBRATE: top = 0xff41dd43; bottom = 0xff24a126; break;
            default: return;
            }
            GradientDrawable tile = new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
                new int[]{top, bottom});
            tile.setCornerRadius(dp(7));
            setBackground(tile);
        }

        @Override protected void onDraw(Canvas c) {
            c.scale(getWidth()/30f, getHeight()/30f);
            p.setStyle(Paint.Style.STROKE);
            p.setStrokeWidth(1.9f);
            p.setColor(Color.WHITE);
            switch (icon) {
            case BACK:
            case NEXT:
                boolean back = icon == Icon.BACK;
                if (back != (getLayoutDirection() == LAYOUT_DIRECTION_RTL))
                    c.scale(-1, 1, 15, 15);
                p.setColor(back ? ink : MUTED);
                p.setStrokeWidth(back ? 1.8f : 2.2f);
                c.drawLine(12, 9, 18, 15, p);
                c.drawLine(18, 15, 12, 21, p);
                break;
            case CHECK:
                p.setColor(blue);
                p.setStrokeWidth(3.4f);
                c.drawLine(3, 15, 11, 23, p);
                c.drawLine(11, 23, 27, 7, p);
                break;
            case BACKGROUND:
                p.setStrokeWidth(1.2f);
                for (int i = 0; i < 8; ++i) {
                    c.drawOval(11, 4, 19, 15, p);
                    c.rotate(45, 15, 15);
                }
                break;
            case POSITION:
                p.setStyle(Paint.Style.FILL);
                c.drawRoundRect(5, 6, 12, 24, 2, 2, p);
                c.drawRoundRect(15, 6, 25, 13, 2, 2, p);
                c.drawRoundRect(15, 16, 25, 24, 2, 2, p);
                break;
            case EDITOR:
                c.rotate(40, 15, 15);
                p.setStyle(Paint.Style.FILL);
                c.drawRoundRect(8, 4, 22, 13, 1.8f, 1.8f, p);
                c.drawRoundRect(8, 14, 22, 17, 1.5f, 1.5f, p);
                c.drawRoundRect(12.5f, 16, 17.5f, 26, 2.5f, 2.5f, p);
                p.setColor(0xffef9830);
                c.drawCircle(15, 23, 1, p);
                break;
            case RECORD:
                c.drawCircle(15, 15, 9, p);
                p.setStyle(Paint.Style.FILL);
                c.drawCircle(15, 15, 5, p);
                break;
            case LANGUAGE:
                p.setStrokeWidth(1.45f);
                c.drawCircle(15, 15, 10, p);
                c.drawOval(10, 5, 20, 25, p);
                c.drawLine(5, 15, 25, 15, p);
                c.drawLine(7, 10, 23, 10, p);
                c.drawLine(7, 20, 23, 20, p);
                break;
            case START:
                c.drawArc(6, 6, 24, 24, -55, 290, false, p);
                c.drawLine(15, 4, 15, 15, p);
                break;
            case VIBRATE:
                c.drawRoundRect(10, 6, 20, 24, 2, 2, p);
                c.drawLine(14, 21, 16, 21, p);
                for (int i = 0; i < 2; ++i) {
                    c.drawLine(6, 10, 6, 20, p);
                    c.drawLine(3, 13, 3, 17, p);
                    c.scale(-1, 1, 15, 15);
                }
                break;
            }
        }
    }

    // This language choice is local to Control Center. Never change Android's
    // application locale or the launcher catalog's sorting and search rules.
    private enum Words {
        EN("en-US", "Control Center", "Enable Feature", "Customize Control Center", "Background",
            "Position", "Custom Controls", "Other Settings", "Choose Screen Record", "Language",
            "Allow Auto-start", "Vibration", "Preview", "Default Recorder", "Back", "No apps available"),
        VI("vi-VN", "Trung tâm điều khiển", "Bật tính năng", "Tùy chỉnh trung tâm điều khiển", "Nền",
            "Vị trí", "Tùy chỉnh điều khiển", "Cài đặt khác", "Chọn ứng dụng ghi màn hình", "Ngôn ngữ",
            "Cho phép tự khởi động", "Rung", "Xem trước", "Ứng dụng ghi mặc định", "Quay lại", "Không có ứng dụng"),
        ID("id-ID", "Pusat Kontrol", "Aktifkan fitur", "Sesuaikan Pusat Kontrol", "Latar belakang",
            "Posisi", "Sesuaikan kontrol", "Pengaturan lain", "Pilih perekam layar", "Bahasa",
            "Izinkan mulai otomatis", "Getaran", "Pratinjau", "Perekam default", "Kembali", "Aplikasi tidak tersedia"),
        MS("ms-MY", "Pusat Kawalan", "Dayakan ciri", "Sesuaikan Pusat Kawalan", "Latar belakang",
            "Kedudukan", "Sesuaikan kawalan", "Tetapan lain", "Pilih perakam skrin", "Bahasa",
            "Benarkan mula automatik", "Getaran", "Pratonton", "Perakam lalai", "Kembali", "Tiada aplikasi"),
        TH("th-TH", "ศูนย์ควบคุม", "เปิดใช้งาน", "ปรับแต่งศูนย์ควบคุม", "พื้นหลัง",
            "ตำแหน่ง", "ปรับแต่งตัวควบคุม", "การตั้งค่าอื่น ๆ", "เลือกแอปบันทึกหน้าจอ", "ภาษา",
            "อนุญาตให้เริ่มอัตโนมัติ", "การสั่น", "ดูตัวอย่าง", "แอปบันทึกเริ่มต้น", "ย้อนกลับ", "ไม่มีแอปที่ใช้ได้"),
        JA("ja-JP", "コントロールセンター", "機能を有効にする", "コントロールセンターをカスタマイズ", "背景",
            "位置", "コントロールを編集", "その他の設定", "画面収録アプリを選択", "言語",
            "自動起動を許可", "振動", "プレビュー", "標準の録画アプリ", "戻る", "利用できるアプリがありません"),
        DE("de-DE", "Kontrollzentrum", "Funktion aktivieren", "Kontrollzentrum anpassen", "Hintergrund",
            "Position", "Steuerelemente anpassen", "Weitere Einstellungen", "Bildschirmrekorder wählen", "Sprache",
            "Autostart erlauben", "Vibration", "Vorschau", "Standardrekorder", "Zurück", "Keine Apps verfügbar"),
        FR("fr-FR", "Centre de contrôle", "Activer la fonction", "Personnaliser le centre de contrôle", "Arrière-plan",
            "Position", "Modifier les commandes", "Autres réglages", "Choisir un enregistreur d’écran", "Langue",
            "Autoriser le démarrage automatique", "Vibration", "Aperçu", "Enregistreur par défaut", "Retour", "Aucune application"),
        HI("hi-IN", "नियंत्रण केंद्र", "सुविधा चालू करें", "नियंत्रण केंद्र बदलें", "बैकग्राउंड",
            "स्थान", "कंट्रोल बदलें", "अन्य सेटिंग", "स्क्रीन रिकॉर्डर चुनें", "भाषा",
            "अपने आप शुरू होने दें", "कंपन", "झलक", "डिफ़ॉल्ट रिकॉर्डर", "वापस", "कोई ऐप उपलब्ध नहीं है"),
        PT("pt-PT", "Central de controlo", "Ativar funcionalidade", "Personalizar a central de controlo", "Fundo",
            "Posição", "Editar controlos", "Outras definições", "Escolher gravador de ecrã", "Idioma",
            "Permitir início automático", "Vibração", "Pré-visualizar", "Gravador predefinido", "Voltar", "Sem aplicações disponíveis"),
        ES("es-ES", "Centro de control", "Activar función", "Personalizar el centro de control", "Fondo",
            "Posición", "Editar controles", "Otros ajustes", "Elegir grabadora de pantalla", "Idioma",
            "Permitir inicio automático", "Vibración", "Vista previa", "Grabadora predeterminada", "Atrás", "No hay aplicaciones");

        final Locale locale;
        final String title, enable, customize, background, position, editor, other, record, language,
            auto, vibration, preview, recorder, back, empty;

        Words(String tag, String title, String enable, String customize, String background, String position,
              String editor, String other, String record, String language, String auto, String vibration,
              String preview, String recorder, String back, String empty) {
            locale = Locale.forLanguageTag(tag);
            this.title = title;
            this.enable = enable;
            this.customize = customize;
            this.background = background;
            this.position = position;
            this.editor = editor;
            this.other = other;
            this.record = record;
            this.language = language;
            this.auto = auto;
            this.vibration = vibration;
            this.preview = preview;
            this.recorder = recorder;
            this.back = back;
            this.empty = empty;
        }

        static Words current(Home h) {
            String tag = h.prefs.getString("cc_language", "");
            Locale language = tag.isEmpty() ? Locale.getDefault() : Locale.forLanguageTag(tag);
            for (Words words : values())
                if (words.locale.getLanguage().equals(language.getLanguage()))
                    return words;
            return EN;
        }

        String displayName() {
            String name = locale.getDisplayLanguage(locale);
            return name.substring(0, 1).toUpperCase(locale) + name.substring(1);
        }

        String flag() {
            String country = locale.getCountry();
            int offset = 0x1f1e6 - 'A';
            return new String(Character.toChars(offset + country.charAt(0)))
                + new String(Character.toChars(offset + country.charAt(1)));
        }
    }
}
