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
        System.out.println("Looks, independent materials, widget textures and invalid inputs passed");
    }
}
