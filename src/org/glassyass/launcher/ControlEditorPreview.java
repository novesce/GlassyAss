// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.graphics.*;
import android.view.View;
import org.glassyass.launcher.ControlPanel.Presets;

// Read-only previews. Drawing the fixed controls keeps system actions out of editing.
final class ControlEditorPreview extends View {
    private static final String[] SYMBOLS = {"airplane","wifi","data","bluetooth","hotspot","sync",
        "music","previous","play","next","rotation","silent","brightness","volume"};
    private static final String[] LABELS = {"Unknown","30s","Screen timeout","Evening Light",
        "GlassyAss","1:20","-2:20","Airplane Mode","Off","Wi-Fi","Connected","Cellular Data","On",
        "Bluetooth","AirPods Pro","Personal Hotspot","2 Connections","Sync","On"};
    private static final int BOX=0, METER=1, ICON=2, TITLE=3, TEXT=4;
    private static native int plan(int[] out, int page, int width, int height, float density);
    private static native int background(int[] out, int[] grid, int height, float density);
    final int[] commands;
    // Themed drawables need individual bounds. Plain vectors use the plan directly.
    private final ControlGlyphs[] icons;
    private final Home h;
    static final String[] DESCRIPTIONS = {"Controls", "Music preview", "Network preview"};
    private final int page;
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);

    ControlEditorPreview(Home home, int page, int[] grid) {
        super(home);
        h = home;
        this.page = page;
        // Capacities for controls, music and network. The native packing
        // test covers all three, including both volume occurrences.
        int[] values = Presets.values;
        int count = values[Presets.PREVIEW_ICONS+page];
        icons = h.themed ? new ControlGlyphs[count] : null;
        commands = new int[values[Presets.PREVIEW_WORDS+page]+3*count];
        setImportantForAccessibility(values[Presets.PREVIEW_ACCESS+page]);
        int label = values[Presets.PREVIEW_LABEL+page];
        if (label != 0) setContentDescription(DESCRIPTIONS[label]);
        else if (grid != null) prepare(background(commands,grid,h.surface.getHeight(),h.density));
    }

    @Override protected void onSizeChanged(int w, int ht, int oldW, int oldH) {
        super.onSizeChanged(w,ht,oldW,oldH);
        if (page != 0) prepare(plan(commands,page,w,ht,h.density));
    }
    void prepare(int end) {
        if (icons == null) return;
        for (int j=0, i=commands[3]; i<end; j++) {
            int symbol=commands[i++], color=commands[i++];
            ControlGlyphs glyph=icons[j];
            if (glyph==null) {
                glyph=icons[j]=new ControlGlyphs(h,SYMBOLS[symbol]);
                glyph.setLevel(70);
                glyph.ink(color);
            }
            glyph.place(commands,i);
            i+=7;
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
                if (icons == null) ControlGlyphs.preview(c,commands,commands[3]+9*j);
                else icons[j].draw(c);
                ++j;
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
