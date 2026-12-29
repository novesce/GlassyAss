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
    public static final String ROTATE = "allowLandscape";

    // Both Homes and the companion tasks share a single, per-app preference.
    // USER respects Android's rotation lock. Never write a system setting.
    public static boolean tablet(Activity host) {
        // Use APIs available in the standalone API 1 build too.
        DisplayMetrics m = host.getResources().getDisplayMetrics();
        return m.density > 0 && Math.min(m.widthPixels,m.heightPixels) >= 600 * m.density;
    }
    public static void applyOrientation(Activity host) {
        boolean rotate = host.getSharedPreferences("home", 0).getBoolean(ROTATE, tablet(host));
        int mode = rotate ? ActivityInfo.SCREEN_ORIENTATION_USER : ActivityInfo.SCREEN_ORIENTATION_PORTRAIT;
        if (host.getRequestedOrientation() != mode) host.setRequestedOrientation(mode);
    }

    public Workspace(Activity host, boolean embedded) {
        home = host;
        this.embedded = embedded;
    }

    protected boolean visible(String key) { return true; }
    protected String[] styles(List<ResolveInfo> apps) { return null; }
    protected void authorize(ComponentName app, Runnable open) { open.run(); }

    static native int plan(int width, int height, int density, int heap);

    static native int platform(int sdk);
    static native int legacyPixels(int width, int height, float density, int heap, int[] metrics);
    static native int legacyAttach(int[] metrics, int[] measured, int[] plan, int w, int h,
            float density, int heap, int screenHeight, int sdk, boolean animate,
            int first, int count, int state);
    static native boolean geometry(int[] metrics);
    static native boolean legacySurface(int[] metrics);
    static native boolean legacyLayout(int[] measured, boolean initial, int[] plan, int first,
            int count, int state, int shadow);
    static native int legacyPage(int[] measured, int[] plan, int offset, int count, int state,
            int shadow, ByteBuffer catalog, String query, int[] rows, int previous);
    static native int legacyStyle(int action, int choice, boolean names);
    private static native ByteBuffer legacyPack(String[] fields, int units);
    static native boolean arrange(ByteBuffer buffer);
    static native int select(ByteBuffer buffer, String text, boolean dock);
    static native int legacySearch(ByteBuffer buffer, String text, int[] rows, int previous);
    static native int legacyLibrary(ByteBuffer buffer, String text, int[] rows, int previous, int[] plan);
    static native String legacyToggle(ByteBuffer catalog, int[] order, int count, int target, boolean library);
    static native String legacyWritePins(ByteBuffer catalog, int[] order, int count, int removeTarget);

    static native long input(int action, int state, int first, int size,
            float dx, float dy, float horizontal, float vertical);
    static native boolean frame(int[] plan);
    static native int[] legacyDock(ByteBuffer catalog, String saved, int[] slots);
    static native int[] legacyImportedPins(ByteBuffer catalog, String saved);
    static native String legacyPinText(ByteBuffer catalog, int[] order, int count);
    static native int editDock(ByteBuffer catalog, int[] order, int count, int target, boolean library);
    static native int effect(int stage, int flags, int a, int b, long ram,
            float animator, float transition, int padding, int edge, int[] pivot);

    // Only navigation commands use negative codes. Pointer actions retain
    // their raw Android values, so a second pointer cannot complete a swipe.
    static final int PREV=-1, NEXT=-2, CENTER=-3, BACK=-4, HOME=-5, TEXT=-6;
    static final int LIBRARY=1, CANCELLED=2, FOCUSED=4, TYPED=8, RESETTING=16;
    static final int TRACK=1, EAT=2, CANCEL_GRID=4, SHOW=8, VERTICAL=16, FOCUS=32,
            HIDE_IME=64, CLEAR_TEXT=128, CLEAR_FOCUS=256, FOCUS_HOME=512;

    static long javaInput(int action, int state, int first, int size,
            float dx, float dy, float horizontal, float vertical) {
        boolean library = (state & LIBRARY) != 0;
        int flags = SHOW;
        if (action == TEXT) return (state & RESETTING) != 0 ? 0 : SHOW | VERTICAL;
        if (action == CENTER && !library) return SHOW | VERTICAL | FOCUS;
        if (action == BACK && first == 0 && (state & (LIBRARY | TYPED | FOCUSED)) == 0) return 0;
        if (action == HOME || action == BACK || action == CENTER)
            return SHOW | FOCUS_HOME | (library ? HIDE_IME : 0)
                    | ((state & TYPED) != 0 ? CLEAR_TEXT : 0)
                    | ((state & FOCUSED) != 0 ? CLEAR_FOCUS : 0);
        if (action != PREV && action != NEXT) {
            if (action == MotionEvent.ACTION_DOWN) return TRACK;
            if ((state & CANCELLED) != 0) return EAT;
            if (library || (action != MotionEvent.ACTION_MOVE && action != MotionEvent.ACTION_UP)) return 0;
            boolean swipe = Math.abs(dx) > horizontal && Math.abs(dx) > Math.abs(dy);
            boolean up = dy < -vertical && -dy > Math.abs(dx);
            if (!swipe && !up) return 0;
            flags |= CANCEL_GRID | EAT;
            if (up) return flags | VERTICAL;
            action = dx < 0 ? NEXT : PREV;
        }
        return ((long)(action == NEXT ? first + size : first - size) << 32) | flags;
    }

    // Keep the API 1 verifier away from property animation and launch options.
    interface Motion {
        void useNative(boolean enabled);
        boolean ready(Activity home);
        void reveal(View view, int distance);
        void open(Activity home, Intent intent, View source, int edge);
    }
    private Motion motion;
    interface Keyboard { void set(View field, boolean show); }
    private Keyboard keys;
    private void keyboard(boolean show) {
        if ((features & KEYS) == 0) return;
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
    private int first, columns, pageSize, iconSide, geometryVersion;
    // Style writes the first eight words. The pixel plan survives every
    // measurement, page turn and cell recycle for this display.
    static final int GAP=8, DOCK_TOP=9, PILL_RADIUS=10,
            PILL_HEIGHT=14, SMALL_ICON=15, STROKE=17, CELL_INSET=18, PAGE_INSET=19,
            SEARCH_INSET=20, PILL_INSET=21, SEARCH_RADIUS=22, TRAY_RADIUS=23,
            HEADER_HEIGHT=24, RAIL_HEIGHT=25, STEP_WIDTH=26, STYLE_WIDTH=27,
            NARROW=28, SHORT_SCREEN=29, TILE_RADIUS=30, TILE_END=31, PIXEL_WORDS=32;
    private final int[] metrics = new int[PIXEL_WORDS];
    // The cache limit and bitmap edge are consumed only at attach.
    static final int TRAY_HEIGHT=11, CACHE_LIMIT=12, BITMAP_EDGE=22;
    private static final int GRID_INPUTS=17;
    private final int[] measured = new int[23];
    private TextView previous, next, pages;
    private LinearLayout header, page;
    private Drawable backdrop;
    private int palette, stripResource, skyResource;
    static final int KEYS=1, MOTION=2, VIEWPORT=4;
    private int features, tileGap;
    private float tileRadius;
    private boolean names;
    private static final String[] COLORS={"Original","Midnight","Lagoon","Orchid","Terracotta","Graphite"};
    private static final int[] BASE={0xff0a142c,0xff101932,0xff093a39,0xff392456,0xff572d27,0xff17181d};
    private static final int[] LIGHT={0xffe0f5ff,0xffa3c7ff,0xff9aefd4,0xffe2c5ff,0xffffc49b,0xffd0d4df};

    // The API 1 build only needs a few integers and one static backdrop.
    private void readStyle(DisplayMetrics m) {
        SharedPreferences prefs=home.getPreferences(0);
        names = prefs.getBoolean("labelsLegacy", true);
        metrics[0] = prefs.getInt("paletteLegacy", 0);
        metrics[1] = prefs.getInt("columnsLegacy", 0);
        metrics[2] = prefs.getInt("scaleLegacy", 100);
        metrics[4] = m.widthPixels;
        metrics[7] = names ? 1 : 0;
    }

    static void javaSurface(int[] v) {
        int icon = v[17] < v[19] || v[4] < v[18] ? v[15] : v[6];
        int inset = v[8], label = v[7] != 0 ? v[11] : 0;
        v[6] = icon;
        v[5] = 0;
        javaGeometry(v);
        v[3] = v[1];
        v[4] = v[6];
        v[5] = Math.max(inset, (v[4] - v[2] - label) / 2);
        v[8] = icon;
        v[9] = v[22] / 10;
        v[10] = (v[20] >= 3 ? KEYS : 0) | (v[20] >= 21 && v[21] != 0 ? MOTION : 0)
                | (v[20] >= 35 ? VIEWPORT : 0);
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

    static void javaLayout(int[] m, boolean initial, int[] plan, int first, int count,
            int state, int shadow) {
        if (initial) javaSurface(m);
        else javaGeometry(m);
        m[TRAY_HEIGHT] += m[2];
        frameInputs(plan, m, first, first, count, state | STAGE, shadow);
        javaFrame(plan);
    }

    private void measureGrid(int h) {
        System.arraycopy(metrics, 0, measured, 0, GRID_INPUTS);
        measured[5] = h;
        int state = frameState(library), count = matches.size(), shadow = metrics[CELL_INSET];
        boolean ready = false;
        if (nativeReady) {
            try {
                ready = legacyLayout(measured, false, display, first, count, state, shadow);
            } catch (UnsatisfiedLinkError stale) {
                nativeReady = false;
            }
        }
        if (!ready) javaLayout(measured, false, display, first, count, state, shadow);
        publishGeometry();
    }

    private void publishGeometry() {
        changes = 0;
        if (nativeReady) System.arraycopy(measured, 0, display, FRAME_WORDS, 8);
        display[TITLE] = -1; // Staged geometry has not updated the rail yet.
        ++geometryVersion;
        palette = measured[0];
        columns = measured[1];
        iconSide = measured[2];
        pageSize = measured[3];
    }

    // UI thread only. The first eleven slots supply the snapshot. Binding a
    // recycled view reads the finished plan, including the label shadow.
    static final int WAS_LIBRARY=2, HAS_APPS=4, LABELS=8, STAGE=16, PACKED_SEARCH=32;
    static final int FIRST=0, NUMBER=1, TOTAL=2, COUNT=3, PREVIOUS=4, FOLLOWING=5,
            HEADER=6, TRAY=7, TITLE=8, EMPTY=9, REVEAL=10, HEIGHT=11, TOP=12,
            INK=13, SHADOW=14, SHADE=15, BACKGROUND=16, ACCENT=17, HINT=18,
            GLASS_TOP=19, GLASS_BOTTOM=20, BAKED=21, SCROLL=22, FRAME_WORDS=23;
    // One reusable frame. Cache the projected IDs of the first 8 x 7
    // cells after the layout snapshot. Later rows still use Rows.index.
    static final int LIVE_PAGE=64, ROW_START=FRAME_WORDS+8, LIVE_WORDS=ROW_START+56;
    private final int[] display = new int[earlyCanvas ? FRAME_WORDS : LIVE_WORDS];
    static final int STEP_BACK=1, STEP_FORWARD=2, CAPTION=4, PLACEHOLDER=8, SCROLLBAR=16;
    private int changes;
    private static final String[] EMPTY_TEXT = {
        "No apps installed", "No matching apps", "Hold a pin to unpin"
    };

    static void javaFrame(int[] v) {
        int offset=v[0], old=v[1], size=v[2], count=v[3], state=v[4], palette=v[5];
        int shadow=v[6], height=v[7], top=v[8], libraryHeight=v[9], libraryTop=v[10];
        boolean vertical=(state & LIBRARY)!=0, changed=vertical!=((state & WAS_LIBRARY)!=0);
        boolean labels=vertical || (state & LABELS)!=0;
        int total=count==0 ? 1 : (count-1)/size+1;
        int current=vertical ? 0 : Math.max(0, Math.min(total-1, offset/size));
        int first=(state & STAGE)!=0 ? old : current*size;
        v[FIRST]=first;
        v[NUMBER]=current+1;
        v[TOTAL]=total;
        v[COUNT]=vertical ? count : Math.min(size, Math.max(0, count-first));
        v[PREVIOUS]=current>0 ? View.VISIBLE : View.INVISIBLE;
        v[FOLLOWING]=!vertical && current+1<total ? View.VISIBLE : View.INVISIBLE;
        v[HEADER]=changed ? (vertical ? View.VISIBLE : View.GONE) : -1;
        v[TRAY]=vertical ? View.GONE : View.VISIBLE;
        v[TITLE]=vertical ? 2 : total==1 ? 0 : 1;
        v[EMPTY]=(state & HAS_APPS)==0 ? 0 : vertical ? 1 : 2;
        v[REVEAL]=changed || old!=first ? (count==0 ? 2 : 1) : 0;
        v[HEIGHT]=vertical ? libraryHeight : height;
        v[TOP]=vertical ? libraryTop : top;
        v[INK]=labels ? Color.WHITE : Color.TRANSPARENT;
        v[SHADOW]=labels ? shadow : 0;
        v[SHADE]=labels ? 0x99000000 : 0;
        v[BACKGROUND]=BASE[palette];
        v[ACCENT]=LIGHT[palette];
        v[HINT]=palette==0 ? 0xffc3e3ed : LIGHT[palette];
        v[GLASS_TOP]=palette==0 ? 0x552d567b : 0x44ffffff;
        v[GLASS_BOTTOM]=palette==0 ? 0x44305575 : BASE[palette];
        v[BAKED]=palette==0 ? 1 : 0;
        v[SCROLL]=vertical ? 1 : 0;
    }

    private int frameState(boolean vertical) {
        return (vertical ? LIBRARY : 0) | (library ? WAS_LIBRARY : 0)
                | (all.isEmpty() ? 0 : HAS_APPS) | (names ? LABELS : 0);
    }

    private static void frameInputs(int[] v, int[] m, int offset, int first, int count,
            int state, int shadow) {
        v[0]=offset;
        v[1]=first;
        v[2]=m[3];
        v[3]=count;
        v[4]=state;
        v[5]=m[0];
        v[6]=shadow;
        v[7]=m[4];
        v[8]=m[5];
        v[9]=m[6];
        v[10]=m[7];
    }

    private void paintStyle() {
        int base=display[BACKGROUND], light=display[ACCENT];
        backdrop=display[BAKED]!=0 ? home.getResources().getDrawable(skyResource) :
            new GradientDrawable(GradientDrawable.Orientation.TL_BR,
                new int[]{base,0xff0c0d16,base});
        if (library) page.setBackgroundColor(base);
        else page.setBackgroundDrawable(backdrop);
        if (display[BAKED]!=0) tray.setBackgroundResource(stripResource);
        else tray.setBackgroundDrawable(glass(metrics[TRAY_RADIUS],0x38ffffff,base));
        tray.setPadding(metrics[GAP],0,metrics[GAP],0);
        pages.setBackgroundDrawable(glass(metrics[PILL_RADIUS],display[GLASS_TOP],display[GLASS_BOTTOM]));
        pages.setPadding(metrics[PILL_INSET],0,metrics[PILL_INSET],0);
        pages.setTextColor(light);
        previous.setTextColor(light);
        next.setTextColor(light);
        search.setHintTextColor(display[HINT]);
    }

    static int javaStyle(int action, int choice, boolean names) {
        if (action == 3) return names ? 0 : 1;
        if (action == 4) return 0;
        if (choice < 0 || choice >= (action == 0 ? COLORS.length : 4)) return -1;
        if (action == 0) return choice;
        if (action == 1) return choice == 0 ? 0 : choice + 2;
        return action == 2 ? 80 + choice * 10 : -1;
    }

    private int styleValue(int action, int choice) {
        return nativeReady ? legacyStyle(action, choice, names) : javaStyle(action, choice, names);
    }

    private void customize() {
        final SharedPreferences prefs=home.getPreferences(0);
        final int cols=prefs.getInt("columnsLegacy",0);
        final int scale=prefs.getInt("scaleLegacy",100);
        final SharedPreferences display=home.getSharedPreferences("home",0);
        final boolean rotate=display.getBoolean(ROTATE,tablet(home));
        String[] options={"Colors · "+COLORS[palette],"Columns · "+(cols==0?"Auto":String.valueOf(columns)),
            "Icon size · "+scale+"%",names?"Hide Home labels":"Show Home labels","Reset appearance",
            rotate?"Lock to portrait":"Allow landscape"};
        new android.app.AlertDialog.Builder(home).setTitle("Customize").setItems(options,
            new DialogInterface.OnClickListener() {
                public void onClick(DialogInterface d,final int i) {
                    if (i==5) {
                        if (display.edit().putBoolean(ROTATE,!rotate).commit()) applyOrientation(home);
                        return;
                    }
                    final SharedPreferences.Editor edit=prefs.edit();
                    int immediate = styleValue(i, -1);
                    if (immediate >= 0) {
                        if (i==3) applyStyle(edit.putBoolean("labelsLegacy", immediate != 0));
                        else applyStyle(edit.remove("paletteLegacy").remove("scaleLegacy")
                            .remove("columnsLegacy").remove("labelsLegacy"));
                        return;
                    }
                    String[] choices=i==0?COLORS:i==1?new String[]{"Auto","3","4","5"}:
                        new String[]{"80%","90%","100%","110%"};
                    new android.app.AlertDialog.Builder(home).setItems(choices,
                        new DialogInterface.OnClickListener() {
                            public void onClick(DialogInterface d,int value) {
                                int setting = styleValue(i, value);
                                if (setting >= 0) applyStyle(edit.putInt(i==0 ? "paletteLegacy" :
                                        i==1 ? "columnsLegacy" : "scaleLegacy", setting));
                            }
                        }).show();
                }
            }).show();
    }
    private void applyStyle(SharedPreferences.Editor prefs) {
        prefs.commit(); // apply() is not available on early Android.
        readStyle(home.getResources().getDisplayMetrics());
        measureGrid(0);
        paintStyle();
        tray.getLayoutParams().height=measured[TRAY_HEIGHT];
        tray.requestLayout();
        grid.setNumColumns(columns);
        grid.setAdapter(adapter);
        ((Pages)grid).measureRows(grid.getHeight());
        showPins();
    }
    private List<App> desktop = Collections.emptyList();

    private void initMotion() {
        try {
            Motion candidate = (Motion)Class.forName("org.glassyass.launcher.legacy.MotionEffects").newInstance();
            candidate.useNative(nativeReady);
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

    // Pure Java on API 1/2, a missing library, or an unusual density.
    static int javaPixels(int w, int h, float density, int heap, int[] pixels) {
        int sizes = javaPlan(w, h, Math.round(density * 256), heap);
        int[] units = {4, 6, 16, 20, 24, 28, 32, 36, 50, 1, 2, 8, 14, 15, 18, 23,
                40, 46, 52, 54, 288, 360};
        for (int i = 0; i < units.length; ++i) pixels[GAP+i] = Math.round(units[i] * density);
        int edge = (sizes >> 8) & 255;
        pixels[TILE_RADIUS] = Float.floatToIntBits(edge * .23f);
        pixels[TILE_END] = edge - edge / 10;
        return sizes;
    }

    static void javaAttach(int[] metrics, int[] measured, int[] plan, int w, int h,
            float density, int heap, int screenHeight, int sdk, boolean animate,
            int first, int count, int state) {
        int sizes = javaPixels(w, h, density, heap, metrics);
        metrics[3] = sizes & 255;
        metrics[6] = metrics[STEP_WIDTH];
        System.arraycopy(metrics, 0, measured, 0, GRID_INPUTS);
        measured[17] = screenHeight;
        measured[18] = metrics[NARROW];
        measured[19] = metrics[SHORT_SCREEN];
        measured[20] = sdk;
        measured[21] = animate ? 1 : 0;
        measured[BITMAP_EDGE] = (sizes >> 8) & 255;
        javaLayout(measured, true, plan, first, count, state, metrics[CELL_INSET]);
        metrics[6] = measured[8];
        measured[CACHE_LIMIT] = sizes >> 16;
    }

    private void layout(DisplayMetrics m, boolean animate) {
        int w = Math.round(m.widthPixels / m.density), h = Math.round(m.heightPixels / m.density);
        int heap = (int)(Runtime.getRuntime().maxMemory() >> 20);
        readStyle(m);
        int state = frameState(library), count = matches.size(), result = 0;
        if (!earlyCanvas) {
            try {
                if (!embedded) System.loadLibrary("fast");
                result = legacyAttach(metrics, measured, display, w, h, m.density, heap,
                        m.heightPixels, sdk, animate, first, count, state);
                if (result != 1) sdk = platform(sdk); // Same gates on an unusual display.
            } catch (LinkageError unavailable) {
                // No matching ABI, incompatible loader, or missing JNI symbol.
            } catch (SecurityException denied) {}
        }
        // A rejected style can still use the native catalog and later measurements.
        nativeReady = result != 0;
        if (result != 1) javaAttach(metrics, measured, display, w, h, m.density, heap,
                m.heightPixels, sdk, animate, first, count, state);
        publishGeometry();
        edge = measured[BITMAP_EDGE];
        limit = measured[CACHE_LIMIT];
        tileGap = measured[9];
        tileRadius = Float.intBitsToFloat(metrics[TILE_RADIUS]);
        features = measured[10];
    }

    private static final class App implements Comparable<App> {
        final ComponentName component;
        final String name, style;
        // The indexed catalog owns these strings after sorting. Recreate a
        // key only for the unindexed dock fallback.
        String key, search;
        String key() {
            if (key == null) key = component.flattenToString();
            return key;
        }
        App(ComponentName component, String key, CharSequence label, String style) {
            this.style = style;
            this.component = component;
            this.key = key;
            name = label == null ? component.getPackageName() : label.toString();
            search = name.toLowerCase();
        }
        public int compareTo(App other) { return search.compareTo(other.search); }
    }

    // Binary layout is shared with legacy/native/catalog.h. Direct memory
    // belongs to this scan only. Indices reference the filtered app list,
    // never hidden packages or untrusted components from saved preferences.
    static final class Batch {
        ByteBuffer data;
        private String[] fields;
        private final int units, order, scratch;
        private int used;

        Batch(int count, int units) {
            fields = new String[2 * count];
            this.units = units;
            order = 8 + 8 * count;
            scratch = order + 4 * count;
        }
        void append(String key, String label) {
            fields[used++] = key;
            fields[used++] = label;
        }
        boolean finish() {
            data = legacyPack(fields, units);
            fields = null;
            if (data == null) return false;
            data.order(ByteOrder.nativeOrder());
            return true;
        }
        // Keep the exact scan-time locale folding even on a failed select.
        String label(int sorted) {
            int offset = 8 + 8 * original(sorted);
            CharBuffer text = data.asCharBuffer();
            int start = text.capacity() - data.getInt(order - 4);
            ((Buffer)text).position(start + (data.getInt(offset) & 0x3fffffff));
            ((Buffer)text).limit(start + data.getInt(offset + 4));
            return text.toString();
        }
        // Native sort flattens the moves into scratch. A negative entry
        // begins a cycle and saves the reference needed by its last move.
        <T> void reorder(ArrayList<T> list) {
            int moves = result(0), next = result(1);
            T saved = null;
            for (int i = 1; i <= moves; ++i) {
                int dest = next;
                if (dest < 0) {
                    dest = ~dest;
                    saved = list.get(dest);
                }
                next = result(i + 1);
                list.set(dest, next < 0 ? saved : list.get(next));
            }
        }
        int original(int i) {
            int word = data.getInt(order + 4 * i);
            return data.getInt(0) <= 65536 ? word & 65535 : word;
        }
        int match(int i) { return data.getInt(order + 4 * i) >>> 16; }
        int result(int i) { return data.getInt(scratch + 4 * i); }
    }

    // Only resolve the rows that GridView requests. Home uses the native
    // desktop projection directly. Searches never overwrite those indices.
    static final class Rows<T> extends AbstractList<T> {
        private final ArrayList<T> all;
        private final Batch batch;
        private final boolean search;
        private int[] ids;
        private int count;

        Rows(ArrayList<T> all, Batch batch, boolean search) {
            this.all = all;
            this.batch = batch;
            this.search = search;
            if (search && all.size() > 65536) ids = new int[all.size()];
            count = search ? 0 : batch.result(4);
        }
        public int size() { return count; }
        int index(int i) {
            if (i < 0 || i >= count) throw new IndexOutOfBoundsException();
            if (!search) return batch.result(5 + i);
            return ids == null ? batch.match(i) : ids[i];
        }
        public T get(int i) { return all.get(index(i)); }
        int previous(String text, String last) {
            return last != null && text.startsWith(last) ? count : -1;
        }
        int page(int[] measured, int[] display, int offset, int state, int shadow, String query, String last) {
            if (search && ids == null) state |= PACKED_SEARCH;
            int changes = legacyPage(measured, display, offset, count, state, shadow,
                    batch.data, query, ids, query == null ? -1 : previous(query, last));
            if (query != null && changes >= 0) count = display[COUNT];
            return changes;
        }
        boolean search(String text, String last) { return search(text, last, null); }
        boolean search(String text, String last, int[] plan) {
            // Standalone projections can coexist with the live library.
            if (ids == null) ids = new int[all.size()];
            int previous = previous(text, last);
            int n = plan == null ? legacySearch(batch.data, text, ids, previous)
                    : legacyLibrary(batch.data, text, ids, previous, plan);
            if (n < 0) return false;
            count = n;
            return true;
        }
    }

    private static Batch index(ArrayList<App> list, long units) {
        if (28 + 16L * list.size() + 2 * units > Integer.MAX_VALUE) return null;
        try {
            Batch b = new Batch(list.size(), (int)units);
            for (App app : list) b.append(app.key, app.search);
            if (!b.finish()) return null;
            b.reorder(list);
            for (int i = 0; i < list.size(); ++i) {
                App app = list.get(i);
                app.key = app.search = null;
            }
            return b;
        } catch (OutOfMemoryError low) {
            return null;
        } catch (UnsatisfiedLinkError stale) {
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
    private int edge, limit;
    private volatile int generation;
    private ArrayList<App> all = new ArrayList<App>();
    private Batch batch;
    private List<App> matches = desktop;
    private Rows<App> indexedSearch;
    private ArrayList<App> filtered;
    private String lastQuery;
    private ArrayList<App> dockApps;
    private ArrayList<String> pins;
    private final LinkedHashMap<App, Bitmap> icons = new LinkedHashMap<App, Bitmap>(32, .75f, true);

    private GradientDrawable glass(int radius, int top, int bottom) {
        GradientDrawable pane = new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
                new int[]{top, bottom});
        pane.setCornerRadius(radius);
        pane.setStroke(metrics[STROKE], 0x66beffff);
        return pane;
    }

    public final void attach(int stripId, int skyId, int viewportId, View switcher, boolean animate) {
        layout(home.getResources().getDisplayMetrics(), animate);
        stripResource=stripId;
        skyResource=skyId;
        if ((features & MOTION) != 0) initMotion();
        pm = home.getPackageManager();
        HandlerThread thread = new HandlerThread("Legacy icons", android.os.Process.THREAD_PRIORITY_BACKGROUND);
        thread.start();
        worker = new Handler(thread.getLooper());

        page = new LinearLayout(home);
        // Early software canvases can reuse the window buffer on a partial
        // redraw. Erase the dirty rectangle before drawing updated text.
        page.setOrientation(LinearLayout.VERTICAL);
        page.setPadding(metrics[PAGE_INSET], metrics[PAGE_INSET], metrics[PAGE_INSET], 0);
        page.setFocusableInTouchMode(true);
        search = new EditText(home);
        search.setSingleLine(true);
        search.setTextSize(17);
        search.setHint("Search apps");
        search.setTextColor(Color.WHITE);
        search.setHintTextColor(0xffc3e3ed);
        search.setBackgroundDrawable(glass(metrics[SEARCH_RADIUS], 0x80001b30, 0x44002437));
        search.setPadding(metrics[SEARCH_INSET], 0, metrics[SEARCH_INSET], 0);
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
        header.addView(style,metrics[STYLE_WIDTH],-1);
        if (switcher != null) header.addView(switcher, -2, -1);
        page.addView(header, -1, metrics[HEADER_HEIGHT]);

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
                launch(item(index), view);
            }
        });
        grid.setOnItemLongClickListener(new AdapterView.OnItemLongClickListener() {
            public boolean onItemLongClick(AdapterView<?> parent, View view, int index, long id) {
                int target = cachedId(index), row = first + index;
                if (target < 0 && matches == all) target = row;
                if (target < 0 && matches instanceof Rows) target = ((Rows<?>)matches).index(row);
                App app = target >= 0 ? all.get(target) : matches.get(row);
                if (target < 0 && batch != null) target = all.indexOf(app);
                toggle(app, target);
                return true;
            }
        });
        page.addView(grid, new LinearLayout.LayoutParams(-1, 0, 1));
        page.addView(empty, new LinearLayout.LayoutParams(-1, 0, 1));
        grid.setEmptyView(empty);
        LinearLayout rail = new LinearLayout(home);
        rail.setGravity(Gravity.CENTER);
        previous = step("‹", PREV);
        next = step("›", NEXT);
        pages = step("Search", CENTER);
        rail.addView(previous, metrics[STEP_WIDTH], -1);
        paintStyle();
        rail.addView(pages, -2, metrics[PILL_HEIGHT]);
        rail.addView(next, metrics[STEP_WIDTH], -1);
        page.addView(rail, -1, metrics[RAIL_HEIGHT]);
        LinearLayout.LayoutParams strip = new LinearLayout.LayoutParams(-1, measured[TRAY_HEIGHT]);
        strip.bottomMargin = metrics[PAGE_INSET];
        page.addView(tray, strip);
        // The framework handles cutouts and edge-to-edge system bars on
        // recent releases. Keep the old software view tree one level flatter.
        if ((features & VIEWPORT) != 0) {
            FrameLayout frame = (FrameLayout)home.getLayoutInflater().inflate(viewportId, null);
            frame.addView(page, -1, -1);
            home.setContentView(frame);
        } else home.setContentView(page);
        page.requestFocus();
        search.addTextChangedListener(new TextWatcher() {
            public void beforeTextChanged(CharSequence s, int start, int count, int after) {}
            public void onTextChanged(CharSequence s, int start, int before, int count) {}
            public void afterTextChanged(Editable text) {
                navigate(TEXT);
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
                Intent intent = new Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_LAUNCHER);
                List<ResolveInfo> available = pm.queryIntentActivities(intent, 0);
                if (ticket != generation) return;
                final ArrayList<App> list = new ArrayList<App>(available.size());
                String ownPackage = home.getPackageName();
                String[] tiles = styles(available);
                long units = 0;
                for (int i = 0; i < available.size(); ++i) {
                    if (ticket != generation) return;
                    ResolveInfo r = available.get(i);
                    ActivityInfo a = r.activityInfo;
                    if (a == null || !a.exported || ownPackage.equals(a.packageName)) continue;
                    ComponentName component = new ComponentName(a.packageName, a.name);
                    String key = component.flattenToString();
                    if (!visible(key)) continue;
                    App app = new App(component, key, r.loadLabel(pm), tiles == null ? null : tiles[i]);
                    if (nativeReady) units += (long)key.length() + app.search.length();
                    list.add(app);
                }
                if (ticket != generation) return;
                final Batch prepared = nativeReady ? index(list, units) : null;
                if (prepared == null) Collections.sort(list);
                if (ticket != generation) return;
                ui.post(new Runnable() {
                    public void run() {
                        if (ticket != generation) return;
                        icons.clear();
                        all = list;
                        batch = prepared;
                        // A closed library must not retain apps from a previous scan.
                        indexedSearch = null;
                        filtered = null;
                        lastQuery = null;
                        showPins();
                    }
                });
            }
        });
    }

    private TextView step(String label, final int action) {
        TextView button = new TextView(home);
        button.setText(label);
        button.setTextSize(action == CENTER ? 14 : 26);
        button.setTextColor(0xffe0f5ff);
        button.setGravity(Gravity.CENTER);
        button.setFocusable(true);
        button.setOnClickListener(new View.OnClickListener() {
            public void onClick(View v) {
                navigate(action);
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
            boolean sample = action == MotionEvent.ACTION_DOWN || (!cancelled && !library
                    && (action == MotionEvent.ACTION_MOVE || action == MotionEvent.ACTION_UP));
            // An ordinary library scroll belongs entirely to GridView.
            // After cancellation consume the tail until the next DOWN.
            if (!sample && action >= 0) return cancelled || super.dispatchTouchEvent(ev);
            float x = ev.getX(), y = ev.getY();
            long command = decide(action, cancelled ? CANCELLED : 0, x - downX, y - downY);
            if ((command & TRACK) != 0) {
                downX = x;
                downY = y;
                cancelled = false;
            }
            if ((command & CANCEL_GRID) != 0) {
                cancelled = true;
                MotionEvent stop = MotionEvent.obtain(ev);
                stop.setAction(MotionEvent.ACTION_CANCEL);
                super.dispatchTouchEvent(stop);
                stop.recycle();
                applyNavigation(command);
            }
            return (command & EAT) != 0 || super.dispatchTouchEvent(ev);
        }
    }

    private long decide(int action, int flags, float x, float y) {
        if (library) flags |= LIBRARY;
        // Gestures use the same rounded dimensions as the view tree.
        return nativeReady ? input(action, flags, first, pageSize, x, y, metrics[PILL_HEIGHT], metrics[SMALL_ICON])
                : javaInput(action, flags, first, pageSize, x, y, metrics[PILL_HEIGHT], metrics[SMALL_ICON]);
    }

    private boolean navigate(int action) {
        int flags = (resetting ? RESETTING : 0) | (search.hasFocus() ? FOCUSED : 0)
                | (search.length() != 0 ? TYPED : 0);
        long command = decide(action, flags, 0, 0);
        if ((command & SHOW) == 0) return false;
        applyNavigation(command);
        return true;
    }

    private void applyNavigation(long command) {
        if ((command & HIDE_IME) != 0) keyboard(false);
        if ((command & CLEAR_TEXT) != 0) {
            resetting = true;
            search.getText().clear();
            resetting = false;
        }
        if ((command & CLEAR_FOCUS) != 0) search.clearFocus();
        if ((command & FOCUS_HOME) != 0) page.requestFocus();
        showPage((int)(command >> 32), (command & VERTICAL) != 0);
        if ((command & FOCUS) != 0) {
            search.requestFocus();
            search.post(new Runnable() {
                public void run() {
                    if (library && search.hasFocus()) keyboard(true);
                }
            });
        }
    }

    private List<App> pageFrame(int offset, boolean vertical, List<App> results, String query) {
        int state = frameState(vertical), shadow = metrics[CELL_INSET];
        if (nativeReady) {
            try {
                state |= LIVE_PAGE;
                changes = results instanceof Rows
                        ? ((Rows<?>)results).page(null, display, offset, state, shadow, query, lastQuery)
                        : legacyPage(null, display, offset, results.size(), state, shadow, null, null, null, -1);
                if (changes >= 0) return results;
            } catch (UnsatisfiedLinkError stale) {
                nativeReady = false;
            }
        }
        if (query != null) return null; // Retry with the scan-time labels.
        frameInputs(display, measured, offset, first, results.size(), state, shadow);
        javaFrame(display);
        changes = STEP_BACK | STEP_FORWARD | CAPTION | PLACEHOLDER | SCROLLBAR;
        return results;
    }

    private List<App> libraryFrame(int offset) {
        String text = search.getText().toString().trim().toLowerCase();
        if (text.length() == 0) return pageFrame(offset, true, all, null);
        if (text.equals(lastQuery))
            return pageFrame(offset, true, indexedSearch != null ? indexedSearch : filtered, null);
        if (nativeReady && batch != null && filtered == null) {
            try {
                if (indexedSearch == null) indexedSearch = new Rows<App>(all, batch, true);
                if (pageFrame(offset, true, indexedSearch, text) != null) {
                    lastQuery = text;
                    return indexedSearch;
                }
            } catch (OutOfMemoryError low) {}
        }
        indexedSearch = null;
        if (filtered == null) filtered = new ArrayList<App>();
        else filtered.clear();
        for (int i = 0; i < all.size(); ++i) {
            App app = all.get(i);
            String label = batch == null ? app.search : batch.label(i);
            if (label.indexOf(text) >= 0) filtered.add(app);
        }
        lastQuery = text;
        return pageFrame(offset, true, filtered, null);
    }

    private void showPage(int offset, boolean vertical) {
        List<App> results = vertical ? libraryFrame(offset) : pageFrame(offset, false, desktop, null);
        if (display[HEADER] >= 0) {
            header.setVisibility(display[HEADER]);
            tray.setVisibility(display[TRAY]);
            if (vertical) page.setBackgroundColor(display[BACKGROUND]);
            else page.setBackgroundDrawable(backdrop);
        }
        library = vertical;
        matches = results;
        first = display[FIRST];
        if ((changes & STEP_BACK) != 0) previous.setVisibility(display[PREVIOUS]);
        if ((changes & STEP_FORWARD) != 0) next.setVisibility(display[FOLLOWING]);
        if ((changes & CAPTION) != 0)
            pages.setText(display[TITLE] == 2 ? "Back to Home" : display[TITLE] == 0 ? "Search" :
                    display[NUMBER] + " / " + display[TOTAL] + "   ·   Search");
        if ((changes & PLACEHOLDER) != 0) empty.setText(EMPTY_TEXT[display[EMPTY]]);
        if ((changes & SCROLLBAR) != 0) grid.setVerticalScrollBarEnabled(display[SCROLL] != 0);
        adapter.notifyDataSetChanged();
        grid.setSelection(0);
        // The earliest software buffers can retain the previous page when
        // all icons hit the cache and no later image invalidation follows.
        if (earlyCanvas) {
            ui.removeCallbacks(finishPage);
            ui.postDelayed(finishPage, 48);
        }
        if (motion != null && display[REVEAL] != 0)
            motion.reveal(display[REVEAL] == 2 ? empty : grid, metrics[DOCK_TOP]);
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

    static final int DOCK_FULL=8, PINNED=16, UNPINNED=24, REVEAL_DOCK=32;
    private final int[] dockOrder = new int[5]; // Four sorted IDs and edit feedback.
    private int[] importedOrder;
    private int indexedPins = -1;

    private int pinCount() {
        return importedOrder != null ? importedOrder.length : indexedPins >= 0 ? indexedPins : dockApps.size();
    }

    private int pinIndex(int slot) {
        return importedOrder != null ? importedOrder[slot] : indexedPins >= 0 ? dockOrder[slot] : -1;
    }

    private int editKeys(App app) {
        if (indexedPins >= 0 || importedOrder != null) {
            if (pins == null) pins = new ArrayList<String>(pinCount());
            else pins.clear();
            for (int i = 0; i < pinCount(); ++i) pins.add(all.get(pinIndex(i)).key());
        }
        boolean remove = pins.remove(app.key());
        if (!remove && pins.size() >= 4) return DOCK_FULL;
        if (!remove) pins.add(app.key());
        return !library ? REVEAL_DOCK : remove ? UNPINNED : PINNED;
    }

    private void toggle(App app, int target) {
        // A detached selector may still refer to the previous package scan.
        if (target >= 0 && (target >= all.size() || all.get(target) != app)) target = -1;
        int feedback = -1;
        String saved = null;
        boolean projected = false;
        try {
            if (importedOrder != null) {
                if (target >= 0) saved = legacyWritePins(batch.data, importedOrder,
                        importedOrder.length, target);
                feedback = saved == null ? DOCK_FULL : library ? UNPINNED : REVEAL_DOCK;
            } else if (indexedPins >= 0) {
                dockOrder[4] = -1;
                saved = legacyToggle(batch.data, dockOrder, indexedPins, target, library);
                if (saved != null) {
                    projected = true;
                    indexedPins = dockOrder[4] & 7;
                    feedback = dockOrder[4] & ~7;
                } else if (dockOrder[4] == DOCK_FULL) feedback = DOCK_FULL;
            }
        } catch (UnsatisfiedLinkError stale) {
            // Resolve by component key if the native writer is missing.
        }
        if (feedback < 0) feedback = editKeys(app);
        if (feedback == DOCK_FULL) {
            Toast.makeText(home, "Hold a pin to remove it first", Toast.LENGTH_SHORT).show();
            return;
        }
        if (saved == null) saved = TextUtils.join("\n", pins);
        home.getPreferences(0).edit().putString("pins", saved).commit();
        showPins(projected ? saved : null);
        if (feedback == REVEAL_DOCK) {
            if (motion != null) motion.reveal(tray, metrics[GAP]);
        } else Toast.makeText(home, feedback == UNPINNED ? "Removed from dock" : "Pinned to dock",
                Toast.LENGTH_SHORT).show();
    }

    private void resolvePins(String saved) {
        if (pins != null) pins.clear();
        if (dockApps != null) dockApps.clear();
        indexedPins = -1;
        importedOrder = null;
        if (batch != null) {
            try {
                int[] order = legacyDock(batch.data, saved, dockOrder);
                if (order == dockOrder) indexedPins = order[4];
                else importedOrder = order;
                if (order != null) return;
            } catch (UnsatisfiedLinkError stale) {}
        }
        if (pins == null) pins = new ArrayList<String>(4);
        if (dockApps == null) dockApps = new ArrayList<App>(4);
        desktop = new ArrayList<App>(all.size());
        if (saved == null) {
            // Seed the dock from installed launchable components only.
            String[] roles = { "dialer", "messaging", "browser", "camera" };
            for (String role : roles) {
                for (App app : all) {
                    String pkg = app.component.getPackageName();
                    if ((pkg.endsWith("." + role) || ("messaging".equals(role) && pkg.endsWith(".mms"))
                            || ("browser".equals(role) && pkg.endsWith(".chrome"))
                            || ("camera".equals(role) && pkg.endsWith(".camera2"))) && !pins.contains(app.key())) {
                        pins.add(app.key());
                        break;
                    }
                }
            }
            saved = TextUtils.join("\n", pins);
            pins.clear();
        }
        for (String key : saved.split("\n")) {
            if (key.length() == 0) continue;
            for (final App app : all) if (app.key().equals(key)) {
                pins.add(key);
                dockApps.add(app);
                break;
            }
        }
        for (App app : all) if (!pins.contains(app.key())) desktop.add(app);
    }

    private void showPins() { showPins(null); }

    private void showPins(String projected) {
        tray.removeAllViews();
        String saved = home.getPreferences(0).getString("pins", null);
        // Keep the preference readback authoritative, including listeners
        // that changed the saved value synchronously during commit.
        if (projected == null || !projected.equals(saved)) resolvePins(saved);
        if (indexedPins >= 0 || importedOrder != null)
            desktop = batch.result(4) == all.size() ? all : new Rows<App>(all, batch, false);
        int count = pinCount();
        for (int i = 0; i < count; ++i) {
            int id = pinIndex(i);
            Cell cell = new Cell(true, id);
            cell.bind(id < 0 ? dockApps.get(i) : all.get(id));
            cell.setBackgroundResource(android.R.drawable.list_selector_background);
            // The platform selector replaces padding on some releases.
            cell.setPadding(0, metrics[DOCK_TOP], 0, 0);
            cell.setOnClickListener(cell);
            cell.setOnLongClickListener(cell);
            tray.addView(cell, new LinearLayout.LayoutParams(0, -1, 1));
        }
        showPage(first, library);
        if (count == 0) {
            TextView hint = new TextView(home);
            hint.setText("Quick launch\nHold an app to pin it here");
            hint.setTextColor(0xffe4ffff);
            hint.setGravity(Gravity.CENTER);
            tray.addView(hint);
        }
    }

    // Low five bits select changed controls. Higher bits count cached IDs.
    private int cachedId(int index) {
        return index >= 0 && index < (changes >> 5) ? display[ROW_START + index] : -1;
    }

    private App item(int index) {
        int id = cachedId(index);
        return id >= 0 ? all.get(id) : matches.get(first + index);
    }

    private final BaseAdapter adapter = new BaseAdapter() {
        public int getCount() { return display[COUNT]; }
        public App getItem(int i) { return item(i); }
        public long getItemId(int i) { return i; }
        public View getView(int index, View old, ViewGroup parent) {
            Cell cell = old == null ? new Cell(false, -1) : (Cell)old;
            cell.bind(getItem(index));
            return cell;
        }
    };

    private final class Cell extends TextView implements View.OnClickListener, View.OnLongClickListener {
        private Runnable job;
        private App bound;
        private int appliedGeometry;
        private boolean appliedLibrary;
        final boolean dock;
        final int dockId;
        // Only pins install these listeners. Retain the scan-time ID even
        // if a detached selector fires after a refresh.
        public void onClick(View v) { launch(bound, v); }
        public boolean onLongClick(View v) { toggle(bound, dockId); return true; }

        Cell(boolean dock, int dockId) {
            super(Workspace.this.home);
            this.dock = dock;
            this.dockId = dockId;
            setGravity(Gravity.TOP | Gravity.CENTER_HORIZONTAL);
            setSingleLine(true);
            setEllipsize(TextUtils.TruncateAt.END);
            // Dock labels remain available to accessibility services.
            // Grid ink, shadow and padding are installed by the first bind.
            setTextSize(dock ? 1 : 12);
            setCompoundDrawablePadding(dock ? 0 : metrics[GAP]);
            if (dock) setTextColor(Color.TRANSPARENT);
        }
        void image(Bitmap bitmap) {
            Drawable icon = bitmap == null ? new ColorDrawable(0x304ecfcc) : new BitmapDrawable(bitmap);
            icon.setBounds(0, 0, iconSide, iconSide);
            setCompoundDrawables(null, icon, null, null);
            // Early GridView sometimes leaves the last updated cell stale.
            if (bitmap != null && earlyCanvas) (dock ? tray : grid).invalidate();
        }
        void bind(final App app) {
            // Style/size changes install geometry. Switching modes also
            // changes label visibility, cell height and padding. Otherwise
            // a recycled cell already has the exact TextView properties.
            if (!dock && (bound == null || appliedGeometry != geometryVersion
                    || appliedLibrary != library)) {
                appliedGeometry = geometryVersion;
                appliedLibrary = library;
                setHeight(display[HEIGHT]);
                setTextColor(display[INK]);
                setShadowLayer(display[SHADOW], 0, 1, display[SHADE]);
                setPadding(metrics[CELL_INSET], display[TOP], metrics[CELL_INSET], 0);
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

    // The single icon worker can share drawing state across cache misses.
    // Never retain the canvas or its target bitmap here.
    private Paint tilePaint;
    private RectF tileBounds;

    // The compatibility APK has no theme pack. Composite its system icons
    // into a single rounded bitmap on the worker, once per cache miss.
    protected Bitmap tile(ComponentName app, String style, int size)
            throws PackageManager.NameNotFoundException {
        Drawable icon = pm.getActivityIcon(app);
        Bitmap tile = Bitmap.createBitmap(size, size, Bitmap.Config.ARGB_8888);
        Canvas canvas = new Canvas(tile);
        float radius = size == edge ? tileRadius : size * .23f;
        if (tilePaint == null) {
            tileBounds = new RectF();
            tilePaint = new Paint(Paint.ANTI_ALIAS_FLAG);
            tilePaint.setColor(0xfff4f8ff);
        }
        tileBounds.set(0, 0, size, size);
        canvas.drawRoundRect(tileBounds, radius, radius, tilePaint);
        int gap = size == edge ? tileGap : size / 10;
        int end = size == edge ? metrics[TILE_END] : size - gap;
        icon.setBounds(gap, gap, end, end);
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

    public final void reset() { navigate(HOME); }
    public final boolean back() { return navigate(BACK); }

    public final void trim() {
        icons.clear();
        if (!library) {
            indexedSearch = null;
            filtered = null;
            lastQuery = null;
        }
    }
    public final void destroy() {
        ++generation;
        home.unregisterReceiver(packages);
        worker.getLooper().quit();
        ui.removeCallbacksAndMessages(null);
    }
}
