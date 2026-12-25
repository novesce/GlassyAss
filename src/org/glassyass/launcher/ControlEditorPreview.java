// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.graphics.*;
import android.view.View;
import java.util.HashMap;

// Read-only previews. Drawing the fixed controls keeps system actions out of editing.
final class ControlEditorPreview extends View {
    private static final int GLASS = 0x33efefef;
    private static final String[] NETWORK = {"airplane","wifi","data","bluetooth","hotspot","sync"};
    private static final String[] NAMES = {"Airplane Mode","Wi-Fi","Cellular Data","Bluetooth","Personal Hotspot","Sync"};
    private static final String[] STATES = {"Off","Connected","On","AirPods Pro","2 Connections","On"};
    private static final int[] COLORS = {0x44ffffff,0xff102dd0,0xff287925,0xff102dd0,0xff287925,0xff102dd0};
    private final Home h;
    private final int page;
    private final int[] grid;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final HashMap<String, ControlGlyphs> icons = new HashMap<>();

    ControlEditorPreview(Home home, int page, int[] grid) {
        super(home);
        h = home;
        this.page = page;
        this.grid = grid;
        setImportantForAccessibility(page == 0 ? IMPORTANT_FOR_ACCESSIBILITY_NO : IMPORTANT_FOR_ACCESSIBILITY_YES);
        if (page != 0) setContentDescription(page == 1 ? "Music preview" : "Network preview");
    }
    private void box(Canvas c, float x, float y, float w, float ht, float r, int color) {
        paint.setColor(color);
        c.drawRoundRect(x, y, x+w, y+ht, r, r, paint);
    }
    private void icon(Canvas c, String key, float cx, float cy, float size) {
        ControlGlyphs glyph = icons.computeIfAbsent(key, k -> new ControlGlyphs(h,k));
        glyph.setLevel(70);
        int x = Math.round(cx - size/2), y = Math.round(cy - size/2), d = Math.round(size);
        glyph.setBounds(x, y, x+d, y+d);
        glyph.draw(c);
    }
    private void label(Canvas c, String name, float x, float y, float size, boolean bold) {
        paint.setColor(bold ? Color.WHITE : 0xcfffffff);
        paint.setTypeface(bold ? h.art.bold : h.art.font);
        paint.setTextSize(size);
        c.drawText(name, x, y, paint);
    }
    private void bubble(Canvas c, String key, float cx, float cy, float d, int color) {
        box(c, cx-d/2, cy-d/2, d, d, d/2, color);
        icon(c, key, cx, cy, d*.52f);
    }
    private void meter(Canvas c, float x, float y, float w, float ht, float fraction, String id) {
        box(c,x,y,w,ht,w/2,0x55000000);
        c.save();
        c.clipRect(x,y+ht*(1-fraction),x+w,y+ht);
        box(c,x,y,w,ht,w/2,0xe0ffffff);
        c.restore();
        ControlGlyphs symbol = icons.computeIfAbsent(id, k -> new ControlGlyphs(h,k));
        symbol.ink(id.equals("brightness") ? 0xffffd60a : 0xff64d2ff);
        icon(c,id,x+w/2,y+ht-w*.52f,w*.45f);
    }
    private void transport(Canvas c, float x, float y, float width) {
        icon(c,"previous",x+width*.22f,y,width*.13f);
        icon(c,"play",x+width*.5f,y,width*.15f);
        icon(c,"next",x+width*.78f,y,width*.13f);
    }
    private void main(Canvas c) {
        float x = grid[0], y = grid[1], s = grid[2], b = grid[3], gap = grid[4], step = s+gap;
        box(c,x,y,b,b,b*.23f,GLASS);
        bubble(c,"airplane",x+b*.28f,y+b*.28f,b*.37f,0xd9ca4d02);
        bubble(c,"data",x+b*.72f,y+b*.28f,b*.37f,0xd9237d12);
        bubble(c,"wifi",x+b*.28f,y+b*.72f,b*.37f,0xd90020d3);
        bubble(c,"bluetooth",x+b*.72f,y+b*.72f,b*.37f,GLASS);
        float music = x+b+gap;
        box(c,music,y,b,b,b*.23f,GLASS);
        box(c,music+b*.11f,y+b*.1f,b*.32f,b*.32f,b*.07f,GLASS);
        icon(c,"music",music+b*.27f,y+b*.26f,b*.18f);
        label(c,"Unknown",music+b*.11f,y+b*.59f,b*.095f,true);
        transport(c,music,y+b*.79f,b);
        y += b+gap;
        bubble(c,"rotation",x+s/2,y+s/2,s,GLASS);
        bubble(c,"silent",x+step+s/2,y+s/2,s,GLASS);
        meter(c,x+2*step,y,s,b,.2f,"brightness");
        meter(c,x+3*step,y,s,b,.4f,"volume");
        y += b-s;
        box(c,x,y,b,s,s/2,GLASS);
        label(c,"30s",x+s*.39f,y+s*.45f,s*.23f,true);
        label(c,"Screen timeout",x+s*.39f,y+s*.72f,s*.18f,false);
    }
    @Override protected void onDraw(Canvas c) {
        if (page == 0) {
            main(c);
            return;
        }
        float top = h.dp(64), height = getHeight()-top-h.dp(12);
        if (height <= 0) return;
        float width = Math.min(getWidth()-h.dp(80),height/(page == 1 ? 1.69f : 1.41f));
        if (width <= 0) return;
        c.translate((getWidth()-width)/2,top+(height-width*(page == 1 ? 1.69f : 1.41f))/2);
        c.scale(width/300,width/300);
        if (page == 2) {
            for (int i = 0; i < NETWORK.length; i++) {
                float y = i*72;
                box(c,0,y,300,62,31,GLASS);
                bubble(c,NETWORK[i],31,y+31,38,COLORS[i]);
                label(c,NAMES[i],55,y+26,13,true);
                label(c,STATES[i],55,y+44,13,false);
            }
            return;
        }
        box(c,0,0,300,506,30,GLASS);
        // Original abstract cover.
        box(c,16,16,268,268,26,0xff4a3879);
        box(c,37,52,184,184,92,0xffed907e);
        box(c,90,103,169,156,78,0xff2c6593);
        icon(c,"music",156,154,85);
        label(c,"Evening Light",18,322,16,true);
        label(c,"GlassyAss",18,343,13,false);
        box(c,18,359,264,6,3,GLASS);
        box(c,18,359,81,6,3,-1);
        label(c,"1:20",18,383,11,false);
        label(c,"-2:20",253,383,11,false);
        transport(c,12,422,276);
        icon(c,"volume",25,475,16);
        box(c,45,472,218,6,3,GLASS);
        box(c,45,472,63,6,3,-1);
        icon(c,"volume",278,475,20);
    }
}
