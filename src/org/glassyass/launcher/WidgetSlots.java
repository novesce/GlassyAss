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
    private static native int filterChanges(String labels, int[] index, int count, String query,
        boolean narrowing);
    private static final int LOAD_PHOTO = 1, LOAD_PROVIDER = 2, RETRY = 3, MISSING = 4;
    private static final int EDIT = 1, SHOW = 2, CHANGE_PHOTO = 4, SETTINGS = 8, RESTORE = 16, EMPTY = 32;
    private static final int UNHANDLED = 0, CONSUME = 1, ABANDON = 2, FIRST_PHOTO = 4, SECOND_PHOTO = 5;
    private static final int REJECT = 0, PROMPT = 1;
    private static native int inventory(int[] owned, int left, int right, int pending);
    private static native int restoreAction(int slot, int id, boolean active, boolean failed, int present);
    private static native int menu(int slot, int mask, int id, boolean active, boolean configure, int features);
    private static native boolean pickable(int category, int features);
    private static native int providers(int[] pairs);
    private static native int route(int code, boolean ok, int pending, int slot, int allocated);
    private static native int binding(int code, boolean matches, int allocated, int returned,
        boolean configure, int features, int sdk);
    private static native float appearance(int mode, int curve, int inset, float density, int[] out);
    private static native long contentSize(int width, int height, int inset);
    private final int[] frameStyle = new int[3];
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
        int present = 3;
        try {
            int[] owned = host.getAppWidgetIds();
            present = inventory(owned, ids[0], ids[1], allocated);
            if (owned != null)
                for (int id : owned)
                    if (id > 0) release(id);
        } catch (RuntimeException ignored) {
            // Still try the saved IDs if the host inventory was unavailable.
        }
        for (int i = 0; i < ids.length; i++) restore(i, present);
        try {
            host.startListening();
        } catch (RuntimeException e) {
            message("Widget updates are unavailable");
        }
    }
    private void restore(int index, int present) {
        int id = ids[index];
        try {
            // In safe mode a temporarily absent provider is still ours.
            if (id > 0 && present != 3 && home.getPackageManager().isSafeMode()) present = 3;
            Slot child = children[index];
            switch (restoreAction(index, id, child != null, child != null && child.sizeFailed, present)) {
            case MISSING:
                replace(index, null, mask());
                break;
            case RETRY:
                // Retry after a service interruption, never every animation frame.
                child.lastSize = 0;
                child.measured = false;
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
        AppWidgetProviderInfo info = ids[index] > 0 && active(index)
            ? children[index].provider.getAppWidgetInfo() : null;
        int actions = menu(index, mask(), ids[index], active(index), info != null && info.configure != null,
            features(info));
        home.header(box, slotTitle(index, actions), null, null);
        if ((actions & EDIT) != 0)
            row(box, "Move or resize", () -> WidgetEditor.open(home, index));
        else if ((actions & SHOW) != 0)
            row(box, "Show " + label(index), () -> {
                home.close();
                replace(index, children[index], mask() | (1 << index));
            });
        row(box, "Customize widget", () -> new Customize(home).widget(index));
        row(box, (actions & CHANGE_PHOTO) != 0 ? "Change Photo" : "Choose a photo", () -> choosePhoto(index));
        row(box, "Choose installed widget", () -> pick(index));
        if ((actions & SETTINGS) != 0)
            row(box, "Configure " + label(index), () -> {
                home.close();
                try {
                    host.startAppWidgetConfigureActivityForResult(home, ids[index], 0, RECONFIGURE, null);
                } catch (RuntimeException e) {
                    message("Cannot configure that widget");
                }
            });
        if ((actions & RESTORE) != 0)
            row(box, "Restore " + BUILTIN[index], () -> {
                home.close();
                replace(index, null, mask() | (1 << index));
            });
        if ((actions & EDIT) != 0)
            row(box, "Remove " + label(index), () -> confirmRemoval(index));
        sheet(box, false);
    }
    void addWidget() {
        pick(-1);
    }
    String slotTitle(int index) {
        return slotTitle(index, menu(index, mask(), ids[index], active(index), false, 0));
    }
    private String slotTitle(int index, int actions) {
        String name = (actions & EMPTY) != 0 ? "Empty"
            : label(index) + ((actions & EDIT) == 0 ? " (hidden)" : "");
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
                for (int i = 0; i < installed.size(); ++i) {
                    AppWidgetProviderInfo info = installed.get(i);
                    if (info == null || info.provider == null) continue;
                    pairs[2*i] = info.widgetCategory;
                    pairs[2*i + 1] = features(info);
                }
                int count = providers(pairs);
                for (int i = 0; i < count; ++i) {
                    AppWidgetProviderInfo info = installed.get(pairs[i]);
                    choices.add(new Choice(info, providerTitle(info)));
                }
                Collator order = Collator.getInstance();
                choices.sort((a, b) -> order.compare(a.title, b.title));
            } catch (RuntimeException e) {
                home.ui.post(() -> {
                    if (outer.isAttachedToWindow()) message("Android widgets are unavailable");
                });
            }
            // Fold once off the UI thread. Row listeners retain no duplicate search strings.
            PickerFilter labels = new PickerFilter(choices.size() + 1);
            labels.add("photos gallery choose a photo");
            for (Choice choice : choices)
                labels.add(Home.fold(choice.title + " " + choice.info.provider.getPackageName()));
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
    // Both pickers start with visible rows. Native search keeps two masks
    // per 32 rows after the label ends, so only changed Views need a visit.
    static final class PickerFilter {
        private StringBuilder text = new StringBuilder();
        private final int[] index;
        private int used;
        private String labels, previous = "";
        private boolean any = true;

        PickerFilter(int count) {
            index = new int[count + 2 * ((count + 31) / 32)];
        }
        void add(String folded) {
            text.append(folded);
            index[used++] = text.length();
        }
        boolean apply(LinearLayout rows, int offset, CharSequence input) {
            if (labels == null) {
                labels = text.toString();
                text = null;
            }
            String query = Home.fold(input.toString().trim());
            if (used == 0 || query.equals(previous)) return used > 0 && any;
            any = filterChanges(labels, index, used, query, query.startsWith(previous)) > 0;
            previous = query;
            for (int i = used, left = used; left > 0; i += 2, left -= 32, offset += 32) {
                for (int bits = index[i + 1]; bits != 0; bits &= bits - 1) {
                    int bit = Integer.numberOfTrailingZeros(bits);
                    rows.getChildAt(offset + bit).setVisibility((index[i] & (1 << bit)) == 0 ? VISIBLE : GONE);
                }
            }
            return any;
        }
    }

    private static final class Choice {
        final AppWidgetProviderInfo info;
        final String title;
        Choice(AppWidgetProviderInfo info, String title) {
            this.info = info;
            this.title = title;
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
    private static int features(AppWidgetProviderInfo info) {
        return info != null && Build.VERSION.SDK_INT >= 28 ? info.widgetFeatures : 0;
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
            int version = ++versions[index];
            PhotoWidget.prepare(home, index, value.getData(), () -> versions[index] == version, image -> {
                PhotoWidget photo = new PhotoWidget(home, index, image, () -> choosePhoto(index));
                replace(index, new Slot(index, photo), mask() | (1 << index));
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
        shown &= ~(1 << index);
        previous &= ~(1 << index);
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
        private boolean editing;
        private int at, pose;
        private float x, y;
        private long lastSize;
        private boolean measured;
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
            int area = Look.LEFT + index;
            corners = appearance(styled.get(area, Look.MODE), styled.get(area, Look.CURVE),
                styled.v[Look.FRAME], home.density, frameStyle);
            inset = frameStyle[1];
            measured = false;
            int p = frameStyle[2];
            setPadding(p, p, p, p);
            setBackground(frameStyle[0] != 0
                ? new Coating(home, styled, area).over(home.rounded(0x44282939, 24), home.dp(24)) : null);
            widget.invalidateOutline();
        }
        void size(int w, int h, int index) {
            LayoutParams lp = (LayoutParams) getLayoutParams();
            if (lp.width != w || lp.height != h) {
                lp.width = w;
                lp.height = h;
                setLayoutParams(lp);
            }
            // Let the frame follow the drag locally. Publishing temporary
            // dimensions can reconfigure a provider even if the user cancels.
            if (provider == null) return;
            measured = home.surface.widgetPreview == null;
            if (!measured) return;
            int dw = frames.getInt(index * 8), dh = frames.getInt(index * 8 + 4);
            long size = ((long) dw << 32) | (dh & 0xffffffffL);
            if (size == lastSize) return;
            lastSize = size;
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
    // One change mask per hosted view. Surface still owns the direct rows
    // and paints the two built-ins itself. Allocate nothing for those.
    private static final int SIZE = 1, POSITION = 2, PIVOT = 4, ROTATION = 8,
        TILT = 16, SCALE = 32, ALPHA = 64, POSE = 128;
    private static native int hostBytes();
    private static native int frameChanges(ByteBuffer state, FloatBuffer plan, int shown, int previous,
        int at0, int pose0, int inset0, float x0, float y0,
        int at1, int pose1, int inset1, float x1, float y1);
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
        int dirty = 0;
        if (shown != 0) {
            if (frames == null)
                frames = ByteBuffer.allocateDirect(hostBytes()).order(ByteOrder.nativeOrder());
            Slot a = children[0], b = children[1];
            dirty = frameChanges(frames, pendingPlan, shown, previous,
                a == null ? 0 : a.at, a == null ? 0 : a.pose, a == null ? 0 : a.inset,
                a == null ? 0 : a.x, a == null ? 0 : a.y,
                b == null ? 0 : b.at, b == null ? 0 : b.pose, b == null ? 0 : b.inset,
                b == null ? 0 : b.x, b == null ? 0 : b.y);
        }
        for (int i = 0; i < 2; i++, dirty >>>= 8) {
            Slot v = children[i];
            if (v == null) continue;
            if ((shown & (1 << i)) == 0) {
                if (v.getVisibility() != INVISIBLE) v.setVisibility(INVISIBLE);
                continue;
            }
            int at = v.at;
            FloatBuffer plan = pendingPlan;
            // A preview can finish without a geometry change. Publish the
            // committed provider size once, including a retry after restore.
            if ((dirty & SIZE) != 0 || (v.provider != null && !v.measured && home.surface.widgetPreview == null))
                v.size((int) plan.get(at), (int) plan.get(at + 1), i);
            v.editMode(home.panels.editing());
            if ((dirty & POSE) != 0) EditMotion.place(v.widget, plan, v.pose);
            if ((dirty & POSITION) != 0) {
                v.setTranslationX(v.x);
                v.setTranslationY(v.y);
            }
            if ((dirty & PIVOT) != 0) {
                v.setPivotX(plan.get(at + 4));
                v.setPivotY(plan.get(at + 5));
            }
            if ((dirty & ROTATION) != 0) v.setRotation(plan.get(at + 6));
            if ((dirty & TILT) != 0) v.setRotationY(plan.get(at + 7));
            if ((dirty & SCALE) != 0) {
                float scale = plan.get(at + 8);
                v.setScaleX(scale);
                v.setScaleY(scale);
            }
            if ((dirty & ALPHA) != 0) v.setAlpha(plan.get(at + 9));
            if (v.getVisibility() != VISIBLE) v.setVisibility(VISIBLE);
        }
        pendingPlan = null;
    }
}
