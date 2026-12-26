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
        BEVEL=23, BEVEL_ALPHA=24, FLAGS=27, OPS=28, OPS_TEXTURED=29;
    private static final int BASE_LAYER=1, LINES_LAYER=2, PATTERN_LAYER=3, GLOSS_LAYER=4,
        BEVEL_LAYER=5, BORDER_LAYER=6;
    private static final int X=0, Y=1, SCALE=2, RADIUS=3, WIDTH=4, LINE=5, STEP=6, STOP=7;
    private static final int HIGHLIGHT=1, RAISED=2;
    private static final float[] CLAY_STOPS={0,.55f,1};
    private static final int WORDS=30, GRADIENT_DIMS=12, BEVEL_DIMS=22;
    // Only clay needs room for bevel width and three inset rects.
    private static final int X0=8, Y0=9, X1=10, Y1=11, BEVEL_WIDTH=12, INSETS=13;
    private final int[] plan;
    private final float[] dim;
    private static native void layoutGradient(float[] dim,int mode,float w,float h,float x,float y,float step);
    private static native void compile(int[] v,int area,float density,int[] plan,float[] dim);
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.DITHER_FLAG);
    private Shader fill, texture, gloss, pattern, bevel;
    private ColorFilter pigment;
    private final Textures textures;
    private float width, height;
    Coating(Home h,Look look, int area) {
        plan=new int[WORDS];
        dim=new float[look.get(area,MODE)==CLAY?BEVEL_DIMS:GRADIENT_DIMS];
        compile(look.v,area,h.density,plan,dim);
        textures=h.textures;
    }
    private static native void compileSamples(int[] input,int area,boolean textures,int[][] styles,
        int[][] saved,float density,int sky,int[][] plans,float[][] dims);
    // Each chip takes ownership of its row. No packed page or draft survives construction.
    static final class Samples {
        private final int[][] plans=new int[finishes.length+IMAGE][];
        private final float[][] dims=new float[plans.length][];
        Samples(Home h,Look look,int area,boolean textures) {
            compileSamples(look.v,area,textures,null,null,h.density,colors[SKY-INK],plans,dims);
        }
        Samples(Home h,Look.Gallery gallery) {
            compileSamples(null,ALL,false,rows(gallery.styles),rows(gallery.saved),
                h.density,colors[SKY-INK],plans,dims);
        }
        private static int[][] rows(Look[] looks) {
            int[][] rows=new int[looks.length][];
            for(int i=0;i<looks.length;i++) if(looks[i]!=null) rows[i]=looks[i].v;
            return rows;
        }
        int wash(int i) { return plans[i][WORDS]; }
    }
    Coating(Home h,Samples samples,int i) {
        textures=h.textures;
        plan=samples.plans[i];
        dim=samples.dims[i];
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
            layoutGradient(dim,mode,w,h,dim[X],dim[Y],dim[STEP]);
            fill=new LinearGradient(dim[X0],dim[Y0],dim[X1],dim[Y1],colors,mode==CLAY?CLAY_STOPS:null,clamp);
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
            Bitmap tile=textures.lines(mode,plan[PIXELS],plan[SECOND],dim[LINE],dim[X],dim[Y]);
            texture=new BitmapShader(tile,Shader.TileMode.REPEAT,Shader.TileMode.REPEAT);
            Matrix tilt=new Matrix();
            tilt.setRotate(plan[ROTATION]);
            texture.setLocalMatrix(tilt);
        }
    }
    void draw(Canvas c,float left,float top,float w,float h,float radius) {
        if ((plan[OPS]|plan[OPS_TEXTURED])==0 || w<=0 || h<=0) return;
        if (w!=width || h!=height) prepare(w,h);
        int ops=plan[pattern==null ? OPS : OPS_TEXTURED];
        if (ops==0) return;
        c.save();
        c.translate(left,top);
        float half=Math.min(w,h)*.5f;
        float r=Math.min(half,radius*dim[RADIUS]);
        paint.setStyle(Paint.Style.FILL);
        for (;ops!=0;ops>>>=4) {
            int op=ops&15;
            switch (op) {
            case BASE_LAYER:
                paint.setShader(fill);
                paint.setColor(plan[BASE]);
                paint.setAlpha(plan[ALPHA]);
                break;
            case LINES_LAYER:
                paint.setShader(texture);
                break;
            case PATTERN_LAYER:
                paint.setShader(pattern);
                paint.setColorFilter(pigment);
                paint.setAlpha(plan[PATTERN_ALPHA]);
                break;
            case GLOSS_LAYER:
                paint.setShader(gloss);
                paint.setAlpha(plan[GLOSS_ALPHA]);
                break;
            case BEVEL_LAYER:
                paint.setShader(bevel);
                paint.setStyle(Paint.Style.STROKE);
                paint.setStrokeWidth(dim[BEVEL_WIDTH]);
                for (int i=0, at=INSETS;i<3;i++,at+=3) {
                    float pad=dim[at];
                    paint.setAlpha(plan[BEVEL_ALPHA+i]);
                    float corner=Math.max(0,r-pad);
                    c.drawRoundRect(pad,pad,dim[at+1],dim[at+2],corner,corner,paint);
                }
                continue;
            case BORDER_LAYER:
                float stroke=Math.min(dim[WIDTH],half);
                float inset=stroke/2;
                paint.setShader(null);
                paint.setColor(plan[BORDER]);
                paint.setAlpha(plan[BORDER_ALPHA]);
                paint.setStyle(Paint.Style.STROKE);
                paint.setStrokeWidth(stroke);
                float corner=Math.max(0,r-inset);
                c.drawRoundRect(inset,inset,w-inset,h-inset,corner,corner,paint);
                continue;
            }
            c.drawRoundRect(0,0,w,h,r,r,paint);
            if (op==PATTERN_LAYER) paint.setColorFilter(null);
        }
        paint.setShader(null);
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
