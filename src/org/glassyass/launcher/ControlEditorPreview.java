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
    // Each drawing occurrence owns its bounds. Music has two volume glyphs.
    private final ControlGlyphs[] icons = new ControlGlyphs[30];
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
        for (int j=0, i=4; j<commands[3]; j++, i+=8) {
            if (commands[i]!=ICON) continue;
            ControlGlyphs glyph=icons[j];
            if (glyph==null) {
                glyph=icons[j]=new ControlGlyphs(h,SYMBOLS[commands[i+1]]);
                glyph.setLevel(70);
                glyph.ink(commands[i+6]);
            }
            glyph.setBounds(commands[i+2],commands[i+3],commands[i+4],commands[i+5]);
        }
    }
    private float px(int i) { return Float.intBitsToFloat(commands[i]); }

    @Override protected void onDraw(Canvas c) {
        if (commands[3]==0) return;
        if (page!=0) {
            c.translate(px(0),px(1));
            c.scale(px(2),px(2));
        }
        for (int j=0, i=4; j<commands[3]; j++, i+=8) {
            int op=commands[i], value=commands[i+1];
            switch (op) {
            case BOX:
            case METER:
                float x=px(i+2), y=px(i+3), right=px(i+4), bottom=px(i+5), size=px(i+6);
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
                icons[j].draw(c);
                break;
            case TITLE:
            case TEXT:
                paint.setColor(commands[i+7]);
                paint.setTypeface(op==TITLE ? h.art.bold : h.art.font);
                paint.setTextSize(px(i+6));
                c.drawText(LABELS[value],px(i+2),px(i+3),paint);
                break;
            }
        }
    }
}
