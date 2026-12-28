// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.animation.ValueAnimator;
import java.nio.ByteBuffer;
import android.app.Dialog;
import android.content.Intent;
import android.content.ComponentName;
import android.net.Uri;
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
import java.util.Locale;

final class ControlSettings {
    private final Home h;
    private final boolean dark;
    private final int ink, background, fill, blue, rule;
    private final Words words;
    private static native void options(int[] out, float density, int screenWidth, boolean dark, int ink);
    private static final int PLAIN=0, ICON=7, START=1, SYMBOL=14, NEXT=15, TRACK_W=16, TRACK_H=17,
        LINE=18, CHECK_SIZE=19, ACCENT=20, RIPPLE=21, STROKE=22, HINT=23, NOTE=24,
        TILES=27, MARKS=41, TICK=51, RADIUS=59, TRANSFORMS=60, STYLE_WORDS=100;
    private final int[] metrics;
    private Switches switches;
    private static final int MUTED = 0xff8b8b8b;

    static void show(Home h) {
        new ControlSettings(h).main();
    }

    static void recorder(Home h) {
        new ControlSettings(h).chooseRecorder();
    }

    // The returned column already has 16 dp side margins and scrolls beneath
    // the fixed navigation bar. Back gestures and the arrow use the same path.
    LinearLayout page(String title, Runnable back) {
        return scroll(title, back, null);
    }

    void option(LinearLayout block, String label, String key, boolean initial, Runnable after) {
        toggle(block, null, label, key, initial, after);
    }

    ControlSettings(Home home) {
        h = home;
        int[] theme = new int[STYLE_WORDS];
        dark = SettingsHub.readMode(h,theme);
        ink = theme[0];
        background = theme[1];
        fill = theme[2];
        rule = theme[4];
        words = Words.current(h);
        // The theme values are copied above. Reuse their storage for control_options.
        metrics = theme;
        options(metrics, h.density, h.getResources().getDisplayMetrics().widthPixels, dark, ink);
        blue = metrics[ACCENT];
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
        v.setForeground(new RippleDrawable(ColorStateList.valueOf(metrics[RIPPLE]),
            null, h.rounded(Color.WHITE, 12)));
        v.setOnClickListener(view -> action.run());
        SpringMotion.press(v,.04f);
        v.setFocusable(true);
    }

    private LinearLayout screen(String title, Runnable back, View trailing) {
        h.close();
        switches = null;
        Dialog dialog = new Dialog(h.owner(), android.R.style.Theme_Material_NoActionBar);
        h.popup = dialog;
        Window window = dialog.getWindow();
        window.setBackgroundDrawable(new ColorDrawable(background));
        window.setStatusBarColor(background);
        window.setNavigationBarColor(background);
        window.setWindowAnimations(0);
        window.getDecorView().setSystemUiVisibility(dark ? 0 :
            View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR | View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR);
        LinearLayout root = h.column();
        root.setLayoutDirection(android.text.TextUtils.getLayoutDirectionFromLocale(words.locale));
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
        circle.setStroke(Math.max(1, dp(.75f)), metrics[STROKE]);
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
        SpringMotion.sheet(root);
        dialog.setContentView(root);
        dialog.show();
        window.setLayout(-1, -1);
        return root;
    }

    private LinearLayout scroll(String title, Runnable back, View trailing) {
        LinearLayout root = screen(title, back, trailing);
        ScrollView scroll = new SpringScroll(h);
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
        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(-1, metrics[LINE]);
        params.setMarginStart(start);
        block.addView(line, params);
    }

    private LinearLayout row(LinearLayout block, Icon icon, String name) {
        int i = icon == null ? PLAIN : ICON;
        divider(block, metrics[i++]);
        LinearLayout row = new LinearLayout(h);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setPaddingRelative(metrics[i++], 0, metrics[i++], 0);
        row.setMinimumHeight(metrics[i++]);
        if (icon != null)
            row.addView(new Mark(icon), metrics[SYMBOL], metrics[SYMBOL]);
        TextView label = text(name, 14, ink);
        int indent = metrics[i++], vertical = metrics[i++];
        label.setPaddingRelative(indent, vertical, metrics[i], vertical);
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
        row.addView(new Mark(Icon.NEXT), metrics[NEXT], metrics[NEXT]);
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
        if (switches == null) switches = new Switches();
        Slide slide = new Slide(checked);
        switches.add(slide);
        row.addView(slide, metrics[TRACK_W], metrics[TRACK_H]);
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
        boolean enabled = ControlPosition.enabled(h);
        preview.setVisibility(enabled ? View.VISIBLE : View.GONE);
        LinearLayout enable = row(access, null, words.enable);
        Slide master = addSwitch(enable, enabled, words.enable);
        TextView hint = text(ControlPosition.hint(h), 14, metrics[HINT]);
        hint.setPadding(dp(12), dp(10), dp(12), 0);
        hint.setVisibility(enabled ? View.VISIBLE : View.GONE);
        tap(enable, () -> {
            if (!master.on) {
                permissions(true, false);
                return;
            }
            h.disableControls();
            master.flip();
            hint.setVisibility(View.GONE);
            preview.setVisibility(View.GONE);
        });
        link(access, null, "Permissions", () -> permissions(false, false));
        content.addView(hint, -1, -2);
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

    private static final int OPEN = 0, CHECK = 1, TOGGLE = 2;
    private static final int ENABLED = 0, WANTED = 1, GRANTED = 2, PROMPT = 3;
    private static native void setupStep(int event, boolean enable, boolean enabled,
        boolean wanted, boolean granted, boolean[] state);

    private final class Setup {
        final boolean enable;
        final boolean[] state = {false, h.prefs.getBoolean("cc_overlay", false), false, false};

        Setup(boolean enable) { this.enable = enable; }

        boolean[] step(int event) {
            boolean granted = (state[WANTED] || event == TOGGLE) && Settings.canDrawOverlays(h);
            setupStep(event, enable, !enable && ControlPosition.enabled(h), state[WANTED], granted, state);
            return state;
        }
    }

    static void setup(Home h, Runnable done) {
        ControlSettings settings = new ControlSettings(h);
        settings.afterSetup = done;
        settings.permissions(true, true);
    }
    private Runnable afterSetup;
    private Runnable restoreSetup;
    private void permissions(boolean enable, boolean fromHome) {
        permissions(new Setup(enable), fromHome, OPEN);
    }

    private void permissions(Setup setup, boolean fromHome, int event) {
        boolean enabled = setup.step(event)[ENABLED];
        TextView done = text("Done", 16, blue);
        done.setTypeface(h.art.bold);
        done.setGravity(Gravity.CENTER);
        done.setMinWidth(dp(60));
        LinearLayout content = scroll(words.title, fromHome ? null : this::main, done);
        Dialog owner = h.controlSetup = h.popup;
        TextView title = text("Permissions", 28, ink);
        heading(title);
        content.addView(title, -1, -2);
        TextView caption = text((enabled ? ControlPosition.hint(h)
            : "Turn on " + words.enable + " to use the edge swipe.") + " No permissions are needed on Home.", 15, ink);
        caption.setPadding(0, dp(6), 0, dp(20));
        content.addView(caption);
        LinearLayout group = group(content, null);
        Uri pkg = Uri.parse("package:" + h.getPackageName());
        restoreSetup = () -> permissions(setup, fromHome, CHECK);
        ArrayList<Runnable> checks = new ArrayList<>();
        access(group, "Display over other apps", "Swipe from the same edge inside other apps. Android may ask you to find GlassyAss in a list.",
            () -> setup.step(CHECK)[GRANTED], () -> {
                if (setup.step(TOGGLE)[PROMPT]) {
                    manage(new Intent(Settings.ACTION_MANAGE_OVERLAY_PERMISSION, pkg),
                        new Intent(Settings.ACTION_MANAGE_OVERLAY_PERMISSION));
                }
            }, checks);
        access(group, "Unrestricted battery use", "Only needed if Android stops the edge handle. Leaving optimization on saves power.",
            () -> h.powerBudget.power.isIgnoringBatteryOptimizations(h.getPackageName()),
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
        // Settings grants special access out of process. Recheck when the
        // dialog regains focus, also after denial or returning via Back.
        content.getViewTreeObserver().addOnWindowFocusChangeListener(focus -> {
            if (focus && h.controlSetup == owner && owner.isShowing())
                for (int i = 0; i < checks.size(); i++) checks.get(i).run();
        });
        tap(done, () -> {
            if (h.controlSetup != owner || !owner.isShowing()) return;
            boolean[] result = setup.step(CHECK);
            h.prefs.edit().putBoolean("cc_enabled", result[ENABLED])
                .putBoolean("cc_overlay", result[GRANTED])
                .putBoolean("cc_setup_done", true).apply();
            h.panels.updateControlEdge();
            if (afterSetup != null) afterSetup.run();
            else if (fromHome) h.controls();
            else main();
        });
    }

    private void access(LinearLayout parent, String title, String detail,
            java.util.function.BooleanSupplier granted, Runnable action, ArrayList<Runnable> checks) {
        divider(parent, metrics[START]);
        LinearLayout row = new LinearLayout(h);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setPaddingRelative(dp(16), dp(14), dp(12), dp(14));
        LinearLayout labels = h.column();
        TextView name = text(title, 16, ink);
        name.setTypeface(h.art.bold);
        labels.addView(name);
        TextView note = text(detail, 13, metrics[NOTE]);
        note.setPadding(0, dp(4), dp(12), 0);
        labels.addView(note);
        row.addView(labels, new LinearLayout.LayoutParams(0, -2, 1));
        Slide slide = addSwitch(row, granted.getAsBoolean(), title + ". " + detail);
        Runnable check = () -> {
            if (granted.getAsBoolean() != slide.on) slide.flip();
        };
        checks.add(check);
        tap(row, () -> {
            action.run();
            if (row.isAttachedToWindow()) check.run();
        });
        parent.addView(row, -1, -2);
    }

    private void manage(Intent page, Intent fallback) {
        Runnable open = () -> {
            try {
                h.owner().startActivity(page);
            } catch (android.content.ActivityNotFoundException | SecurityException unavailable) {
                h.safe(fallback);
            }
        };
        if (h.guard.locked.contains("com.android.settings")
                || (page.getComponent() != null && h.guard.locked.contains(page.getComponent().getPackageName()))) {
            Runnable restore = restoreSetup;
            h.guard.authenticate(() -> {
                if (restore != restoreSetup || h.isDestroyed() || h.isFinishing()) return;
                restore.run();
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
    private static native void switchFrames(int[] rows, int count, float density, boolean dark);

    // One batch per page. A focus change can animate all four permissions
    // together. The first dirty slide samples the others before replay.
    private final class Switches {
        private static final int STRIDE = 7;
        final ArrayList<Slide> slides = new ArrayList<>(4);
        int[] rows = new int[4*STRIDE];

        void add(Slide slide) {
            slides.add(slide);
            if (slides.size()*STRIDE > rows.length)
                rows = java.util.Arrays.copyOf(rows,2*rows.length);
        }
        void sample() {
            for (int i=0; i<slides.size(); ++i) {
                Slide s = slides.get(i);
                if (!s.changed()) continue;
                int at = s.offset;
                rows[at++] = 1;
                rows[at++] = s.lastWidth = s.getWidth();
                rows[at++] = s.lastHeight = s.getHeight();
                s.lastRtl = s.getLayoutDirection() == View.LAYOUT_DIRECTION_RTL;
                s.lastDensity = h.density;
                rows[at++] = s.lastRtl ? 1 : 0;
                rows[at++] = s.on ? 1 : 0;
                rows[at++] = Float.floatToRawIntBits(s.start);
                rows[at] = Float.floatToRawIntBits(s.lastFraction = s.fraction);
            }
            switchFrames(rows,slides.size(),h.density,dark);
        }
    }

    private final class Slide extends View {
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Switches batch = switches;
        private final int offset = batch.slides.size()*Switches.STRIDE;
        private int lastWidth = -1, lastHeight;
        private boolean lastRtl;
        private float lastDensity, lastFraction, progress;
        private ValueAnimator motion;
        private boolean on;
        private float start, fraction = 1;

        Slide(boolean initial) {
            super(h);
            on = initial;
            progress = on ? 1 : 0;
            setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
        }

        void flip() {
            if (motion != null)
                motion.cancel();
            start = progress;
            lastWidth = -1;
            on = !on;
            if (!Mini.motion(h)) {
                fraction = 1;
                invalidate();
                return;
            }
            if (motion == null) {
                motion = ValueAnimator.ofFloat(0, 1).setDuration(300);
                motion.setInterpolator(SpringMotion.TIMING);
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

        private boolean changed() {
            return fraction != lastFraction || getWidth() != lastWidth || getHeight() != lastHeight ||
                (getLayoutDirection() == LAYOUT_DIRECTION_RTL) != lastRtl || h.density != lastDensity;
        }
        @Override protected void onDraw(Canvas c) {
            if (changed()) batch.sample();
            // A reversal starts at the last drawn frame, even if a sibling
            // sampled this slide while it was clipped by the scroll view.
            int[] rows = batch.rows;
            int at = offset;
            int track = rows[++at];
            progress = Float.intBitsToFloat(rows[++at]);
            int width = getWidth(), height = getHeight();
            paint.setColor(track);
            c.drawRoundRect(0, 0, width, height, height, height, paint);
            paint.setColor(Color.WHITE);
            c.drawRoundRect(Float.intBitsToFloat(rows[++at]), Float.intBitsToFloat(rows[++at]),
                Float.intBitsToFloat(rows[++at]), Float.intBitsToFloat(rows[++at]), height, height, paint);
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
        for (Home.Item app : h.apps)
            if (app.component != null && h.visible(app)) apps.add(app);
        ControlCatalog packages = new ControlCatalog(apps.size(), i -> apps.get(i).component.getPackageName());
        packages.uniquePackages(h.getPackageName());
        LinearLayout root = screen(words.recorder, this::main, null);
        if (packages.size() == 0) {
            TextView empty = text(words.empty, 14, MUTED);
            empty.setGravity(Gravity.CENTER);
            root.addView(empty, -1, -1);
            return;
        }
        String selected = h.prefs.getString("cc_recorder", "");
        int tick = metrics[CHECK_SIZE];
        ListView list = new ListView(h);
        SpringScroll.tune(list);
        list.setBackground(h.rounded(fill, 24));
        list.setClipToOutline(true);
        boolean rtl = h.getResources().getConfiguration().getLayoutDirection() == View.LAYOUT_DIRECTION_RTL;
        list.setDivider(new InsetDrawable(new ColorDrawable(rule), rtl ? 0 : dp(60), 0, rtl ? dp(60) : 0, 0));
        list.setDividerHeight(metrics[LINE]);
        list.setAdapter(new BaseAdapter() {
            @Override public int getCount() { return packages.size(); }
            @Override public Home.Item getItem(int i) { return apps.get(packages.get(i)); }
            @Override public long getItemId(int i) { return i; }
            @Override public View getView(int i, View recycled, ViewGroup parent) {
                AppRow row = recycled == null ? new AppRow(tick) : (AppRow)recycled;
                row.bind(getItem(i), selected);
                return row;
            }
        });
        list.setOnItemClickListener((parent, view, i, id) -> {
            Home.Item app = apps.get(packages.get(i));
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
            divider(radios, dp(60));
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
                int i=TICK+1;
                p.setStrokeWidth(metrics[i++]);
                int x=metrics[i++], y=metrics[i++], jointX=metrics[i++], jointY=metrics[i++];
                c.drawLine(x,y,jointX,jointY,p);
                c.drawLine(jointX,jointY,metrics[i++],metrics[i],p);
            }
        });
        mark.setIntrinsicWidth(metrics[TICK]);
        mark.setIntrinsicHeight(metrics[TICK]);
        return mark;
    }

    private enum Icon {
        BACK, NEXT, CHECK, BACKGROUND, POSITION, EDITOR, RECORD, LANGUAGE, START, VIBRATE
    }

    private static final String[] LOCAL_MARKS={"local_ic_bg_control_center","local_ic_postion_control_center",
        "local_ic_icon_custom","local_ic_rec","local_ic_lang","local_ic_auto_start","local_ic_vibra"};

    private final class Mark extends View {
        private final int index;
        private int program;
        Mark(Icon icon) {
            super(h);
            index=icon.ordinal();
            int tile=index-Icon.BACKGROUND.ordinal();
            if (tile>=0) {
                if (h.themed) {
                    int res=getResources().getIdentifier(LOCAL_MARKS[tile],"drawable",h.getPackageName());
                    if (res!=0) {
                        setBackgroundResource(res);
                        setWillNotDraw(true);
                        return;
                    }
                }
                int at=TILES+2*tile;
                GradientDrawable bg=new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
                    new int[]{metrics[at],metrics[at+1]});
                bg.setCornerRadius(metrics[RADIUS]);
                setBackground(bg);
            }
            program=ControlGlyphs.markProgram(index);
        }
        @Override protected void onDraw(Canvas c) {
            int at=TRANSFORMS+4*index;
            float scale=Float.intBitsToFloat(metrics[at]);
            c.scale(scale,scale);
            float mirror=Float.intBitsToFloat(metrics[at+(getLayoutDirection()==LAYOUT_DIRECTION_RTL ? 2 : 1)]);
            if (mirror<0) {
                float pivot=Float.intBitsToFloat(metrics[at+3]);
                c.scale(mirror,1,pivot,pivot);
            }
            ControlGlyphs.drawMark(c,metrics[MARKS+index],program);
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
        FA("fa-IR", "مرکز کنترل", "فعال‌سازی", "شخصی‌سازی مرکز کنترل", "پس‌زمینه",
            "موقعیت", "ویرایش کنترل‌ها", "سایر تنظیمات", "انتخاب ضبط‌کننده صفحه", "زبان",
            "اجازه شروع خودکار", "لرزش", "پیش‌نمایش", "ضبط‌کننده پیش‌فرض", "بازگشت", "برنامه‌ای یافت نشد"),
        AR("ar-SA", "مركز التحكم", "تفعيل الميزة", "تخصيص مركز التحكم", "الخلفية",
            "الموضع", "تعديل عناصر التحكم", "إعدادات أخرى", "اختيار مسجل الشاشة", "اللغة",
            "السماح بالتشغيل التلقائي", "الاهتزاز", "معاينة", "المسجل الافتراضي", "رجوع", "لا توجد تطبيقات متاحة"),
        KO("ko-KR", "제어 센터", "기능 활성화", "제어 센터 사용자화", "배경",
            "위치", "제어 항목 편집", "기타 설정", "화면 녹화 앱 선택", "언어",
            "자동 시작 허용", "진동", "미리보기", "기본 녹화 앱", "뒤로", "사용 가능한 앱 없음"),
        RU("ru-RU", "Пункт управления", "Включить", "Настроить пункт управления", "Фон",
            "Расположение", "Редактор кнопок", "Другие настройки", "Выбор записи экрана", "Язык",
            "Разрешить автозапуск", "Вибрация", "Предпросмотр", "Запись по умолчанию", "Назад", "Приложений нет"),
        TR("tr-TR", "Denetim Merkezi", "Özelliği aç", "Denetim Merkezi’ni özelleştir", "Arka plan",
            "Konum", "Denetimleri düzenle", "Diğer ayarlar", "Ekran kaydediciyi seç", "Dil",
            "Otomatik başlatmaya izin ver", "Titreşim", "Önizleme", "Varsayılan kaydedici", "Geri", "Uygulama yok"),
        FIL("fil-PH", "Control Center", "Paganahin", "I-customize ang Control Center", "Background",
            "Posisyon", "Mga kontrol", "Iba pang setting", "Pumili ng recorder", "Wika",
            "Payagan ang awtomatikong pagsisimula", "Pag-vibrate", "Preview", "Default na recorder", "Bumalik", "Walang app"),
        MY("my-MM", "ထိန်းချုပ်ရေးစင်တာ", "ဖွင့်ရန်", "စိတ်ကြိုက်ပြင်ရန်", "နောက်ခံ",
            "နေရာ", "ခလုတ်များ", "အခြားဆက်တင်များ", "မှတ်တမ်းတင်အက်ပ် ရွေးရန်", "ဘာသာစကား",
            "အလိုအလျောက်စတင်ခွင့်", "တုန်ခါမှု", "အစမ်းကြည့်ရန်", "မူလမှတ်တမ်းတင်အက်ပ်", "နောက်သို့", "အက်ပ်မရှိပါ"),
        KM("km-KH", "មជ្ឈមណ្ឌលបញ្ជា", "បើកមុខងារ", "ប្ដូរតាមចិត្ត", "ផ្ទៃខាងក្រោយ",
            "ទីតាំង", "ប៊ូតុងបញ្ជា", "ការកំណត់ផ្សេងៗ", "ជ្រើសកម្មវិធីថតអេក្រង់", "ភាសា",
            "អនុញ្ញាតឱ្យចាប់ផ្តើមស្វ័យប្រវត្តិ", "រំញ័រ", "មើលជាមុន", "កម្មវិធីថតលំនាំដើម", "ត្រឡប់", "គ្មានកម្មវិធី"),
        SW("sw-KE", "Kituo cha udhibiti", "Washa", "Geuza kituo kukufaa", "Mandhari",
            "Nafasi", "Vidhibiti", "Mipangilio mingine", "Chagua kinasa skrini", "Lugha",
            "Ruhusu kuanza kiotomatiki", "Mtetemo", "Onyesho", "Kinasa chaguomsingi", "Rudi", "Hakuna programu"),
        UR("ur-PK", "کنٹرول سینٹر", "فعال کریں", "کنٹرول سینٹر ترتیب دیں", "پس منظر",
            "مقام", "کنٹرولز", "دیگر ترتیبات", "اسکرین ریکارڈر منتخب کریں", "زبان",
            "خودکار آغاز کی اجازت", "وائبریشن", "پیش منظر", "ڈیفالٹ ریکارڈر", "واپس", "کوئی ایپ نہیں"),
        BN("bn-BD", "কন্ট্রোল সেন্টার", "চালু করুন", "কন্ট্রোল সেন্টার সাজান", "পটভূমি",
            "অবস্থান", "নিয়ন্ত্রণ সম্পাদনা", "অন্যান্য সেটিংস", "স্ক্রিন রেকর্ডার বেছে নিন", "ভাষা",
            "নিজে থেকে চালুর অনুমতি", "কম্পন", "প্রিভিউ", "ডিফল্ট রেকর্ডার", "ফিরুন", "কোনও অ্যাপ নেই"),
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
            Locale language = tag.isEmpty() ? h.language.locale : Locale.forLanguageTag(tag);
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
