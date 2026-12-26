// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher.legacy;

import android.app.Activity;
import android.content.*;
import android.content.pm.*;
import android.graphics.*;
import android.graphics.drawable.*;
import android.os.*;
import android.text.*;
import android.util.DisplayMetrics;
import android.view.*;
import android.widget.*;
import java.nio.Buffer;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.CharBuffer;
import java.util.*;

/** Shared lightweight Home. The host owns the Activity, resource IDs and app locks. */
public class Workspace {
    private final Activity home;
    private final boolean embedded;
    public Workspace(Activity host, boolean embedded) {
        home = host;
        this.embedded = embedded;
    }

    protected boolean visible(String key) { return true; }
    protected String[] styles(List<ResolveInfo> apps) { return null; }
    protected void authorize(ComponentName app, Runnable open) { open.run(); }

    static native int plan(int width, int height, int density, int heap);

    static native int platform(int sdk);
    static native boolean geometry(int[] metrics);
    static native boolean arrange(ByteBuffer buffer);
    static native int select(ByteBuffer buffer, String text, boolean dock);

    // Keep the API 1 verifier away from property animation and launch options.
    interface Motion {
        boolean ready(Activity home);
        void reveal(View view, int distance);
        void open(Activity home, Intent intent, View source, int edge);
    }
    private Motion motion;
    interface Keyboard { void set(View field, boolean show); }
    private Keyboard keys;
    private void keyboard(boolean show) {
        if (sdk < 3) return;
        try {
            if (keys == null)
                keys = (Keyboard)Class.forName("org.glassyass.launcher.legacy.SoftKeys").newInstance();
            keys.set(search, show);
        } catch (Exception unavailable) {
            // Hardware key input and normal tap-to-focus still work.
        } catch (LinkageError unavailable) {}
    }
    private boolean library, resetting;
    private int sdk = Integer.parseInt(Build.VERSION.SDK);
    private final boolean earlyCanvas = sdk <= 2;
    private boolean nativeReady;
    private final Runnable finishPage = new Runnable() {
        public void run() { page.invalidate(); }
    };
    private int first, columns, pageSize, cellHeight, iconSide;
    private int cellTop, libraryHeight, libraryTop;
    private int[] metrics;
    private TextView previous, next, pages;
    private LinearLayout header, page;
    private Drawable backdrop;
    private int palette, iconDp, autoCols, stripResource, skyResource;
    private boolean names;
    private static final String[] COLORS={"Original","Midnight","Lagoon","Orchid","Terracotta","Graphite"};
    private static final int[] BASE={0xff0a142c,0xff101932,0xff093a39,0xff392456,0xff572d27,0xff17181d};
    private static final int[] LIGHT={0xffe0f5ff,0xffa3c7ff,0xff9aefd4,0xffe2c5ff,0xffffc49b,0xffd0d4df};

    // The API 1 build only needs a few integers and one static backdrop.
    private void readStyle(DisplayMetrics m) {
        SharedPreferences prefs=home.getPreferences(0);
        names = prefs.getBoolean("labelsLegacy", true);
        int requested = prefs.getInt("columnsLegacy", 0);
        int scale = prefs.getInt("scaleLegacy", 100);
        metrics = new int[]{prefs.getInt("paletteLegacy", 0), requested, scale, autoCols,
                m.widthPixels, 0, dp(iconDp), names ? 1 : 0, dp(4), dp(6), dp(16),
                dp(20), dp(24), dp(28), dp(32), dp(36), dp(50)};
        measureGrid(0);
    }

    // API 1/2 and devices without a matching native library. This is also
    // the host parity oracle for the GNU23 style, row and cell calculations.
    static void javaGeometry(int[] v) {
        int requested = v[1], scale = v[2], width = v[4], h = v[5];
        int columns = requested == 0 ? v[3] : Math.max(2, Math.min(requested, Math.max(2, width / v[16])));
        int max = Math.max(v[12], (width - v[10]) / Math.max(4, columns) - v[9]);
        int side = v[6] * scale / 100;
        if (requested != 0 || scale != 100) side = Math.min(side, max);
        int rows = Math.max(1, Math.min(7, h / (side + v[15])));
        int height = Math.max(side + v[13], h / rows);
        v[0] = Math.max(0, Math.min(COLORS.length - 1, v[0]));
        v[1] = columns;
        v[2] = side;
        v[3] = rows * columns;
        v[4] = height;
        v[5] = Math.max(v[8], (height - side - (v[7] != 0 ? v[11] : 0)) / 2);
        v[6] = side + v[14];
        v[7] = Math.max(v[8], (v[14] - v[11]) / 2);
    }

    private final int[] measured = new int[17];
    private void measureGrid(int h) {
        System.arraycopy(metrics, 0, measured, 0, metrics.length);
        measured[5] = h;
        if (!nativeReady || !geometry(measured)) javaGeometry(measured);
        palette = measured[0];
        columns = measured[1];
        iconSide = measured[2];
        pageSize = measured[3];
        cellHeight = measured[4];
        cellTop = measured[5];
        libraryHeight = measured[6];
        libraryTop = measured[7];
    }
    private void paintStyle() {
        backdrop=palette==0?home.getResources().getDrawable(skyResource):
            new GradientDrawable(GradientDrawable.Orientation.TL_BR,
                new int[]{BASE[palette],0xff0c0d16,BASE[palette]});
        if (library) page.setBackgroundColor(BASE[palette]);
        else page.setBackgroundDrawable(backdrop);
        if (palette==0) tray.setBackgroundResource(stripResource);
        else tray.setBackgroundDrawable(glass(23,0x38ffffff,BASE[palette]));
        tray.setPadding(dp(4),0,dp(4),0);
        pages.setBackgroundDrawable(glass(16,palette==0?0x552d567b:0x44ffffff,
            palette==0?0x44305575:BASE[palette]));
        pages.setPadding(dp(15),0,dp(15),0);
        pages.setTextColor(LIGHT[palette]);
        previous.setTextColor(LIGHT[palette]);
        next.setTextColor(LIGHT[palette]);
        search.setHintTextColor(palette==0?0xffc3e3ed:LIGHT[palette]);
    }
    private void customize() {
        final SharedPreferences prefs=home.getPreferences(0);
        final int cols=prefs.getInt("columnsLegacy",0);
        final int scale=prefs.getInt("scaleLegacy",100);
        String[] options={"Colors · "+COLORS[palette],"Columns · "+(cols==0?"Auto":String.valueOf(columns)),
            "Icon size · "+scale+"%",names?"Hide Home labels":"Show Home labels","Reset appearance"};
        new android.app.AlertDialog.Builder(home).setTitle("Customize").setItems(options,
            new DialogInterface.OnClickListener() {
                public void onClick(DialogInterface d,final int i) {
                    final SharedPreferences.Editor edit=prefs.edit();
                    if (i==3) { applyStyle(edit.putBoolean("labelsLegacy",!names)); return; }
                    if (i==4) {
                        applyStyle(edit.remove("paletteLegacy").remove("scaleLegacy")
                            .remove("columnsLegacy").remove("labelsLegacy"));
                        return;
                    }
                    String[] choices=i==0?COLORS:i==1?new String[]{"Auto","3","4","5"}:
                        new String[]{"80%","90%","100%","110%"};
                    new android.app.AlertDialog.Builder(home).setItems(choices,
                        new DialogInterface.OnClickListener() {
                            public void onClick(DialogInterface d,int value) {
                                if (i==0) edit.putInt("paletteLegacy",value);
                                if (i==1) edit.putInt("columnsLegacy",value==0?0:value+2);
                                if (i==2) edit.putInt("scaleLegacy",80+value*10);
                                applyStyle(edit);
                            }
                        }).show();
                }
            }).show();
    }
    private void applyStyle(SharedPreferences.Editor prefs) {
        prefs.commit(); // apply() is not available on early Android.
        readStyle(home.getResources().getDisplayMetrics());
        paintStyle();
        tray.getLayoutParams().height=iconSide+dp(20);
        tray.requestLayout();
        grid.setNumColumns(columns);
        grid.setAdapter(adapter);
        ((Pages)grid).measureRows(grid.getHeight());
        showPins();
    }
    private final ArrayList<App> desktop = new ArrayList<App>();

    private void initMotion() {
        if (sdk < 21) return;
        try {
            Motion candidate = (Motion)Class.forName("org.glassyass.launcher.legacy.MotionEffects").newInstance();
            if (candidate.ready(home)) motion = candidate;
        } catch (Exception unavailable) {
            // A missing platform service must never prevent Home opening.
        } catch (LinkageError unavailable) {}
    }

    static int javaPlan(int w, int h, int density, int heap) {
        int cols = w < 288 ? 3 : w < 460 ? 4 : w < 540 ? 5 : w < 640 ? 6 : w < 720 ? 7 : 8;
        int dp = h < 360 || w < 288 ? 36 : 52;
        int px = (Math.max(64, Math.min(2048, density)) * dp + 128) >> 8;
        px = Math.max(20, Math.min(heap < 24 ? 48 : 80, px));
        int kb = heap < 16 ? 128 : heap < 32 ? 256 : heap < 64 ? 512 : 1024;
        int count = kb >> (px <= 32 ? 2 : px <= 45 ? 3 : px <= 64 ? 4 : 5);
        return cols | (px << 8) | (Math.min(96, count) << 16);
    }

    private int layout(DisplayMetrics m) {
        int w = Math.round(m.widthPixels / m.density), h = Math.round(m.heightPixels / m.density);
        int scale = Math.round(m.density * 256), heap = (int)(Runtime.getRuntime().maxMemory() >> 20);
        if (!earlyCanvas) {
            try {
                if (!embedded) System.loadLibrary("fast");
                sdk = platform(sdk);
                int sizes = plan(w, h, scale, heap);
                nativeReady = true;
                return sizes;
            } catch (LinkageError unavailable) {
                // No matching ABI, incompatible loader, or missing JNI symbol.
            } catch (SecurityException denied) {}
        }
        return javaPlan(w, h, scale, heap);
    }

    private static final class App implements Comparable<App> {
        final ComponentName component;
        final String name, key, search, style;
        App(ActivityInfo info, CharSequence label, String style) {
            this.style = style;
            component = new ComponentName(info.packageName, info.name);
            key = component.flattenToString();
            name = label == null ? info.packageName : label.toString();
            search = name.toLowerCase();
        }
        public int compareTo(App other) { return search.compareTo(other.search); }
    }

    // Binary layout is shared with legacy/native/catalog.h. Direct memory
    // belongs to this scan only. Indices reference the filtered app list,
    // never hidden packages or untrusted components from saved preferences.
    static final class Batch {
        final ByteBuffer data;
        private final CharBuffer strings;
        private final int order, scratch;
        private int cursor = 4;

        Batch(int count, int units) {
            int header = 28 + 16 * count;
            data = ByteBuffer.allocateDirect(header + 2 * units).order(ByteOrder.nativeOrder());
            data.putInt(0, count);
            order = 8 + 8 * count;
            scratch = order + 4 * count;
            strings = data.asCharBuffer();
            ((Buffer)strings).position(header / 2);
            start = header / 2;
        }
        private final int start;
        void append(String key, String label) {
            data.putInt(cursor, strings.position() - start);
            strings.put(key);
            data.putInt(cursor + 4, strings.position() - start);
            strings.put(label);
            cursor += 8;
        }
        boolean finish() {
            data.putInt(cursor, strings.position() - start);
            return arrange(data);
        }
        int original(int i) { return data.getInt(order + 4 * i); }
        int result(int i) { return data.getInt(scratch + 4 * i); }
    }

    private static Batch index(ArrayList<App> list) {
        long units = 0;
        for (App app : list) units += (long)app.key.length() + app.search.length();
        if (28 + 16L * list.size() + 2 * units > Integer.MAX_VALUE) return null;
        try {
            Batch b = new Batch(list.size(), (int)units);
            for (App app : list) b.append(app.key, app.search);
            if (!b.finish()) return null;
            ArrayList<App> original = new ArrayList<App>(list);
            for (int i = 0; i < list.size(); ++i) list.set(i, original.get(b.original(i)));
            return b;
        } catch (OutOfMemoryError low) {
            return null;
        }
    }

    private final Handler ui = new Handler();
    private Handler worker;
    private PackageManager pm;
    private EditText search;
    private LinearLayout tray;
    private GridView grid;
    private TextView empty;
    private float density;
    private int edge, limit;
    private volatile int generation;
    private ArrayList<App> all = new ArrayList<App>();
    private Batch batch;
    private ArrayList<App> matches = desktop;
    private final ArrayList<App> filtered = new ArrayList<App>();
    private String lastQuery;
    private final ArrayList<App> dockApps = new ArrayList<App>(4);
    private final ArrayList<String> pins = new ArrayList<String>();
    private final LinkedHashMap<App, Bitmap> icons = new LinkedHashMap<App, Bitmap>(32, .75f, true);

    private int dp(int n) { return Math.round(n * density); }

    private GradientDrawable glass(int radius, int top, int bottom) {
        GradientDrawable pane = new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
                new int[]{top, bottom});
        pane.setCornerRadius(dp(radius));
        pane.setStroke(dp(1), 0x66beffff);
        return pane;
    }

    public final void attach(int stripId, int skyId, int viewportId, View switcher, boolean animate) {
        DisplayMetrics m = home.getResources().getDisplayMetrics();
        density = m.density;
        int sizes = layout(m);
        if (animate) initMotion();
        edge = (sizes >> 8) & 255;
        limit = sizes >> 16;
        autoCols = sizes & 255;
        stripResource=stripId;
        skyResource=skyId;
        iconDp=m.heightPixels<dp(360) || m.widthPixels<dp(288) ? 36 : 52;
        readStyle(m);
        pageSize = columns;
        cellHeight = libraryHeight;
        cellTop = Math.max(dp(4), (cellHeight - iconSide - (names ? dp(20) : 0)) / 2);
        pm = home.getPackageManager();
        HandlerThread thread = new HandlerThread("Legacy icons", android.os.Process.THREAD_PRIORITY_BACKGROUND);
        thread.start();
        worker = new Handler(thread.getLooper());

        page = new LinearLayout(home);
        // Early software canvases can reuse the window buffer on a partial
        // redraw. Erase the dirty rectangle before drawing updated text.
        page.setOrientation(LinearLayout.VERTICAL);
        page.setPadding(dp(8), dp(8), dp(8), 0);
        page.setFocusableInTouchMode(true);
        search = new EditText(home);
        search.setSingleLine(true);
        search.setTextSize(17);
        search.setHint("Search apps");
        search.setTextColor(Color.WHITE);
        search.setHintTextColor(0xffc3e3ed);
        search.setBackgroundDrawable(glass(18, 0x80001b30, 0x44002437));
        search.setPadding(dp(14), 0, dp(14), 0);
        header = new LinearLayout(home);
        header.setVisibility(View.GONE);
        header.addView(search, new LinearLayout.LayoutParams(0, -1, 1));
        TextView style=new TextView(home);
        style.setText("Style");
        style.setTextColor(Color.WHITE);
        style.setGravity(Gravity.CENTER);
        style.setFocusable(true);
        style.setOnClickListener(new View.OnClickListener() {
            public void onClick(View v) { keyboard(false); customize(); }
        });
        header.addView(style,dp(54),-1);
        if (switcher != null) header.addView(switcher, -2, -1);
        page.addView(header, -1, dp(40));

        tray = new LinearLayout(home);
        tray.setGravity(Gravity.CENTER);


        empty = new TextView(home);
        empty.setGravity(Gravity.CENTER);
        empty.setTextColor(0xffd8f3fa);
        empty.setText("Loading apps…");
        grid = new Pages();
        grid.setCacheColorHint(0);
        grid.setNumColumns(columns);
        grid.setStretchMode(GridView.STRETCH_COLUMN_WIDTH);
        grid.setAdapter(adapter);
        grid.setOnItemClickListener(new AdapterView.OnItemClickListener() {
            public void onItemClick(AdapterView<?> parent, View view, int index, long id) {
                launch(matches.get(first + index), view);
            }
        });
        grid.setOnItemLongClickListener(new AdapterView.OnItemLongClickListener() {
            public boolean onItemLongClick(AdapterView<?> parent, View view, int index, long id) {
                toggle(matches.get(first + index));
                return true;
            }
        });
        page.addView(grid, new LinearLayout.LayoutParams(-1, 0, 1));
        page.addView(empty, new LinearLayout.LayoutParams(-1, 0, 1));
        grid.setEmptyView(empty);
        LinearLayout rail = new LinearLayout(home);
        rail.setGravity(Gravity.CENTER);
        previous = step("‹", -1);
        next = step("›", 1);
        pages = step("Search", 0);
        rail.addView(previous, dp(52), -1);
        paintStyle();
        rail.addView(pages, -2, dp(32));
        rail.addView(next, dp(52), -1);
        page.addView(rail, -1, dp(46));
        LinearLayout.LayoutParams strip = new LinearLayout.LayoutParams(-1, iconSide + dp(20));
        strip.bottomMargin = dp(8);
        page.addView(tray, strip);
        // The framework handles cutouts and edge-to-edge system bars on
        // recent releases. Keep the old software view tree one level flatter.
        if (sdk >= 35) {
            FrameLayout frame = (FrameLayout)home.getLayoutInflater().inflate(viewportId, null);
            frame.addView(page, -1, -1);
            home.setContentView(frame);
        } else home.setContentView(page);
        page.requestFocus();
        search.addTextChangedListener(new TextWatcher() {
            public void beforeTextChanged(CharSequence s, int start, int count, int after) {}
            public void onTextChanged(CharSequence s, int start, int before, int count) {}
            public void afterTextChanged(Editable text) {
                if (!resetting) showPage(0, true);
            }
        });
        IntentFilter changes = new IntentFilter(Intent.ACTION_PACKAGE_ADDED);
        changes.addAction(Intent.ACTION_PACKAGE_REMOVED);
        changes.addAction(Intent.ACTION_PACKAGE_CHANGED);
        changes.addDataScheme("package");
        home.registerReceiver(packages, changes);
        // Froyo and later send these without a package URI when storage changes.
        IntentFilter media = new IntentFilter("android.intent.action.EXTERNAL_APPLICATIONS_AVAILABLE");
        media.addAction("android.intent.action.EXTERNAL_APPLICATIONS_UNAVAILABLE");
        home.registerReceiver(packages, media);
        refresh();
    }

    private final BroadcastReceiver packages = new BroadcastReceiver() {
        @Override public void onReceive(Context context, Intent event) { refresh(); }
    };

    private void refresh() {
        final int ticket = ++generation;
        worker.removeCallbacksAndMessages(null);
        worker.post(new Runnable() {
            public void run() {
                final ArrayList<App> list = new ArrayList<App>();
                Intent intent = new Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_LAUNCHER);
                List<ResolveInfo> available = pm.queryIntentActivities(intent, 0);
                String[] tiles = styles(available);
                for (int i = 0; i < available.size(); ++i) {
                    if (ticket != generation) return;
                    ResolveInfo r = available.get(i);
                    ActivityInfo a = r.activityInfo;
                    if (a == null || !a.exported || home.getPackageName().equals(a.packageName)) continue;
                    App app = new App(a, r.loadLabel(pm), tiles == null ? null : tiles[i]);
                    if (visible(app.key)) list.add(app);
                }
                if (ticket != generation) return;
                final Batch prepared = nativeReady ? index(list) : null;
                if (prepared == null) Collections.sort(list);
                ui.post(new Runnable() {
                    public void run() {
                        if (ticket != generation) return;
                        icons.clear();
                        all = list;
                        batch = prepared;
                        lastQuery = null;
                        showPins();
                    }
                });
            }
        });
    }

    private TextView step(String label, final int direction) {
        TextView button = new TextView(home);
        button.setText(label);
        button.setTextSize(direction == 0 ? 14 : 26);
        button.setTextColor(0xffe0f5ff);
        button.setGravity(Gravity.CENTER);
        button.setFocusable(true);
        button.setOnClickListener(new View.OnClickListener() {
            public void onClick(View v) {
                if (direction != 0) showPage(first + direction * pageSize, false);
                else if (library) reset();
                else {
                    showPage(0, true);
                    search.requestFocus();
                    search.post(new Runnable() {
                        public void run() {
                            if (library && search.hasFocus()) keyboard(true);
                        }
                    });
                }
            }
        });
        return button;
    }

    // The same GridView recycles cells on every page and in the vertical
    // library. No bitmap snapshots or offscreen page views are needed.
    private final class Pages extends GridView {
        float downX, downY;
        boolean cancelled;
        Pages() { super(Workspace.this.home); }

        @Override protected void onSizeChanged(int w, int h, int oldW, int oldH) {
            super.onSizeChanged(w, h, oldW, oldH);
            if (h <= 0 || h == oldH) return;
            measureRows(h);
        }
        void measureRows(int h) {
            measureGrid(h);
            ui.post(new Runnable() {
                public void run() { showPage(first, library); }
            });
        }

        @Override public boolean dispatchTouchEvent(MotionEvent ev) {
            int action = ev.getAction();
            if (action == MotionEvent.ACTION_DOWN) {
                downX = ev.getX();
                downY = ev.getY();
                cancelled = false;
            }
            if (cancelled) return true;
            if (!library && (action == MotionEvent.ACTION_MOVE || action == MotionEvent.ACTION_UP)) {
                float x = ev.getX() - downX, y = ev.getY() - downY;
                boolean swipe = Math.abs(x) > dp(32) && Math.abs(x) > Math.abs(y);
                boolean up = y < -dp(36) && -y > Math.abs(x);
                if (swipe || up) {
                    cancelled = true;
                    MotionEvent stop = MotionEvent.obtain(ev);
                    stop.setAction(MotionEvent.ACTION_CANCEL);
                    super.dispatchTouchEvent(stop);
                    stop.recycle();
                    showPage(up ? 0 : first + (x < 0 ? pageSize : -pageSize), up);
                    return true;
                }
            }
            return super.dispatchTouchEvent(ev);
        }
    }

    private ArrayList<App> searchResults() {
        String text = search.getText().toString().trim().toLowerCase();
        if (text.length() == 0) return all;
        if (text.equals(lastQuery)) return filtered;
        filtered.clear();
        int count = batch == null ? -1 : select(batch.data, text, false);
        if (count >= 0) {
            for (int i = 0; i < count; ++i) filtered.add(all.get(batch.result(i)));
        } else {
            for (App app : all) if (app.search.indexOf(text) >= 0) filtered.add(app);
        }
        lastQuery = text;
        return filtered;
    }

    private void showPage(int offset, boolean vertical) {
        int old = first;
        boolean changed = vertical != library;
        if (changed) {
            header.setVisibility(vertical ? View.VISIBLE : View.GONE);
            tray.setVisibility(vertical ? View.GONE : View.VISIBLE);
            if (vertical) page.setBackgroundColor(BASE[palette]);
            else page.setBackgroundDrawable(backdrop);
        }
        library = vertical;
        matches = library ? searchResults() : desktop;
        int total = Math.max(1, (matches.size() + pageSize - 1) / pageSize);
        int current = library ? 0 : Math.max(0, Math.min(total - 1, offset / pageSize));
        first = current * pageSize;
        previous.setVisibility(current > 0 ? View.VISIBLE : View.INVISIBLE);
        next.setVisibility(!library && current + 1 < total ? View.VISIBLE : View.INVISIBLE);
        pages.setText(library ? "Back to Home" : total == 1 ? "Search" :
                (current + 1) + " / " + total + "   ·   Search");
        empty.setText(all.isEmpty() ? "No apps installed" : library ? "No matching apps" : "Hold a pin to unpin");
        grid.setVerticalScrollBarEnabled(library);
        adapter.notifyDataSetChanged();
        grid.setSelection(0);
        // The earliest software buffers can retain the previous page when
        // all icons hit the cache and no later image invalidation follows.
        if (earlyCanvas) {
            ui.removeCallbacks(finishPage);
            ui.postDelayed(finishPage, 48);
        }
        if (motion != null && (changed || old != first))
            motion.reveal(matches.isEmpty() ? empty : grid, dp(6));
    }

    private void launch(final App app, final View source) {
        authorize(app.component, new Runnable() {
            public void run() { open(app, source); }
        });
    }

    private void open(App app, View source) {
        try {
            Intent intent = new Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_LAUNCHER)
                    .setComponent(app.component).setFlags(Intent.FLAG_ACTIVITY_NEW_TASK
                            | Intent.FLAG_ACTIVITY_RESET_TASK_IF_NEEDED);
            if (motion == null) home.startActivity(intent);
            else motion.open(home, intent, source, iconSide);
        } catch (RuntimeException missing) {
            Toast.makeText(home, "Cannot open " + app.name, Toast.LENGTH_SHORT).show();
            refresh();
        }
    }

    private void toggle(App app) {
        boolean remove = pins.remove(app.key);
        if (!remove && pins.size() >= 4) {
            Toast.makeText(home, "Hold a pin to remove it first", Toast.LENGTH_SHORT).show();
            return;
        }
        if (!remove) pins.add(app.key);
        home.getPreferences(0).edit().putString("pins", TextUtils.join("\n", pins)).commit();
        showPins();
        if (library)
            Toast.makeText(home, remove ? "Removed from dock" : "Pinned to dock", Toast.LENGTH_SHORT).show();
        else if (motion != null) motion.reveal(tray, dp(4));
    }

    private void resolvePins(String saved) {
        pins.clear();
        dockApps.clear();
        desktop.clear();
        int count = batch == null ? -1 : select(batch.data, saved, true);
        if (count >= 0) {
            for (int i = 0; i < count; ++i) {
                App app = all.get(batch.result(i));
                pins.add(app.key);
                dockApps.add(app);
            }
            int remaining = batch.result(4);
            for (int i = 0; i < remaining; ++i) desktop.add(all.get(batch.result(5 + i)));
            return;
        }
        if (saved == null) {
            // Seed the dock from installed launchable components only.
            String[] roles = { "dialer", "messaging", "browser", "camera" };
            for (String role : roles) {
                for (App app : all) {
                    String pkg = app.component.getPackageName();
                    if ((pkg.endsWith("." + role) || ("messaging".equals(role) && pkg.endsWith(".mms"))
                            || ("browser".equals(role) && pkg.endsWith(".chrome"))
                            || ("camera".equals(role) && pkg.endsWith(".camera2"))) && !pins.contains(app.key)) {
                        pins.add(app.key);
                        break;
                    }
                }
            }
            saved = TextUtils.join("\n", pins);
            pins.clear();
        }
        for (String key : saved.split("\n")) {
            if (key.length() == 0) continue;
            for (final App app : all) if (app.key.equals(key)) {
                pins.add(key);
                dockApps.add(app);
                break;
            }
        }
        for (App app : all) if (!pins.contains(app.key)) desktop.add(app);
    }

    private void showPins() {
        tray.removeAllViews();
        resolvePins(home.getPreferences(0).getString("pins", null));
        for (final App app : dockApps) {
            Cell cell = new Cell(true);
            cell.bind(app);
            cell.setBackgroundResource(android.R.drawable.list_selector_background);
            // The platform selector replaces padding on some releases.
            cell.setPadding(0, dp(6), 0, 0);
            cell.setOnClickListener(new View.OnClickListener() {
                public void onClick(View v) { launch(app, v); }
            });
            cell.setOnLongClickListener(new View.OnLongClickListener() {
                public boolean onLongClick(View v) { toggle(app); return true; }
            });
            tray.addView(cell, new LinearLayout.LayoutParams(0, -1, 1));
        }
        showPage(first, library);
        if (pins.isEmpty()) {
            TextView hint = new TextView(home);
            hint.setText("Quick launch\nHold an app to pin it here");
            hint.setTextColor(0xffe4ffff);
            hint.setGravity(Gravity.CENTER);
            tray.addView(hint);
        }
    }

    private final BaseAdapter adapter = new BaseAdapter() {
        public int getCount() { return library ? matches.size() : Math.min(pageSize, matches.size() - first); }
        public App getItem(int i) { return matches.get(first + i); }
        public long getItemId(int i) { return i; }
        public View getView(int index, View old, ViewGroup parent) {
            Cell cell = old == null ? new Cell(false) : (Cell)old;
            cell.bind(getItem(index));
            return cell;
        }
    };

    private final class Cell extends TextView {
        private Runnable job;
        private App bound;
        final boolean dock;
        Cell(boolean dock) {
            super(Workspace.this.home);
            this.dock = dock;
            setGravity(Gravity.TOP | Gravity.CENTER_HORIZONTAL);
            setSingleLine(true);
            setEllipsize(TextUtils.TruncateAt.END);
            setTextColor(Color.WHITE);
            setTextSize(12);
            setCompoundDrawablePadding(dp(4));
            setPadding(dp(2), dp(4), dp(2), dp(4));
            if (dock) {
                // Keep the label available to accessibility services. The
                // top compound drawable is centered in the 20dp extra space.
                setTextSize(1);
                setTextColor(Color.TRANSPARENT);
                setCompoundDrawablePadding(0);
            } else setShadowLayer(dp(2), 0, 1, 0x99000000);
        }
        void image(Bitmap bitmap) {
            Drawable icon = bitmap == null ? new ColorDrawable(0x304ecfcc) : new BitmapDrawable(bitmap);
            icon.setBounds(0, 0, iconSide, iconSide);
            setCompoundDrawables(null, icon, null, null);
            // Early GridView sometimes leaves the last updated cell stale.
            if (bitmap != null && earlyCanvas) (dock ? tray : grid).invalidate();
        }
        void bind(final App app) {
            if (!dock) {
                setHeight(library ? libraryHeight : cellHeight);
                boolean show=library || names;
                setTextColor(show?Color.WHITE:Color.TRANSPARENT);
                setShadowLayer(show?dp(2):0,0,1,show?0x99000000:0);
                setPadding(dp(2), library ? libraryTop : cellTop, dp(2), 0);
            }
            if (bound == app) return;
            bound = app;
            if (job != null) worker.removeCallbacks(job);
            job = null;
            setText(app.name);
            Bitmap cached = icons.get(app);
            image(cached);
            if (cached != null) return;
            final int ticket = generation;
            job = new Runnable() {
                public void run() {
                    final Runnable request = this;
                    final Bitmap bitmap = thumbnail(app);
                    if (bitmap == null || ticket != generation) return;
                    ui.post(new Runnable() {
                        public void run() {
                            if (job != request || ticket != generation) return;
                            icons.put(app, bitmap);
                            if (icons.size() > limit) icons.remove(icons.keySet().iterator().next());
                            job = null;
                            image(bitmap);
                        }
                    });
                }
            };
            worker.post(job);
        }
    }

    // The compatibility APK has no theme pack. Composite its system icons
    // into a single rounded bitmap on the worker, once per cache miss.
    protected Bitmap tile(ComponentName app, String style, int size)
            throws PackageManager.NameNotFoundException {
        Drawable icon = pm.getActivityIcon(app);
        Bitmap tile = Bitmap.createBitmap(size, size, Bitmap.Config.ARGB_8888);
        Canvas canvas = new Canvas(tile);
        float radius = size * .23f;
        RectF rect = new RectF(0, 0, size, size);
        Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        paint.setColor(0xfff4f8ff);
        canvas.drawRoundRect(rect, radius, radius, paint);
        int gap = size / 10;
        icon.setBounds(gap, gap, size - gap, size - gap);
        icon.draw(canvas);
        return tile;
    }

    private Bitmap thumbnail(App app) {
        try {
            return tile(app.component, app.style, edge);
        } catch (PackageManager.NameNotFoundException removed) {
            return null;
        } catch (RuntimeException invalid) {
            return null;
        } catch (OutOfMemoryError low) {
            return null;
        }
    }

    public final void reset() {
        if (library) keyboard(false);
        resetting = true;
        if (search.length() != 0) search.getText().clear();
        resetting = false;
        if (search.hasFocus()) search.clearFocus();
        page.requestFocus();
        showPage(0, false);
    }

    public final boolean back() {
        if (!search.hasFocus() && search.length() == 0 && !library && first == 0) return false;
        reset();
        return true;
    }

    public final void trim() { icons.clear(); }
    public final void destroy() {
        ++generation;
        home.unregisterReceiver(packages);
        worker.getLooper().quit();
        ui.removeCallbacksAndMessages(null);
    }
}
