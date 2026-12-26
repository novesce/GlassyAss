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
    private static native int plan(int[] out, int[] grid, int page, int width, int height, float density);
    final int[] commands;
    // Each drawing occurrence owns its bounds. Music has two volume glyphs.
    private final ControlGlyphs[] icons;
    private final Home h;
    private final int page;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);

    ControlEditorPreview(Home home, int page, int[] grid) {
        super(home);
        h = home;
        this.page = page;
        // Capacities for controls, music and network. The native packing
        // test covers all three, including both volume occurrences.
        commands = new int[page == 0 ? 195 : page == 1 ? 130 : 202];
        icons = new ControlGlyphs[page == 0 ? 12 : 6];
        setImportantForAccessibility(page == 0 ? IMPORTANT_FOR_ACCESSIBILITY_NO : IMPORTANT_FOR_ACCESSIBILITY_YES);
        if (page != 0) setContentDescription(page == 1 ? "Music preview" : "Network preview");
        else if (grid != null) prepare(plan(commands,grid,0,0,0,h.density));
    }

    @Override protected void onSizeChanged(int w, int ht, int oldW, int oldH) {
        super.onSizeChanged(w,ht,oldW,oldH);
        if (page != 0) prepare(plan(commands,null,page,w,ht,h.density));
    }
    void prepare(int end) {
        for (int j=0, i=commands[3]; i<end; j++) {
            int symbol=commands[i++], color=commands[i++];
            ControlGlyphs glyph=icons[j];
            if (glyph==null) {
                glyph=icons[j]=new ControlGlyphs(h,SYMBOLS[symbol]);
                glyph.setLevel(70);
                glyph.ink(color);
            }
            glyph.setBounds(commands[i++],commands[i++],commands[i++],commands[i++]);
        }
    }
    private float px(int i) { return Float.intBitsToFloat(commands[i]); }

    @Override protected void onDraw(Canvas c) {
        if (commands[3]<=4) return;
        if (page!=0) {
            c.translate(px(0),px(1));
            c.scale(px(2),px(2));
        }
        for (int j=0, i=4; i<commands[3];) {
            int op=commands[i++];
            switch (op) {
            case BOX:
            case METER:
                paint.setColor(commands[i++]);
                float x=px(i++), y=px(i++), right=px(i++), bottom=px(i++), size=px(i++);
                c.drawRoundRect(x,y,right,bottom,size,size,paint);
                if (op==METER) {
                    c.save();
                    c.clipRect(x,px(i++),right,bottom);
                    paint.setColor(0xe0ffffff);
                    c.drawRoundRect(x,y,right,bottom,size,size,paint);
                    c.restore();
                }
                break;
            case ICON:
                icons[j++].draw(c);
                break;
            case TITLE:
            case TEXT:
                int value=commands[i++];
                paint.setColor(commands[i++]);
                paint.setTypeface(op==TITLE ? h.art.bold : h.art.font);
                paint.setTextSize(px(i++));
                c.drawText(LABELS[value],px(i++),px(i++),paint);
                break;
            }
        }
    }
}
