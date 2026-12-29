// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.AlertDialog;
import android.widget.*;
import static org.glassyass.launcher.WidgetTile.*;

// Android owns scroll and accessibility. Geometry comes from grid_tray and
// the same widget display lists used by individual Home slots.
final class TodayPane extends SpringScroll {
    private static final int[] DEFAULTS={APPS,FORECAST,WEEK,BATTERY};
    private final Home home;
    private final LinearLayout stack;
    private final WidgetTile[] cards=new WidgetTile[DEFAULTS.length];
    private int cardHeight,gap;
    private float last=Float.NaN;

    TodayPane(Home h) {
        super(h);
        home=h;
        stack=h.column();
        setVerticalScrollBarEnabled(false);
        addView(stack,-1,-2);
    }

    void place(int[] tray) {
        FrameLayout.LayoutParams lp=(FrameLayout.LayoutParams)getLayoutParams();
        if (lp.width!=tray[8] || lp.height!=tray[9] || lp.leftMargin!=tray[6] || lp.topMargin!=tray[7]) {
            lp.width=tray[8];lp.height=tray[9];lp.leftMargin=tray[6];lp.topMargin=tray[7];
            setLayoutParams(lp);
            last=Float.NaN;
        }
        if (cardHeight==tray[10] && gap==tray[11]) return;
        cardHeight=tray[10];
        gap=tray[11];
        for (int i=0;i<cards.length;i++) {
            if(cards[i]==null) {
                int id=home.prefs.getInt("todayCard"+i,DEFAULTS[i]);
                install(i,valid(id)?id:DEFAULTS[i]);
            } else cards[i].setLayoutParams(params(i));
        }
    }
    private LinearLayout.LayoutParams params(int i) {
        LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,cardHeight);
        if(i>0) lp.topMargin=gap;
        return lp;
    }
    private void install(int i,int kind) {
        if(cards[i]!=null) stack.removeView(cards[i]);
        WidgetTile tile=cards[i]=new WidgetTile(home,2+i,kind);
        tile.setOnLongClickListener(v->{
            new AlertDialog.Builder(home.owner()).setTitle("Choose a Today widget")
                .setItems(NAMES,(dialog,index)->{
                    home.prefs.edit().putInt("todayCard"+i,TODAY-index).apply();
                    install(i,TODAY-index);
                }).show();
            return true;
        });
        stack.addView(tile,i,params(i));
    }
    void apps() {
        if (getVisibility()!=VISIBLE) return;
        for(WidgetTile tile:cards) if(tile!=null && tile.kind==APPS) tile.refresh(true);
    }
    void refresh(boolean resume) {
        if (getVisibility()!=VISIBLE) return;
        for(WidgetTile tile:cards) if(tile!=null) tile.refresh(resume);
    }
    void pauseTiles() {
        for(WidgetTile tile:cards) if(tile!=null) tile.pause();
    }
    void position(float page) {
        if(last==page) return;
        last=page;
        boolean show=page<1;
        if(show!=(getVisibility()==VISIBLE)) {
            setVisibility(show?VISIBLE:INVISIBLE);
            // Do provider work outside dispatchDraw and only on the first spread.
            post(()->{
                if(!isAttachedToWindow()) return;
                if(home.active && getVisibility()==VISIBLE) refresh(true);
                else pauseTiles();
            });
        }
        if(show) {
            setTranslationX(-page*home.surface.getWidth());
            setAlpha(1-Math.abs(page));
        }
    }
}
