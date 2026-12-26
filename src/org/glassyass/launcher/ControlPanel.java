// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.animation.ValueAnimator;
import android.app.Dialog;
import android.content.res.*;
import android.graphics.*;
import android.graphics.drawable.*;
import android.media.AudioManager;
import android.media.session.PlaybackState;
import android.os.*;
import android.provider.Settings;
import android.telephony.TelephonyManager;
import android.util.LongSparseArray;
import android.util.TypedValue;
import android.view.*;
import android.view.animation.*;
import android.widget.*;
import java.util.ArrayList;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.IntBuffer;

final class ControlPanel {
    private static final int MUSIC = AudioManager.STREAM_MUSIC;
    private static final int STATUS=0, EDIT=1, NETWORK=2, PLAYER=3, ROTATION=4, SILENT=5,
        TIMEOUT=6, LIGHT=7, AUDIO=8, FIRST=9;
    private static final String[] RADIOS = {"airplane","wifi","data","bluetooth","hotspot","sync"};
    private static final String[] LABELS = {"Airplane Mode","Wi-Fi","Cellular Data","Bluetooth","Personal Hotspot","Sync"};
    private static native int layout(ByteBuffer bounds, int width, int height, boolean tablet);
    private static native int sample(ByteBuffer state, int active, int battery, int timeoutMs,
        int volume, int maximum, boolean playing, long position, long duration);
    private static native int samplePlayback(ByteBuffer state, int active, int battery, int timeoutMs,
        int volume, int maximum, boolean playing, long position, long duration,
        long updated, long now, float speed);
    private static native int timeout(int seconds);
    private static native int level(int start, float dy, int height);
    private static native int meterStep(ByteBuffer state, int action, float y, int progress,
        int height, int slop, boolean pressed, boolean sound, boolean expanded);
    private static native int[] presets();
    private static native int pagerBytes();
    private static native void pagerInit(ByteBuffer state, int width, int height, int slop, float density);
    private static native int pagerStep(ByteBuffer state, int event, float x, float y, int value, boolean reduced);

    private final Home h;
    private final AudioManager audio;
    private final ControlMusic.Player music;
    private final ArrayList<Runnable> musicRefresh = new ArrayList<>();
    private final TileArt art;
    private final ArrayList<Runnable> refresh = new ArrayList<>();
    private final ArrayList<Meter> meters = new ArrayList<>();
    // Byte offsets in control_panel. The first 40 bytes are the control_sample.
    private static final int LOCKED=64, MUTED=128;
    private static final int RECEPTION=40, INITIAL=44, PENDING=48, PROGRESS=52, CLOCK=56,
        ELAPSED=60, REMAINING=64, PLAY=68, CARRIER=72, WIFI_STATE=76, LOCK_STATE=80,
        MUTE_STATE=84, SIGNAL=88, BATTERY_INK=104, BATTERY_LEVEL=108, DELAY=112,
        MINUTES=116, RADIO_COUNT=120, RADIO_UPDATES=124;
    private final ByteBuffer snapshot = ByteBuffer.allocateDirect(176).order(ByteOrder.nativeOrder());
    private interface RadioUpdate { void apply(int state); }
    private static final String[] RADIO_STATES = {"Off", "On", "Settings"};
    private final RadioUpdate[] compact = new RadioUpdate[RADIOS.length];
    private final RadioUpdate[] details = new RadioUpdate[RADIOS.length];
    private Runnable timeline;
    private Dialog dialog;
    private FrameLayout root;
    private Pager pager;
    private View expanded;
    private int width, height, gap, small, battery;
    private boolean landscape, playing;
    // Word offsets into control_parts, returned along with the slot rectangles.
    private static final int TIME_VALUE=0, TIME_LABEL=4, TRACK=8, KEYS=12, SETTINGS=16,
        WIDE=20, GAP=21, BUTTON_PAD=22, APP_PAD=23, METER_W=24, METER_H=25,
        LIST_WIDTH=26, ROW_GAP=27, RADIO_SIDE=28, ROW_PAD=29, LINE_PAD=30,
        COVER=31, CARD_PAD=32, CARD_WIDTH=33, KEY_SMALL=34, KEY_LARGE=35,
        DETAIL_COLOR=36, RADIO=42, RADIO_WORDS=7, PART_WORDS=84;
    // control_details follows the original layout prefix without moving any field.
    private static final int STATUS_PAD=84, BARS_W=85, BARS_H=86, THIRD=87, WIFI=88,
        LOCK=89, WIFI_W=90, ICON_H=91, LOCK_W=92, PCT_PAD=93, CELL=94, ARTIST_H=95,
        KEYS_H=96, VOLUME_H=97, ART_SIZE=98, LABEL_TEXT=99, TIME_TEXT=100, STATUS_TEXT=101,
        CONNECTION_TEXT=102, ARTIST_TEXT=103, TRACK_TEXT=104, CLOCK_TEXT=105,
        SETTINGS_TEXT=106, BARS=107, NORMAL=119, EXPANDED=224, DETAIL_WORDS=245;
    private IntBuffer bounds, parts;
    private float px(int index) { return Float.intBitsToFloat(parts.get(index)); }
    private SeekBar musicVolume;
    private final Runnable tick = new Runnable() {
        @Override public void run() {
            if (!dialog.isShowing() || !root.isShown() || root.getWindowVisibility()!=View.VISIBLE) return;
            update();
            root.postDelayed(this, 1000);
        }
    };

    ControlPanel(Home home) {
        h = home;
        audio = h.getSystemService(AudioManager.class);
        music = new ControlMusic.Player(h);
        boolean dark = h.night;
        art = ControlBackground.blurred(h) && h.glass.controls() ? new TileArt(h.density, dark, h.glass.launcher()) : null;
    }

    // The guide owns input. Reuse the real layout without opening a
    // second dialog, starting the media listener, or scheduling the clock.
    View preview() {
        h.controlBackground.prepare(h);
        root = new FrameLayout(h) {
            @Override protected void dispatchDraw(Canvas c) {
                ControlBackground.paint(h, c, getWidth(), getHeight());
                super.dispatchDraw(c);
            }
            @Override protected void onMeasure(int ws, int hs) {
                int w = MeasureSpec.getSize(ws), ht = MeasureSpec.getSize(hs);
                if (w > 0 && ht > 0 && (w != width || ht != height)) populate(w, ht);
                super.onMeasure(ws, hs);
            }
            @Override public boolean dispatchTouchEvent(MotionEvent e) { return false; }
        };
        root.setDescendantFocusability(ViewGroup.FOCUS_BLOCK_DESCENDANTS);
        root.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
        root.setLayoutDirection(View.LAYOUT_DIRECTION_LTR);
        h.controlBackground.attach(root);
        return root;
    }

    void show() {
        h.close();
        dialog = new Dialog(h.owner(), android.R.style.Theme_Material_NoActionBar) {
            @Override public void onBackPressed() {
                if (expanded != null) collapse();
                else if (landscape && pager != null && pager.selected() != 0) pager.go(0);
                else cancel();
            }
        };
        h.popup = dialog;
        Window w = dialog.getWindow();
        w.setWindowAnimations(0);
        w.setBackgroundDrawable(new ColorDrawable(0xff172039));
        w.setNavigationBarColor(Color.TRANSPARENT);
        w.addFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN);
        if (Build.VERSION.SDK_INT >= 30) w.setDecorFitsSystemWindows(false);
        root = new FrameLayout(h) {
            @Override public void onWindowFocusChanged(boolean focus) {
                super.onWindowFocusChanged(focus);
                musicVisible(focus && isShown() && getWindowVisibility() == VISIBLE);
            }
            @Override public void onVisibilityAggregated(boolean visible) {
                super.onVisibilityAggregated(visible);
                removeCallbacks(tick);
                if (visible) postDelayed(tick,1000);
                musicVisible(visible && hasWindowFocus());
            }
            @Override protected void onDetachedFromWindow() {
                removeCallbacks(tick);
                musicVisible(false);
                super.onDetachedFromWindow();
            }
            @Override protected void dispatchDraw(Canvas c) {
                ControlBackground.paint(h, c, getWidth(), getHeight());
                super.dispatchDraw(c);
            }
            @Override protected void onMeasure(int ws, int hs) {
                int w = MeasureSpec.getSize(ws) - getPaddingLeft() - getPaddingRight();
                int h = MeasureSpec.getSize(hs) - getPaddingTop() - getPaddingBottom();
                if (w > 0 && h > 0 && (w != width || h != height)) populate(w,h);
                super.onMeasure(ws,hs);
            }
        };
        h.controlBackground.attach(root);
        root.setLayoutDirection(View.LAYOUT_DIRECTION_LTR);
        if (Build.VERSION.SDK_INT >= 28) root.setAccessibilityPaneTitle("Control Center");
        if (Build.VERSION.SDK_INT >= 30) root.setOnApplyWindowInsetsListener((v, in) -> {
            Insets safe = in.getInsets(WindowInsets.Type.navigationBars() | WindowInsets.Type.displayCutout());
            v.setPadding(safe.left, safe.top, safe.right, safe.bottom);
            return in;
        });
        dialog.setContentView(root);
        dialog.setOnCancelListener(d -> h.controlBack());
        dialog.setOnDismissListener(d -> {
            root.removeCallbacks(tick);
            if (pager != null) pager.stop();
            if (h.popup == dialog) h.popup = null;
        });
        dialog.show();
        w.setLayout(-1,-1);
    }

    private void populate(int w, int ht) {
        width = w;
        height = ht;
        if (pager != null) pager.stop();
        root.removeAllViews();
        meters.clear();
        refresh.clear();
        musicRefresh.clear();
        expanded = null;
        musicVolume = null;
        timeline = null;
        snapshot.putInt(PENDING,0);
        Configuration cfg = h.getResources().getConfiguration();
        String[] items = ControlEditor.items(h);
        int slotWords = 1 + (FIRST + items.length)*4;
        ByteBuffer slots = ByteBuffer.allocateDirect((slotWords + PART_WORDS + DETAIL_WORDS)*4).order(ByteOrder.nativeOrder());
        layout(slots, w, ht, cfg.smallestScreenWidthDp >= 600);
        bounds = slots.asIntBuffer();
        slots.position(slotWords*4);
        parts = slots.asIntBuffer();
        landscape = parts.get(WIDE) != 0;
        small = bounds.get(3+4*ROTATION);
        gap = parts.get(GAP);
        pager = new Pager();
        root.addView(pager,-1,-1);
        FrameLayout grid = new FrameLayout(h);
        grid.setClipChildren(false);
        grid.setOnClickListener(v -> dialog.cancel());
        if (landscape) {
            HorizontalScrollView scroll = new HorizontalScrollView(h);
            scroll.setHorizontalScrollBarEnabled(false);
            scroll.addView(grid,bounds.get(0),-1);
            pager.pages[0].addView(scroll,-1,-1);
        } else pager.pages[0].addView(grid,-1,-1);
        if (dialog != null) slot(root, status(), STATUS);
        View add = icon("plus",parts.get(KEY_SMALL));
        bind(add,"Edit controls",glass(100), h::editControls);
        slot(pager.pages[0],add,EDIT);
        slot(grid,network(),NETWORK);
        slot(grid,player(),PLAYER);
        slot(grid,button("rotation","Portrait Orientation Lock"),ROTATION);
        slot(grid,button("silent","Silent Mode"),SILENT);
        slot(grid,timeoutTile(),TIMEOUT);
        slot(grid,new Meter(false),LIGHT);
        slot(grid,new Meter(true),AUDIO);
        for (int i=0; i<items.length; ++i) slot(grid,shortcut(items[i]),FIRST+i);
        // The guide never accepts input. For a real dialog attach the pages
        // before the first drag so no views are inflated during a swipe.
        if (dialog != null) {
            musicPage(pager.pages[1]);
            connections(pager.pages[2]);
        }
        if (!landscape) root.addView(pager.rail, new FrameLayout.LayoutParams(-2,-2,Gravity.END|Gravity.CENTER_VERTICAL));
        pager.display(true);
        update(true);
    }

    private void update() { update(false); }
    private void update(boolean initial) {
        int flags = 0;
        for (int i=0;i<RADIOS.length;i++) if (ControlActions.active(h,RADIOS[i])) flags |= 1<<i;
        if (ControlActions.active(h,"rotation")) flags |= LOCKED;
        if (ControlActions.active(h,"silent")) flags |= MUTED;
        music.checkAccess();
        BatteryManager manager = h.getSystemService(BatteryManager.class);
        battery = manager == null ? -1 : manager.getIntProperty(BatteryManager.BATTERY_PROPERTY_CAPACITY);
        int delay = Settings.System.getInt(h.getContentResolver(),Settings.System.SCREEN_OFF_TIMEOUT,30000);
        int volume = audio == null ? 0 : audio.getStreamVolume(MUSIC);
        int maximum = audio == null ? 1 : audio.getStreamMaxVolume(MUSIC);
        updateMusic(flags,delay,volume,maximum,initial);
        int radios = snapshot.getInt(RADIO_COUNT);
        for (int i=0, at=RADIO_UPDATES; i<radios; ++i, at+=8) {
            int id = snapshot.getInt(at), state = snapshot.getInt(at+4);
            compact[id].apply(state);
            if (details[id]!=null) details[id].apply(state);
        }
        for (int i=0;i<refresh.size();i++) refresh.get(i).run();
        int level = snapshot.getInt(12);
        int light = -1;
        for (int i=0;i<meters.size();i++) {
            Meter meter = meters.get(i);
            if (meter.isPressed()) continue;
            if (!meter.sound && light < 0) light = ControlActions.level(h);
            meter.read(meter.sound ? level : light);
        }
        if (musicVolume != null && !musicVolume.isPressed() && musicVolume.getProgress()!=level)
            musicVolume.setProgress(level);
    }
    private void musicVisible(boolean visible) {
        if (visible) music.start();
        else music.stop();
        if (pager != null && root.isAttachedToWindow()) updateMusic(-1,0,0,0,false);
    }
    private void updateMusic(int flags,int delay,int volume,int maximum,boolean initial) {
        PlaybackState state = music.state();
        playing = state != null ? music.playing() : audio != null && audio.isMusicActive();
        long position = state == null ? -1 : state.getPosition();
        long updated = position >= 0 && state.getState() == PlaybackState.STATE_PLAYING
            ? state.getLastPositionUpdateTime() : 0;
        snapshot.putInt(INITIAL,initial ? 1 : 0);
        samplePlayback(snapshot,flags,battery,delay,volume,maximum,playing,position,music.duration,
            updated,updated > 0 ? SystemClock.elapsedRealtime() : 0,updated > 0 ? state.getPlaybackSpeed() : 0);
        for (int i=0;i<musicRefresh.size();i++) musicRefresh.get(i).run();
        if (timeline != null && snapshot.getInt(PENDING)!=0 && pager.pages[1].getVisibility()==View.VISIBLE)
            timeline.run();
    }
    private void run(String id) {
        run(id, null);
    }
    private void run(String id, View source) {
        // The action handles dismissal after haptics and app visibility checks.
        ControlActions.run(h,id,source);
        if (dialog.isShowing()) update();
    }
    private void volume(int percent) {
        if (audio == null || audio.isVolumeFixed()) { run("sound"); return; }
        try { audio.setStreamVolume(MUSIC,audio.getStreamMaxVolume(MUSIC)*percent/100,0); }
        catch (SecurityException e) { run("sound"); }
    }
    private void key(int code) {
        if (music.key(code) || audio == null) return;
        try {
            audio.dispatchMediaKeyEvent(new KeyEvent(KeyEvent.ACTION_DOWN,code));
            audio.dispatchMediaKeyEvent(new KeyEvent(KeyEvent.ACTION_UP,code));
        } catch (SecurityException denied) { run("sound"); }
    }
    private void slot(FrameLayout parent, View v, int slot) {
        int i = 1 + slot*4;
        put(parent,v,bounds.get(i),bounds.get(i+1),bounds.get(i+2),bounds.get(i+3));
        if (!h.reduced) {
            v.setScaleX(.8f); v.setScaleY(.8f); v.setAlpha(0);
            v.animate().scaleX(1).scaleY(1).alpha(1).setDuration(250).start();
        }
    }
    private void part(FrameLayout parent, View v, int i) {
        put(parent,v,parts.get(i),parts.get(i+1),parts.get(i+2),parts.get(i+3));
    }
    private static void put(FrameLayout parent, View child, int x, int y, int w, int h) {
        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(w,h);
        lp.leftMargin = x; lp.topMargin = y;
        parent.addView(child,lp);
    }
    private void bind(View v, String label, Drawable bg, Runnable click) {
        v.setContentDescription(label);
        v.setBackground(new RippleDrawable(ColorStateList.valueOf(0x40ffffff),bg,h.rounded(Color.WHITE,100)));
        v.setOnClickListener(b -> click.run());
        v.setFocusable(true);
    }
    private ImageView icon(String id, int size) {
        ImageView v = new ImageView(h);
        ControlGlyphs glyph = new ControlGlyphs(h,id,size);
        glyph.setBounds(0,0,size,size);
        v.setImageDrawable(glyph);
        v.setScaleType(ImageView.ScaleType.CENTER_INSIDE);
        return v;
    }
    private static ControlGlyphs glyph(ImageView v) { return (ControlGlyphs)v.getDrawable(); }
    private TextView text(String msg, int size) {
        TextView v = h.title(msg,14);
        v.setIncludeFontPadding(false);
        v.setSingleLine();
        v.setTextColor(Color.WHITE);
        v.setTypeface(h.art.font);
        v.setTextSize(TypedValue.COMPLEX_UNIT_PX,px(size));
        v.setGravity(Gravity.CENTER);
        return v;
    }
    private static void pad(View v,int n) { v.setPadding(n,n,n,n); }
    private ImageView button(String id, String name) {
        ImageView v = icon(id,small);
        pad(v,parts.get(BUTTON_PAD));
        bind(v,name,glass(100),() -> run(id,v));
        int field = id.equals("rotation") ? LOCK_STATE : id.equals("silent") ? MUTE_STATE : -1;
        refresh.add(() -> {
            boolean active;
            if (field >= 0) {
                int visibility = snapshot.getInt(field);
                if (visibility < 0) return;
                active = visibility == View.VISIBLE;
            } else active = ControlActions.active(h,id);
            if (id.equals("battery")) {
                int level = snapshot.getInt(BATTERY_LEVEL);
                if (level >= 0) glyph(v).setLevel(level);
            }
            if (v.isSelected() == active) return;
            v.setSelected(active);
            glyph(v).ink(!active ? Color.WHITE : id.equals("rotation") ? 0xffec6b69 :
                id.equals("silent") ? 0xff685cdc : 0xff1878fe);
            bind(v,name,active ? h.rounded(0xc3ffffff,100) : glass(100),() -> run(id,v));
        });
        return v;
    }
    private View shortcut(String id) {
        if (id.startsWith("app:")) {
            String key = id.substring(4);
            for (Home.Item app : h.apps) if (app.key.equals(key) && h.visible(app)) {
                FrameLayout cell = new FrameLayout(h);
                Home.Tile tile = h.new Tile();
                tile.item = app;
                pad(cell,parts.get(APP_PAD));
                cell.addView(tile,-1,-1);
                bind(cell,app.name,glass(100),() -> run(id,tile));
                return cell;
            }
        }
        return button(id,ControlEditor.label(h,id));
    }

    private View timeoutTile() {
        FrameLayout tile = new FrameLayout(h);
        TextView value = text("",TIME_TEXT);
        value.setBackground(h.rounded(0x33efefef,100));
        part(tile,value,TIME_VALUE);
        TextView label=text("Screen Timeout",LABEL_TEXT);
        label.setSingleLine(false); label.setMaxLines(2); label.setGravity(Gravity.CENTER_VERTICAL);
        part(tile,label,TIME_LABEL);
        bind(tile,"Screen Timeout",glass(100),() -> run("timeout"));
        refresh.add(() -> {
            int delay=snapshot.getInt(DELAY);
            if (delay<0) return;
            String s=delay+(snapshot.getInt(MINUTES)!=0 ? "m" : "s");
            if (!s.contentEquals(value.getText())) {
                value.setText(s); tile.setContentDescription("Screen Timeout, "+s);
            }
        });
        return tile;
    }

    private View status() {
        LinearLayout row = new LinearLayout(h);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setPadding(parts.get(STATUS_PAD),0,parts.get(STATUS_PAD),0);
        TelephonyManager tel = h.getSystemService(TelephonyManager.class);
        String carrier = "";
        try {
            if (tel != null) carrier = tel.getNetworkOperatorName();
        } catch (SecurityException | UnsupportedOperationException ignored) {}
        int signal = 0;
        if (tel != null && Build.VERSION.SDK_INT >= 28) {
            try {
                android.telephony.SignalStrength strength = tel.getSignalStrength();
                if (strength != null) signal = strength.getLevel();
            } catch (SecurityException | UnsupportedOperationException ignored) {
                // Do not request phone permissions for the status strip.
            }
        }
        snapshot.putInt(RECEPTION,signal);
        TextView name = text(carrier,STATUS_TEXT);
        View bars = new View(h) {
            final Paint ink = new Paint(Paint.ANTI_ALIAS_FLAG);
            @Override protected void onDraw(Canvas c) {
                for (int i=0;i<4;i++) {
                    ink.setColor(snapshot.getInt(SIGNAL+4*i));
                    int j=BARS+3*i;
                    c.drawRoundRect(px(j),px(j+1),px(j+2),getHeight(),2,2,ink);
                }
            }
        };
        row.addView(bars,parts.get(BARS_W),parts.get(BARS_H));
        name.setMaxWidth(parts.get(THIRD));
        name.setEllipsize(android.text.TextUtils.TruncateAt.END);
        row.addView(name,-2,-2);
        ImageView wifi=icon("wifi",parts.get(WIFI)), lock=icon("rotation",parts.get(LOCK)), mute=icon("silent",parts.get(LOCK));
        row.addView(wifi,parts.get(WIFI_W),parts.get(ICON_H));
        row.addView(new Space(h),new LinearLayout.LayoutParams(0,1,1));
        row.addView(lock,parts.get(LOCK_W),parts.get(ICON_H));
        row.addView(mute,parts.get(LOCK_W),parts.get(ICON_H));
        TextView pct=text("",STATUS_TEXT);
        pct.setPadding(0,0,parts.get(PCT_PAD),0);
        row.addView(pct,-2,-2);
        ImageView cell=icon("saver",parts.get(CELL));
        row.addView(cell,parts.get(CELL),parts.get(CELL));
        refresh.add(() -> {
            int carrierVisibility = snapshot.getInt(CARRIER);
            if (carrierVisibility>=0) {
                bars.invalidate();
                name.setVisibility(carrierVisibility);
            }
            showStatus(wifi,WIFI_STATE);
            showStatus(lock,LOCK_STATE);
            showStatus(mute,MUTE_STATE);
            int ink=snapshot.getInt(BATTERY_INK);
            if (ink!=0) {
                pct.setText(battery+"%");
                glyph(cell).setLevel(battery);
                glyph(cell).ink(ink);
            }
        });
        return row;
    }
    private void showStatus(View view, int field) {
        int visibility=snapshot.getInt(field);
        if (visibility>=0) view.setVisibility(visibility);
    }
    private ImageView radio(int i, int side, int padding, int on, TextView detail) {
        ImageView v=icon(RADIOS[i],side);
        pad(v,padding);
        GradientDrawable bg=h.rounded(0x30ffffff,100);
        v.setBackground(bg);
        RadioUpdate[] copies = detail==null ? compact : details;
        copies[i] = index -> {
            boolean enabled=index==1;
            v.setSelected(enabled);
            bg.setColor(enabled ? h.look.color(Look.RADIO,on) : 0x30ffffff);
            String state = RADIO_STATES[index];
            if(detail!=null) detail.setText(state);
            else v.setContentDescription(LABELS[i]+", "+state);
        };
        return v;
    }
    private View network() {
        FrameLayout box=new FrameLayout(h);
        box.setBackground(glass(28));
        for(int j=0;j<RADIOS.length;j++){
            int r=RADIO+j*RADIO_WORDS;
            int i=parts.get(r), d=parts.get(r+3);
            ImageView v=radio(i,d,parts.get(r+4),parts.get(r+6),null);
            if(parts.get(r+5)!=0) {
                v.setOnClickListener(t -> run(RADIOS[i]));
                v.setOnLongClickListener(t -> { pager.go(2); return true; });
            } else v.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
            put(box,v,parts.get(r+1),parts.get(r+2),d,d);
        }
        box.setContentDescription("Connectivity");
        box.setOnClickListener(v -> pager.go(2));
        box.setOnLongClickListener(v -> { pager.go(2); return true; });
        return box;
    }
    private void connections(FrameLayout page) {
        LinearLayout list=h.column();
        int d=parts.get(RADIO_SIDE), m=parts.get(ROW_PAD);
        for(int i=0;i<6;i++){
            int k=i;
            LinearLayout row=new LinearLayout(h);
            row.setGravity(Gravity.CENTER_VERTICAL);
            pad(row,m);
            LinearLayout lines=h.column();
            TextView state=text("",CONNECTION_TEXT);
            state.setTextColor(0xb3ffffff);
            lines.addView(text(LABELS[i],CONNECTION_TEXT),-2,-2);
            lines.addView(state,-2,-2);
            lines.setPadding(parts.get(LINE_PAD),0,0,0);
            row.addView(radio(i,d,m,parts.get(DETAIL_COLOR+i),state),d,d);
            row.addView(lines,-2,-2);
            row.setBackground(glass(100));
            row.setOnClickListener(v -> run(RADIOS[k]));
            LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,-2);
            if(i>0) lp.topMargin=parts.get(ROW_GAP);
            list.addView(row,lp);
        }
        if (landscape) {
            ScrollView scroll=new ScrollView(h);
            scroll.setVerticalScrollBarEnabled(false);
            scroll.addView(list,-1,-2);
            page.addView(scroll,new FrameLayout.LayoutParams(parts.get(LIST_WIDTH),-1,Gravity.CENTER));
        } else page.addView(list,new FrameLayout.LayoutParams(parts.get(LIST_WIDTH),-2,Gravity.CENTER));
    }
    private LinearLayout keys(boolean large) {
        LinearLayout keys=new LinearLayout(h);
        keys.setGravity(Gravity.CENTER);
        String[] ids={"previous","play","next"};
        int[] codes={KeyEvent.KEYCODE_MEDIA_PREVIOUS,KeyEvent.KEYCODE_MEDIA_PLAY_PAUSE,KeyEvent.KEYCODE_MEDIA_NEXT};
        for(int i=0;i<3;i++){
            int code=codes[i];
            ImageView v=icon(ids[i],parts.get(large?KEY_LARGE:KEY_SMALL));
            bind(v,i==0?"Previous":i==1?"Play":"Next",h.rounded(0,100),() -> key(code));
            if(!large) v.setOnLongClickListener(t -> { pager.go(1); return true; });
            if(i==1) musicRefresh.add(() -> {
                int play=snapshot.getInt(PLAY);
                if (play<0) return;
                glyph(v).symbol(play!=0?"pause":"play"); v.setContentDescription(play!=0?"Pause":"Play");
            });
            keys.addView(v,new LinearLayout.LayoutParams(0,-1,1));
        }
        return keys;
    }
    private String trackName() {
        return music.title != null ? music.title : playing ? "Playing" : "Not Playing";
    }
    private static void showText(TextView view, String value) {
        if (!value.contentEquals(view.getText())) view.setText(value);
    }
    private View player() {
        FrameLayout box=new FrameLayout(h);
        box.setBackground(glass(28));
        TextView label=text("Not Playing",LABEL_TEXT);
        label.setEllipsize(android.text.TextUtils.TruncateAt.END);
        musicRefresh.add(() -> showText(label,trackName()));
        part(box,label,TRACK);
        part(box,keys(false),KEYS);
        box.setContentDescription("Now Playing");
        box.setOnClickListener(v -> pager.go(1));
        box.setOnLongClickListener(v -> { pager.go(1); return true; });
        return box;
    }
    private void musicPage(FrameLayout page) {
        int d=parts.get(COVER);
        LinearLayout card=h.column();
        card.setGravity(Gravity.CENTER_HORIZONTAL);
        pad(card,parts.get(CARD_PAD));
        card.setBackground(glass(28));
        ImageView art=icon("music",parts.get(ART_SIZE));
        art.setBackground(h.rounded(0x66000000,28));
        glyph(art).ink(0x80ffffff);
        card.addView(art,d,d);
        String launcher=h.getApplicationInfo().loadLabel(h.getPackageManager()).toString();
        TextView app=text(launcher,ARTIST_TEXT);
        app.setEllipsize(android.text.TextUtils.TruncateAt.END);
        app.setTextColor(0xb3ffffff);
        card.addView(app,-2,parts.get(ARTIST_H));
        TextView track=text("",TRACK_TEXT);
        track.setEllipsize(android.text.TextUtils.TruncateAt.END);
        card.addView(track,-2,parts.get(LOCK_W));
        View progress=new View(h);
        progress.setBackground(h.rounded(0x60ffffff,6));
        ClipDrawable fill=new ClipDrawable(h.rounded(Color.WHITE,6),Gravity.LEFT,ClipDrawable.HORIZONTAL);
        progress.setForeground(fill);
        LinearLayout.LayoutParams line=new LinearLayout.LayoutParams(-1,Math.max(1,h.dp(4)));
        line.topMargin=gap;
        card.addView(progress,line);
        LinearLayout times=new LinearLayout(h);
        TextView elapsed=text("0:00",CLOCK_TEXT), remaining=text("-0:00",CLOCK_TEXT);
        times.addView(elapsed,-2,-2);
        times.addView(new Space(h),new LinearLayout.LayoutParams(0,1,1));
        times.addView(remaining,-2,-2);
        card.addView(times,-1,gap);
        musicRefresh.add(() -> {
            showText(app,music.artist != null ? music.artist : music.title == null ? launcher : "");
            showText(track,trackName());
        });
        timeline=() -> {
            snapshot.putInt(PENDING,0);
            int level=snapshot.getInt(PROGRESS), clock=snapshot.getInt(CLOCK);
            if (level>=0) fill.setLevel(level);
            if (clock>=0) times.setVisibility(clock);
            long seconds=snapshot.getLong(24), left=snapshot.getLong(32);
            if (snapshot.getInt(ELAPSED)!=0)
                showText(elapsed,seconds<0 ? "0:00" : android.text.format.DateUtils.formatElapsedTime(seconds));
            if (snapshot.getInt(REMAINING)!=0)
                showText(remaining,left>=0 ? "-"+android.text.format.DateUtils.formatElapsedTime(left)
                    : left==-1 ? "-0:00" : "");
        };
        card.addView(keys(true),-1,parts.get(KEYS_H));
        LinearLayout volume=new LinearLayout(h);
        volume.setGravity(Gravity.CENTER_VERTICAL);
        ImageView low=icon("volume",parts.get(ICON_H)), high=icon("volume",parts.get(ICON_H));
        glyph(low).setLevel(10); glyph(high).setLevel(100);
        volume.addView(low,parts.get(ICON_H),parts.get(ICON_H));
        musicVolume=new SeekBar(h);
        musicVolume.setMax(100);
        musicVolume.setContentDescription("Media volume");
        musicVolume.setThumbTintList(ColorStateList.valueOf(Color.WHITE));
        musicVolume.setProgressTintList(ColorStateList.valueOf(Color.WHITE));
        musicVolume.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
            public void onStartTrackingTouch(SeekBar bar) {}
            public void onStopTrackingTouch(SeekBar bar) {}
            public void onProgressChanged(SeekBar bar,int n,boolean user){ if(user) volume(n); }
        });
        volume.addView(musicVolume,new LinearLayout.LayoutParams(0,-1,1));
        volume.addView(high,parts.get(ICON_H),parts.get(ICON_H));
        card.addView(volume,-1,parts.get(VOLUME_H));
        TextView device=text("Bluetooth",LABEL_TEXT);
        bind(device,"Bluetooth",h.rounded(0x1affffff,100),() -> run("bluetooth"));
        card.addView(device,parts.get(THIRD),parts.get(VOLUME_H));
        if (landscape) {
            ScrollView scroll=new ScrollView(h);
            scroll.setVerticalScrollBarEnabled(false);
            scroll.addView(card,-1,-2);
            page.addView(scroll,new FrameLayout.LayoutParams(parts.get(CARD_WIDTH),-1,Gravity.CENTER));
        } else page.addView(card,new FrameLayout.LayoutParams(parts.get(CARD_WIDTH),-2,Gravity.CENTER));
    }

    // Load control_presets once, after native initialization. SeekBar progress
    // is bounded to 0..100 even for accessibility and keyboard input.
    private static final class Presets {
        static final int LIGHT_INK=101, AUDIO_INK=102, RAIL=103;
        static final int[] values=presets();
    }
    static void selectPage(LinearLayout rail, View[] pages, int index) {
        int[] values=Presets.values;
        for (int i=0, at=Presets.RAIL+12*index; i<3; ++i, at+=4) {
            if (rail!=null) {
                View dot=rail.getChildAt(i);
                dot.setSelected(values[at+2]!=0);
                dot.setAlpha(Float.intBitsToFloat(values[at]));
                float scale=Float.intBitsToFloat(values[at+1]);
                dot.setScaleX(scale);
                dot.setScaleY(scale);
            }
            if (pages!=null && pages[i]!=null)
                pages[i].setImportantForAccessibility(values[at+3]);
        }
    }

    private final class Meter extends SeekBar {
        final boolean sound;
        final int gauge;
        final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG);
        final ControlGlyphs mark;
        final int slop = ViewConfiguration.get(h).getScaledTouchSlop();
        private static final int HOLD=-1, PRESS=1, RELEASE=2, WAIT=4, CLEAR=8,
            SET=16, APPLY=32, CLICK=64, LONG=128;
        final ByteBuffer drag=ByteBuffer.allocateDirect(16).order(ByteOrder.nativeOrder());
        Meter(boolean sound) {
            super(ControlPanel.this.h);
            this.sound=sound;
            gauge=expanded==null ? NORMAL : EXPANDED;
            mark=new ControlGlyphs(h,sound?"volume":"brightness");
            mark.ink(Presets.values[sound ? Presets.AUDIO_INK : Presets.LIGHT_INK]);
            setMax(100);
            setContentDescription(sound?"Media volume":"Brightness");
            setBackground(glass(100));
            setClipToOutline(true);
            fill.setColor(h.look.color(Look.METER,0xe0ffffff));
            setOnSeekBarChangeListener(new OnSeekBarChangeListener() {
                public void onProgressChanged(SeekBar bar,int n,boolean user) {
                    if(user) apply(n);
                    invalidate();
                }
                public void onStartTrackingTouch(SeekBar bar) {}
                public void onStopTrackingTouch(SeekBar bar) {}
            });
            setOnLongClickListener(v -> {
                if(expanded!=null) return false;
                setPressed(false);
                enlarge(sound);
                return true;
            });
            meters.add(this);
            if (expanded!=null) read(!sound ? ControlActions.level(h) : audio==null ? 0 :
                audio.getStreamVolume(MUSIC)*100/Math.max(1,audio.getStreamMaxVolume(MUSIC)));
        }
        void read(int value) {
            if (getProgress()!=value) setProgress(value);
        }
        void apply(int n) {
            if(sound) volume(n);
            else ControlActions.brightness(h,Presets.values[n]);
        }
        @Override protected synchronized void onDraw(Canvas c) {
            int n=getProgress(), w=getWidth(), ht=getHeight();
            c.drawRect(0,parts.get(gauge+4+n),w,ht,fill);
            mark.setBounds(parts.get(gauge),parts.get(gauge+1),parts.get(gauge+2),parts.get(gauge+3));
            mark.setLevel(n);
            mark.draw(c);
        }
        final Runnable hold=() -> step(HOLD,0);
        private void step(int action, float y) {
            int effects=meterStep(drag,action,y,getProgress(),getHeight(),slop,isPressed(),sound,expanded!=null);
            if((effects & PRESS)!=0) {
                getParent().requestDisallowInterceptTouchEvent(true);
                setPressed(true);
            }
            if((effects & WAIT)!=0) postDelayed(hold,ViewConfiguration.getLongPressTimeout());
            if((effects & CLEAR)!=0) removeCallbacks(hold);
            if((effects & SET)!=0) setProgress(drag.getInt(0));
            if((effects & APPLY)!=0) apply(drag.getInt(0));
            if((effects & CLICK)!=0) performClick();
            if((effects & LONG)!=0) performLongClick();
            if((effects & RELEASE)!=0) setPressed(false);
        }
        @Override public boolean onTouchEvent(MotionEvent e) {
            step(e.getActionMasked(),e.getRawY());
            return true;
        }
        @Override protected void onDetachedFromWindow() {
            removeCallbacks(hold);
            super.onDetachedFromWindow();
        }
    }
    private void enlarge(boolean sound) {
        FrameLayout shade=new FrameLayout(h);
        expanded=shade;
        shade.setBackgroundColor(0x77000000);
        shade.setOnClickListener(v -> collapse());
        shade.addView(new Meter(sound),new FrameLayout.LayoutParams(parts.get(METER_W),parts.get(METER_H),Gravity.CENTER));
        TextView title=text(sound?"Sound":"Brightness",SETTINGS_TEXT);
        bind(title,sound?"Sound settings":"Display settings",glass(100),() -> run(sound?"sound":"brightness"));
        part(shade,title,SETTINGS);
        pager.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
        root.addView(shade,-1,-1);
    }
    private void collapse() {
        meters.remove(meters.size()-1);
        root.removeView(expanded);
        expanded=null;
        pager.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_AUTO);
        update();
    }

    private final class Pager extends FrameLayout {
        final FrameLayout[] pages=new FrameLayout[3];
        final LinearLayout rail=landscape ? null : h.column();
        // Events, effects and native-order frame offsets match control_layout.h.
        private static final int DOWN=0, PROBE=1, ABANDON=2, MOVE=3, UP=4, CANCEL=5, GO=6, FRAME=7;
        private static final int CAPTURE=1, DISPLAY=2, SELECT=4, ANIMATE=8, SPRING=16, DISMISS=32;
        private static final int VISIBLE_MASK=12, SELECTED=16, DURATION=20, TRACKING=24;
        final int max=ViewConfiguration.get(h).getScaledMaximumFlingVelocity();
        private VelocityTracker velocity;
        private static final int MOVED=80, TOGGLED=84;
        private final ByteBuffer state=dialog==null ? null :
            ByteBuffer.allocateDirect(pagerBytes()).order(ByteOrder.nativeOrder());
        ValueAnimator animation;
        Pager() {
            super(ControlPanel.this.h);
            if(state!=null) pagerInit(state,width,height,ViewConfiguration.get(h).getScaledPagingTouchSlop(),h.density);
            String[] icons={"favorites","page_music","page_network"};
            String[] names={"Favorites","Now Playing","Connectivity"};
            setClipChildren(false);
            for(int i=0;i<3;i++){
                final int index=i;
                if(i==0 || dialog!=null) {
                    FrameLayout page=pages[i]=new FrameLayout(h);
                    if(dialog!=null) page.setOnClickListener(v -> dialog.cancel());
                    addView(page,-1,-1);
                }
                if(rail==null) continue;
                ImageView tag=icon(icons[i],h.dp(13));
                tag.setContentDescription(names[i]);
                tag.setOnClickListener(v -> go(index));
                rail.addView(tag,h.dp(13)+parts.get(ICON_H),h.dp(13)+2*gap);
            }
            selectPage(rail,pages,state==null ? 0 : selected());
        }
        int selected() { return state.getInt(SELECTED); }
        void display(boolean initial) {
            if(state==null) return;
            int mask=state.getInt(VISIBLE_MASK);
            int moved=initial ? mask : state.getInt(MOVED);
            int toggled=initial ? 7 : state.getInt(TOGGLED);
            for(int i=0;i<pages.length;i++){
                int bit=1<<i;
                if((moved & bit)!=0) pages[i].setTranslationY(state.getFloat(i*4));
                if((toggled & bit)!=0) pages[i].setVisibility((mask & bit)!=0 ? VISIBLE : INVISIBLE);
            }
            if((toggled & mask & 2)!=0 && snapshot.getInt(PENDING)!=0) timeline.run();
        }
        void stop() {
            if(animation!=null) animation.cancel();
            if(velocity!=null) {
                velocity.recycle();
                velocity=null;
            }
        }
        void go(int n) { step(GO,0,0,n); }
        private boolean step(int event, float x, float y, int value) {
            int effects=pagerStep(state,event,x,y,value,h.reduced);
            if((effects & DISMISS)!=0) {
                dialog.cancel();
                return false;
            }
            if((effects & (CAPTURE|SELECT))!=0 && animation!=null) animation.cancel();
            if((effects & SELECT)!=0) selectPage(rail,pages,selected());
            if((effects & DISPLAY)!=0) display(false);
            if((effects & ANIMATE)!=0) {
                animation=ValueAnimator.ofFloat(0,1);
                animation.setDuration(state.getInt(DURATION));
                animation.setInterpolator((effects & SPRING)!=0
                    ? new PathInterpolator(.16f,.545f,.455f,1) : new LinearInterpolator());
                animation.addUpdateListener(a -> step(FRAME,a.getAnimatedFraction(),0,0));
                animation.start();
            }
            return (effects & CAPTURE)!=0;
        }
        @Override public boolean onInterceptTouchEvent(MotionEvent e) {
            if(state==null) return false;
            int action=e.getActionMasked();
            if(action==MotionEvent.ACTION_DOWN) {
                if(velocity==null) velocity=VelocityTracker.obtain();
                else velocity.clear();
                velocity.addMovement(e);
                step(DOWN,e.getX(),e.getY(),0);
            } else if(action==MotionEvent.ACTION_POINTER_DOWN) {
                step(ABANDON,0,0,0);
            } else if(action==MotionEvent.ACTION_MOVE && state.getInt(TRACKING)!=0) {
                velocity.addMovement(e);
                return step(PROBE,e.getX(),e.getY(),0);
            }
            return false;
        }
        @Override public boolean onTouchEvent(MotionEvent e) {
            if(velocity==null || state.getInt(TRACKING)==0) return true;
            velocity.addMovement(e);
            int action=e.getActionMasked();
            if(action==MotionEvent.ACTION_MOVE) {
                step(MOVE,e.getX(),e.getY(),0);
            } else if(action==MotionEvent.ACTION_UP) {
                velocity.computeCurrentVelocity(1000,max);
                step(UP,e.getX(),e.getY(),(int)velocity.getYVelocity());
            } else if(action==MotionEvent.ACTION_CANCEL || action==MotionEvent.ACTION_POINTER_DOWN) {
                step(CANCEL,0,0,0);
            }
            return true;
        }
    }

    // Per-dialog cache of transparent tile artwork only. A software canvas keeps the
    // blurred DST_OUT mask isolated from wallpaper, labels and control contents.
    private static final class TileArt {
        private static final int[] COLORS = {0x0affffff, 0xffffffff, 0x00ffffff, 0xffffffff, 0x00ffffff};
        private static final float[] STOPS = {.08f, .42f, .58f, .92f, 1f};
        private final LongSparseArray<Bitmap> shapes = new LongSparseArray<>();
        private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Paint rim = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Paint cut = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Matrix rotation = new Matrix();
        private final Path mask = new Path();
        private final Canvas canvas = new Canvas();
        private final int tint;
        private final String cacheKey;

        private final boolean launcher;
        TileArt(float density, boolean dark, boolean launcher) {
            this.launcher = launcher;
            tint = dark ? 0x66555555 : 0x33efefef;
            cacheKey = "tile:" + density + ":" + tint + ":" + launcher + ":";
            rim.setStyle(Paint.Style.STROKE);
            rim.setStrokeWidth(density);
            rim.setAlpha(128);
            cut.setColor(0x80000000);
            cut.setMaskFilter(new BlurMaskFilter(6 * density, BlurMaskFilter.Blur.NORMAL));
            cut.setXfermode(new PorterDuffXfermode(PorterDuff.Mode.DST_OUT));
        }

        private Bitmap shape(int width, int height, int radius) {
            long key = ((long)radius << 48) | ((long)width << 24) | height;
            Bitmap result = shapes.get(key);
            if (result != null)
                return result;
            String shared = cacheKey + key;
            result = LauncherRim.findTile(shared);
            if (result != null) {
                shapes.put(key, result);
                return result;
            }
            result = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
            if (launcher && Home.rim(result, radius, rim.getStrokeWidth(), tint, true)) {
                shapes.put(key, result);
                LauncherRim.keepTile(shared, result);
                return result;
            }
            canvas.setBitmap(result);
            fill.setColor(0x80868686);
            canvas.drawRoundRect(0, 0, width, height, radius, radius, fill);
            fill.setColor(tint);
            canvas.drawRoundRect(0, 0, width, height, radius, radius, fill);

            float cx = width * .5f, cy = height * .5f, inset = rim.getStrokeWidth() * .5f;
            SweepGradient sweep = new SweepGradient(cx, cy, COLORS, STOPS);
            rotation.setRotate(90, cx, cy);
            sweep.setLocalMatrix(rotation);
            rim.setShader(sweep);
            canvas.drawRoundRect(inset, inset, width - inset, height - inset, radius, radius, rim);

            mask.rewind();
            mask.addRoundRect(0, 0, width, height, radius, radius, Path.Direction.CW);
            canvas.drawPath(mask, cut);
            canvas.setBitmap(null);
            shapes.put(key, result);
            if (!launcher) LauncherRim.keepTile(shared, result);
            return result;
        }

        Drawable tile(int radius) {
            return new Drawable() {
                private final Paint paint = new Paint(Paint.FILTER_BITMAP_FLAG);
                private Bitmap bitmap;

                @Override
                protected void onBoundsChange(Rect bounds) {
                    bitmap = bounds.isEmpty() ? null : shape(bounds.width(), bounds.height(), radius);
                }
                @Override
                public void draw(Canvas c) {
                    if (bitmap != null)
                        c.drawBitmap(bitmap, null, getBounds(), paint);
                }
                @Override
                public void getOutline(Outline outline) {
                    outline.setRoundRect(getBounds(), radius);
                }
                @Override
                public void setAlpha(int alpha) {
                    paint.setAlpha(alpha);
                    invalidateSelf();
                }
                @Override
                public int getAlpha() {
                    return paint.getAlpha();
                }
                @Override
                public void setColorFilter(ColorFilter filter) {
                    paint.setColorFilter(filter);
                    invalidateSelf();
                }
                @Override
                public int getOpacity() {
                    return PixelFormat.TRANSLUCENT;
                }
            };
        }
    }

    private Drawable glass(int radius) {
        Coating coat=Coating.forArea(h,Look.CONTROL);
        if (coat==null) return originalGlass(radius);
        return coat.over(coat.replaces()?null:originalGlass(radius),h.dp(radius));
    }
    private Drawable originalGlass(int radius) {
        if (art != null)
            return art.tile(h.dp(radius));
        GradientDrawable plain = h.rounded(0xec22232b, radius);
        plain.setStroke(Math.max(1, h.dp(.7f)), 0x48ffffff);
        return plain;
    }

}
