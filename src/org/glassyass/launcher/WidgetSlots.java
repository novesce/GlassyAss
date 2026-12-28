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
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.FloatBuffer;
import java.text.Collator;
import java.util.ArrayList;
import java.util.List;

// Slot identity survives moves and resizes. The native grid owns placement.
final class WidgetSlots extends FrameLayout {
    private final Home home;
    private final AppWidgetManager manager;
    private final AppWidgetHost host;
    private final Slot[] children = new Slot[2];
    // IDs, then generations for outstanding photo requests.
    private final int[] slots = {-1, -1, 0, 0};
    private static final String[] BUILTIN = {"Clock", "Calendar"};
    private static final String[] SIDE = {"Left", "Right"};
    // Home uses 273 for the default-launcher role.
    private static final int BIND = 271, CONFIGURE = 272, RECONFIGURE = 274;
    private static final int PHOTO = 285;
    private static final int REMOVE = -1, KEEP = 0, SHOW = 1;
    private static native void bindSize(long ptr, int slot, int mask, int[] dims);
    private static final int WRITE_MASK = 1, CLEAR_CELLS = 2, DELETE_PHOTO = 4, RELEASE_ID = 8;
    private static native int replacement(int[] slots, int slot, int current, int mask, int visibility);
    private static native int matches(String labels, int[] ends, String query, byte[] visible);
    private static native int filterChanges(String labels, int[] index, int count, String query,
        boolean narrowing, int offset);
    private static final int LOAD_PHOTO = 1, LOAD_PROVIDER = 2, RETRY = 3, MISSING = 4;
    // Main-thread scratch for menu rows or the three frame style words.
    private final int[] slotPlan = new int[10];
    private static final int UNHANDLED = 0, CONSUME = 1, ABANDON = 2, FIRST_PHOTO = 4, SECOND_PHOTO = 5;
    private static final int REJECT = 0, PROMPT = 1;
    private static native int inventory(int[] owned, int left, int right, int pending);
    private static native int restoreAction(int slot, int id, boolean active, boolean failed, int present);
    private static native int menu(int slot, int mask, int id, boolean active, boolean configure, int features, int[] rows);
    private static native boolean pickable(int category, int features);
    private static native int providers(int[] pairs);
    private static native int route(int code, boolean ok, int pending, int slot, int allocated);
    private static native int binding(int code, boolean matches, int allocated, int returned,
        boolean configure, int features, int sdk);
    private static native float appearance(int mode, int curve, int inset, float density, int[] out);
    private static native long contentSize(int width, int height, int inset);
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
                for (int i = 0; i < children.length; i++)
                    if (slots[i] == id)
                        replace(i, null, KEEP);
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
        for (int i = 0; i < children.length; i++)
            slots[i] = h.prefs.getInt("slot" + i, -1);
    }
    void save(Bundle b) {
        b.putInt("slot", picking);
        b.putInt("allocated", allocated);
        b.putInt("widgetStep", pending);
        if (requested != null)
            b.putString("widgetProvider", requested.flattenToString());
    }
    void start() {
        int present = 3;
        try {
            int[] owned = host.getAppWidgetIds();
            present = inventory(owned, slots[0], slots[1], allocated);
            if (owned != null)
                for (int id : owned) release(id);
        } catch (RuntimeException ignored) {
            // Still try the saved IDs if the host inventory was unavailable.
        }
        for (int i = 0; i < children.length; i++) restore(i, present);
        try {
            host.startListening();
        } catch (RuntimeException e) {
            message("Widget updates are unavailable");
        }
    }
    private void restore(int index, int present) {
        int id = slots[index];
        try {
            // In safe mode a temporarily absent provider is still ours.
            if (id > 0 && present != 3 && home.getPackageManager().isSafeMode()) present = 3;
            Slot child = children[index];
            switch (restoreAction(index, id, child != null, child != null && child.sizeFailed, present)) {
            case MISSING:
                replace(index, null, KEEP);
                break;
            case RETRY:
                // Retry after a service interruption, never every animation frame.
                child.state |= RETRY_SIZE;
                home.surface.invalidate();
                break;
            case LOAD_PHOTO:
                attach(index, new Slot(index, new PhotoWidget(home, index, null, () -> choosePhoto(index))));
                home.surface.layoutScene(false);
                break;
            case LOAD_PROVIDER:
                AppWidgetProviderInfo info = manager.getAppWidgetInfo(id);
                if (info != null) {
                    attach(index, new Slot(index, id, info));
                    home.surface.layoutScene(false);
                }
                break;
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
                replace(index, null, REMOVE);
                home.edit(true);
            });
    }
    void clearDown() {
        if (widgetDown != null) widgetDown.recycle();
        widgetDown = null;
    }
    MotionEvent pendingDown() { return widgetDown; }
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
            ScrollView scroll = new SpringScroll(home);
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
        AppWidgetProviderInfo info = slots[index] > 0 && active(index)
            ? children[index].provider.getAppWidgetInfo() : null;
        int end = menu(index, mask(), slots[index], active(index), info != null && info.configure != null,
            features(info), slotPlan);
        home.header(box, plannedTitle(index), null, null);
        for (int at = 3; at < end; ++at) {
            switch (slotPlan[at]) {
            case 0: row(box, "Move or resize", () -> WidgetEditor.open(home, index)); break;
            case 1: row(box, "Show " + label(index), () -> {
                home.close();
                replace(index, children[index], SHOW);
            }); break;
            case 2: row(box, "Customize widget", () -> new Customize(home).widget(index)); break;
            case 3: case 4:
                row(box, slotPlan[at] == 3 ? "Change Photo" : "Choose a photo", () -> choosePhoto(index));
                break;
            case 5: row(box, "Choose installed widget", () -> pick(index)); break;
            case 6: row(box, "Configure " + label(index), () -> {
                home.close();
                try {
                    host.startAppWidgetConfigureActivityForResult(home, slots[index], 0, RECONFIGURE, null);
                } catch (RuntimeException e) {
                    message("Cannot configure that widget");
                }
            }); break;
            case 7: row(box, "Restore " + BUILTIN[index], () -> {
                home.close();
                replace(index, null, SHOW);
            }); break;
            case 8: row(box, "Remove " + label(index), () -> confirmRemoval(index)); break;
            }
        }
        sheet(box, false);
    }
    void addWidget() {
        pick(-1);
    }
    String slotTitle(int index) {
        menu(index, mask(), slots[index], active(index), false, 0, slotPlan);
        return plannedTitle(index);
    }
    private String plannedTitle(int index) {
        String name = slotPlan[0] == 2 ? "Empty" : label(index) + (slotPlan[0] == 1 ? " (hidden)" : "");
        // After a move or swap the slot number no longer implies a side.
        boolean moved = home.prefs.contains("widgetCells0") || home.prefs.contains("widgetCells1");
        return (moved ? "Slot " + slotPlan[1] : SIDE[index]) + "   ·   " + name;
    }
    private void choosePhoto(int index) {
        slots[2 + index]++;
        PhotoWidget.pick(home, PHOTO + index);
    }
    private void chooseSlot(AppWidgetProviderInfo provider, String title) {
        LinearLayout box = home.column();
        home.header(box, "Choose a slot", null, null);
        box.addView(home.title(provider == null
            ? "Choose a slot, then pick a photo. A private copy stays on Home until you replace or remove it."
            : "Place " + title + " in an empty slot or replace a widget.", 15));
        for (int i = 0; i < children.length; i++) {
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
        ScrollView scroll = new SpringScroll(home);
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
            for (int i = 0; i < children.length; i++) {
                int slot = i;
                String title = slotTitle(i);
                TextView button = home.button(title, () -> change(slot));
                button.setMinHeight(home.dp(48));
                button.setMaxLines(2);
                button.setEllipsize(android.text.TextUtils.TruncateAt.END);
                button.setFocusable(true);
                button.setContentDescription("Manage " + title);
                slots.addView(button, new LinearLayout.LayoutParams(0, -2, 1));
            }
            outer.addView(slots);
        }
        sheet(outer, true);
        // Loading other apps' labels can require package and resource I/O.
        home.icons.execute(() -> {
            ArrayList<Choice> choices = new ArrayList<>();
            try {
                List<AppWidgetProviderInfo> installed = manager.getInstalledProviders();
                int[] pairs = new int[installed.size() * 2];
                for (int i = 0, at = 0; i < installed.size(); ++i, at += 2) {
                    AppWidgetProviderInfo info = installed.get(i);
                    if (info == null || info.provider == null) continue;
                    pairs[at] = info.widgetCategory;
                    pairs[at + 1] = features(info);
                }
                int count = providers(pairs);
                choices.ensureCapacity(count);
                for (int i = 0; i < count; ++i) {
                    choices.add(new Choice(installed.get(pairs[i]), index));
                }
                Collator order = Collator.getInstance();
                choices.sort((a, b) -> order.compare(a.title, b.title));
            } catch (RuntimeException e) {
                home.ui.post(() -> {
                    if (outer.isAttachedToWindow()) message("Android widgets are unavailable");
                });
            }
            // Fold once off the UI thread. Row listeners retain no duplicate search strings.
            PickerFilter labels = new PickerFilter(choices.size() + 1, i -> {
                if (i == 0) return "photos gallery choose a photo";
                Choice choice = choices.get(i - 1);
                return choice.title + " " + choice.info.provider.getPackageName();
            });
            home.ui.post(() -> {
                if (!outer.isAttachedToWindow())
                    return;
                for (Choice choice : choices) row(rows, choice.title, choice);
                status.setText("No matching widgets");
                labels.watch(search, rows, status, scroll);
            });
        });
    }

    // Both pickers use the same folded index. Only the provider list has
    // its status as a leading child and scrolls back to the top on input.
    static final class PickerFilter implements TextWatcher {
        private final String labels;
        private final int[] index;
        private final int size;
        private String previous = "";
        private LinearLayout rows;
        private TextView status;
        private ScrollView scroll;

        PickerFilter(int count, java.util.function.IntFunction<String> label) {
            size = count;
            index = new int[count + 2 * ((count + 31) / 32) + 1 + count];
            StringBuilder text = new StringBuilder();
            for (int i = 0; i < count; ++i)
                index[i] = text.append(Home.fold(label.apply(i))).length();
            labels = text.toString();
        }
        void watch(EditText field, LinearLayout rows, TextView status, ScrollView scroll) {
            this.rows = rows;
            this.status = status;
            this.scroll = scroll;
            field.addTextChangedListener(this);
            if (scroll != null) {
                status.setVisibility(GONE);
                onTextChanged(field.getText(), 0, 0, 0);
            }
        }
        public void beforeTextChanged(CharSequence s, int start, int count, int after) {}
        public void afterTextChanged(Editable s) {}
        public void onTextChanged(CharSequence input, int start, int before, int count) {
            String query = Home.fold(input.toString().trim());
            if (!query.equals(previous)) apply(query);
            if (scroll != null) scroll.scrollTo(0, 0);
        }
        private void apply(String query) {
            int end = filterChanges(labels, index, size, query, query.startsWith(previous), scroll == null ? 0 : 1);
            if (end < 0) return;
            previous = query;
            int at = index.length - size - 1;
            int empty = index[at++];
            for (; at < end; ++at) {
                int change = index[at];
                rows.getChildAt(change >>> 4).setVisibility(change & 15);
            }
            status.setVisibility(empty);
        }
    }

    private final class Choice implements Runnable {
        final AppWidgetProviderInfo info;
        final String title;
        final int index;
        Choice(AppWidgetProviderInfo info, int index) {
            this.info = info;
            this.index = index;
            title = providerTitle(info);
        }
        public void run() {
            if (index < 0) chooseSlot(info, title);
            else request(index, info);
        }
    }
    private void request(int index, AppWidgetProviderInfo provider) {
        home.close();
        if (allocated > 0)
            abandon();
        slots[2 + index]++;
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
            // bindSize leaves the output untouched for an unmeasured grid.
            slotPlan[0] = 0;
            bindSize(home.ptr, index, mask(), slotPlan);
            if (slotPlan[0] > 0 && slotPlan[1] > 0) sizeOptions(options, slotPlan[0], slotPlan[1]);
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
    private static int features(AppWidgetProviderInfo info) {
        return info != null && Build.VERSION.SDK_INT >= 28 ? info.widgetFeatures : 0;
    }
    private void release(int id) {
        if (id <= 0 || id == slots[0] || id == slots[1])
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
        int action = route(code, result == Activity.RESULT_OK, pending, picking, allocated);
        if (action == UNHANDLED) return false;
        if (action == CONSUME) return true;
        if (action == ABANDON) {
            abandon();
            return true;
        }
        if (action == FIRST_PHOTO || action == SECOND_PHOTO) {
            int index = action - FIRST_PHOTO;
            if (value == null || value.getData() == null || !"content".equals(value.getData().getScheme())) {
                message("No readable photo was selected");
                return true;
            }
            int version = ++slots[2 + index];
            PhotoWidget.prepare(home, index, value.getData(), () -> slots[2 + index] == version, image -> {
                PhotoWidget photo = new PhotoWidget(home, index, image, () -> choosePhoto(index));
                replace(index, new Slot(index, photo), SHOW);
                home.surface.event(5, 0, 0, 0);
            });
            return true;
        }
        Slot slot;
        try {
            // Some providers return RESULT_OK without data. Only use our own ID.
            AppWidgetProviderInfo info = manager.getAppWidgetInfo(allocated);
            boolean matches = info != null && requested != null && requested.equals(info.provider);
            int returned = matches && value != null
                ? value.getIntExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, allocated) : allocated;
            int next = binding(code, matches, allocated, returned, info != null && info.configure != null,
                features(info), Build.VERSION.SDK_INT);
            if (next == REJECT) {
                abandon();
                message("Widget is no longer available");
                return true;
            }
            if (next == PROMPT) {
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
        replace(picking, slot, SHOW);
        clearPending();
        home.surface.event(5, 0, 0, 0); // Show the first Home page.
        return true;
    }
    private void attach(int index, Slot slot) {
        if (slot == children[index])
            return;
        if (children[index] != null)
            removeView(children[index]);
        shown &= ~(1 << index);
        previous &= ~(1 << index);
        children[index] = slot;
        if (slot != null)
            addView(slot, new LayoutParams(1, 1, Gravity.TOP | Gravity.LEFT));
    }
    private void replace(int index, Slot slot, int visibility) {
        int previous = slots[index];
        attach(index, slot);
        int current = slot == null ? -1 : slot.provider == null ? PhotoWidget.ID : slot.provider.getAppWidgetId();
        int actions = replacement(slots, index, current, mask(), visibility);
        SharedPreferences.Editor prefs = home.prefs.edit().putInt("slot" + index, current);
        if ((actions & WRITE_MASK) != 0) {
            int nextMask = actions >>> 4;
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
        if (Build.VERSION.SDK_INT >= 31) {
            ArrayList<SizeF> sizes = new ArrayList<>(1);
            sizes.add(new SizeF(dw, dh));
            options.putParcelableArrayList(AppWidgetManager.OPTION_APPWIDGET_SIZES, sizes);
        }
    }

    // The page pivot belongs to the frame. Its child rocks about its own center.
    private final class Slot extends FrameLayout {
        final View widget;
        final AppWidgetHostView provider;
        final String name;
        private final GestureDetector hold;
        private int state;
        private int at, pose;
        private float x, y;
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
            state = FRESH | (provider != null ? PROVIDER : 0);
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
            // Touch uses Surface's badge hit test. Mirror it for TalkBack and keyboard users.
            widget.setImportantForAccessibility(frames.getInt(ACCESSIBILITY_OFFSET));
            setDescendantFocusability(frames.getInt(FOCUS_OFFSET));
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
            int area = Look.LEFT + index;
            corners = appearance(styled.get(area, Look.MODE), styled.get(area, Look.CURVE),
                styled.v[Look.FRAME], home.density, slotPlan);
            inset = slotPlan[1];
            int p = slotPlan[2];
            setPadding(p, p, p, p);
            setBackground(slotPlan[0] != 0
                ? new Coating(home, styled, area).over(home.rounded(0x44282939, 24), home.dp(24)) : null);
            widget.invalidateOutline();
        }
        void size(int w, int h) {
            LayoutParams lp = (LayoutParams) getLayoutParams();
            if (lp.width != w || lp.height != h) {
                lp.width = w;
                lp.height = h;
                setLayoutParams(lp);
            }
        }
        void publishSize(int dw, int dh) {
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
    // widget_host starts with two content sizes, then accessibility and focus.
    // Native commands address cached operands by byte offset.
    private static final int ACCESSIBILITY_OFFSET = 16, FOCUS_OFFSET = 20;
    private static final int PROVIDER = 1, FRESH = 2, RETRY_SIZE = 4;
    private static native int hostBytes();
    private static native int frameChanges(ByteBuffer state, FloatBuffer plan, int shown, int previous,
        boolean preview, boolean editing,
        int state0, int at0, int pose0, int inset0, float x0, float y0,
        int state1, int at1, int pose1, int inset1, float x1, float y1);
    private ByteBuffer frames;
    private FloatBuffer pendingPlan;
    private int shown, previous;
    void begin() {
        previous = shown;
        shown = 0;
    }
    void place(int index, float x, float y, FloatBuffer plan, int at, int pose) {
        Slot v = children[index];
        if (v == null) return;
        v.style(index);
        shown |= 1 << index;
        pendingPlan = plan;
        v.at = at;
        v.pose = pose;
        v.x = x;
        v.y = y;
    }
    // Finish before dispatchDraw reaches the hosted siblings of Surface.
    // Never call into JNI for each widget or replay idle View setters.
    void finish() {
        int at = -1;
        boolean editing = false;
        if (pendingPlan != null) {
            editing = home.panels.editing();
            if (frames == null)
                frames = ByteBuffer.allocateDirect(hostBytes()).order(ByteOrder.nativeOrder());
            Slot a = children[0], b = children[1];
            at = frameChanges(frames, pendingPlan, shown, previous, home.surface.widgetPreview != null, editing,
                a == null ? 0 : a.state,
                a == null ? 0 : a.at, a == null ? 0 : a.pose, a == null ? 0 : a.inset,
                a == null ? 0 : a.x, a == null ? 0 : a.y,
                b == null ? 0 : b.state,
                b == null ? 0 : b.at, b == null ? 0 : b.pose, b == null ? 0 : b.inset,
                b == null ? 0 : b.x, b == null ? 0 : b.y);
            pendingPlan = null;
            if (at == 0) return;
        } else if (previous == 0) return;
        for (Slot v : children) {
            int op = at < 0 ? -1 : frames.get(at++);
            if (v == null) continue;
            if (op == -1) {
                if (v.getVisibility() != INVISIBLE) v.setVisibility(INVISIBLE);
                continue;
            }
            v.state &= PROVIDER;
            for (; op >= 0; op = frames.get(at++)) {
                if (op != 2 && op != 3) frames.position(Byte.toUnsignedInt(frames.get(at++)));
                switch (op) {
                case 0: v.size((int)frames.getFloat(), (int)frames.getFloat()); break;
                case 2: v.publishSize(frames.getInt(frames.get(at++)), frames.getInt(frames.get(at++))); break;
                case 3: v.editMode(editing); break;
                case 4:
                    v.widget.setTranslationX(frames.getFloat());
                    v.widget.setTranslationY(frames.getFloat());
                    v.widget.setRotation(frames.getFloat());
                    break;
                case 7: v.setTranslationX(frames.getFloat()); v.setTranslationY(frames.getFloat()); break;
                case 9: v.setPivotX(frames.getFloat()); v.setPivotY(frames.getFloat()); break;
                case 11: v.setRotation(frames.getFloat()); break;
                case 12: v.setRotationY(frames.getFloat()); break;
                case 13:
                    float scale = frames.getFloat();
                    v.setScaleX(scale);
                    v.setScaleY(scale);
                    break;
                case 14: v.setAlpha(frames.getFloat()); break;
                }
            }
            if (v.getVisibility() != VISIBLE) v.setVisibility(VISIBLE);
        }
    }
}
