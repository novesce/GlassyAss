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
    private static final int PAINT_FLAGS=Paint.ANTI_ALIAS_FLAG|Paint.FILTER_BITMAP_FLAG;
    private final Paint p;
    private final RectF r;
    private final Bitmap[] icons;
    private final String[] labels;
    // native/preview.h. Only the main preview has a foreground scene.
    private static final int CIRCLE=0, MARKS=1, LINE=2, TEXT_RUN=3, BOX=4, BITMAP=5, CAPTION=6;
    private static final String[] TEXTS={"12","10:10","MON   TUE   WED","16","17","18","Clock",
        "Calendar","Settings","Appearance","Edit","Search"};
    private final int[] attrs;
    private final float[] coords;
    private int count, width, height, skyWidth, skyHeight;
    private boolean dirty, coatingDirty, night, lite;
    private float density;
    private static native int planScene(int[] attrs,float[] coords,int[] draft,int[] defaults,
        int area,int key,int width,int height,int skyWidth,int skyHeight,float density,boolean night,boolean lite);
    private Look look;
    private int area, key, wash;
    private Coating finish;
    private ColorFilter filter;
    private static final int CHIP_WORDS=7;
    private static native void planChips(float[] out,int[] sizes,int count,int sw,int sh,float density);

    // Layout records every measured sample before the first chip draws.
    // Reuse measurements across page rebuilds without retaining any views.
    static final class Chips {
        private final Paint paint=new Paint(PAINT_FLAGS);
        private final RectF rect=new RectF();
        private static final int SAMPLES=finishes.length+IMAGE;
        private final int[] sizes=new int[2*SAMPLES];
        private final float[] values=new float[CHIP_WORDS*SAMPLES];
        private int skyWidth, skyHeight, count;
        private float density;
        private boolean dirty;

        void measure(int sample,int w,int height) {
            int at=2*sample;
            if (sizes[at]==w && sizes[at+1]==height) return;
            sizes[at]=w;
            sizes[at+1]=height;
            count=Math.max(count,sample+1);
            dirty=true;
        }
        float[] get(int sw,int sh,float d) {
            if (dirty || skyWidth!=sw || skyHeight!=sh || density!=d) {
                planChips(values,sizes,count,sw,sh,d);
                skyWidth=sw; skyHeight=sh; density=d;
                dirty=false;
            }
            return values;
        }
    }
    private int sample;
    @Override protected void onSizeChanged(int w,int height,int oldW,int oldH) {
        super.onSizeChanged(w,height,oldW,oldH);
        if(chips!=null) chips.measure(sample,w,height);
    }
    private final Chips chips;
    LookPreview(Home h,Chips chips) {
        super(h);
        this.h=h; this.chips=chips;
        boolean chip=chips!=null;
        p=chip?chips.paint:new Paint(PAINT_FLAGS);
        r=chip?chips.rect:new RectF();
        setBackground(h.rounded(0xff253656,chip?12:20));
        setClipToOutline(true);
        icons=chip?null:new Bitmap[4];
        labels=chip?null:new String[4];
        attrs=chip?null:new int[3+8*3];
        coords=chip?null:new float[8+8*5];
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
    LookPreview(Home h,Chips chips,Coating.Samples samples,int index) {
        this(h,chips);
        sample=index;
        finish=new Coating(h,samples,index);
        wash=samples.wash(index);
    }
    void update(Look look,int area,int key) {
        this.look=look; this.area=area; this.key=key;
        dirty=true;
        coatingDirty=false;
        finish=new Coating(h,look,area);
        filter=chips!=null ? null : Coating.filter(look);
        invalidate();
    }
    private void type(Canvas c,String text,float x,float y,float size,int color) {
        p.setColor(color);
        p.setTextSize(size);
        p.setTextAlign(Paint.Align.CENTER);
        c.drawText(text,x,y-(p.ascent()+p.descent())/2,p);
    }
    // Size, font, wash and frame sliders leave the compiled coating and icon
    // filter intact. A compare gesture can still switch to a different draft.
    void updateSlider(Look draft,int target,int focus,boolean material) {
        if (draft!=look || target!=area) {
            update(draft,target,focus);
            return;
        }
        // Several input events can precede one draw. Only the last material
        // is visible, and its fields never enter the foreground display list.
        coatingDirty|=material;
        dirty|=!material || key!=focus;
        key=focus;
        invalidate();
    }
    @Override protected void onDraw(Canvas c) {
        if (coatingDirty) {
            finish=new Coating(h,look,area);
            coatingDirty=false;
        }
        if (finish==null) return;
        int w=getWidth(), b=getHeight();
        Bitmap sky=h.surface.previewSky();
        if (sky!=null && sky.isRecycled()) sky=null;
        int sw=sky==null?0:sky.getWidth(), sh=sky==null?0:sky.getHeight();
        float d=h.density;
        boolean chip=chips!=null;
        int base=sample*CHIP_WORDS;
        float[] backing=chip ? chips.get(sw,sh,d) : coords;
        if (!chip && (dirty || width!=w || height!=b || skyWidth!=sw || skyHeight!=sh
                || density!=d || night!=h.night || lite!=h.lite())) {
            width=w; height=b; skyWidth=sw; skyHeight=sh; density=d;
            night=h.night; lite=h.lite();
            count=planScene(attrs,coords,look.v,Look.colors,area,key,w,b,sw,sh,d,night,lite);
            dirty=false;
        }
        if (sky!=null) {
            r.set(0,backing[base],w,b);
            p.setColor(Color.WHITE);
            c.drawBitmap(sky,null,r,p);
        }
        c.drawColor(chip ? (look==null ? wash : look.wash()) : attrs[0]);
        float m=backing[base+1], rad=backing[base+6];
        r.set(m,m,backing[base+2],backing[base+3]);
        if (!finish.replaces()) {
            p.setColor(0x61485770);
            c.drawRoundRect(r,rad,rad,p);
            p.setColor(0x55ffffff);
            p.setStyle(Paint.Style.STROKE);
            p.setStrokeWidth(d);
            c.drawRoundRect(r,rad,rad,p);
            p.setStyle(Paint.Style.FILL);
        }
        finish.draw(c,m,m,backing[base+4],backing[base+5],rad);
        if (chip) return;
        p.setTypeface(h.art.bold);
        for (int i=0,j=3,k=8;i<count;i++,j+=3,k+=5) {
            int color=attrs[j+1], index=attrs[j+2];
            float x=coords[k], y=coords[k+1], a=coords[k+2], z=coords[k+3], last=coords[k+4];
            switch (attrs[j]) {
            case CIRCLE:
                p.setColor(color);
                c.drawCircle(x,y,a,p);
                break;
            case MARKS:
                p.setColor(color);
                c.save();
                for (int mark=0;mark<index;mark++) {
                    c.drawCircle(x,a,z,p);
                    c.rotate(last,x,y);
                }
                c.restore();
                break;
            case LINE:
                p.setColor(color);
                p.setStrokeWidth(last);
                c.drawLine(x,y,a,z,p);
                break;
            case TEXT_RUN:
                type(c,TEXTS[index],x,y,a,color);
                break;
            case BOX:
                p.setColor(color);
                c.drawRoundRect(x,y,a,z,last,last,p);
                break;
            case BITMAP:
                p.setColor(Color.WHITE);
                r.set(x,y,a,z);
                p.setColorFilter(filter);
                Bitmap icon=icons[index];
                if (icon!=null && !icon.isRecycled()) c.drawBitmap(icon,null,r,p);
                else { p.setColor(color); c.drawRoundRect(r,last,last,p); }
                p.setColorFilter(null);
                break;
            case CAPTION:
                p.setTypeface(attrs[2]!=0?h.art.bold:h.art.font);
                if (coords[7]>0) p.setShadowLayer(coords[7],0,d,attrs[1]);
                c.save();
                c.clipRect(z,0,last,b);
                type(c,labels[index]==null?"App":labels[index],x,y,a,color);
                c.restore();
                p.clearShadowLayer();
                break;
            }
        }
    }
}
