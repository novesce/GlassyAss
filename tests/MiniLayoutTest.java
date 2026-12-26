// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import java.util.Arrays;

// Compare the native activity layouts with the original Java expressions.
final class MiniLayoutTest {
    private static void layouts() {
        int[] gallery=new int[90], weather=new int[Weather.LAYOUT_SIZE], rows=new int[16];
        for (int dpi=80;dpi<=960;dpi++) {
            float density=dpi/160f;
            int sdk=26+dpi%11;
            Gallery.layoutPlan(density,sdk,gallery);
            for (int dp=0;dp<=84;dp++) assert gallery[dp]==Math.round(dp*density);
            assert gallery[85]==Math.round(340*density);
            assert gallery[86]==Math.min(384,Math.round(128*density));
            assert gallery[87]==2048;
            assert gallery[88]==(sdk>=29?1:0);
            assert gallery[89]==(sdk>=28?1:0);

            Weather.rowSizes(density,rows);
            Weather.rowSizes(density,weather);
            for (int i=0;i<16;i++) assert weather[i]==rows[i];
            for (int dp=0;dp<=124;dp++) assert weather[16+dp]==Math.round(dp*density);
        }
        int at=16+125;
        for (int i=0;i<24;i++,at+=4) {
            assert weather[at]==4+i && weather[at+1]==(i+1)*5+2;
            assert weather[at+2]==83+i && weather[at+3]==38+1+i;
        }
        for (int i=0;i<10;i++,at+=6) {
            assert weather[at]==28+i && weather[at+1]==(1+24+i)*5+2;
            assert weather[at+2]==63+i && weather[at+3]==73+i;
            assert weather[at+4]==4+2*i && weather[at+5]==5+2*i;
        }
        assert at==weather.length;
        int[] shortPlan=new int[89];
        Gallery.layoutPlan(2,28,shortPlan);
        Weather.rowSizes(2,shortPlan);
        for (int n:shortPlan) assert n==0;
    }

    private static void cityMask() {
        int n=8;
        String[] times=new String[n*34];
        double[] values=new double[n*166];
        for (int i=0;i<n;i++) {
            Arrays.fill(times,i*34,i*34+24,"2026-12-22T13:15");
            Arrays.fill(times,i*34+24,i*34+34,"2026-12-22");
            values[i*166+2]=i;
            values[i*166+3]=i==0?0:1;
        }
        times[5*34]=null;
        times[6*34+33]="invalid";
        int[] skies=new int[n+1];
        String[] cards=Weather.citySummaries(times,values,false,skies);
        assert cards.length==3*n;
        assert Arrays.equals(skies,new int[]{1,0,0,4,4,-1,-1,4,(1<<1)|1|(1<<4)});
        Arrays.fill(times,null);
        Weather.citySummaries(times,values,false,skies);
        for (int i=0;i<n;i++) assert skies[i]==-1;
        assert skies[n]==0;
        assert Weather.citySummaries(times,values,false,new int[n+2])==null;
        assert Weather.citySummaries(Arrays.copyOf(times,times.length-1),values,false,skies)==null;
    }

    public static void main(String[] args) {
        System.loadLibrary("glassyass");
        layouts();
        cityMask();
        System.out.println("Mini layouts, decoder choices, forecast bindings and sky mask passed");
    }
}
