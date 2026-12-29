// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.AlertDialog;
import android.content.*;
import android.database.Cursor;
import android.graphics.*;
import android.net.Uri;
import android.provider.AlarmClock;
import android.provider.CalendarContract;
import android.text.TextPaint;
import android.text.TextUtils;
import android.view.*;
import android.widget.FrameLayout;
import java.time.*;
import java.time.format.DateTimeFormatter;
import java.util.*;
import static org.glassyass.launcher.WidgetTile.*;

// Android supplies locale, time zones, authorized provider data and launch
// targets. The GNU23 display list is reused between data and size changes.
final class WidgetBoard {
    static final int READ_EVENTS=292;
    private static final String CALENDAR=android.Manifest.permission.READ_CALENDAR;
    private static final String[] CITIES={"America/Los_Angeles","America/New_York","Europe/London","Asia/Tokyo"};
    private final WidgetTile tile;
    private final Home home;
    private final int kind;
    private final int[] values=new int[4], records=new int[64*8];
    private final String[] labels=new String[40], fitted=new String[64];
    private final TextPaint measure=new TextPaint(Paint.ANTI_ALIAS_FLAG);
    private final String[] spoken=new String[4];
    private List<Home.Item> apps;
    private int used,count,request,width,height,zoom;
    private LocalDate date;

    WidgetBoard(WidgetTile tile) {
        this.tile=tile;
        home=tile.h;
        kind=tile.kind;
    }
    void pause() { ++request; }
    void activate() {
        if(kind==APPS) home.library(true,null);
        else if(kind==WORLD || kind==DIAL) home.safe(new Intent(AlarmClock.ACTION_SHOW_ALARMS));
        else if(kind==THEME) new Customize(home).show();
        else if(kind==ASSIST) home.safe(new Intent(Intent.ACTION_ASSIST));
        else if(kind==AGENDA && !permitted())
            new AlertDialog.Builder(home.owner()).setTitle("Show calendar events?")
                .setMessage("Upcoming Events reads the next seven days from your calendars. Event titles and times appear on Home.")
                .setNegativeButton("Cancel",null)
                .setPositiveButton("Continue",(dialog,which)->home.requestPermissions(new String[]{CALENDAR},READ_EVENTS)).show();
        else home.safe(new Intent(Intent.ACTION_VIEW,Uri.parse("content://com.android.calendar/time/"+System.currentTimeMillis())));
    }
    private boolean permitted() {
        return home.checkSelfPermission(CALENDAR)==android.content.pm.PackageManager.PERMISSION_GRANTED;
    }
    private void agenda() {
        int generation=++request;
        count=1;
        boolean access=permitted();
        labels[1]=access?"Loading…":"Allow access";
        if(!access || home.icons.isShutdown()) return;
        boolean full=android.text.format.DateFormat.is24HourFormat(home);
        DateTimeFormatter time=DateTimeFormatter.ofPattern(full?"HH:mm":"h:mm a",home.language.locale);
        home.icons.execute(()->{
            ArrayList<String> events=new ArrayList<>(5);
            long now=System.currentTimeMillis();
            ZoneId zone=ZoneId.systemDefault();
            LocalDate today=Instant.ofEpochMilli(now).atZone(zone).toLocalDate();
            String[] projection={"begin","title","allDay"};
            try(Cursor rows=CalendarContract.Instances.query(home.getContentResolver(),projection,
                    now,now+7*86400000L)) {
                while(rows!=null && events.size()<5 && rows.moveToNext()) {
                    boolean allDay=rows.getInt(2)!=0;
                    ZonedDateTime start=Instant.ofEpochMilli(rows.getLong(0)).atZone(allDay?ZoneOffset.UTC:zone);
                    String day=start.toLocalDate().equals(today)?"":start.format(DateTimeFormatter.ofPattern("EEE ",home.language.locale));
                    events.add(day+(allDay?"All day":time.format(start))+"   "+(rows.isNull(1)?"Event":rows.getString(1)));
                }
                if(events.isEmpty()) events.add("No events this week");
            } catch(RuntimeException e) { events.clear();events.add("Calendar unavailable"); }
            home.ui.post(()->{
                if(generation!=request || home.isDestroyed()) return;
                count=events.size();
                for(int i=0;i<count;i++) labels[i+1]=events.get(i);
                layout();
            });
        });
    }

    private void forecast() {
        if (home.icons.isShutdown()) return;
        int generation=++request;
        if (count==0) {
            count=1;
            labels[0]="Weather";
            labels[1]="Loading…";
        }
        // Parse the saved report off the frame thread. A replaced or paused
        // tile must never publish the result of an older read.
        home.icons.execute(()->{
            String[] rows=new String[11];
            int days=Weather.outlook(home,rows);
            home.ui.post(()->{
                if(generation!=request || home.isDestroyed()) return;
                count=days;
                System.arraycopy(rows,0,labels,0,rows.length);
                layout();
            });
        });
    }

    void refresh(boolean resume) {
        Locale locale=home.language.locale;
        LocalDate today=LocalDate.now();
        if(!resume && kind!=WORLD && kind!=DIAL && kind!=AGENDA && today.equals(date)) return;
        date=today;
        String description=NAMES[TODAY-kind];
        switch(kind) {
        case WEEK: case MONTH:
            values[0]=today.withDayOfMonth(1).getDayOfWeek().getValue()-1;
            values[1]=today.lengthOfMonth();
            values[2]=today.getDayOfMonth();
            labels[0]=today.format(DateTimeFormatter.ofPattern("MMMM yyyy",locale));
            for(int i=1;i<=7;i++) labels[i]=DayOfWeek.of(i).getDisplayName(java.time.format.TextStyle.NARROW,locale);
            LocalDate start=kind==WEEK ? today.minusDays(today.getDayOfWeek().getValue()-1) : today.withDayOfMonth(1);
            for(int i=0;i<(kind==WEEK?7:values[1]);i++)
                labels[8+i]=String.format(locale,"%d",start.plusDays(i).getDayOfMonth());
            description=today.format(DateTimeFormatter.ofPattern("EEEE d MMMM yyyy",locale));
            break;
        case WORLD: case DIAL:
            boolean full=android.text.format.DateFormat.is24HourFormat(home);
            DateTimeFormatter fmt=DateTimeFormatter.ofPattern(full?"HH:mm":"h:mm a",locale);
            Instant instant=Instant.now();
            for(int i=0;i<(kind==DIAL?1:4);i++) {
                String key=home.prefs.getString(zoneKey(i),CITIES[i]);
                ZoneId zone=ZoneId.systemDefault();
                if(kind==WORLD) try { zone=ZoneId.of(key); } catch(DateTimeException ignored) {}
                ZonedDateTime now=instant.atZone(zone);
                values[i]=now.getHour()*60+now.getMinute();
                labels[i]=zone.getId().substring(zone.getId().lastIndexOf('/')+1).replace('_',' ');
                spoken[i]=labels[i]+", "+fmt.format(now);
                if(kind==DIAL) description=spoken[i];
            }
            if(kind==DIAL) for(int i=0;i<12;i++) labels[i]=String.valueOf(i+1);
            break;
        case APPS:
            apps=home.prefs.getBoolean("suggest",true)?home.catalog.available(true):new ArrayList<>();
            apps.removeIf(app -> home.hidden.contains(app.key));
            count=apps.size(); labels[0]=home.tr("Search");
            break;
        case ASSIST:
            labels[0]="Assistant"; labels[1]="Ask assistant"; labels[2]="Voice search";
            break;
        case THEME:
            labels[0]=home.tr("Themes"); labels[1]=home.tr("Customize"); labels[2]="Materials";
            break;
        case FORECAST:
            forecast();
            break;
        case AGENDA:
            labels[0]="Upcoming Events"; agenda();
            break;
        }
        tile.setContentDescription(description);
        layout();
    }
    private String zoneKey(int i) { return "widgetCity"+tile.index+"."+i; }
    private void city(int i) {
        String[] cities=new TreeSet<>(ZoneId.getAvailableZoneIds()).toArray(new String[0]);
        new AlertDialog.Builder(home.owner()).setTitle("Choose city")
            .setItems(cities,(dialog,index)->{
                home.prefs.edit().putString(zoneKey(i),cities[index]).apply();
                refresh(true);
            }).show();
    }
    private void perform(int i, View source) {
        if(kind==WORLD) city(i);
        else if(kind==APPS) {
            Home.Item item=apps.get(i);
            if(home.visible(item) && !home.hidden.contains(item.key) && home.apps.contains(item))
                home.launchFrom(item,source);
        } else if(i==0) activate();
        else if(kind==THEME) new Customize(home).materials();
        else home.safe(new Intent(android.speech.RecognizerIntent.ACTION_WEB_SEARCH));
    }
    void prepare(int w,int h) {
        int scale=home.prefs.getInt("widgetZoom"+tile.index,100);
        if(width==w && height==h && zoom==scale) return;
        width=w; height=h; zoom=scale;
        layout();
    }
    private void layout() {
        if(width<=0 || height<=0) return;
        used=board(kind,width,height,home.density,zoom,count,values,records);
        int children=0;
        StringBuilder read=new StringBuilder();
        for(int p=0;p<used;p+=8) {
            int op=records[p],i=records[p+1],x=records[p+2],y=records[p+3],a=records[p+4],b=records[p+5];
            if(op==0) {
                measure.setTypeface(records[p+7]!=0?home.art.bold:home.art.font);
                measure.setTextSize(b);
                fitted[p/8]=TextUtils.ellipsize(labels[i],measure,a,TextUtils.TruncateAt.END).toString();
                if(kind==FORECAST || kind==AGENDA) read.append(labels[i]).append(' ');
            } else if(op==3 || op==4) {
                View v;
                if(children<tile.getChildCount()) v=tile.getChildAt(children);
                else {
                    v=op==3?home.new Tile():new View(home);
                    v.setFocusable(true);
                    v.setOnClickListener(button->perform(i,button));
                    v.setOnLongClickListener(button->tile.performLongClick());
                    tile.addView(v);
                }
                if(op==3) {
                    Home.Item app=apps.get(i);
                    ((Home.Tile)v).item=app;
                    v.setContentDescription(app.name);
                    v.invalidate();
                    int size=records[p+7];
                    x+=(a-size)/2; y+=(b-size)/2; a=b=size;
                } else v.setContentDescription(kind==WORLD?spoken[i]+", change city":labels[i+1]);
                FrameLayout.LayoutParams lp=(FrameLayout.LayoutParams)v.getLayoutParams();
                if(lp.width!=a || lp.height!=b || lp.leftMargin!=x || lp.topMargin!=y) {
                    lp.gravity=Gravity.TOP|Gravity.LEFT;
                    lp.width=a;lp.height=b;lp.leftMargin=x;lp.topMargin=y;
                    v.setLayoutParams(lp);
                }
                children++;
            }
        }
        if(read.length()>0) tile.setContentDescription(read.toString().trim());
        if(children<tile.getChildCount()) tile.removeViews(children,tile.getChildCount()-children);
        tile.invalidate();
    }

    void draw(Canvas c, TextPaint paint, int ink) {
        for(int p=0;p<used;p+=8) {
            int op=records[p],color=records[p+6],weight=records[p+7];
            float x=records[p+2],y=records[p+3],a=records[p+4],b=records[p+5];
            paint.setColor(color==0?ink:color);
            switch(op) {
            case 0:
                paint.setTypeface(weight!=0?home.art.bold:home.art.font);
                paint.setTextSize(b);
                c.drawText(fitted[p/8],x,y-(paint.ascent()+paint.descent())*.5f,paint);
                break;
            case 1: c.drawCircle(x,y,a,paint); break;
            case 2:
                paint.setStrokeCap(Paint.Cap.ROUND);
                paint.setStrokeWidth(weight);
                c.drawLine(x,y,a,b,paint);
                break;
            case 5: c.drawRoundRect(x,y,x+a,y+b,b*.42f,b*.42f,paint); break;
            }
        }
    }
}
