// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;
import android.graphics.*;
import android.graphics.drawable.*;
import static org.glassyass.launcher.Look.*;

// All coordinates are local. A scrolling card reuses the same shader, including
// on software Canvas. Pattern tiles cost at most 96 x 96 pixels, never a screen.
final class Coating {
    // native/material.h. Compile once per style, never per draw or scroll.
    private static final int STYLE=0, BASE=1, SECOND=2, ROTATION=4,
        TILE=5, SIZE_OR_ID=6, DYE=7, PATTERN_ALPHA=8, BORDER=9,
        PIXELS=11, FILL=13, GLOSS_RAMP=18, GLOSS_ALPHA=22,
        BEVEL=23, BEVEL_ALPHA=24, RAMP=27, PLAIN=28, TEXTURED=29;
    private static final int STATIC_PAINT=1, BASE_LAYER=2, LINES_LAYER=4, PATTERN_LAYER=8, GLOSS_LAYER=16,
        BEVEL_LAYER=32, BORDER_LAYER=64, RESTORE_FILL=128, FILTER=256;
    private static final int CLAY_RAMP=256, LINE_SLOT=9;
    private static final int X=0, Y=1, SCALE=2, RADIUS=3, WIDTH=4, LINE=5, STEP=6, STOP=7;
    private static final float[] CLAY_STOPS={0,.55f,1}, SHARP={0,.46f,.47f,1}, SOFT={0,.46f,.86f,1};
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
    private float width, height, half, stroke, inset, right, bottom;
    private int[] fillColors, glossColors;
    private int layers;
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
        boolean resizeY=h!=height;
        width=w; height=h;
        half=Math.min(w,h)*.5f;
        int mode=plan[STYLE], ramp=plan[RAMP];
        Bitmap sample=pattern==null && plan[TILE]!=0 ? textures.get(plan[TILE],plan[SIZE_OR_ID]) : null;
        layers=plan[pattern==null && sample==null ? PLAIN : TEXTURED];
        if (layers==0) return;
        Shader.TileMode clamp=Shader.TileMode.CLAMP;
        if ((ramp&255)!=0 && (layers&BASE_LAYER)!=0) {
            if (fillColors==null) fillColors=java.util.Arrays.copyOfRange(plan,FILL,ramp&255);
            layoutGradient(dim,mode,w,h,dim[X],dim[Y],dim[STEP]);
            fill=new LinearGradient(dim[X0],dim[Y0],dim[X1],dim[Y1],fillColors,(ramp&CLAY_RAMP)!=0?CLAY_STOPS:null,clamp);
        }
        if ((layers&BEVEL_LAYER)!=0 && (resizeY || bevel==null))
            bevel=new LinearGradient(0,0,0,h,plan[BEVEL],0x83000000,clamp);
        if ((layers&GLOSS_LAYER)!=0 && (resizeY || gloss==null)) {
            if (glossColors==null) glossColors=java.util.Arrays.copyOfRange(plan,GLOSS_RAMP,GLOSS_RAMP+4);
            gloss=new LinearGradient(0,0,0,h,glossColors,dim[STOP]==.47f?SHARP:SOFT,clamp);
        }
        if (sample!=null) {
            pattern=new BitmapShader(sample,Shader.TileMode.REPEAT,Shader.TileMode.REPEAT);
            Matrix transform=textures.transform;
            // Procedural patterns retain the logical size of the full tile.
            float factor=dim[SCALE]/(plan[TILE]==IMAGE ? Math.max(sample.getWidth(),sample.getHeight()) : 64);
            transform.setScale(factor,factor);
            transform.postRotate(plan[ROTATION]);
            pattern.setLocalMatrix(transform);
            if (plan[DYE]!=0) pigment=plan[TILE]==IMAGE
                ? new LightingColorFilter(plan[DYE],0)
                : new PorterDuffColorFilter(plan[DYE],PorterDuff.Mode.SRC_IN);
        }
        if (texture==null && (layers&LINES_LAYER)!=0) {
            Bitmap tile=textures.lines(ramp>>>LINE_SLOT,plan[PIXELS],plan[SECOND],dim[LINE],dim[X],dim[Y]);
            texture=new BitmapShader(tile,Shader.TileMode.REPEAT,Shader.TileMode.REPEAT);
            textures.transform.setRotate(plan[ROTATION]);
            texture.setLocalMatrix(textures.transform);
        }
        if ((layers&BORDER_LAYER)!=0) {
            stroke=Math.min(dim[WIDTH],half);
            inset=stroke*.5f;
            right=w-inset;
            bottom=h-inset;
        }
        // A later resize can switch from the plain to the textured stack.
        if ((layers&STATIC_PAINT)!=0) {
            if ((layers&BORDER_LAYER)!=0) bindBorder();
            else bindFill();
        }
    }
    private void bindBorder() {
        paint.setShader(null);
        paint.setColor(plan[BORDER]);
        paint.setStyle(Paint.Style.STROKE);
        paint.setStrokeWidth(stroke);
    }
    private void bindFill() {
        if ((layers&RESTORE_FILL)!=0) paint.setStyle(Paint.Style.FILL);
        paint.setShader(fill);
        paint.setColor(plan[BASE]);
    }
    void draw(Canvas c,float left,float top,float w,float h,float radius) {
        if (w!=width || h!=height) {
            if ((plan[PLAIN]|plan[TEXTURED])==0 || w<=0 || h<=0) return;
            prepare(w,h);
        }
        if (layers==0) return;
        c.save();
        c.translate(left,top);
        float r=Math.min(half,radius*dim[RADIUS]);
        if ((layers&BASE_LAYER)!=0) {
            if ((layers&STATIC_PAINT)==0) bindFill();
            c.drawRoundRect(0,0,w,h,r,r,paint);
        }
        if ((layers&LINES_LAYER)!=0) {
            paint.setShader(texture);
            c.drawRoundRect(0,0,w,h,r,r,paint);
        }
        if ((layers&PATTERN_LAYER)!=0) {
            paint.setShader(pattern);
            if ((layers&FILTER)!=0) paint.setColorFilter(pigment);
            paint.setAlpha(plan[PATTERN_ALPHA]);
            c.drawRoundRect(0,0,w,h,r,r,paint);
            if ((layers&FILTER)!=0) paint.setColorFilter(null);
        }
        if ((layers&GLOSS_LAYER)!=0) {
            paint.setShader(gloss);
            paint.setAlpha(plan[GLOSS_ALPHA]);
            c.drawRoundRect(0,0,w,h,r,r,paint);
        }
        if ((layers&BEVEL_LAYER)!=0) {
            paint.setShader(bevel);
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(dim[BEVEL_WIDTH]);
            for (int i=0, at=INSETS;i<3;i++,at+=3) {
                float pad=dim[at];
                paint.setAlpha(plan[BEVEL_ALPHA+i]);
                float corner=Math.max(0,r-pad);
                c.drawRoundRect(pad,pad,dim[at+1],dim[at+2],corner,corner,paint);
            }
        }
        if ((layers&BORDER_LAYER)!=0) {
            if ((layers&STATIC_PAINT)==0) bindBorder();
            float corner=Math.max(0,r-inset);
            c.drawRoundRect(inset,inset,right,bottom,corner,corner,paint);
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
    private static native void iconMatrix(float[] matrix,int mode,int tint);
    static ColorFilter filter(Look look) {
        if (look.v[ICON_MODE]==0) return null;
        float[] matrix=new float[20];
        iconMatrix(matrix,look.v[ICON_MODE],look.color(ICON));
        return new ColorMatrixColorFilter(matrix);
    }
}
