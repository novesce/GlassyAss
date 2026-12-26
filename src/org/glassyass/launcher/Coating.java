// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;
import android.graphics.*;
import android.graphics.drawable.*;
import static org.glassyass.launcher.Look.*;

// All coordinates are local. A scrolling card reuses the same shader, including
// on software Canvas. Pattern tiles cost at most 96 x 96 pixels, never a screen.
final class Coating {
    // native/material.h. Compile once per style, never per draw or scroll.
    private static final int STYLE=0, BASE=1, SECOND=2, ALPHA=3, ROTATION=4,
        TILE=5, PHOTO_ID=6, DYE=7, PATTERN_ALPHA=8, BORDER=9, BORDER_ALPHA=10,
        PIXELS=11, STOPS=12, FILL=13, GLOSS_RAMP=18, GLOSS_ALPHA=22,
        BEVEL=23, BEVEL_ALPHA=24, FLAGS=27;
    private static final int X=0, Y=1, SCALE=2, RADIUS=3, WIDTH=4, LINE=5, STEP=6, STOP=7;
    private static final int HIGHLIGHT=1, RAISED=2, RIM=4;
    private static final float[] CLAY_STOPS={0,.55f,1};
    private final int[] plan=new int[28];
    private final float[] dim=new float[8];
    private static native void compile(int[] v,int area,float density,int[] plan,float[] dim);
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.DITHER_FLAG);
    private final RectF box = new RectF();
    private Shader fill, texture, gloss, pattern, bevel;
    private ColorFilter pigment;
    private final Textures textures;
    private float width, height;
    Coating(Home h,Look look, int area) {
        compile(look.v,area,h.density,plan,dim);
        textures=h.textures;
    }
    static Coating forArea(Home h,int area) {
        return h.look.get(area,MODE)==ORIGINAL ? null : new Coating(h,h.look,area);
    }
    boolean replaces() { return plan[STYLE]!=GLASS && plan[STYLE]!=ORIGINAL; }
    private void prepare(float w,float h) {
        width=w; height=h;
        int mode=plan[STYLE], count=plan[STOPS];
        Shader.TileMode clamp=Shader.TileMode.CLAMP;
        if (count!=0) {
            int[] colors=java.util.Arrays.copyOfRange(plan,FILL,FILL+count);
            if(mode==CLAY) fill=new LinearGradient(0,0,w*.25f,h,colors,CLAY_STOPS,clamp);
            else {
                float x=dim[X], y=dim[Y], span=(w*Math.abs(x)+h*Math.abs(y))*.5f;
                float xx=w*.5f, yy=h*.5f;
                fill=new LinearGradient(xx-x*span,yy-y*span,xx+x*span,yy+y*span,colors,null,clamp);
            }
        }
        if ((plan[FLAGS]&RAISED)!=0)
            bevel=new LinearGradient(0,0,0,h,plan[BEVEL],0x83000000,clamp);
        if ((plan[FLAGS]&HIGHLIGHT)!=0)
            gloss=new LinearGradient(0,0,0,h,java.util.Arrays.copyOfRange(plan,GLOSS_RAMP,GLOSS_RAMP+4),
                new float[]{0,.46f,dim[STOP],1},clamp);
        Bitmap sample=pattern==null ? textures.get(plan[TILE],plan[PHOTO_ID]) : null;
        if (sample!=null) {
            pattern=new BitmapShader(sample,Shader.TileMode.REPEAT,Shader.TileMode.REPEAT);
            Matrix transform=new Matrix();
            float factor=dim[SCALE]/Math.max(sample.getWidth(),sample.getHeight());
            transform.setScale(factor,factor);
            transform.postRotate(plan[ROTATION]);
            pattern.setLocalMatrix(transform);
            if (plan[DYE]!=0) pigment=plan[TILE]==IMAGE
                ? new LightingColorFilter(plan[DYE],0)
                : new PorterDuffColorFilter(plan[DYE],PorterDuff.Mode.SRC_IN);
        }
        if (texture==null && plan[PIXELS]>0) {
            Bitmap tile=textures.lines(mode,plan[PIXELS],plan[SECOND],dim[LINE]);
            texture=new BitmapShader(tile,Shader.TileMode.REPEAT,Shader.TileMode.REPEAT);
            Matrix tilt=new Matrix();
            tilt.setRotate(plan[ROTATION]);
            texture.setLocalMatrix(tilt);
        }
    }
    void draw(Canvas c,float left,float top,float w,float h,float radius) {
        int mode=plan[STYLE];
        if (mode==BARE || mode==ORIGINAL || w<=0 || h<=0) return;
        if (w!=width || h!=height) prepare(w,h);
        c.save();
        c.translate(left,top);
        float r=Math.min(Math.min(w,h)*.5f,radius*dim[RADIUS]);
        box.set(0,0,w,h);
        paint.setStyle(Paint.Style.FILL);
        int alpha=plan[ALPHA];
        if (mode!=OUTLINE && (alpha>0 || (mode==GLASS && pattern!=null))) {
            paint.setShader(fill);
            paint.setColor(plan[BASE]);
            paint.setAlpha(alpha);
            c.drawRoundRect(box,r,r,paint);
            if (texture!=null) {
                paint.setShader(texture);
                c.drawRoundRect(box,r,r,paint);
            }
            if (pattern!=null) {
                paint.setShader(pattern);
                paint.setColorFilter(pigment);
                paint.setAlpha(plan[PATTERN_ALPHA]);
                c.drawRoundRect(box,r,r,paint);
                paint.setColorFilter(null);
            }
            if (gloss!=null) {
                paint.setShader(gloss);
                paint.setAlpha(plan[GLOSS_ALPHA]);
                c.drawRoundRect(box,r,r,paint);
            }
            if (bevel!=null) {
                paint.setShader(bevel);
                paint.setStyle(Paint.Style.STROKE);
                float step=Math.min(dim[STEP],Math.min(w,h)/12f);
                paint.setStrokeWidth(step);
                for (int i=0;i<3;i++) {
                    float pad=(i+.5f)*step;
                    box.set(pad,pad,w-pad,h-pad);
                    paint.setAlpha(plan[BEVEL_ALPHA+i]);
                    c.drawRoundRect(box,Math.max(0,r-pad),Math.max(0,r-pad),paint);
                }
                box.set(0,0,w,h);
            }
            paint.setShader(null);
        }
        if ((plan[FLAGS]&RIM)!=0) {
            float width=Math.min(dim[WIDTH],Math.min(w,h)*.5f);
            box.inset(width/2,width/2);
            paint.setColor(plan[BORDER]);
            paint.setAlpha(plan[BORDER_ALPHA]);
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(width);
            r=Math.max(0,r-width/2);
            c.drawRoundRect(box,r,r,paint);
        }
        c.restore();
    }
    Drawable over(Drawable base,float radius) {
        Drawable overlay=new GradientDrawable() {
            @Override public void draw(Canvas c) {
                Rect b=getBounds();
                Coating.this.draw(c,b.left,b.top,b.width(),b.height(),radius);
            }
        };
        ((GradientDrawable)overlay).setCornerRadius(radius);
        return replaces()?overlay:new LayerDrawable(new Drawable[]{base,overlay});
    }
    static ColorFilter filter(Look look) {
        if (look.v[ICON_MODE]==0) return null;
        ColorMatrix gray=new ColorMatrix();
        gray.setSaturation(0);
        if (look.v[ICON_MODE]==2) {
            int tint=look.color(ICON);
            ColorMatrix m=new ColorMatrix();
            m.setScale(Color.red(tint)/255f,Color.green(tint)/255f,Color.blue(tint)/255f,1);
            gray.postConcat(m);
        }
        return new ColorMatrixColorFilter(gray);
    }
}
