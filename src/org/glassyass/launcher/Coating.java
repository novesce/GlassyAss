// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;
import android.graphics.*;
import android.graphics.drawable.*;
import static org.glassyass.launcher.Look.*;

// All coordinates are local. A scrolling card reuses the same shader, including
// on software Canvas. Pattern tiles cost at most 96 x 96 pixels, never a screen.
final class Coating {
    private final Look look;
    private final int area;
    private final float density;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.DITHER_FLAG);
    private final RectF box = new RectF();
    private Shader fill, texture, gloss, pattern, bevel;
    private ColorFilter pigment;
    private final Textures textures;
    private float width, height;
    Coating(Home h,Look look, int area) {
        this.look=look; this.area=area; this.density=h.density;
        textures=h.textures;
    }
    static Coating forArea(Home h,int area) {
        return h.look.get(area,MODE)==ORIGINAL ? null : new Coating(h,h.look,area);
    }
    private int get(int key) { return look.get(area,key); }
    boolean replaces() { return get(MODE)!=GLASS && get(MODE)!=ORIGINAL; }
    private static int blend(int a,int b,int t) {
        return Color.rgb((Color.red(a)*(100-t)+Color.red(b)*t)/100,
            (Color.green(a)*(100-t)+Color.green(b)*t)/100,
            (Color.blue(a)*(100-t)+Color.blue(b)*t)/100);
    }
    private void prepare(float w,float h) {
        width=w; height=h;
        int a=get(TINT), b=get(END), mode=get(MODE);
        int light=get(LIGHT)==0 ? Color.WHITE : get(LIGHT), rgb=light&0xffffff;
        double angle=Math.toRadians(get(ANGLE));
        float x=(float)Math.cos(angle), y=(float)Math.sin(angle);
        float span=(w*Math.abs(x)+h*Math.abs(y))*.5f;
        float xx=w*.5f, yy=h*.5f;
        Shader.TileMode clamp=Shader.TileMode.CLAMP;
        if (mode==GRADIENT || mode==PEARL || mode==METAL || mode==GLOSS) {
            int[] colors=mode==PEARL ? new int[]{a,blend(a,light,38),b,blend(b,light,50),a}
                : mode==METAL ? new int[]{a,b,blend(a,light,48),a,b}
                : new int[]{a,b};
            fill=new LinearGradient(xx-x*span,yy-y*span,xx+x*span,yy+y*span,colors,null,clamp);
        }
        if (mode==CLAY) {
            fill=new LinearGradient(0,0,w*.25f,h,new int[]{blend(a,light,28),a,blend(a,Color.BLACK,18)},
                new float[]{0,.55f,1},clamp);
            bevel=new LinearGradient(0,0,0,h,0xd0000000|rgb,0x83000000,clamp);
        }
        if (get(SHINE)>0 && mode!=CLAY)
            gloss=new LinearGradient(0,0,0,h,new int[]{0xba000000|rgb,0x32000000|rgb,rgb,0x38000000},
                new float[]{0,.46f,mode==GLOSS?.47f:.86f,1},clamp);
        Bitmap sample=pattern==null ? textures.get(get(PATTERN),get(PHOTO)) : null;
        if (sample!=null) {
            pattern=new BitmapShader(sample,Shader.TileMode.REPEAT,Shader.TileMode.REPEAT);
            Matrix transform=new Matrix();
            float factor=get(GRAIN)*density/Math.max(sample.getWidth(),sample.getHeight());
            transform.setScale(factor,factor);
            transform.postRotate(get(ANGLE));
            pattern.setLocalMatrix(transform);
            if (get(PIGMENT)!=0) pigment=get(PATTERN)==IMAGE
                ? new LightingColorFilter(get(PIGMENT),0)
                : new PorterDuffColorFilter(get(PIGMENT),PorterDuff.Mode.SRC_IN);
        }
        if (texture==null && (mode==GRID || mode==STRIPE || mode==DOTS || mode==METAL)) {
            int px=Math.max(3,Math.min(96,Math.round(density*get(GRAIN))));
            Bitmap tile=Bitmap.createBitmap(px,px,Bitmap.Config.ARGB_8888);
            Canvas pattern=new Canvas(tile);
            Paint brush=new Paint(Paint.ANTI_ALIAS_FLAG);
            brush.setColor(b);
            if (mode==DOTS) pattern.drawCircle(px*.5f,px*.5f,px*.14f,brush);
            else if (mode==METAL) {
                for (int row=0;row<px;row+=2) {
                    brush.setColor((row%6==0) ? 0x26ffffff : 0x14000000);
                    pattern.drawRect(0,row,px,row+1,brush);
                }
            } else {
                pattern.drawRect(0,0,px,mode==GRID ? Math.max(1,px*.06f) : px*.38f,brush);
                if (mode==GRID) pattern.drawRect(0,0,Math.max(1,px*.06f),px,brush);
            }
            texture=new BitmapShader(tile,Shader.TileMode.REPEAT,Shader.TileMode.REPEAT);
            Matrix tilt=new Matrix();
            tilt.setRotate(get(ANGLE));
            texture.setLocalMatrix(tilt);
        }
    }
    void draw(Canvas c,float left,float top,float w,float h,float radius) {
        int mode=get(MODE);
        if (mode==BARE || mode==ORIGINAL || w<=0 || h<=0) return;
        if (w!=width || h!=height) prepare(w,h);
        c.save();
        c.translate(left,top);
        float r=Math.min(Math.min(w,h)*.5f,radius*(mode==GLASS?1:get(CURVE)*.01f));
        box.set(0,0,w,h);
        paint.setStyle(Paint.Style.FILL);
        int alpha=get(OPACITY)*255/100;
        if (mode!=OUTLINE && (alpha>0 || (mode==GLASS && pattern!=null))) {
            paint.setShader(fill);
            paint.setColor(get(TINT));
            paint.setAlpha(alpha);
            c.drawRoundRect(box,r,r,paint);
            if (texture!=null) {
                paint.setShader(texture);
                c.drawRoundRect(box,r,r,paint);
            }
            if (pattern!=null) {
                paint.setShader(pattern);
                paint.setColorFilter(pigment);
                paint.setAlpha(get(DEPTH)*(mode==GLASS?255:alpha)/100);
                c.drawRoundRect(box,r,r,paint);
                paint.setColorFilter(null);
            }
            if (gloss!=null) {
                paint.setShader(gloss);
                paint.setAlpha(get(SHINE)*alpha/100);
                c.drawRoundRect(box,r,r,paint);
            }
            if (bevel!=null && get(SHINE)>0) {
                paint.setShader(bevel);
                paint.setStyle(Paint.Style.STROKE);
                float step=Math.min(density*2,Math.min(w,h)/12f);
                paint.setStrokeWidth(step);
                for (int i=0;i<3;i++) {
                    float pad=(i+.5f)*step;
                    box.set(pad,pad,w-pad,h-pad);
                    paint.setAlpha(get(SHINE)*alpha/(100*(i+1)));
                    c.drawRoundRect(box,Math.max(0,r-pad),Math.max(0,r-pad),paint);
                }
                box.set(0,0,w,h);
            }
            paint.setShader(null);
        }
        if (get(STROKE)>0) {
            float width=Math.min(get(STROKE)*density*.1f,Math.min(w,h)*.5f);
            box.inset(width/2,width/2);
            paint.setColor(get(EDGE));
            if (mode==OUTLINE) paint.setAlpha(alpha);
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
