// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.graphics.*;
import android.graphics.drawable.Drawable;

// Original 24-unit artwork. The level on the meters is a percentage.
final class ControlGlyphs extends Drawable {
    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private int symbol, program;
    private float extent;
    private String id;
    private final int size;
    @Override public int getIntrinsicWidth() { return size; }
    @Override public int getIntrinsicHeight() { return size; }

    private final Home home;
    private Drawable artwork, alt;
    private Drawable load(String name) {
        int resource = home.getResources().getIdentifier("local_" + name, "drawable", home.getPackageName());
        return resource == 0 ? null : home.getDrawable(resource).mutate();
    }

    // Resolve the private pack only when attaching a control. No resource
    // lookup or bitmap conversion in draw() or a pointer/volume callback.
    private Drawable resolve(String name) {
        switch (name) {
        case "favorites": return load("ic_page_one");
        case "page_music": return load("ic_page_music");
        case "page_network": return load("ic_page_network");
        case "airplane": return load("ic_airplan");
        case "bluetooth": return load("ic_bluetooth");
        case "data": return load("ic_data");
        case "wifi": return load("ic_wifi_control_center");
        case "hotspot": return load("ic_hotspot");
        case "sync": return load("ic_sync");
        case "rotation": {
            Drawable center = load("ic_lock_rotate_off"), ring = load("ic_lock_rotate_out_off");
            return center == null || ring == null ? null :
                new android.graphics.drawable.LayerDrawable(new Drawable[] {center,ring});
        }
        case "silent": return load("ic_silent");
        case "flash": return load("ic_flash_control_center");
        case "alarm": return load("ic_timer");
        case "calculator": return load("ic_calculator");
        case "camera": return load("ic_camera_control");
        case "record": return load("ic_screen_record_alls");
        case "voice": return load("ic_microphone");
        case "appearance": return load("ic_dark_mode_off");
        case "battery": return load("ic_battery");
        case "settings": return load("ic_setting_control_center");
        case "plus": return load("ic_add_control");
        case "play": return load("ic_play_control_center");
        case "pause": return load("ic_pause_control_center");
        case "next": return load("ic_next_black");
        case "previous": return load("ic_pre");
        case "music": return load("ic_music");
        default: return null;
        }
    }
    ControlGlyphs(Home h, String id) { this(h,id,-1); }
    ControlGlyphs(Home h, String id, int size) {
        home = h;
        if (h.themed) {
            artwork = resolve(id);
            if (id.equals("play") || id.equals("pause"))
                alt = resolve(id.equals("play") ? "pause" : "play");
            if (artwork != null) artwork.setTint(Color.WHITE);
            if (alt != null) alt.setTint(Color.WHITE);
        }
        this.size = size;
        this.id = id;
        if (artwork == null) select(id);
        p.setColor(Color.WHITE);
        p.setStrokeCap(Paint.Cap.ROUND);
        p.setStrokeJoin(Paint.Join.ROUND);
    }
    void symbol(String name) {
        if (!id.equals(name)) {
            id = name;
            Drawable saved = artwork;
            artwork = alt;
            alt = saved;
            if (artwork == null) select(name);
            invalidateSelf();
        }
    }
    void ink(int color) {
        if (p.getColor() != color) {
            p.setColor(color);
            if (artwork != null) artwork.setTint(color);
            invalidateSelf();
        }
    }
    @Override protected boolean onLevelChange(int n) {
        if (artwork == null) selectLevel(n);
        invalidateSelf();
        return true;
    }
    @Override public void setAlpha(int alpha) { p.setAlpha(alpha); invalidateSelf(); }
    @Override public int getAlpha() { return p.getAlpha(); }
    @Override public void setColorFilter(ColorFilter filter) { p.setColorFilter(filter); invalidateSelf(); }
    @Override public int getOpacity() { return PixelFormat.TRANSLUCENT; }
    @Override public void draw(Canvas c) {
        Rect b = getBounds();
        if (artwork != null) {
            int side = Math.min(b.width(),b.height());
            int x = b.centerX() - side/2, y = b.centerY() - side/2;
            artwork.setBounds(x,y,x+side,y+side);
            artwork.draw(c);
            return;
        }
        float unit = Math.min(b.width(),b.height()) / 24f;
        c.save();
        c.translate(b.exactCenterX(), b.exactCenterY());
        c.scale(unit,unit);
        c.translate(-12,-12);
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(2);
        Vectors.draw(c,p,program,12,extent);
        c.restore();
    }

    private static final int LIGHT=16, BATTERY=23, VOLUME=41;
    private void select(String name) {
        symbol = index(name);
        selectLevel(getLevel());
    }
    private void selectLevel(int n) {
        float[] ops = Vectors.ops;
        int i = Vectors.LEVELS + 3*n;
        if (symbol == VOLUME) {
            program = (int)(n<0 ? ops[46] : n>100 ? ops[45] : ops[i+2]);
        } else {
            program = (int)ops[symbol==LIGHT && n<=0 ? 30 : symbol];
            // Android Drawable levels are not clamped. Preserve unusual values
            // supplied by a provider outside the normal percentage range.
            if (symbol==LIGHT) extent = n>=0 && n<=100 ? ops[i] : 4.6f-.04f*n;
            if (symbol==BATTERY) extent = n>=0 && n<=100 ? ops[i+1] : 3+15*n/100f;
        }
    }

    // Resolve the launcher's aliases only when binding or swapping artwork.
    private static int index(String name) {
        switch (name) {
        case "plus": return 1;
        case "favorites": return 2;
        case "airplane": return 3;
        case "page_network": case "network": case "data": return 4;
        case "wifi": return 5;
        case "bluetooth": return 6;
        case "sync": return 7;
        case "hotspot": return 8;
        case "rotation": case "rotate": return 9;
        case "silent": case "dnd": case "focus": return 10;
        case "previous": return 11;
        case "next": return 12;
        case "play": return 13;
        case "pause": return 14;
        case "page_music": case "music": return 15;
        case "brightness": return LIGHT;
        case "sound": case "volume": return VOLUME;
        case "flash": case "torch": case "flashlight": return 17;
        case "alarm": case "clock": case "timer": return 18;
        case "calculator": case "calc": return 19;
        case "camera": return 20;
        case "record": case "screen_record": case "screenrecord": return 21;
        case "screenshot": return 22;
        case "battery": case "saver": return BATTERY;
        case "voice": case "microphone": case "recorder": return 24;
        case "appearance": case "dark": case "dark_mode": return 25;
        case "night": case "night_shift": case "nightlight": return 26;
        case "note": case "notes": return 27;
        case "settings": return 28;
        case "location": return 29;
        default: return 0;
        }
    }

    private static native float[] vectors();
    static int markProgram(int ordinal) { return (int)Vectors.ops[31+ordinal]; }
    static void drawMark(Canvas c, Paint p, int program) { Vectors.draw(c,p,program,15,0); }

    // One lazy load for the whole process. Paths are built once and are
    // read-only thereafter. Paint, tint and alpha still belong to the Drawable.
    private static final class Vectors {
        static final int LEVELS=47;
        static final float[] ops=vectors();
        static final Path[] paths=paths();

        private static Path[] paths() {
            float[] a=ops;
            int i=LEVELS+3*101;
            Path[] result=new Path[(int)a[i++]];
            for (int k=0; k<result.length; k++) {
                Path path=result[k]=new Path();
                while (a[i]!=0) {
                    switch ((int)a[i++]) {
                    case 1: path.moveTo(a[i],a[i+1]); i+=2; break;
                    case 2: path.lineTo(a[i],a[i+1]); i+=2; break;
                    case 3: path.cubicTo(a[i],a[i+1],a[i+2],a[i+3],a[i+4],a[i+5]); i+=6; break;
                    case 4: path.quadTo(a[i],a[i+1],a[i+2],a[i+3]); i+=4; break;
                    case 5: path.close(); break;
                    case 6: path.addCircle(a[i],a[i+1],a[i+2],Path.Direction.CCW); i+=3; break;
                    case 7: path.addRoundRect(a[i],a[i+1],a[i+2],a[i+3],a[i+4],a[i+4],Path.Direction.CW);
                            i+=5; break;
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
            float[] a=ops;
            for (;;) {
                int op=(int)a[i++];
                switch (op) {
                case 0: return;
                case 1: p.setStyle(Paint.Style.FILL); break;
                case 2: p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(a[i++]); break;
                case 3: c.drawLine(a[i],a[i+1],a[i+2],a[i+3],p); i+=4; break;
                case 4: c.drawCircle(a[i],a[i+1],a[i+2],p); i+=3; break;
                case 5: c.drawRoundRect(a[i],a[i+1],a[i+2],a[i+3],a[i+4],a[i+4],p); i+=5; break;
                case 6: c.drawOval(a[i],a[i+1],a[i+2],a[i+3],p); i+=4; break;
                case 7: case 8:
                    c.drawArc(a[i],a[i+1],a[i+2],a[i+3],a[i+4],a[i+5],op==8,p); i+=6; break;
                case 9: c.drawPath(paths[(int)a[i++]],p); break;
                case 10: c.rotate(a[i++],center,center); break;
                case 11: p.setStrokeCap(Paint.Cap.BUTT); break;
                case 12: p.setStrokeCap(Paint.Cap.ROUND); break;
                case 13: c.translate(a[i++],0); break;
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
