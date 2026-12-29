// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.content.*;
import android.graphics.*;
import android.net.Uri;
import android.os.BatteryManager;
import android.provider.AlarmClock;
import android.text.*;
import android.view.View;
import android.widget.FrameLayout;
import java.time.*;
import java.time.format.DateTimeFormatter;
import java.util.Locale;

// The Home clock and lifecycle drive these tiles. No new timer, polling,
// network request or full-size bitmap. C computes the layout on resize.
final class WidgetTile extends FrameLayout {
    static final int TODAY=-10, CLOCK=-11, BATTERY=-12, WEATHER=-13;
    static final int DIGITAL=-14, WORLD=-15, MONTH=-16, APPS=-17, THEME=-18,
        ASSIST=-19, FORECAST=-20, DIAL=-21, WEEK=-22, AGENDA=-23;
    static final String[] NAMES={"Today","World Clock","Battery","Weather","Digital Clock",
        "Four Clocks","Month","App Suggestions","Themes","Assistant","Weather Forecast",
        "Analog Clock","Week","Upcoming Events"};
    static boolean valid(int id) { return id<=TODAY && id>=AGENDA; }
    static native int board(int kind,int width,int height,float density,int zoom,int count,int[] values,int[] out);
    private final WidgetBoard content;
    // Mirrors the cached geometry and paint records in widgets.h.
    private static final int X=0, SIZE=4, RADIUS=8, ELLIPSIS=9, BASE_SIZE=10,
        MEASURED=11, METRICS=12, BASELINE=18;
    private static final int START=0, END=1, INK=2, COUNT=3, BOLD=4;
    private static native void plan(int width,int height,float density,int zoom,int shape,
        int kind,int slot,int[] look,float[] out,int[] render);
    private static native boolean fitText(float[] layout);
    final Home h;
    final int kind,index;
    private final TextPaint paint=new TextPaint(Paint.ANTI_ALIAS_FLAG);
    private final float[] dims=new float[BASELINE+3];
    private final int[] render=new int[5];
    private final String[] lines=new String[3], fitted=new String[3];
    private Shader sky;
    private final BroadcastReceiver power=new BroadcastReceiver(){
        @Override public void onReceive(Context context,Intent value) {
            int level=value.getIntExtra(BatteryManager.EXTRA_LEVEL,-1);
            int max=value.getIntExtra(BatteryManager.EXTRA_SCALE,100);
            int status=value.getIntExtra(BatteryManager.EXTRA_STATUS,0);
            update("Battery",level<0 || max<=0?"—":Math.round(level*100f/max)+"%",
                status==BatteryManager.BATTERY_STATUS_FULL?"Full":
                status==BatteryManager.BATTERY_STATUS_CHARGING?"Charging":"On battery");
        }
    };
    private boolean listening;
    WidgetTile(Home home,int slot,int id) {
        super(home);
        h=home; kind=id; index=slot;
        setWillNotDraw(false);
        content=id<=WORLD ? new WidgetBoard(this) : null;
        paint.setTextAlign(Paint.Align.CENTER);
        setOnClickListener(v->{
            if (content!=null && kind!=FORECAST) { content.activate(); return; }
            if(kind==WEATHER || kind==FORECAST) {
                for(Home.Item it:h.apps) if(it.mini && "Forecast".equals(it.component.getClassName())) {
                    if (h.visible(it)) { h.launch(it,null); return; }
                    break;
                }
                h.slots.message("Show Weather in Settings → Mini Apps first.");
            } else if(kind==TODAY) h.safe(new Intent(Intent.ACTION_VIEW,
                Uri.parse("content://com.android.calendar/time/"+System.currentTimeMillis())));
            else if(kind==CLOCK || kind==DIGITAL) h.safe(new Intent(AlarmClock.ACTION_SHOW_ALARMS));
            else h.safe(new Intent(android.provider.Settings.ACTION_BATTERY_SAVER_SETTINGS));
        });
        if(kind==BATTERY) update("Battery","—",""); else refresh(true);
    }
    void refresh(boolean resume) {
        if(content!=null) { content.refresh(resume); return; }
        if(kind==BATTERY) {
            if(resume && !listening && isAttachedToWindow()) {
                h.registerReceiver(power,new IntentFilter(Intent.ACTION_BATTERY_CHANGED));
                listening=true;
            }
        } else if(kind==WEATHER) {
            if(resume) {
                String[] saved=Weather.tile(h);
                update(saved[0],saved[1],saved[2]);
            }
        } else {
            Locale locale=h.language.locale;
            ZoneId zone=ZoneId.systemDefault();
            String name="Local time";
            String key=h.prefs.getString("widgetZone"+index,"");
            if(kind==CLOCK && !key.isEmpty()) {
                try {
                    zone=ZoneId.of(key);
                    name=key.substring(key.lastIndexOf('/')+1).replace('_',' ');
                } catch (DateTimeException ignored) {}
            }
            ZonedDateTime now=ZonedDateTime.now(zone);
            if(kind==TODAY) update(now.format(DateTimeFormatter.ofPattern("EEEE",locale)),
                now.format(DateTimeFormatter.ofPattern("d",locale)),now.format(DateTimeFormatter.ofPattern("MMMM",locale)));
            else {
                boolean full=android.text.format.DateFormat.is24HourFormat(h);
                update(name,now.format(DateTimeFormatter.ofPattern(full?"HH:mm":"h:mm",locale)),
                    now.format(DateTimeFormatter.ofPattern(full?"EEE d":"a  ·  EEE",locale)));
            }
        }
    }
    void pause() {
        if(content!=null) content.pause();
        if(listening) { h.unregisterReceiver(power); listening=false; }
    }
    @Override protected void onAttachedToWindow() {
        super.onAttachedToWindow();
        if(kind==BATTERY && h.active) refresh(true);
    }
    @Override protected void onDetachedFromWindow() { pause(); super.onDetachedFromWindow(); }
    private void update(String title,String value,String detail) {
        if(title.equals(lines[0]) && value.equals(lines[1]) && detail.equals(lines[2])) return;
        lines[0]=title; lines[1]=value; lines[2]=detail;
        setContentDescription(title+", "+value+", "+detail);
        fit();
    }
    // The host gives its slots exact bounds. Create and size the tap targets
    // before FrameLayout measures them, including the very first Home frame.
    @Override protected void onMeasure(int widthSpec,int heightSpec) {
        if(content!=null) content.prepare(MeasureSpec.getSize(widthSpec),MeasureSpec.getSize(heightSpec));
        super.onMeasure(widthSpec,heightSpec);
    }
    @Override protected void onSizeChanged(int w,int height,int oldW,int oldH) { style(); }
    void style() {
        int w=getWidth(), height=getHeight();
        if(w<=0 || height<=0) return;
        plan(w,height,h.density,h.prefs.getInt("widgetZoom"+index,100),
            h.prefs.getInt("widgetShape"+index,0),kind,index,h.look.v,dims,render);
        sky=render[START]==0?null:new LinearGradient(0,0,w,height,render[START],render[END],Shader.TileMode.CLAMP);
        if(content==null) fit();
        else content.prepare(w,height);
    }
    private void line(int i) {
        paint.setTypeface(i==render[BOLD]?h.art.bold:h.art.font);
        paint.setTextSize(dims[SIZE+i]);
    }
    private void measureLine(int i) {
        line(i);
        dims[METRICS+2*i]=paint.ascent();
        dims[METRICS+2*i+1]=paint.descent();
    }
    private void fit() {
        if(render[COUNT]==0) return;
        int value=render[BOLD];
        line(value);
        paint.setTextSize(dims[BASE_SIZE]);
        dims[MEASURED]=paint.measureText(lines[value]);
        for(int i=0;i<render[COUNT];i++) measureLine(i);
        // Android font metrics can change nonlinearly at the fitted size.
        if(fitText(dims)) {
            measureLine(value);
            fitText(dims);
        }
        for(int i=0;i<render[COUNT];i++) {
            line(i);
            fitted[i]=TextUtils.ellipsize(lines[i],paint,dims[ELLIPSIS],TextUtils.TruncateAt.END).toString();
        }
        invalidate();
    }
    @Override protected void onDraw(Canvas canvas) {
        if(sky!=null) {
            paint.setAlpha(255);
            paint.setShader(sky);
            canvas.drawRoundRect(0,0,getWidth(),getHeight(),dims[RADIUS],dims[RADIUS],paint);
            paint.setShader(null);
        }
        if(content!=null) { content.draw(canvas,paint,render[INK]); return; }
        paint.setColor(render[INK]);
        for(int i=0;i<render[COUNT];i++) {
            line(i);
            canvas.drawText(fitted[i],dims[X],dims[BASELINE+i],paint);
        }
    }
}
