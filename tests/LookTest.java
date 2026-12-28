// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;
import static org.glassyass.launcher.Look.*;
import java.util.Arrays;

public final class LookTest {
    private static void roundTrip(Look l) {
        Look decoded=Look.read(l.encode());
        assert decoded!=null && Arrays.equals(l.v,decoded.v);
    }
    public static void main(String[] args) {
        assert colors.length==DIAL-INK;
        assert patterns.length==IMAGE+1;
        assert finishes.length==CLAY+1;
        assert Look.read(null)==null && Look.read("GA1,x")==null;
        for(int p=0;p<presets.length;p++) roundTrip(Look.preset(p));
        Look original=new Look(), draft=original.copy();
        int[] modes={GLASS,CLAY,METAL,PEARL,GRADIENT,MATTE}, textures={0,3,9,6,11,1};
        for(int k=0;k<modes.length;k++) {
            Look quick=original.finishRecipe(LEFT,k);
            assert quick.get(LEFT,MODE)==modes[k] && quick.get(LEFT,PATTERN)==textures[k];
            assert quick.get(LEFT,DEPTH)==(k==2?45:20) && original.linked(LEFT);
            Look applied=quick.copySurfaces(LEFT,(1<<ALL)|(1<<FOLDERS)|(1<<DOCK));
            assert !applied.linked(DOCK) && !applied.linked(FOLDERS) && applied.linked(RIGHT);
            for(int i=0;i<STRIDE;i++) assert applied.get(DOCK,i)==quick.get(LEFT,i)
                && applied.get(ALL,i)==quick.get(LEFT,i) && applied.get(RIGHT,i)==quick.get(LEFT,i);
            roundTrip(applied);
        }
        draft.finish(ALL,GLASS);
        draft.set(ALL,TINT,0xff0aefbb);
        draft.set(ALL,PIGMENT,0xffac5623);
        draft.set(RIGHT,PATTERN,IMAGE);
        draft.set(RIGHT,PHOTO,Integer.MAX_VALUE);
        draft.set(ALL,TINT,0xff00babe);
        assert draft.get(RIGHT,TINT)==0xff0aefbb && draft.get(LEFT,TINT)==0xff00babe;
        assert draft.get(LEFT,PHOTO)==0 && draft.get(RIGHT,PIGMENT)==0xffac5623;
        assert original.get(RIGHT,MODE)==ORIGINAL;
        assert original.settingsInk(123)==123 && original.settingsBg(PANEL,12)==12;
        draft.v[CARD]=0xff101020;
        assert draft.settingsInk(0xff000000)==0xffffffff;
        assert draft.settingsBg(PANEL,0xffffffff)!=0xffffffff;
        draft.v[TEXT]=0xffaaaaaa;
        assert draft.settingsInk(0xff000000)==0xffaaaaaa;
        roundTrip(draft);
        draft.link(RIGHT);
        assert draft.get(RIGHT,PHOTO)==0 && draft.get(RIGHT,TINT)==0xff00babe;
        for(int a=0;a<surfaces.length;a++) for(int m=0;m<finishes.length;m++) {
            draft.finish(a,m);
            draft.set(a,PATTERN,m);
            draft.set(a,EDGE,0xffffffff);
            draft.set(a,LIGHT,0xff935515);
            draft.set(a,PHOTO,Integer.MAX_VALUE);
            roundTrip(draft);
        }
        for(int k=INK;k<DIAL;k++) draft.v[k]=0xff000000;
        roundTrip(draft);
        assert Look.read(draft.encode()+",1")==null;
        draft.v[UP]=7;
        assert Look.read(draft.encode())==null;
        draft.v[UP]=0;
        draft.set(MENU,GRAIN,0);
        assert Look.read(draft.encode())==null;
        History log=new History();
        Look live=new Look();
        for(int n=0;n<81;n++) { log.mark(live); live.v[WASH]=n+1; }
        for(int n=80;n>=41;n--) { log.restore(live,false); assert live.v[WASH]==n; }
        assert !log.canUndo() && log.canRedo();
        for(int n=42;n<=81;n++) { log.restore(live,true); assert live.v[WASH]==n; }
        assert log.canUndo() && !log.canRedo();
        log.restore(live,false); log.mark(live); live.v[WASH]=7;
        assert !log.canRedo();
        log.restore(live,false); assert live.v[WASH]==80;
        live.picture(DOCK,7); live.texture(DOCK,5);
        assert live.get(DOCK,GRAIN)==32 && live.get(DOCK,DEPTH)==50;
        live.linkAll(); assert live.linked(DOCK);
        live.v[UP]=4; live.v[FRAME]=2; live.v[SIZE]=110;
        for(Look style:live.styles()) {
            assert style.v[UP]==4 && style.v[FRAME]==2 && style.v[SIZE]==110;
            roundTrip(style);
        }
        System.out.println("Looks, independent materials, widget textures and invalid inputs passed");
    }
}
