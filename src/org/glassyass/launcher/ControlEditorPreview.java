// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.graphics.*;
import android.view.View;

// Read-only previews. Drawing the fixed controls keeps system actions out of editing.
final class ControlEditorPreview extends View {
    private static final String[] SYMBOLS = {"airplane","wifi","data","bluetooth","hotspot","sync",
        "music","previous","play","next","rotation","silent","brightness","volume"};
    private static final String[] LABELS = {"Unknown","30s","Screen timeout","Evening Light",
        "GlassyAss","1:20","-2:20","Airplane Mode","Off","Wi-Fi","Connected","Cellular Data","On",
        "Bluetooth","AirPods Pro","Personal Hotspot","2 Connections","Sync","On"};
    private static final int BOX=0, METER=1, ICON=2, TITLE=3, TEXT=4;
    private static native void plan(int[] out, int[] grid, int page, int width, int height, float density);
    private final int[] commands = new int[4 + 8*30]; // control_preview
    private final ControlGlyphs[] icons = new ControlGlyphs[SYMBOLS.length];
    private final Home h;
    private final int page;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);

    ControlEditorPreview(Home home, int page, int[] grid) {
        super(home);
        h = home;
        this.page = page;
        setImportantForAccessibility(page == 0 ? IMPORTANT_FOR_ACCESSIBILITY_NO : IMPORTANT_FOR_ACCESSIBILITY_YES);
        if (page != 0) setContentDescription(page == 1 ? "Music preview" : "Network preview");
        else if (grid != null) layoutControls(grid);
    }

    // Board coordinates can change even when the View's own bounds stay fixed.
    void layoutControls(int[] grid) {
        prepare(grid,0,0);
        invalidate();
    }
    @Override protected void onSizeChanged(int w, int ht, int oldW, int oldH) {
        super.onSizeChanged(w,ht,oldW,oldH);
        if (page != 0) prepare(null,w,ht);
    }
    private void prepare(int[] grid, int w, int ht) {
        plan(commands,grid,page,w,ht,h.density);
        for (int i=4; i<4+8*commands[3]; i+=8) {
            if (commands[i]!=ICON) continue;
            int id=commands[i+1];
            if (icons[id]!=null) continue;
            ControlGlyphs glyph=icons[id]=new ControlGlyphs(h,SYMBOLS[id]);
            glyph.setLevel(70);
            if (id==12) glyph.ink(0xffffd60a);
            if (id==13 && page==0) glyph.ink(0xff64d2ff);
        }
    }
    private float px(int i) { return Float.intBitsToFloat(commands[i]); }

    @Override protected void onDraw(Canvas c) {
        if (commands[3]==0) return;
        if (page!=0) {
            c.translate(px(0),px(1));
            c.scale(px(2),px(2));
        }
        for (int i=4; i<4+8*commands[3]; i+=8) {
            int op=commands[i], value=commands[i+1];
            float x=px(i+2), y=px(i+3), right=px(i+4), bottom=px(i+5), size=px(i+6);
            switch (op) {
            case BOX:
            case METER:
                paint.setColor(value);
                c.drawRoundRect(x,y,right,bottom,size,size,paint);
                if (op==METER) {
                    c.save();
                    c.clipRect(x,px(i+7),right,bottom);
                    paint.setColor(0xe0ffffff);
                    c.drawRoundRect(x,y,right,bottom,size,size,paint);
                    c.restore();
                }
                break;
            case ICON:
                ControlGlyphs glyph=icons[value];
                glyph.setBounds((int)x,(int)y,(int)right,(int)bottom);
                glyph.draw(c);
                break;
            case TITLE:
            case TEXT:
                paint.setColor(op==TITLE ? Color.WHITE : 0xcfffffff);
                paint.setTypeface(op==TITLE ? h.art.bold : h.art.font);
                paint.setTextSize(size);
                c.drawText(LABELS[value],x,y,paint);
                break;
            }
        }
    }
}
