// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.graphics.*;
import android.graphics.drawable.Drawable;

// Original 24-unit artwork. The level on the meters is a percentage.
final class ControlGlyphs extends Drawable {
    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Path path = new Path();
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
        invalidateSelf();
        return true;
    }
    @Override public void setAlpha(int alpha) { p.setAlpha(alpha); invalidateSelf(); }
    @Override public int getAlpha() { return p.getAlpha(); }
    @Override public void setColorFilter(ColorFilter filter) { p.setColorFilter(filter); invalidateSelf(); }
    @Override public int getOpacity() { return PixelFormat.TRANSLUCENT; }
    private void stroke(float width) { p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(width); }
    private void fill() { p.setStyle(Paint.Style.FILL); }
    private void line(Canvas c, float a, float b, float x, float y) { c.drawLine(a,b,x,y,p); }
    private void triangle(Canvas c, float x, float y, float w, float h) {
        path.rewind();
        path.moveTo(x,y);
        path.lineTo(x+w,y+h/2);
        path.lineTo(x,y+h);
        path.close();
        c.drawPath(path,p);
    }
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
        stroke(2);
        path.rewind();
        int n = getLevel();
        switch (id) {
        case "plus":
            line(c,3,12,21,12); line(c,12,3,12,21); break;
        case "favorites":
            fill();
            path.moveTo(12,22); path.cubicTo(8,19,1,14,1,8);
            path.cubicTo(1,2,8,0,12,6); path.cubicTo(16,0,23,2,23,8);
            path.cubicTo(23,14,16,19,12,22); c.drawPath(path,p); break;
        case "airplane":
            fill();
            path.moveTo(1,9); path.lineTo(4,9); path.lineTo(7,11); path.lineTo(10,11);
            path.lineTo(7,2); path.lineTo(10,2); path.lineTo(16,10);
            path.cubicTo(20,10,23,10,23,12); path.cubicTo(23,14,20,14,16,14);
            path.lineTo(10,22); path.lineTo(7,22); path.lineTo(10,13);
            path.lineTo(7,13); path.lineTo(4,15); path.lineTo(1,15); path.lineTo(2,12);
            path.close(); c.drawPath(path,p); break;
        case "page_network": case "network": case "data":
            stroke(2.2f);
            c.drawArc(1,1,23,23,141,78,false,p); c.drawArc(1,1,23,23,-39,78,false,p);
            c.drawArc(5,5,19,19,146,68,false,p); c.drawArc(5,5,19,19,-34,68,false,p);
            line(c,12,11,12,22); fill(); c.drawCircle(12,11,2.7f,p); break;
        case "wifi":
            stroke(3); p.setStrokeCap(Paint.Cap.BUTT);
            for (int r=8; r<=18; r+=5) c.drawArc(12-r,22-r,12+r,22+r,230,80,false,p);
            p.setStrokeCap(Paint.Cap.ROUND); fill();
            c.drawArc(7,17,17,27,230,80,true,p); break;
        case "bluetooth":
            path.moveTo(5,6); path.lineTo(17,17); path.lineTo(11,22); path.lineTo(11,2);
            path.lineTo(17,7); path.lineTo(5,18); c.drawPath(path,p); break;
        case "sync":
            for(int i=0;i<2;i++){
                c.drawArc(3,3,21,21,193,145,false,p);
                line(c,21,3,21,10); line(c,21,10,15,9); c.rotate(180,12,12);
            } break;
        case "hotspot":
            c.rotate(-40,12,12); c.drawRoundRect(0,7,14,17,5,5,p);
            c.drawRoundRect(10,7,24,17,5,5,p); line(c,7,12,17,12); break;
        case "rotation": case "rotate":
            c.drawArc(1.5f,1.5f,22.5f,22.5f,292,317,false,p);
            line(c,6,1,9,3); line(c,9,3,6,6);
            c.drawRoundRect(9,7,15,14,3,3,p); fill(); c.drawRoundRect(7,11,17,18,2,2,p); break;
        case "silent": case "dnd": case "focus":
            fill(); path.moveTo(4,17); path.cubicTo(8,12,3,4,12,3);
            path.cubicTo(21,4,16,12,20,17); path.quadTo(21,19,18,19); path.lineTo(6,19);
            path.quadTo(3,19,4,17); c.drawPath(path,p); c.drawCircle(12,3,1.8f,p);
            c.drawArc(9,18,15,23,0,180,true,p); stroke(2.2f); line(c,2,2,22,22); break;
        case "previous": case "next":
            if(id.equals("previous")) c.rotate(180,12,12);
            fill(); triangle(c,1,4,11,16); triangle(c,11,4,12,16); break;
        case "play": fill(); triangle(c,5,2,16,20); break;
        case "pause":
            fill(); c.drawRoundRect(4,2,10,22,1,1,p); c.drawRoundRect(14,2,20,22,1,1,p); break;
        case "page_music": case "music":
            fill(); c.drawOval(2,15,10,22,p); c.drawOval(14,12,22,19,p);
            stroke(2); line(c,9,18,9,5); line(c,21,16,21,2);
            stroke(4); line(c,10,6,20,3.5f); break;
        case "brightness":
            fill(); c.drawCircle(12,12,5,p); stroke(1.6f);
            if(n>0) for(int i=0;i<8;i++){
                line(c,12,4.6f,12,4.6f-.04f*n); c.rotate(45,12,12);
            } break;
        case "sound": case "volume":
            c.translate(n==0?4:n<45?2:0,0); fill();
            path.moveTo(1,9); path.lineTo(5,9); path.lineTo(10,4); path.lineTo(10,20);
            path.lineTo(5,15); path.lineTo(1,15); path.close(); c.drawPath(path,p);
            stroke(1.65f);
            if(n==0) line(c,-1,4,15,20);
            for(int i=0;i<3 && n>i*33;i++){
                int r=5+3*i;
                c.drawArc(10-r,12-r,10+r,12+r,-41,82,false,p);
            } break;
        case "flash": case "torch": case "flashlight":
            fill(); c.drawRoundRect(6,1,18,4,1,1,p);
            path.moveTo(6,5); path.lineTo(18,5); path.lineTo(15,10); path.lineTo(15,22);
            path.lineTo(9,22); path.lineTo(9,10); path.close();
            path.addCircle(12,12,1.55f,Path.Direction.CCW); c.drawPath(path,p); break;
        case "alarm": case "clock": case "timer":
            c.drawCircle(12,13,9,p); line(c,10,1,14,1); line(c,19,6,21,4);
            line(c,12,13,15,7); fill(); c.drawCircle(12,13,1.7f,p); break;
        case "calculator": case "calc":
            c.drawRoundRect(4,2,20,22,3,3,p); fill(); c.drawRoundRect(7,5,17,9,1,1,p);
            for(int j=12;j<20;j+=3) for(int i=8;i<=16;i+=4) c.drawCircle(i,j,1.2f,p); break;
        case "camera":
            fill(); path.addRoundRect(1,6,23,21,3,3,Path.Direction.CW);
            path.addCircle(12,13.5f,4.5f,Path.Direction.CCW); c.drawPath(path,p);
            c.drawRoundRect(7,3,17,8,2,2,p); break;
        case "record": case "screen_record": case "screenrecord":
            c.drawCircle(12,12,10,p); fill(); c.drawCircle(12,12,6.7f,p); break;
        case "screenshot":
            for(int i=0;i<4;i++){
                line(c,2,8,2,3); line(c,2,3,7,3); c.rotate(90,12,12);
            } c.drawRoundRect(7,8,17,16,1,1,p); break;
        case "battery": case "saver":
            stroke(1.6f); c.drawRoundRect(1,6,20,18,3,3,p); line(c,23,10,23,14);
            fill(); c.drawRoundRect(3,8,3+15*n/100f,16,1,1,p); break;
        case "voice": case "microphone": case "recorder":
            fill(); c.drawRoundRect(8,1,16,15,4,4,p); stroke(2);
            c.drawArc(5,5,19,18,0,180,false,p); line(c,12,18,12,22); line(c,9,22,15,22); break;
        case "appearance": case "dark": case "dark_mode":
            c.drawCircle(12,12,10,p); fill(); c.drawArc(2,2,22,22,90,180,true,p); break;
        case "night": case "night_shift": case "nightlight":
            fill(); path.moveTo(15,2); path.cubicTo(4,1,-1,15,8,21);
            path.cubicTo(15,25,22,19,22,15); path.cubicTo(14,18,9,8,15,2);
            c.drawPath(path,p); break;
        case "note": case "notes":
            c.drawRoundRect(3,2,21,22,3,3,p); line(c,4,8,20,8); line(c,7,12,17,12);
            line(c,7,16,14,16); break;
        case "settings":
            stroke(3); c.drawCircle(12,12,7.4f,p);
            for(int i=0;i<10;i++){line(c,12,2,12,4);c.rotate(36,12,12);}
            stroke(1.6f); c.drawCircle(12,12,3.4f,p); break;
        case "location":
            fill(); path.moveTo(2,11);path.lineTo(22,2);path.lineTo(13,22);path.lineTo(11,13);
            path.close(); c.drawPath(path,p); break;
        default:
            fill(); for(int i=0;i<4;i++){c.drawRoundRect(2,2,11,11,2,2,p);c.rotate(90,12,12);}
        }
        c.restore();
    }
}
