// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.animation.ValueAnimator;
import android.app.Dialog;
import android.content.res.*;
import android.graphics.*;
import android.graphics.drawable.*;
import android.media.AudioManager;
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
    private static native int timeout(int seconds);
    private static native int level(int start, float dy, int height);
    private static native int meterStep(ByteBuffer state, int action, float y, int progress,
        int height, int slop, boolean pressed, boolean sound, boolean expanded);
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
    private final boolean[] radios = new boolean[6];
    private Dialog dialog;
    private FrameLayout root;
    private Pager pager;
    private View expanded;
    private int base, width, height, gap, small, battery;
    private boolean landscape, playing, locked, silent;
    // Word offsets into control_parts, returned along with the slot rectangles.
    private static final int TIME_VALUE=0, TIME_LABEL=4, TRACK=8, KEYS=12, SETTINGS=16,
        WIDE=20, GAP=21, BUTTON_PAD=22, APP_PAD=23, METER_W=24, METER_H=25,
        LIST_WIDTH=26, ROW_GAP=27, RADIO_SIDE=28, ROW_PAD=29, LINE_PAD=30,
        COVER=31, CARD_PAD=32, CARD_WIDTH=33, KEY_SMALL=34, KEY_LARGE=35,
        DETAIL_COLOR=36, RADIO=42, RADIO_WORDS=7, PART_WORDS=84;
    private IntBuffer bounds, parts;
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
        Configuration cfg = h.getResources().getConfiguration();
        String[] items = ControlEditor.items(h);
        int slotWords = 1 + (FIRST + items.length)*4;
        ByteBuffer slots = ByteBuffer.allocateDirect((slotWords + PART_WORDS)*4).order(ByteOrder.nativeOrder());
        base = layout(slots, w, ht, cfg.smallestScreenWidthDp >= 600);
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
        View add = icon("plus",base*6/100);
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
        musicPage(pager.pages[1]);
        connections(pager.pages[2]);
        if (!landscape) root.addView(pager.rail, new FrameLayout.LayoutParams(-2,-2,Gravity.END|Gravity.CENTER_VERTICAL));
        pager.display();
        update();
    }

    private void update() {
        for (int i=0;i<6;i++) radios[i] = ControlActions.active(h,RADIOS[i]);
        locked = ControlActions.active(h,"rotation");
        silent = ControlActions.active(h,"silent");
        music.checkAccess();
        updateMusic();
        BatteryManager manager = h.getSystemService(BatteryManager.class);
        battery = manager == null ? -1 : manager.getIntProperty(BatteryManager.BATTERY_PROPERTY_CAPACITY);
        for (Runnable task : refresh) task.run();
        for (Meter meter : meters) meter.read();
        if (musicVolume != null && !musicVolume.isPressed()) musicVolume.setProgress(volume());
    }
    private void musicVisible(boolean visible) {
        if (visible) music.start();
        else music.stop();
        updateMusic();
    }
    private void updateMusic() {
        playing = music.hasState() ? music.playing() : audio != null && audio.isMusicActive();
        for (Runnable task : musicRefresh) task.run();
    }
    private void run(String id) {
        run(id, null);
    }
    private void run(String id, View source) {
        // The action handles dismissal after haptics and app visibility checks.
        ControlActions.run(h,id,source);
        if (dialog.isShowing()) update();
    }
    private int volume() {
        return audio == null ? 0 : audio.getStreamVolume(MUSIC)*100/Math.max(1,audio.getStreamMaxVolume(MUSIC));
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
    private TextView text(String msg, float percent) {
        TextView v = h.title(msg,14);
        v.setIncludeFontPadding(false);
        v.setSingleLine();
        v.setTextColor(Color.WHITE);
        v.setTypeface(h.art.font);
        v.setTextSize(TypedValue.COMPLEX_UNIT_PX,base*percent/100);
        v.setGravity(Gravity.CENTER);
        return v;
    }
    private static void pad(View v,int n) { v.setPadding(n,n,n,n); }
    private ImageView button(String id, String name) {
        ImageView v = icon(id,small);
        pad(v,parts.get(BUTTON_PAD));
        bind(v,name,glass(100),() -> run(id,v));
        refresh.add(() -> {
            boolean active = id.equals("rotation") ? locked : id.equals("silent") ? silent : ControlActions.active(h,id);
            if (id.equals("battery")) glyph(v).setLevel(Math.max(0,battery));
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
        TextView value = text("",3.8f);
        value.setBackground(h.rounded(0x33efefef,100));
        part(tile,value,TIME_VALUE);
        TextView label=text("Screen Timeout",3.5f);
        label.setSingleLine(false); label.setMaxLines(2); label.setGravity(Gravity.CENTER_VERTICAL);
        part(tile,label,TIME_LABEL);
        bind(tile,"Screen Timeout",glass(100),() -> run("timeout"));
        refresh.add(() -> {
            int sec=timeout(Settings.System.getInt(h.getContentResolver(),Settings.System.SCREEN_OFF_TIMEOUT,30000)/1000);
            String s=sec<60 ? sec+"s" : sec/60+"m";
            if (!s.contentEquals(value.getText())) {
                value.setText(s); tile.setContentDescription("Screen Timeout, "+s);
            }
        });
        return tile;
    }

    private View status() {
        LinearLayout row = new LinearLayout(h);
        row.setGravity(Gravity.CENTER_VERTICAL);
        row.setPadding(base/80,0,base/80,0);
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
        final int reception = signal;
        TextView name = text(carrier,3.3f);
        View bars = new View(h) {
            final Paint ink = new Paint(Paint.ANTI_ALIAS_FLAG);
            @Override protected void onDraw(Canvas c) {
                float w=getWidth()/4f;
                for (int i=0;i<4;i++) {
                    ink.setColor(!radios[0] && i<reception ? Color.WHITE : 0x55ffffff);
                    c.drawRoundRect(i*w,getHeight()*(3-i)*.23f,i*w+.77f*w,getHeight(),2,2,ink);
                }
            }
        };
        row.addView(bars,base*44/1000,base*28/1000);
        name.setMaxWidth(base/3);
        name.setEllipsize(android.text.TextUtils.TruncateAt.END);
        row.addView(name,-2,-2);
        ImageView wifi=icon("wifi",base/23), lock=icon("rotation",base/27), mute=icon("silent",base/27);
        row.addView(wifi,base/16,base/20);
        row.addView(new Space(h),new LinearLayout.LayoutParams(0,1,1));
        row.addView(lock,base/15,base/20);
        row.addView(mute,base/15,base/20);
        TextView pct=text("",3.3f);
        pct.setPadding(0,0,base/90,0);
        row.addView(pct,-2,-2);
        ImageView cell=icon("saver",base/14);
        row.addView(cell,base/14,base/14);
        refresh.add(() -> {
            bars.invalidate();
            name.setVisibility(radios[0]?View.GONE:View.VISIBLE);
            wifi.setVisibility(radios[1]?View.VISIBLE:View.GONE);
            lock.setVisibility(locked?View.VISIBLE:View.GONE);
            mute.setVisibility(silent?View.VISIBLE:View.GONE);
            if (battery>=0) {
                pct.setText(battery+"%");
                glyph(cell).setLevel(battery);
                glyph(cell).ink(battery<=15 ? 0xffff514b : Color.WHITE);
            }
        });
        return row;
    }
    private ImageView radio(int i, int side, int padding, int on, TextView detail) {
        ImageView v=icon(RADIOS[i],side);
        pad(v,padding);
        GradientDrawable bg=h.rounded(0x30ffffff,100);
        v.setBackground(bg);
        refresh.add(() -> {
            boolean enabled=radios[i];
            if (v.getTag()!=null && v.isSelected()==enabled) return;
            v.setTag(RADIOS[i]);
            v.setSelected(enabled);
            bg.setColor(enabled ? h.look.color(Look.RADIO,on) : 0x30ffffff);
            // Tethering settings are available without privileged state access.
            String state = enabled ? "On" : RADIOS[i].equals("hotspot") ? "Settings" : "Off";
            if(detail!=null) detail.setText(state);
            else v.setContentDescription(LABELS[i]+", "+state);
        });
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
            TextView state=text("",3.75f);
            state.setTextColor(0xb3ffffff);
            lines.addView(text(LABELS[i],3.75f),-2,-2);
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
                glyph(v).symbol(playing?"pause":"play"); v.setContentDescription(playing?"Pause":"Play");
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
        TextView label=text("Not Playing",3.5f);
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
        ImageView art=icon("music",d/2);
        art.setBackground(h.rounded(0x66000000,28));
        glyph(art).ink(0x80ffffff);
        card.addView(art,d,d);
        String launcher=h.getApplicationInfo().loadLabel(h.getPackageManager()).toString();
        TextView app=text(launcher,3);
        app.setEllipsize(android.text.TextUtils.TruncateAt.END);
        app.setTextColor(0xb3ffffff);
        card.addView(app,-2,base/12);
        TextView track=text("",4.2f);
        track.setEllipsize(android.text.TextUtils.TruncateAt.END);
        card.addView(track,-2,base/15);
        View progress=new View(h);
        progress.setBackground(h.rounded(0x60ffffff,6));
        ClipDrawable fill=new ClipDrawable(h.rounded(Color.WHITE,6),Gravity.LEFT,ClipDrawable.HORIZONTAL);
        progress.setForeground(fill);
        LinearLayout.LayoutParams line=new LinearLayout.LayoutParams(-1,Math.max(1,h.dp(4)));
        line.topMargin=gap;
        card.addView(progress,line);
        LinearLayout times=new LinearLayout(h);
        TextView elapsed=text("0:00",2.6f), remaining=text("-0:00",2.6f);
        times.addView(elapsed,-2,-2);
        times.addView(new Space(h),new LinearLayout.LayoutParams(0,1,1));
        times.addView(remaining,-2,-2);
        card.addView(times,-1,gap);
        musicRefresh.add(() -> {
            showText(app,music.artist != null ? music.artist : music.title == null ? launcher : "");
            showText(track,trackName());
            long ms=music.position(), total=music.duration;
            boolean timed=ms>=0 && total>0;
            fill.setLevel(timed ? (int)(10000.0*ms/total) : 0);
            times.setVisibility(ms<0 && playing ? View.INVISIBLE : View.VISIBLE);
            showText(elapsed,ms<0 ? "0:00" : android.text.format.DateUtils.formatElapsedTime(ms/1000));
            showText(remaining,timed ? "-"+android.text.format.DateUtils.formatElapsedTime((total-ms)/1000)
                : ms<0 ? "-0:00" : "");
        });
        card.addView(keys(true),-1,base/5);
        LinearLayout volume=new LinearLayout(h);
        volume.setGravity(Gravity.CENTER_VERTICAL);
        ImageView low=icon("volume",base/20), high=icon("volume",base/20);
        glyph(low).setLevel(10); glyph(high).setLevel(100);
        volume.addView(low,base/20,base/20);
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
        volume.addView(high,base/20,base/20);
        card.addView(volume,-1,base/10);
        TextView device=text("Bluetooth",3.5f);
        bind(device,"Bluetooth",h.rounded(0x1affffff,100),() -> run("bluetooth"));
        card.addView(device,base/3,base/10);
        if (landscape) {
            ScrollView scroll=new ScrollView(h);
            scroll.setVerticalScrollBarEnabled(false);
            scroll.addView(card,-1,-2);
            page.addView(scroll,new FrameLayout.LayoutParams(parts.get(CARD_WIDTH),-1,Gravity.CENTER));
        } else page.addView(card,new FrameLayout.LayoutParams(parts.get(CARD_WIDTH),-2,Gravity.CENTER));
    }

    private final class Meter extends SeekBar {
        final boolean sound;
        final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG);
        final ControlGlyphs mark;
        final int slop = ViewConfiguration.get(h).getScaledTouchSlop();
        private static final int HOLD=-1, PRESS=1, RELEASE=2, WAIT=4, CLEAR=8,
            SET=16, APPLY=32, CLICK=64, LONG=128;
        final ByteBuffer drag=ByteBuffer.allocateDirect(16).order(ByteOrder.nativeOrder());
        Meter(boolean sound) {
            super(ControlPanel.this.h);
            this.sound=sound;
            mark=new ControlGlyphs(h,sound?"volume":"brightness");
            mark.ink(sound?0xff64d2ff:0xffffd60a);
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
            read();
        }
        void read() {
            if (!isPressed()) setProgress(sound ? volume() : ControlActions.level(h));
        }
        void apply(int n) {
            if(sound) volume(n);
            else ControlActions.brightness(h,n*255/100);
        }
        @Override protected synchronized void onDraw(Canvas c) {
            int n=getProgress(), w=getWidth(), ht=getHeight();
            c.drawRect(0,(int)((1-n/100f)*ht),w,ht,fill);
            mark.setBounds(w/4,ht-w/5-w/2,w-w/4,ht-w/5);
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
        TextView title=text(sound?"Sound":"Brightness",4);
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
        final LinearLayout rail=h.column();
        // Events, effects and native-order frame offsets match control_layout.h.
        private static final int DOWN=0, PROBE=1, ABANDON=2, MOVE=3, UP=4, CANCEL=5, GO=6, FRAME=7;
        private static final int CAPTURE=1, DISPLAY=2, SELECT=4, ANIMATE=8, SPRING=16, DISMISS=32;
        private static final int VISIBLE_MASK=12, SELECTED=16, DURATION=20, TRACKING=24;
        final int max=ViewConfiguration.get(h).getScaledMaximumFlingVelocity();
        final VelocityTracker velocity=VelocityTracker.obtain();
        private final ByteBuffer state=ByteBuffer.allocateDirect(pagerBytes()).order(ByteOrder.nativeOrder());
        ValueAnimator animation;
        Pager() {
            super(ControlPanel.this.h);
            pagerInit(state,width,height,ViewConfiguration.get(h).getScaledPagingTouchSlop(),h.density);
            String[] icons={"favorites","page_music","page_network"};
            String[] names={"Favorites","Now Playing","Connectivity"};
            setClipChildren(false);
            for(int i=0;i<3;i++){
                final int index=i;
                FrameLayout page=new FrameLayout(h);
                pages[i]=page;
                page.setOnClickListener(v -> dialog.cancel());
                addView(page,-1,-1);
                ImageView tag=icon(icons[i],h.dp(13));
                tag.setContentDescription(names[i]);
                tag.setOnClickListener(v -> go(index));
                rail.addView(tag,h.dp(13)+base/20,h.dp(13)+2*gap);
            }
            select(selected());
        }
        int selected() { return state.getInt(SELECTED); }
        void select(int n) {
            for(int i=0;i<3;i++){
                View t=rail.getChildAt(i);
                t.setAlpha(i==n?1:.5f);
                t.setScaleX(i==n?1.5f:1); t.setScaleY(t.getScaleX());
                t.setSelected(i==n);
                pages[i].setImportantForAccessibility(i==n?IMPORTANT_FOR_ACCESSIBILITY_AUTO:
                    IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS);
            }
        }
        void display() {
            int mask=state.getInt(VISIBLE_MASK);
            for(int i=0;i<pages.length;i++){
                pages[i].setTranslationY(state.getFloat(i*4));
                pages[i].setVisibility((mask & (1<<i))!=0 ? VISIBLE : INVISIBLE);
            }
        }
        void stop() {
            if(animation!=null) animation.cancel();
            velocity.recycle();
        }
        void go(int n) { step(GO,0,0,n); }
        private boolean step(int event, float x, float y, int value) {
            int effects=pagerStep(state,event,x,y,value,h.reduced);
            if((effects & DISMISS)!=0) {
                dialog.cancel();
                return false;
            }
            if((effects & (CAPTURE|SELECT))!=0 && animation!=null) animation.cancel();
            if((effects & SELECT)!=0) select(selected());
            if((effects & DISPLAY)!=0) display();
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
            int action=e.getActionMasked();
            if(action==MotionEvent.ACTION_DOWN) {
                velocity.clear();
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
            if(state.getInt(TRACKING)==0) return true;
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
