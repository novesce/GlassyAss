// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.*;
import android.appwidget.*;
import android.content.*;
import android.content.pm.PackageManager;
import android.graphics.Canvas;
import android.graphics.Outline;
import android.os.*;
import android.text.Editable;
import android.text.TextWatcher;
import android.util.SizeF;
import android.view.*;
import android.widget.*;
import java.nio.FloatBuffer;
import java.text.Collator;
import java.util.ArrayList;
import java.util.Collections;

// Slot identity survives moves and resizes. The native grid owns placement.
final class WidgetSlots extends FrameLayout {
    private final Home home;
    private final AppWidgetManager manager;
    private final AppWidgetHost host;
    private final Slot[] children = new Slot[2];
    private final int[] ids = {-1, -1};
    private static final String[] BUILTIN = {"Clock", "Calendar"};
    private static final String[] SIDE = {"Left", "Right"};
    // Home uses 273 for the default-launcher role.
    private static final int BIND = 271, CONFIGURE = 272, RECONFIGURE = 274;
    private static final int PHOTO = 285;
    private final int[] versions = new int[2];
    private static native void bindSize(long ptr, int slot, int mask, int[] dims);
    private static final int WRITE_MASK = 1, CLEAR_CELLS = 2, DELETE_PHOTO = 4, RELEASE_ID = 8;
    private static native int replacement(int slot, int previous, int current, int other, int mask, int next);
    private static native int matches(String labels, int[] ends, String query, byte[] visible);
    private int picking = -1, allocated = -1, pending;
    private ComponentName requested;
    private MotionEvent widgetDown;
    private boolean touchedSlot;
    private static native boolean pageDrag(long ptr, float dx, float dy);

    WidgetSlots(Home h, Bundle state) {
        super(h);
        home = h;
        manager = AppWidgetManager.getInstance(h);
        host = new AppWidgetHost(h, 6145) {
            @Override public void onAppWidgetRemoved(int id) {
                for (int i = 0; i < ids.length; i++)
                    if (ids[i] == id)
                        replace(i, null, mask());
            }
        };
        addView(h.surface, new LayoutParams(-1, -1));
        if (state != null) {
            picking = state.getInt("slot", -1);
            allocated = state.getInt("allocated", -1);
            pending = state.getInt("widgetStep", 0);
            String name = state.getString("widgetProvider");
            if (name != null)
                requested = ComponentName.unflattenFromString(name);
        }
        for (int i = 0; i < ids.length; i++)
            ids[i] = h.prefs.getInt("slot" + i, -1);
    }
    void save(Bundle b) {
        b.putInt("slot", picking);
        b.putInt("allocated", allocated);
        b.putInt("widgetStep", pending);
        if (requested != null)
            b.putString("widgetProvider", requested.flattenToString());
    }
    void start() {
        int[] owned = null;
        try {
            // Keep both saved IDs and any bind/configuration still in progress.
            owned = host.getAppWidgetIds();
            for (int id : owned)
                if (id != allocated)
                    release(id);
        } catch (RuntimeException ignored) {
            // Still try the saved IDs if the host inventory was unavailable.
        }
        for (int i = 0; i < ids.length; i++) {
            if (ids[i] == PhotoWidget.ID && !active(i)) {
                int slot = i;
                attach(i, new Slot(i, new PhotoWidget(home, i, null, () -> choosePhoto(slot))));
                home.surface.layoutScene(false);
            } else if (ids[i] > 0)
                restore(i, owned);
        }
        try {
            host.startListening();
        } catch (RuntimeException e) {
            message("Widget updates are unavailable");
        }
    }
    private void restore(int index, int[] owned) {
        int id = ids[index];
        try {
            // Older releases do not notify the host when an app is uninstalled.
            if (owned != null && !home.getPackageManager().isSafeMode()) {
                boolean found = false;
                for (int candidate : owned)
                    found |= candidate == id;
                if (!found) {
                    replace(index, null, mask());
                    return;
                }
            }
            if (active(index) && children[index].sizeFailed) {
                // Retry after a service interruption without hammering the
                // widget service on every frame of a page animation.
                children[index].widthDp = children[index].heightDp = 0;
                home.surface.invalidate();
            } else if (!active(index)) {
                AppWidgetProviderInfo info = manager.getAppWidgetInfo(id);
                if (info != null) {
                    attach(index, new Slot(index, id, info));
                    home.surface.layoutScene(false);
                }
            }
        } catch (RuntimeException e) {
            message("Could not load the " + SIDE[index] + " widget");
        }
    }
    void stop() {
        clearDown();
        try {
            host.stopListening();
        } catch (RuntimeException ignored) {
        }
    }
    void message(String s) {
        Toast.makeText(home, s, Toast.LENGTH_SHORT).show();
    }
    int mask() {
        return home.widgets ? home.prefs.getInt("widgetMask", 3) & 3 : 0;
    }
    void confirmRemoval(int index) {
        int bit = 1 << index;
        if ((mask() & bit) == 0)
            return;
        home.catalog.confirm("Remove “" + label(index) + "”?",
            "This widget will be removed from your Home Screen.", "Remove", () -> {
                replace(index, null, mask() & ~bit);
                home.edit(true);
            });
    }
    private void clearDown() {
        if (widgetDown != null) widgetDown.recycle();
        widgetDown = null;
    }
    static boolean verticalDrag(float dx, float dy, int slop) {
        return Math.abs(dy) >= Math.max(slop, Math.abs(dx));
    }
    boolean keepScroll(MotionEvent e, int slop) {
        if (widgetDown == null || !verticalDrag(e.getX() - widgetDown.getX(),
                e.getY() - widgetDown.getY(), slop)) return false;
        clearDown(); // A later diagonal move must not start paging either.
        return true;
    }
    @Override public boolean dispatchTouchEvent(MotionEvent e) {
        // A widget provider must never receive a tap on its edit badge.
        int action = e.getActionMasked();
        if (action != MotionEvent.ACTION_MOVE) clearDown();
        if (home.panels.editing()) return home.surface.dispatchTouchEvent(e);
        if (action == MotionEvent.ACTION_DOWN) touchedSlot = false;
        boolean handled = super.dispatchTouchEvent(e);
        if (action == MotionEvent.ACTION_DOWN && touchedSlot)
            widgetDown = MotionEvent.obtain(e);
        return handled;
    }
    @Override public boolean onInterceptTouchEvent(MotionEvent e) {
        // Keep taps and vertical scrolling with RemoteViews. A horizontal
        // page swipe uses the same threshold and coordinates as Home. The
        // framework cancels the child and sends subsequent events here.
        if (widgetDown == null || e.getActionMasked() != MotionEvent.ACTION_MOVE ||
            !pageDrag(home.ptr, e.getX() - widgetDown.getX(), e.getY() - widgetDown.getY()))
            return false;
        home.surface.dispatchTouchEvent(widgetDown);
        clearDown();
        home.surface.dispatchTouchEvent(e);
        return true;
    }
    @Override public boolean onTouchEvent(MotionEvent e) {
        return home.surface.dispatchTouchEvent(e);
    }
    @Override
    protected void dispatchDraw(Canvas canvas) {
        super.dispatchDraw(canvas);
        home.surface.drawSpotlight(canvas);
        if (home.panels.editing()) {
            for (Slot frame : children) {
                if (frame == null || frame.getVisibility() != VISIBLE)
                    continue;
                canvas.save();
                canvas.concat(frame.getMatrix());
                canvas.concat(frame.widget.getMatrix());
                home.surface.removeBadge(canvas, 0, 0, home.surface.iconSize, home.panels.editElapsed());
                canvas.restore();
            }
        }
    }
    private void sheet(LinearLayout box, boolean tall) {
        if (!tall) {
            // Keep all slot actions reachable in landscape and with large text.
            ScrollView scroll = new ScrollView(home);
            scroll.addView(box);
            box = home.column();
            box.addView(scroll);
        }
        home.sheet(box, tall, null);
        box.setBackground(GlassPane.wallpaper(home, box, 0xce202027, home.dp(30), .1f));
    }
    private void row(LinearLayout box, String title, Runnable action) {
        TextView item = home.row(box, title, action);
        item.setMinHeight(home.dp(48));
        item.setFocusable(true);
        item.setMaxLines(2);
        item.setEllipsize(android.text.TextUtils.TruncateAt.END);
    }
    void change(int index) {
        LinearLayout box = home.column();
        boolean visible = (mask() & (1 << index)) != 0;
        home.header(box, slotTitle(index), null, null);
        if (visible)
            row(box, "Move or resize", () -> WidgetEditor.open(home, index));
        else if (active(index))
            row(box, "Show " + label(index), () -> {
                home.close();
                replace(index, children[index], mask() | (1 << index));
            });
        row(box, "Customize widget", () -> new Customize(home).widget(index));
        row(box, ids[index] == PhotoWidget.ID ? "Change Photo" : "Choose a photo", () -> choosePhoto(index));
        row(box, "Choose installed widget", () -> pick(index));
        if (ids[index] > 0 && active(index) && reconfigurable(children[index].provider.getAppWidgetInfo()))
            row(box, "Configure " + label(index), () -> {
                home.close();
                try {
                    host.startAppWidgetConfigureActivityForResult(home, ids[index], 0, RECONFIGURE, null);
                } catch (RuntimeException e) {
                    message("Cannot configure that widget");
                }
            });
        if (active(index) || ids[index] > 0 || !visible)
            row(box, "Restore " + BUILTIN[index], () -> {
                home.close();
                replace(index, null, mask() | (1 << index));
            });
        if (visible)
            row(box, "Remove " + label(index), () -> confirmRemoval(index));
        sheet(box, false);
    }
    void addWidget() {
        pick(-1);
    }
    String slotTitle(int index) {
        boolean hidden = (mask() & (1 << index)) == 0;
        String name = hidden && ids[index] == -1 ? "Empty" : label(index) + (hidden ? " (hidden)" : "");
        // After a move or swap the slot number no longer implies a side.
        boolean moved = home.prefs.contains("widgetCells0") || home.prefs.contains("widgetCells1");
        return (moved ? "Slot " + (index + 1) : SIDE[index]) + "   ·   " + name;
    }
    private void choosePhoto(int index) {
        versions[index]++;
        PhotoWidget.pick(home, PHOTO + index);
    }
    private void chooseSlot(AppWidgetProviderInfo provider, String title) {
        LinearLayout box = home.column();
        home.header(box, "Choose a slot", null, null);
        box.addView(home.title(provider == null
            ? "Choose a slot, then pick a photo. A private copy stays on Home until you replace or remove it."
            : "Place " + title + " in an empty slot or replace a widget.", 15));
        for (int i = 0; i < ids.length; i++) {
            int slot = i;
            row(box, slotTitle(i), () -> {
                if (provider == null) choosePhoto(slot);
                else request(slot, provider);
            });
        }
        sheet(box, false);
    }
    private String widgetName(AppWidgetProviderInfo info) {
        try {
            String label = info.loadLabel(home.getPackageManager());
            if (label != null && !label.trim().isEmpty())
                return label.trim();
        } catch (RuntimeException ignored) {
        }
        return info.provider.getShortClassName();
    }
    private String providerTitle(AppWidgetProviderInfo info) {
        PackageManager pm = home.getPackageManager();
        String app = info.provider.getPackageName();
        try {
            app = pm.getApplicationLabel(pm.getApplicationInfo(app, 0)).toString();
        } catch (PackageManager.NameNotFoundException | RuntimeException ignored) {
        }
        String name = widgetName(info);
        return app.equalsIgnoreCase(name) ? name : app + "   ·   " + name;
    }
    private void pick(int index) {
        if (home.getPackageManager().isSafeMode()) {
            message("Widgets are unavailable in safe mode");
            return;
        }
        LinearLayout outer = home.column(), rows = home.column();
        home.header(outer, index < 0 ? "Add Widget" : slotTitle(index), null, null);
        EditText search = home.field("Search widgets");
        outer.addView(search);
        ScrollView scroll = new ScrollView(home);
        scroll.addView(rows);
        outer.addView(scroll, new LinearLayout.LayoutParams(-1, 0, 1));
        TextView status = home.title("Loading Android widgets…", 15);
        status.setGravity(Gravity.CENTER);
        rows.addView(status, -1, home.dp(56));
        row(rows, "Photos   ·   Choose a photo", () -> {
            if (index < 0) chooseSlot(null, "Photos");
            else choosePhoto(index);
        });
        if (index < 0) {
            LinearLayout slots = new LinearLayout(home);
            for (int i = 0; i < ids.length; i++) {
                int slot = i;
                TextView button = home.button(slotTitle(i), () -> change(slot));
                button.setMinHeight(home.dp(48));
                button.setMaxLines(2);
                button.setEllipsize(android.text.TextUtils.TruncateAt.END);
                button.setFocusable(true);
                button.setContentDescription("Manage " + slotTitle(i));
                slots.addView(button, new LinearLayout.LayoutParams(0, -2, 1));
            }
            outer.addView(slots);
        }
        sheet(outer, true);
        // Loading other apps' labels can require package and resource I/O.
        home.icons.execute(() -> {
            ArrayList<Choice> choices = new ArrayList<>();
            try {
                for (AppWidgetProviderInfo info : manager.getInstalledProviders()) {
                    if (info == null || info.provider == null
                        || (info.widgetCategory & AppWidgetProviderInfo.WIDGET_CATEGORY_HOME_SCREEN) == 0
                        || (Build.VERSION.SDK_INT >= 28
                            && (info.widgetFeatures & AppWidgetProviderInfo.WIDGET_FEATURE_HIDE_FROM_PICKER) != 0))
                        continue;
                    choices.add(new Choice(info, providerTitle(info)));
                }
                Collator order = Collator.getInstance();
                choices.sort((a, b) -> order.compare(a.title, b.title));
            } catch (RuntimeException e) {
                home.ui.post(() -> {
                    if (outer.isAttachedToWindow()) message("Android widgets are unavailable");
                });
            }
            home.ui.post(() -> {
                if (!outer.isAttachedToWindow())
                    return;
                for (Choice choice : choices)
                    row(rows, choice.title, () -> {
                        if (index < 0)
                            chooseSlot(choice.info, choice.title);
                        else
                            request(index, choice.info);
                    });
                PickerFilter labels = new PickerFilter(choices.size() + 1);
                labels.add("photos gallery choose a photo");
                for (Choice choice : choices) labels.add(choice.filter);
                TextWatcher filter = new TextWatcher() {
                    public void beforeTextChanged(CharSequence s, int start, int count, int after) {}
                    public void afterTextChanged(Editable s) {}
                    public void onTextChanged(CharSequence s, int start, int before, int count) {
                        boolean any = labels.apply(rows, 1, s);
                        status.setText("No matching widgets");
                        status.setVisibility(any ? GONE : VISIBLE);
                        scroll.scrollTo(0, 0);
                    }
                };
                search.addTextChangedListener(filter);
                filter.onTextChanged(search.getText(), 0, 0, 0);
            });
        });
    }
    // Keep locale folding on Android. Both pickers reuse the folded
    // labels, boundaries and result buffer across all keystrokes.
    static final class PickerFilter {
        private StringBuilder text = new StringBuilder();
        private final int[] ends;
        private final byte[] visible;
        private int used;
        private String labels;

        PickerFilter(int count) {
            ends = new int[count];
            visible = new byte[count];
        }
        void add(String folded) {
            text.append(folded);
            ends[used++] = text.length();
        }
        boolean apply(LinearLayout rows, int offset, CharSequence input) {
            if (labels == null) {
                labels = text.toString();
                text = null;
            }
            int count = matches(labels, ends, Home.fold(input.toString().trim()), visible);
            for (int i = 0; i < used; ++i)
                rows.getChildAt(offset + i).setVisibility(visible[i] != 0 ? VISIBLE : GONE);
            return count > 0;
        }
    }

    private static final class Choice {
        final AppWidgetProviderInfo info;
        final String title, filter;
        Choice(AppWidgetProviderInfo info, String title) {
            this.info = info;
            this.title = title;
            filter = Home.fold(title + " " + info.provider.getPackageName());
        }
    }
    private void request(int index, AppWidgetProviderInfo provider) {
        home.close();
        if (allocated > 0)
            abandon();
        versions[index]++;
        picking = index;
        requested = provider.provider;
        pending = BIND;
        try {
            allocated = host.allocateAppWidgetId();
            if (allocated <= 0) {
                abandon();
                message("Android widgets are unavailable");
                return;
            }
            Bundle options = new Bundle();
            options.putInt(AppWidgetManager.OPTION_APPWIDGET_HOST_CATEGORY,
                AppWidgetProviderInfo.WIDGET_CATEGORY_HOME_SCREEN);
            int[] dims = new int[2];
            bindSize(home.ptr, index, mask(), dims);
            if (dims[0] > 0 && dims[1] > 0) sizeOptions(options, dims[0], dims[1]);
            UserHandle profile = provider.getProfile();
            if (manager.bindAppWidgetIdIfAllowed(allocated, profile, requested, options))
                result(BIND, Activity.RESULT_OK, null);
            else
                home.startActivityForResult(new Intent(AppWidgetManager.ACTION_APPWIDGET_BIND)
                    .putExtra(AppWidgetManager.EXTRA_APPWIDGET_PROVIDER, requested)
                    .putExtra(AppWidgetManager.EXTRA_APPWIDGET_PROVIDER_PROFILE, profile)
                    .putExtra(AppWidgetManager.EXTRA_APPWIDGET_OPTIONS, options)
                    .putExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, allocated), BIND);
        } catch (RuntimeException e) {
            abandon();
            message("Widget could not be added");
        }
    }
    private static boolean reconfigurable(AppWidgetProviderInfo info) {
        return info != null && info.configure != null && Build.VERSION.SDK_INT >= 28
            && (info.widgetFeatures & AppWidgetProviderInfo.WIDGET_FEATURE_RECONFIGURABLE) != 0;
    }
    private static boolean optional(AppWidgetProviderInfo info) {
        return Build.VERSION.SDK_INT >= 31 && reconfigurable(info)
            && (info.widgetFeatures & AppWidgetProviderInfo.WIDGET_FEATURE_CONFIGURATION_OPTIONAL) != 0;
    }
    private void release(int id) {
        if (id <= 0 || id == ids[0] || id == ids[1])
            return;
        try {
            host.deleteAppWidgetId(id);
        } catch (RuntimeException ignored) {
            // Retry orphan cleanup the next time Home starts.
        }
    }
    private void abandon() {
        release(allocated);
        clearPending();
    }
    private void clearPending() {
        allocated = picking = -1;
        pending = 0;
        requested = null;
    }
    boolean result(int code, int result, Intent value) {
        if (code == PHOTO || code == PHOTO + 1) {
            if (result != Activity.RESULT_OK) return true;
            int index = code - PHOTO;
            if (value == null || value.getData() == null || !"content".equals(value.getData().getScheme())) {
                message("No readable photo was selected");
                return true;
            }
            int version = ++versions[index];
            PhotoWidget.prepare(home, index, value.getData(), () -> versions[index] == version, image -> {
                PhotoWidget photo = new PhotoWidget(home, index, image, () -> choosePhoto(index));
                replace(index, new Slot(index, photo), mask() | (1 << index));
                home.surface.event(5, 0, 0, 0);
            });
            return true;
        }
        // A canceled reconfiguration must never delete an existing widget.
        if (code == RECONFIGURE)
            return true;
        if (code != BIND && code != CONFIGURE)
            return false;
        if (code != pending || picking < 0 || picking >= ids.length || allocated <= 0)
            return true;
        if (result != Activity.RESULT_OK) {
            abandon();
            return true;
        }
        Slot slot;
        try {
            // Some providers return RESULT_OK without data. Only use our own ID.
            AppWidgetProviderInfo info = manager.getAppWidgetInfo(allocated);
            if (info == null || requested == null || !requested.equals(info.provider)
                || (value != null && value.getIntExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, allocated)
                        != allocated)) {
                abandon();
                message("Widget is no longer available");
                return true;
            }
            if (code == BIND && info.configure != null && !optional(info)) {
                pending = CONFIGURE;
                host.startAppWidgetConfigureActivityForResult(home, allocated, 0, CONFIGURE, null);
                return true;
            }
            slot = new Slot(picking, allocated, info);
        } catch (RuntimeException e) {
            message(pending == CONFIGURE ? "Cannot configure that widget" : "Widget could not be added");
            abandon();
            return true;
        }
        // Keep the previous view, ID and visibility until the new view exists.
        replace(picking, slot, mask() | (1 << picking));
        clearPending();
        home.surface.event(5, 0, 0, 0); // Show the first Home page.
        return true;
    }
    private void attach(int index, Slot slot) {
        if (slot == children[index])
            return;
        if (children[index] != null)
            removeView(children[index]);
        children[index] = slot;
        if (slot != null)
            addView(slot, new LayoutParams(1, 1, Gravity.TOP | Gravity.LEFT));
    }
    private void replace(int index, Slot slot, int nextMask) {
        int previous = ids[index];
        attach(index, slot);
        versions[index]++;
        ids[index] = slot == null ? -1 : slot.provider == null ? PhotoWidget.ID : slot.provider.getAppWidgetId();
        SharedPreferences.Editor prefs = home.prefs.edit().putInt("slot" + index, ids[index]);
        int actions = replacement(index, previous, ids[index], ids[1 - index], mask(), nextMask);
        if ((actions & WRITE_MASK) != 0) {
            home.widgets = nextMask != 0;
            prefs.putInt("widgetMask", nextMask).putBoolean("widgets", home.widgets);
        }
        if ((actions & CLEAR_CELLS) != 0) prefs.remove("widgetCells" + index);
        prefs.apply();
        if ((actions & DELETE_PHOTO) != 0) PhotoWidget.remove(home, index);
        if ((actions & RELEASE_ID) != 0) release(previous);
        home.surface.layoutScene(false);
    }
    boolean active(int index) {
        return children[index] != null;
    }
    void style() {
        for (int i=0;i<children.length;i++) if (children[i]!=null) children[i].style(i);
    }
    String label(int index) {
        return active(index) ? children[index].name : BUILTIN[index];
    }

    private static void sizeOptions(Bundle options, int dw, int dh) {
        options.putInt(AppWidgetManager.OPTION_APPWIDGET_MIN_WIDTH, dw);
        options.putInt(AppWidgetManager.OPTION_APPWIDGET_MAX_WIDTH, dw);
        options.putInt(AppWidgetManager.OPTION_APPWIDGET_MIN_HEIGHT, dh);
        options.putInt(AppWidgetManager.OPTION_APPWIDGET_MAX_HEIGHT, dh);
        if (Build.VERSION.SDK_INT >= 31)
            options.putParcelableArrayList(AppWidgetManager.OPTION_APPWIDGET_SIZES,
                new ArrayList<>(Collections.singletonList(new SizeF(dw, dh))));
    }

    // The page pivot belongs to the frame. Its child rocks about its own center.
    private final class Slot extends FrameLayout {
        final View widget;
        final AppWidgetHostView provider;
        final String name;
        private final GestureDetector hold;
        private boolean editing;
        private int widthDp, heightDp;
        private boolean sizeFailed;

        Slot(int index, int id, AppWidgetProviderInfo info) {
            this(index, host.createView(home, id, info), widgetName(info));
        }
        Slot(int index, PhotoWidget photo) {
            this(index, photo, "Photos");
        }
        private Slot(int index, View view, String title) {
            super(home);
            name = title;
            widget = view;
            provider = view instanceof AppWidgetHostView ? (AppWidgetHostView) view : null;
            widget.setPadding(0, 0, 0, 0);
            widget.setOutlineProvider(new ViewOutlineProvider() {
                public void getOutline(View view, Outline outline) {
                    int w = view.getWidth(), h = view.getHeight();
                    outline.setRoundRect(0,0,w,h,Math.min(w,h)*.19f*corners);
                }
            });
            widget.setClipToOutline(true);
            setClipChildren(false);
            addView(widget, new LayoutParams(-1, -1));
            setVisibility(INVISIBLE);
            // Expose the same options through Android's accessibility long-click.
            widget.setOnLongClickListener(v -> {
                if (home.panels.editing() || home.popup != null)
                    return false;
                clearDown();
                change(index);
                return true;
            });
            hold = new GestureDetector(home, new GestureDetector.SimpleOnGestureListener() {
                @Override public boolean onDown(MotionEvent e) {
                    return true;
                }
                @Override public void onLongPress(MotionEvent e) {
                    if (!isShown() || !hasWindowFocus() || home.panels.editing())
                        return;
                    // Cancel any pressed RemoteViews child before opening its menu.
                    MotionEvent cancel = MotionEvent.obtain(e);
                    cancel.setAction(MotionEvent.ACTION_CANCEL);
                    Slot.super.dispatchTouchEvent(cancel);
                    cancel.recycle();
                    widget.performLongClick();
                }
            });
            setOnClickListener(v -> {
                if (home.panels.editing())
                    confirmRemoval(index);
            });
            setClickable(false);
            setFocusable(false);
        }
        @Override public boolean dispatchTouchEvent(MotionEvent e) {
            if (e.getActionMasked() == MotionEvent.ACTION_DOWN) touchedSlot = true;
            hold.onTouchEvent(e);
            super.dispatchTouchEvent(e);
            // Even empty provider space must not launch the clock/calendar behind it.
            return true;
        }
        void editMode(boolean enabled) {
            if (editing == enabled)
                return;
            editing = enabled;
            // Touch uses Surface's badge hit test. Mirror it for TalkBack and keyboard users.
            widget.setImportantForAccessibility(enabled ? IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS
                                                         : IMPORTANT_FOR_ACCESSIBILITY_AUTO);
            setDescendantFocusability(enabled ? FOCUS_BLOCK_DESCENDANTS : FOCUS_AFTER_DESCENDANTS);
            setContentDescription(enabled ? "Remove " + name + " widget" : null);
            setClickable(enabled);
            setFocusable(enabled);
        }
        private float corners=1;
        private int inset;
        private Look styled;
        void style(int index) {
            if (styled==home.look) return;
            styled=home.look;
            Coating coating=Coating.forArea(home,Look.LEFT+index);
            boolean frame=coating!=null && styled.get(Look.LEFT+index,Look.MODE)!=Look.BARE;
            corners=coating==null ? 1 : styled.get(Look.LEFT+index,Look.CURVE)*.01f;
            inset=frame ? styled.v[Look.FRAME] : 0;
            int p=home.dp(inset);
            setPadding(p,p,p,p);
            setBackground(frame ? coating.over(home.rounded(0x44282939,24),home.dp(24)) : null);
            widget.invalidateOutline();
        }
        void size(int w, int h, int dw, int dh) {
            dw=Math.max(1,dw-inset*2);
            dh=Math.max(1,dh-inset*2);
            LayoutParams lp = (LayoutParams) getLayoutParams();
            if (lp.width != w || lp.height != h) {
                lp.width = w;
                lp.height = h;
                setLayoutParams(lp);
            }
            // Let the frame follow the drag locally. Publishing temporary
            // dimensions can reconfigure a provider even if the user cancels.
            if (provider == null || home.surface.widgetPreview != null || (dw == widthDp && dh == heightDp))
                return;
            widthDp = dw;
            heightDp = dh;
            // Padding is zero here. updateAppWidgetSize would subtract system padding
            // from the grid's already exact content bounds a second time.
            Bundle options = new Bundle();
            sizeOptions(options, dw, dh);
            try {
                provider.updateAppWidgetOptions(options);
                sizeFailed = false;
            } catch (RuntimeException ignored) {
                sizeFailed = true;
            }
        }
    }
    private int shown;
    void begin() {
        shown = 0;
    }
    // Read the page pivot, child motion and provider dimensions from the
    // same plan as the painted widget, including the idle reset pose.
    void place(int index, float x, float y, FloatBuffer plan, int at, int pose) {
        Slot v = children[index];
        if (v == null)
            return;
        View widget = v.widget;
        v.style(index);
        shown |= 1 << index;
        v.size((int) plan.get(at), (int) plan.get(at + 1), (int) plan.get(at + 2), (int) plan.get(at + 3));
        v.editMode(home.panels.editing());
        EditMotion.place(widget, plan, pose);
        v.setTranslationX(x);
        v.setTranslationY(y);
        v.setPivotX(plan.get(at + 4));
        v.setPivotY(plan.get(at + 5));
        v.setRotation(plan.get(at + 6));
        v.setRotationY(plan.get(at + 7));
        v.setScaleX(plan.get(at + 8));
        v.setScaleY(plan.get(at + 8));
        v.setAlpha(plan.get(at + 9));
        v.setVisibility(VISIBLE);
    }
    void finish() {
        for (int i = 0; i < 2; i++)
            if (children[i] != null && (shown & (1 << i)) == 0)
                children[i].setVisibility(INVISIBLE);
    }
}
