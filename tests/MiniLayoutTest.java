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

    private static void viewPlans() {
        assert Weather.viewPlan(Float.NaN)==null;
        int[] prefix=new int[Weather.SCREEN];
        for (float density:new float[]{.5f,1,1.333f,2.625f,3.5f,6}) {
            int[] plan=Weather.viewPlan(density);
            Weather.rowSizes(density,prefix);
            assert Arrays.equals(prefix,Arrays.copyOf(plan,prefix.length));
            int start=Weather.SCREEN;
            assert plan[start+4]==plan.length;
            int at=plan[start];
            assert plan[at]==0 && plan[at+1]==-1 && plan[at+2]==1;
            int pad=plan[at+2*6+5]>>>4;
            assert plan[pad]==Math.round(20*density);
            int rows=0,days=0,readings=0;
            for (;at<plan[start+1];at+=6) {
                int role=plan[at+1], key=plan[at+2];
                if (role==17) {
                    assert key==83+rows++ && plan[at+3]==1 && plan[at+4]==Math.round(14*density);
                }
                if (role==-8) {
                    assert key==4+2*days++ && plan[at+5]==key+1 && plan[at+3]==0;
                }
                if (role>=0 && (plan[at+5]&2)!=0) readings++;
            }
            assert rows==24 && days==10 && readings==47;
            assert plan[plan[start+1]+6+1]==3 && plan[plan[start+2]+6+1]==2;
            assert plan[plan[start+3]+4*6+3]==Math.round(98*density);
        }
    }

    private static void photoPanels() {
        int[] state=new int[4];
        assert Gallery.panel(0,0,0,false,false,false,false,new int[3])==null;
        String[] labels=Gallery.panel(0,0,0,false,false,true,false,state);
        assert labels[3].equals("View photos") && state[0]==5 && state[2]==0;
        labels=Gallery.panel(1,1,2,true,false,true,false,state);
        assert labels[0].equals("1 photo · Selected only") && labels[1]==null && state[0]==0;
        labels=Gallery.panel(2,-1,0,true,true,false,false,state);
        assert labels[0]==null && labels[1].equals("Can’t load photos") && state[0]==4;
        labels=Gallery.panel(3,1,1,false,false,false,false,state);
        assert labels[0].equals("Zoom In") && Arrays.equals(state,new int[]{-7,8,1,9});
        assert Gallery.beginPhoto(new float[35],0,0)==0;
        for (int i=0;i<3;i++) for (int axis=0;axis<=2;axis++) {
            float[] frame=new float[36];
            frame[2]=640; frame[3]=480;
            float[] expected=frame.clone();
            expected[8]=-94; expected[9]=110;
            expected[10]=(i>0?1:0)|(i<2?2:0);
            expected[11]=axis;
            int movement=Gallery.photoFrame(expected,5,0,640,480);
            int target=Gallery.dragPhoto(frame,-94,110,640,480,i,3,axis);
            assert target==(movement==1?i+1:-2) && Arrays.equals(frame,expected);
            assert Gallery.beginPhoto(frame,3,-1)==235;
            assert frame[8]==expected[12] && frame[9]==expected[13] && frame[10]==1 && frame[11]==-1;
        }
    }

    public static void main(String[] args) {
        System.loadLibrary("glassyass");
        layouts();
        viewPlans();
        photoPanels();
        cityMask();
        System.out.println("Mini layouts, decoder choices, forecast bindings and sky mask passed");
    }
}
