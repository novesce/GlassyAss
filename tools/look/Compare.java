// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;
import java.util.Arrays;
import java.util.Random;
import static org.glassyass.launcher.Look.*;

final class Compare {
    private static int checks;
    static void same(OldLook a,Look b) {
        assert Arrays.equals(a.v,b.v);
        assert a.encode().equals(b.encode());
        assert Arrays.equals(a.v,Look.read(a.encode()).v);
        for(int i=0;i<surfaces.length;i++)
            for(boolean fallback:new boolean[]{true,false})
                assert a.darkSurface(i,fallback)==b.darkSurface(i,fallback);
        for(int ink:new int[]{0xff121721,0xfff3f4ff}) {
            assert a.settingsInk(ink)==b.settingsInk(ink);
            assert a.settingsBg(CARD,ink)==b.settingsBg(CARD,ink);
            assert a.settingsBg(PANEL,ink)==b.settingsBg(PANEL,ink);
        }
        checks++;
    }
    public static void main(String[] args) {
        Random r=new Random(42);
        for(int i=0;i<presets.length;i++) {
            OldLook a=OldLook.preset(i);
            Look b=Look.preset(i);
            same(a,b);
            for(int j=0;j<400;j++) {
                int area=r.nextInt(surfaces.length), mode=r.nextInt(finishes.length);
                int c=0xff000000|r.nextInt(), field=new int[]{TINT,END,EDGE,LIGHT,PIGMENT}[j%5];
                int key=INK+r.nextInt(DIAL-INK);
                a.v[key]=b.v[key]=c;
                if(j%7==0) { a.link(area); b.link(area); }
                else {
                    a.finish(area,mode); b.finish(area,mode);
                    a.set(area,field,c); b.set(area,field,c);
                    int o=r.nextInt(101); a.set(area,OPACITY,o); b.set(area,OPACITY,o);
                }
                same(a,b);
                if(j%20==0) {
                    Look[] finishes=b.materials(area);
                    for(int m=0;m<finishes.length;m++) {
                        OldLook ref=a.copy(); ref.finish(area,m); same(ref,finishes[m]);
                    }
                    Look[] patterns=b.textures(area);
                    for(int k=0;k<patterns.length;k++) {
                        OldLook ref=a.copy(); ref.set(area,PATTERN,k);
                        ref.set(area,DEPTH,85); ref.set(area,GRAIN,30); same(ref,patterns[k]);
                    }
                }
                String s=a.encode();
                int cut=r.nextInt(s.length());
                for(String n:new String[]{"","1","-2147483649","2147483648","-","+",",","٠","x"}) {
                    String edited=s.substring(0,cut)+n+s.substring(cut+1);
                    OldLook left=OldLook.read(edited);
                    Look right=Look.read(edited);
                    assert (left==null)==(right==null) && (left==null || Arrays.equals(left.v,right.v));
                }
            }
        }
        System.out.println(checks+" reference snapshots plus 25200 import mutations passed");
    }
}
