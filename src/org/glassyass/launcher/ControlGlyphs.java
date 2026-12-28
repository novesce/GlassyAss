// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.graphics.*;
import android.graphics.drawable.Drawable;

// Original 24-unit artwork. The level on the meters is a percentage.
final class ControlGlyphs extends Drawable {
    private int binding, program, color=Color.WHITE;
    private float extent, centerX, centerY, unit;
    private ColorFilter filter;
    private final int size;
    private Drawable artwork, alt;
    @Override public int getIntrinsicWidth() { return size; }
    @Override public int getIntrinsicHeight() { return size; }

    private static native String directory();
    private static final String names=directory();
    private static int lookup(String name) {
        int slot=name.hashCode() & 127;
        for (int i; (i=names.charAt(slot))!=0; slot=(slot+1)&127) {
            int n=names.charAt(i);
            if (n==name.length() && names.regionMatches(i+2,name,0,n)) return names.charAt(i+1);
        }
        return 0;
    }
    int button() { return (binding>>>11)-1; }

    private static final class Local {
        static final String[] icons={null,"local_ic_add_control","local_ic_page_one","local_ic_airplan",
            "local_ic_page_network","local_ic_data","local_ic_wifi_control_center","local_ic_bluetooth",
            "local_ic_sync","local_ic_hotspot","local_ic_lock_rotate_off","local_ic_silent","local_ic_pre",
            "local_ic_next_black","local_ic_play_control_center","local_ic_pause_control_center",
            "local_ic_page_music","local_ic_music","local_ic_flash_control_center","local_ic_timer",
            "local_ic_calculator","local_ic_camera_control","local_ic_screen_record_alls","local_ic_battery",
            "local_ic_microphone","local_ic_dark_mode_off","local_ic_setting_control_center",
            "local_ic_lock_rotate_out_off"};
        static Drawable load(Home h,int index) {
            int res=h.getResources().getIdentifier(icons[index],"drawable",h.getPackageName());
            return res==0 ? null : h.getDrawable(res).mutate();
        }
    }

    ControlGlyphs(Home h, String id) { this(h,id,-1); }
    ControlGlyphs(Home h, String id, int size) {
        this.size=size;
        binding=lookup(id);
        int local=(binding>>>6)&31;
        if (h.themed && local!=0) {
            artwork=Local.load(h,local);
            if (local==10) {
                Drawable ring=Local.load(h,27);
                artwork=artwork==null || ring==null ? null :
                    new android.graphics.drawable.LayerDrawable(new Drawable[]{artwork,ring});
            } else if (local==14 || local==15) alt=Local.load(h,local^1);
            if (artwork!=null) artwork.setTint(Color.WHITE);
            if (alt!=null) alt.setTint(Color.WHITE);
        }
        if (artwork==null) selectLevel(getLevel());
    }
    void symbol(String name) {
        int next=lookup(name);
        if (binding==next) return;
        binding=next;
        Drawable saved=artwork;
        artwork=alt;
        alt=saved;
        if (artwork==null) selectLevel(getLevel());
        invalidateSelf();
    }
    void ink(int color) {
        if (this.color!=color) {
            this.color=color;
            if (artwork!=null) artwork.setTint(color);
            invalidateSelf();
        }
    }
    @Override protected boolean onLevelChange(int n) {
        if (artwork == null) selectLevel(n);
        invalidateSelf();
        return true;
    }
    @Override public void setAlpha(int alpha) { color=(color&0xffffff)|(alpha<<24); invalidateSelf(); }
    @Override public int getAlpha() { return color>>>24; }
    @Override public void setColorFilter(ColorFilter filter) { this.filter=filter; invalidateSelf(); }
    @Override public int getOpacity() { return PixelFormat.TRANSLUCENT; }
    // Standalone Canvas callers have native geometry for the whole group.
    // ImageView owns its own drawable bounds and may resize independently.
    void place(int[] plan, int at) {
        if (artwork!=null || alt!=null) {
            setBounds(plan[at],plan[at+1],plan[at+2],plan[at+3]);
            return;
        }
        centerX=Float.intBitsToFloat(plan[at+4]);
        centerY=Float.intBitsToFloat(plan[at+5]);
        unit=Float.intBitsToFloat(plan[at+6]);
    }

    // Play/pause can swap without another bounds change. Size both layers
    // here so the draw path only has to replay the selected artwork.
    @Override protected void onBoundsChange(Rect b) {
        centerX=b.exactCenterX();
        centerY=b.exactCenterY();
        unit=Math.min(b.width(),b.height()) / 24f;
        if (artwork == null && alt == null) return;
        int side = Math.min(b.width(),b.height());
        int x = b.centerX() - side/2, y = b.centerY() - side/2;
        if (artwork != null) artwork.setBounds(x,y,x+side,y+side);
        if (alt != null) alt.setBounds(x,y,x+side,y+side);
    }
    @Override public void draw(Canvas c) {
        if (artwork != null) {
            artwork.draw(c);
            return;
        }
        c.save();
        c.translate(centerX,centerY);
        c.scale(unit,unit);
        c.translate(-12,-12);
        Paint p=Vectors.paint.get();
        p.setColor(color);
        if (filter!=null) p.setColorFilter(filter);
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(2);
        Vectors.draw(c,p,program,12,extent);
        if (filter!=null) p.setColorFilter(null);
        c.restore();
    }

    private static final int LIGHT=16, BATTERY=23, VOLUME=41;
    private void selectLevel(int n) {
        int symbol=binding&63;
        float[] t = Vectors.table;
        if (symbol == VOLUME) {
            program = (int)t[Vectors.SOUND + Math.max(-1,Math.min(101,n))];
        } else {
            program = (int)t[Vectors.PROGRAMS + (symbol==LIGHT && n<=0 ? 30 : symbol)];
            // Provider levels outside 0..100 still extrapolate, including int overflow.
            if (symbol==LIGHT) extent = n>=0 && n<=100 ? t[Vectors.RAYS+n] : 4.6f-.04f*n;
            if (symbol==BATTERY) extent = n>=0 && n<=100 ? t[Vectors.CHARGE+n] : 3+15*n/100f;
        }
    }

    private static native byte[] vectors(float[] table);
    static int markProgram(int ordinal) { return (int)Vectors.table[Vectors.PROGRAMS+31+ordinal]; }
    static void drawMark(Canvas c, int color, int program) {
        Paint p=Vectors.paint.get();
        p.setColor(color);
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(1.9f);
        Vectors.draw(c,p,program,15,0);
    }

    // One lazy load for the whole process. Paths are built once and are
    // read-only thereafter. Only the replay scratch paint is shared per thread.
    private static final class Vectors {
        static final int PROGRAMS=128, RAYS=PROGRAMS+47, CHARGE=RAYS+101, SOUND=CHARGE+102;
        static final float[] table=new float[SOUND+102];
        static final byte[] ops=vectors(table);
        static final Path[] paths=paths();
        static final ThreadLocal<Paint> paint=ThreadLocal.withInitial(() -> {
            Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);
            p.setStrokeCap(Paint.Cap.ROUND);
            p.setStrokeJoin(Paint.Join.ROUND);
            return p;
        });

        private static Path[] paths() {
            byte[] a=ops;
            float[] v=table;
            int i=0;
            Path[] result=new Path[a[i++]];
            for (int k=0; k<result.length; k++) {
                Path path=result[k]=new Path();
                while (a[i]!=0) {
                    switch (a[i++]) {
                    case 1: path.moveTo(v[a[i++]],v[a[i++]]); break;
                    case 2: path.lineTo(v[a[i++]],v[a[i++]]); break;
                    case 3: path.cubicTo(v[a[i++]],v[a[i++]],v[a[i++]],v[a[i++]],v[a[i++]],v[a[i++]]); break;
                    case 4: path.quadTo(v[a[i++]],v[a[i++]],v[a[i++]],v[a[i++]]); break;
                    case 5: path.close(); break;
                    case 6: path.addCircle(v[a[i++]],v[a[i++]],v[a[i++]],Path.Direction.CCW); break;
                    case 7: path.addRoundRect(v[a[i++]],v[a[i++]],v[a[i++]],v[a[i++]],v[a[i++]],v[a[i++]],Path.Direction.CW); break;
                    default: throw new AssertionError("Unknown control path verb");
                    }
                }
                i++;
            }
            return result;
        }

        // Opcodes from control_vector_op. Preserve separate Canvas calls for
        // overlapping strokes, transforms, round caps and filled sectors.
        static void draw(Canvas c, Paint p, int i, float center, float extent) {
            byte[] a=ops;
            float[] v=table;
            for (;;) {
                int op=a[i++];
                switch (op) {
                case 0: return;
                case 1: p.setStyle(Paint.Style.FILL); break;
                case 2: p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(v[a[i++]]); break;
                case 3: c.drawLine(v[a[i++]],v[a[i++]],v[a[i++]],v[a[i++]],p); break;
                case 4: c.drawCircle(v[a[i++]],v[a[i++]],v[a[i++]],p); break;
                case 5: c.drawRoundRect(v[a[i++]],v[a[i++]],v[a[i++]],v[a[i++]],v[a[i++]],v[a[i++]],p); break;
                case 6: c.drawOval(v[a[i++]],v[a[i++]],v[a[i++]],v[a[i++]],p); break;
                case 7: case 8:
                    c.drawArc(v[a[i++]],v[a[i++]],v[a[i++]],v[a[i++]],v[a[i++]],v[a[i++]],a[i++]!=0,p); break;
                case 9: c.drawPath(paths[a[i++]],p); break;
                case 10: c.rotate(v[a[i++]],center,center); break;
                case 11: p.setStrokeCap(Paint.Cap.BUTT); break;
                case 12: p.setStrokeCap(Paint.Cap.ROUND); break;
                case 13: c.translate(v[a[i++]],0); break;
                case 14: c.drawLine(12,4.6f,12,extent,p); break;
                case 15: c.drawRoundRect(3,8,extent,16,1,1,p); break;
                case 16: c.scale(-1,1,center,center); break;
                case 17: p.setColor(0xffef9830); break;
                default: throw new AssertionError("Unknown control drawing verb");
                }
            }
        }
    }
}
