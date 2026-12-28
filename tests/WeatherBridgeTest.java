// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import java.util.Arrays;

// Include weather_plan{,_jni}.c alongside Mini in the host bridge library.
final class WeatherBridgeTest {
    public static void main(String[] args) {
        System.loadLibrary("glassyass");
        float[] motion=new float[13];
        Weather.motionFrame(1,0,500,2,true,motion);
        assert Arrays.equals(Arrays.copyOf(motion,8),new float[]{1,1,0,1,1,1,1,1});
        Weather.motionFrame(1,501,500,2,true,motion);
        assert motion[0]==0 && motion[2]==1;
        Weather.motionFrame(.48f,0,0,2,true,motion);
        assert motion[4]>motion[5] && motion[5]>motion[6] && motion[7]==0;
        assert Arrays.equals(Weather.currentTile("Kyoto",-2.5f,0,true,false,0,900000),
            new String[]{"Kyoto","-3°","Saved forecast"});
        assert Weather.currentTile("Kyoto",Float.NaN,0,true,true,0,0)==null;
        assert Weather.currentTile("Kyoto",15,0,true,true,0,0)[1].equals("59°");
        double[] spring={.2,5,1};
        assert SpringMotion.step(spring,0,16666667,0) && spring[0]>.2 && spring[1]>0;
        double[] list={40,0,0,0};
        assert SpringMotion.scroll(list,1,500,800,2000,true,0,0);
        assert SpringMotion.scroll(list,2,0,800,2000,true,16666667,0) && list[0]>40;
        assert !SpringMotion.step(list,0,16666667,0);
        int[] screen=new int[Weather.SCREEN];
        Weather.rowSizes(2,screen);
        int[] sp={34,16,24,19,15,15,42,14,24,32,19,13,13,34,94,21,18,12,18,16,14,16,17};
        for (int i=0;i<sp.length;i++) {
            int at=Weather.TYPE+i*2;
            assert (screen[at]&255)==sp[i] && screen[at+1]!=0;
        }
        assert screen[Weather.TYPE]==(34|256) && screen[Weather.PAINT+8]==0xffffd655;
        int[] sizes=new int[16];
        float[] units={33,30,36,14,61,112,64,28,30,47,49,52,20,5,3,.5f};
        for (int dpi=80;dpi<=960;dpi++) {
            float density=dpi/160f;
            Weather.rowSizes(density,sizes);
            Weather.motionFrame(.81f,501,500,density,false,motion);
            assert motion[2]==0 && motion[8]==-Math.round(density*9);
            assert motion[9]==Math.round(density*18)*(1-.81f);
            for(int k=0;k<3;k++) assert motion[k+10]==Math.round((28+12*k)*density)*(1-motion[k+4]);
            for (int i=0;i<sizes.length;i++) {
                int expected=Math.round(units[i]*density);
                if (i==0) expected=Math.min(expected,112);
                if (i==15) expected=Math.max(1,expected);
                assert sizes[i]==expected;
            }
        }
        String[] times=new String[8*34];
        double[] values=new double[8*166];
        for (int i=0;i<8;i++) {
            Arrays.fill(times,i*34,i*34+24,"2026-12-22T13:15");
            Arrays.fill(times,i*34+24,i*34+34,"2026-12-22");
            values[i*166]=i-4.5;
            values[i*166+2]=i;
            values[i*166+3]=i==0?0:1;
        }
        times[4*34]=null;
        times[5*34+33]="2026-02-29";
        values[6*166+122]=Double.NaN;
        int[] skies=new int[8];
        String[] cards=Weather.citySummaries(times,values,false,skies);
        assert Arrays.equals(skies,new int[]{1,0,0,4,-1,-1,-1,4});
        assert cards[0].equals("Clear") && cards[1].equals("-5°") && cards[2].equals("H:0° L:0°");
        assert cards[3].equals("Mostly Sunny") && cards[6].equals("Partly Cloudy");
        for (int i=12;i<21;i++) assert cards[i]==null;
        assert cards[22].equals("3°");
        cards=Weather.citySummaries(times,values,true,skies);
        assert cards[22].equals("37°") && cards[23].equals("H:32° L:32°");
        assert Weather.citySummaries(times,new double[165],false,skies)==null;
        double[] raw=Arrays.copyOf(values,166);
        for (int i=129;i<166;i+=4) raw[i]=4;
        for (int i=9;i<126;i+=5) raw[i]=42;
        int[] plan=new int[179], expected=new int[179];
        String[] labels=Mini.weatherReport(raw,false,0,0,plan);
        String[] original=labels.clone();
        for (boolean unit:new boolean[]{true,false}) {
            assert Mini.weatherUnits(raw,unit,0,899999,plan,labels);
            assert Arrays.equals(labels,Mini.weatherReport(raw,unit,0,899999,expected));
            assert Arrays.equals(plan,expected);
            for (int i=0;i<labels.length;i++)
                if (i==0 || (i>=4 && i<38) || i>=83) assert labels[i]==original[i];
        }
        assert !Mini.weatherUnits(raw,true,0,900000,plan,labels);
        assert Arrays.equals(labels,original) && Arrays.equals(plan,expected);
        assert !Mini.weatherUnits(raw,true,0,10,plan,new String[0]);
        System.out.println("Weather city batch, invalid cache isolation and Java density parity passed");
    }
}
