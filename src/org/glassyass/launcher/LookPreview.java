// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.graphics.*;
import android.text.TextUtils;
import android.view.View;
import static org.glassyass.launcher.Look.*;

// No temporary changes to the live workspace. Render only a close-up of the
// selected material, using the same shaders and bitmap filter as Home.
final class LookPreview extends View {
    private final Home h;
    private final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG|Paint.FILTER_BITMAP_FLAG);
    private final RectF r=new RectF();
    private final Bitmap[] icons=new Bitmap[4];
    private final String[] labels=new String[4];
    private Look look;
    private int area, key;
    private Coating finish;
    private ColorFilter filter;
    private final boolean chip;
    LookPreview(Home h,boolean chip) {
        super(h);
        this.h=h; this.chip=chip;
        setBackground(h.rounded(0xff253656,chip?12:20));
        setClipToOutline(true);
        if (chip) return;
        int n=0;
        for (Home.Item it:h.items) {
            if (it.folder() || !h.visible(it) || h.hidden.contains(it.key) || h.guard.requires(it)
                    || it.image==null) continue;
            icons[n]=it.image;
            labels[n]=TextUtils.ellipsize(it.name,h.surface.captions,h.dp(61),TextUtils.TruncateAt.END).toString();
            if (++n==4) break;
        }
    }
    void update(Look look,int area,int key) {
        this.look=look; this.area=area; this.key=key;
        finish=new Coating(h,look,area);
        filter=chip ? null : Coating.filter(look);
        invalidate();
    }
    private void type(Canvas c,String text,float x,float y,float size,int color) {
        p.setColor(color);
        p.setTextSize(size);
        p.setTextAlign(Paint.Align.CENTER);
        c.drawText(text,x,y-(p.ascent()+p.descent())/2,p);
    }
    @Override protected void onDraw(Canvas c) {
        if (look==null) return;
        float w=getWidth(), b=getHeight(), d=h.density;
        Bitmap sky=h.surface.previewSky();
        if (sky!=null && !sky.isRecycled()) {
            float height=Math.max(b,w*sky.getHeight()/sky.getWidth());
            r.set(0,b-height,w,b);
            p.setColor(Color.WHITE);
            c.drawBitmap(sky,null,r,p);
        }
        c.drawColor(look.wash());
        float m=(chip ? 4 : 9)*d, rad=chip ? b*.2f : Math.min(24*d,b*.24f);
        r.set(m,m,w-m,b-m);
        if (!finish.replaces()) {
            p.setColor(0x61485770);
            c.drawRoundRect(r,rad,rad,p);
            p.setColor(0x55ffffff);
            p.setStyle(Paint.Style.STROKE);
            p.setStrokeWidth(d);
            c.drawRoundRect(r,rad,rad,p);
            p.setStyle(Paint.Style.FILL);
        }
        finish.draw(c,m,m,w-2*m,b-2*m,rad);
        if (chip) return;
        p.setTypeface(h.art.bold);
        if (area==LEFT || area==RIGHT) {
            float s=b*.33f;
            if (area==LEFT && look.v[DIAL]!=2) {
                float x=w*.27f,y=b*.5f;
                p.setColor(look.color(FACE)); c.drawCircle(x,y,s,p);
                p.setColor(look.color(MARK));
                c.save();
                for(int i=0;i<12;i++) {
                    c.drawCircle(x,y-s*.84f,s*.035f,p);
                    c.rotate(30,x,y);
                }
                c.restore();
                if (look.v[DIAL]==0)
                    type(c,"12",x,y-s*.59f,s*.27f,look.color(MARK));
                p.setColor(look.color(CLOCK)); p.setStrokeWidth(s*.09f);
                c.drawLine(x,y,x-s*.38f,y-s*.35f,p); c.drawLine(x,y,x+s*.53f,y-s*.45f,p);
                if (look.v[SECONDS]!=0 && !h.lite()) {
                    p.setColor(look.color(HAND)); p.setStrokeWidth(d);
                    c.drawLine(x,y,x+s*.16f,y+s*.86f,p);
                }
            } else if (area==LEFT)
                type(c,"10:10",w*.26f,b*.5f,s*.76f,look.color(CLOCK,Color.WHITE));
            else {
                type(c,"MON   TUE   WED",w*.27f,b*.34f,s*.34f,look.color(MONTH));
                p.setColor(look.color(MONTH)); c.drawCircle(w*.27f,b*.63f,s*.33f,p);
                type(c,"16",w*.17f,b*.63f,s*.4f,look.color(DAY));
                type(c,"17",w*.27f,b*.63f,s*.4f,look.color(TODAY));
                type(c,"18",w*.37f,b*.63f,s*.4f,look.color(WEEKEND));
            }
            type(c,area==LEFT?"Clock":"Calendar",w*.71f,b*.5f,16*d,look.color(WIDGET_INK,look.color(INK)));
            return;
        }
        if (key>=ACCENT && key<=METER || key>=PANEL && key<=SUB) {
            p.setColor(look.settingsBg(PANEL,h.night?Color.BLACK:0xfff2f1f6)); c.drawRoundRect(r,rad,rad,p);
            p.setColor(look.settingsBg(CARD,h.night?0xff1c1c1e:Color.WHITE)); r.inset(m,m); c.drawRoundRect(r,rad*.6f,rad*.6f,p);
            type(c,"Settings",w*.32f,b*.4f,16*d,look.settingsInk(h.night?Color.WHITE:Color.BLACK));
            type(c,"Appearance",w*.32f,b*.64f,12*d,look.color(SUB,0xff8b8b8b));
            p.setColor(look.color(key==RADIO||key==METER ? key : SWITCH));
            c.drawRoundRect(w*.64f,b*.31f,w*.8f,b*.55f,b*.12f,b*.12f,p);
            p.setColor(Color.WHITE); c.drawCircle(w*.8f-b*.12f,b*.43f,b*.10f,p);
            type(c,"Edit",w*.72f,b*.68f,13*d,look.color(ACCENT));
            return;
        }
        if (area==SEARCH || key==DOT || key==RESULT) {
            type(c,"Search",w*.5f,b*.4f,18*d,look.color(key==RESULT ? RESULT : PEBBLE));
            p.setColor(look.color(DOT));
            for(int i=-1;i<2;i++) c.drawCircle(w*.5f+i*14*d,b*.67f,(i==0?4:3)*d,p);
            return;
        }
        float cell=(w-2*m)/4, side=Math.min(cell*.66f,b*.44f)*look.v[SIZE]/100f;
        boolean names=look.v[LABELS]!=0;
        float y=b*(names?.405f:.5f);
        for(int i=0;i<4;i++) {
            float x=m+cell*(i+.5f);
            p.setColor(Color.WHITE);
            r.set(x-side/2,y-side/2,x+side/2,y+side/2);
            p.setColorFilter(filter);
            if (icons[i]!=null && !icons[i].isRecycled()) c.drawBitmap(icons[i],null,r,p);
            else { p.setColor(0x45ffffff); c.drawRoundRect(r,side*.25f,side*.25f,p); }
            p.setColorFilter(null);
            if (names) {
                p.setTypeface(look.v[WEIGHT]==2?h.art.bold:h.art.font);
                int shadow=look.v[SHADOW];
                if (shadow>0) p.setShadowLayer(shadow*d,0,d,look.color(SHADE));
                c.save();
                c.clipRect(x-cell*.47f,0,x+cell*.47f,b);
                type(c,labels[i]==null?"App":labels[i],x,b*.77f,
                    Math.min(12*d,cell*.17f)*look.v[FONT]/100,
                    look.color(area==SHELF?LIBRARY:area==FOLDERS?FOLDER:INK));
                c.restore();
                p.clearShadowLayer();
            }
        }
    }
}
