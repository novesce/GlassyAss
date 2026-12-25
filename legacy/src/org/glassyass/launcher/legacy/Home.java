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
import java.util.*;

public final class Home extends Activity {
    static native int plan(int width, int height, int density, int heap);

    static int javaPlan(int w, int h, int density, int heap) {
        int cols = w < 288 ? 3 : w < 380 ? 4 : w < 460 ? 5 : w < 540 ? 6 : w < 620 ? 7 : 8;
        int dp = h < 360 || w < 288 ? 32 : 40;
        int px = (Math.max(64, Math.min(2048, density)) * dp + 128) >> 8;
        px = Math.max(20, Math.min(heap < 24 ? 48 : 80, px));
        int kb = heap < 16 ? 128 : heap < 32 ? 256 : heap < 64 ? 512 : 1024;
        int count = kb >> (px <= 32 ? 2 : px <= 45 ? 3 : px <= 64 ? 4 : 5);
        return cols | (px << 8) | (Math.min(96, count) << 16);
    }

    private int layout(DisplayMetrics m) {
        int w = Math.round(m.widthPixels / m.density), h = Math.round(m.heightPixels / m.density);
        int scale = Math.round(m.density * 256), heap = (int)(Runtime.getRuntime().maxMemory() >> 20);
        if (!"1".equals(Build.VERSION.SDK) && !"2".equals(Build.VERSION.SDK)) {
            try {
                System.loadLibrary("fast");
                return plan(w, h, scale, heap);
            } catch (LinkageError unavailable) {
                // No matching ABI, incompatible loader, or missing JNI symbol.
            } catch (SecurityException denied) {}
        }
        return javaPlan(w, h, scale, heap);
    }

    private static final class App implements Comparable<App> {
        final ComponentName component;
        final String name, key, search;
        App(ActivityInfo info, CharSequence label) {
            component = new ComponentName(info.packageName, info.name);
            key = component.flattenToString();
            name = label == null ? info.packageName : label.toString();
            search = name.toLowerCase();
        }
        public int compareTo(App other) { return search.compareTo(other.search); }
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
    private final ArrayList<App> matches = new ArrayList<App>();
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

    @Override public void onCreate(Bundle saved) {
        super.onCreate(saved);
        DisplayMetrics m = getResources().getDisplayMetrics();
        density = m.density;
        int sizes = layout(m);
        edge = (sizes >> 8) & 255;
        limit = sizes >> 16;
        pm = getPackageManager();
        HandlerThread thread = new HandlerThread("Legacy icons", android.os.Process.THREAD_PRIORITY_BACKGROUND);
        thread.start();
        worker = new Handler(thread.getLooper());

        LinearLayout page = new LinearLayout(this);
        // Early software canvases can reuse the window buffer on a partial
        // redraw. Erase the dirty rectangle before drawing updated text.
        page.setBackgroundColor(0xff0a142c);
        page.setOrientation(LinearLayout.VERTICAL);
        page.setPadding(dp(8), dp(8), dp(8), 0);
        page.setFocusableInTouchMode(true);
        search = new EditText(this);
        search.setSingleLine(true);
        search.setTextSize(17);
        search.setHint("Search apps");
        search.setTextColor(Color.WHITE);
        search.setHintTextColor(0xffc3e3ed);
        search.setBackgroundDrawable(glass(18, 0x80001b30, 0x44002437));
        search.setPadding(dp(14), 0, dp(14), 0);
        page.addView(search, -1, dp(40));

        tray = new LinearLayout(this);
        tray.setGravity(Gravity.CENTER);
        tray.setBackgroundResource(R.drawable.pinned_glass);
        tray.setPadding(dp(4), 0, dp(4), 0);
        LinearLayout.LayoutParams strip = new LinearLayout.LayoutParams(-1, dp(72));
        strip.topMargin = strip.bottomMargin = dp(8);
        page.addView(tray, strip);

        empty = new TextView(this);
        empty.setGravity(Gravity.CENTER);
        empty.setTextColor(0xffd8f3fa);
        empty.setText("Loading apps…");
        grid = new GridView(this);
        grid.setCacheColorHint(0xff0a142c);
        grid.setNumColumns(sizes & 255);
        grid.setStretchMode(GridView.STRETCH_COLUMN_WIDTH);
        grid.setAdapter(adapter);
        grid.setOnItemClickListener(new AdapterView.OnItemClickListener() {
            public void onItemClick(AdapterView<?> parent, View view, int index, long id) {
                launch(matches.get(index));
            }
        });
        grid.setOnItemLongClickListener(new AdapterView.OnItemLongClickListener() {
            public boolean onItemLongClick(AdapterView<?> parent, View view, int index, long id) {
                toggle(matches.get(index));
                return true;
            }
        });
        page.addView(grid, new LinearLayout.LayoutParams(-1, 0, 1));
        page.addView(empty, new LinearLayout.LayoutParams(-1, 0, 1));
        grid.setEmptyView(empty);
        // The framework handles cutouts and edge-to-edge system bars on
        // recent releases. Keep the old software view tree one level flatter.
        if (Integer.parseInt(Build.VERSION.SDK) >= 35) {
            FrameLayout frame = (FrameLayout)getLayoutInflater().inflate(R.layout.viewport, null);
            frame.addView(page, -1, -1);
            setContentView(frame);
        } else setContentView(page);
        page.requestFocus();
        search.addTextChangedListener(new TextWatcher() {
            public void beforeTextChanged(CharSequence s, int start, int count, int after) {}
            public void onTextChanged(CharSequence s, int start, int before, int count) {}
            public void afterTextChanged(Editable text) { filter(); grid.setSelection(0); }
        });
        IntentFilter changes = new IntentFilter(Intent.ACTION_PACKAGE_ADDED);
        changes.addAction(Intent.ACTION_PACKAGE_REMOVED);
        changes.addAction(Intent.ACTION_PACKAGE_CHANGED);
        changes.addDataScheme("package");
        registerReceiver(packages, changes);
        // Froyo and later send these without a package URI when storage changes.
        IntentFilter media = new IntentFilter("android.intent.action.EXTERNAL_APPLICATIONS_AVAILABLE");
        media.addAction("android.intent.action.EXTERNAL_APPLICATIONS_UNAVAILABLE");
        registerReceiver(packages, media);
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
                for (ResolveInfo r : pm.queryIntentActivities(intent, 0)) {
                    if (ticket != generation) return;
                    ActivityInfo a = r.activityInfo;
                    if (a == null || !a.exported || getPackageName().equals(a.packageName)) continue;
                    list.add(new App(a, r.loadLabel(pm)));
                }
                Collections.sort(list);
                ui.post(new Runnable() {
                    public void run() {
                        if (ticket != generation) return;
                        icons.clear();
                        all = list;
                        filter();
                        showPins();
                    }
                });
            }
        });
    }

    private void filter() {
        String text = search.getText().toString().trim().toLowerCase();
        matches.clear();
        for (App app : all) if (app.search.indexOf(text) >= 0) matches.add(app);
        empty.setText(all.isEmpty() ? "No apps installed" : "No matching apps");
        adapter.notifyDataSetChanged();
    }

    private void launch(App app) {
        try {
            startActivity(new Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_LAUNCHER)
                    .setComponent(app.component).setFlags(Intent.FLAG_ACTIVITY_NEW_TASK
                            | Intent.FLAG_ACTIVITY_RESET_TASK_IF_NEEDED));
        } catch (RuntimeException missing) {
            Toast.makeText(this, "Cannot open " + app.name, Toast.LENGTH_SHORT).show();
            refresh();
        }
    }

    private void toggle(App app) {
        boolean remove = pins.remove(app.key);
        if (!remove && pins.size() >= 4) {
            Toast.makeText(this, "Hold a pin to remove it first", Toast.LENGTH_SHORT).show();
            return;
        }
        if (!remove) pins.add(app.key);
        getPreferences(0).edit().putString("pins", TextUtils.join("\n", pins)).commit();
        showPins();
    }

    private void showPins() {
        tray.removeAllViews();
        pins.clear();
        for (String key : getPreferences(0).getString("pins", "").split("\n")) {
            if (key.length() == 0) continue;
            for (final App app : all) if (app.key.equals(key)) {
                pins.add(key);
                Cell cell = new Cell();
                cell.bind(app);
                cell.setBackgroundResource(android.R.drawable.list_selector_background);
                cell.setOnClickListener(new View.OnClickListener() {
                    public void onClick(View v) { launch(app); }
                });
                cell.setOnLongClickListener(new View.OnLongClickListener() {
                    public boolean onLongClick(View v) { toggle(app); return true; }
                });
                tray.addView(cell, new LinearLayout.LayoutParams(0, -1, 1));
                break;
            }
        }
        if (pins.isEmpty()) {
            TextView hint = new TextView(this);
            hint.setText("Quick launch\nHold an app to pin it here");
            hint.setTextColor(0xffe4ffff);
            hint.setGravity(Gravity.CENTER);
            tray.addView(hint);
        }
    }

    private final BaseAdapter adapter = new BaseAdapter() {
        public int getCount() { return matches.size(); }
        public App getItem(int i) { return matches.get(i); }
        public long getItemId(int i) { return i; }
        public View getView(int index, View old, ViewGroup parent) {
            Cell cell = old == null ? new Cell() : (Cell)old;
            cell.bind(getItem(index));
            return cell;
        }
    };

    private final class Cell extends TextView {
        private Runnable job;
        private App bound;
        Cell() {
            super(Home.this);
            setGravity(Gravity.CENTER);
            setSingleLine(true);
            setEllipsize(TextUtils.TruncateAt.END);
            setTextColor(Color.WHITE);
            setTextSize(12);
            setCompoundDrawablePadding(dp(4));
            setPadding(dp(2), dp(4), dp(2), dp(4));
            setMinHeight(dp(72));
        }
        void image(Bitmap bitmap) {
            Drawable icon = bitmap == null ? new ColorDrawable(0x304ecfcc) : new BitmapDrawable(bitmap);
            icon.setBounds(0, 0, edge, edge);
            setCompoundDrawables(null, icon, null, null);
        }
        void bind(final App app) {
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

    private Bitmap thumbnail(App app) {
        try {
            Drawable d = pm.getActivityIcon(app.component);
            Bitmap b = Bitmap.createBitmap(edge, edge, Bitmap.Config.ARGB_8888);
            d.setBounds(0, 0, edge, edge);
            d.draw(new Canvas(b));
            return b;
        } catch (PackageManager.NameNotFoundException removed) {
            return null;
        } catch (RuntimeException invalid) {
            return null;
        } catch (OutOfMemoryError low) {
            return null;
        }
    }

    private void reset() {
        // Avoid rebuilding and rebinding the entire grid on a warm return.
        if (search.length() != 0) search.getText().clear();
        // The original TextView can omit the callback when clearing text
        // as a task resumes. Restore the full grid only if it is stale.
        if (matches.size() != all.size()) filter();
        if (search.hasFocus()) search.clearFocus();
        grid.requestFocus();
        if (grid.getFirstVisiblePosition() != 0 || (grid.getChildCount() > 0
                && grid.getChildAt(0).getTop() < grid.getPaddingTop()))
            grid.setSelection(0);
    }
    @Override protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
        reset();
    }
    @Override public boolean onKeyDown(int key, KeyEvent event) {
        if (key != KeyEvent.KEYCODE_BACK) return super.onKeyDown(key, event);
        if (event.getRepeatCount() == 0) onBackPressed();
        return true;
    }
    // Also called by gesture navigation. API 1 only delivers key events.
    public void onBackPressed() {
        if (search.hasFocus() || search.length() != 0 || grid.getFirstVisiblePosition() > 0) reset();
        else if (getIntent().hasCategory(Intent.CATEGORY_LAUNCHER)) finish();
    }
    @Override public void onLowMemory() {
        super.onLowMemory();
        icons.clear();
    }
    @Override protected void onDestroy() {
        ++generation;
        unregisterReceiver(packages);
        worker.getLooper().quit();
        super.onDestroy();
    }
}
