// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import java.util.Arrays;
import java.util.Locale;

final class BuiltinTest {
    private static void search() {
        int total=Gallery.BLOCK*4+37;
        for (String needle:new String[]{"","img","i\u0307","ος","none","19"}) {
            int[] hits={}, cursor=new int[3], expected=new int[total];
            int used=0, capacity=0;
            for (int start=0;start<total;start+=Gallery.BLOCK) {
                int rows=Math.min(Gallery.BLOCK,total-start);
                Gallery.Names block=new Gallery.Names(rows);
                StringBuilder text=new StringBuilder();
                int prior=used;
                for (int i=0;i<rows;i++) {
                    String name=(start==512?"İ":"IMG")+(start+i);
                    String folder=start==1024?"ΟΣ":"Camera";
                    block.ends[2*i]=text.append(name).length();
                    block.ends[2*i+1]=i==0?text.append(folder).length():-1;
                    if (name.toLowerCase(Locale.ROOT).contains(needle) ||
                        folder.toLowerCase(Locale.ROOT).contains(needle)) expected[used++]=start+i;
                }
                block.text=text.toString();
                hits=block.append(needle,total,hits,cursor);
                if (used>capacity) capacity=Math.min(total,Math.max(used,Math.max(16,prior*2)));
                assert hits.length==capacity && cursor[0]==start+rows && cursor[1]==used;
                assert Arrays.equals(Arrays.copyOf(hits,used),Arrays.copyOf(expected,used));
            }
        }
        assert Gallery.scanBlock("",new int[]{0,-1},"",1,false,new int[0],new int[3])==null;
    }

    private static void strip() {
        int[] window=new int[20];
        float[] style=new float[10], viewport=new float[10];
        for (int width:new int[]{319,320}) for (int n=1;n<=24;n++) {
            int prior=-1;
            for (int i=0;i<n;i++) {
                assert Gallery.selectPhoto(n,width,i-1,i,false,window,style,viewport)!=null;
                int size=n==1?0:Math.min(width<320?3:5,n);
                int start=Math.min(n-size,Math.max(0,i-size/2));
                assert window[11]==i-1 && window[12]==i+1 && (window[13]!=0)==(n>1);
                int at=15;
                for (int j=0;j<size;j++) if (start!=prior || start+j==i || start+j==i-1)
                    assert window[at++]==j && window[6+j]==start+j;
                assert window[14]==at;
                prior=start;
            }
        }
    }

    private static void weather() {
        int[] sizes=new int[Weather.LAYOUT_SIZE+27];
        Weather.rowSizes(2.625f,sizes);
        for (int n=0,at=Weather.LAYOUT_SIZE;n<=8;n++) {
            assert sizes[at++]==n*166 && sizes[at++]==n*34 && sizes[at++]==n+1;
        }
        double[] source=new double[166], expected=source.clone();
        String[] times=new String[34];
        Arrays.fill(times,0,24,"2026-12-22T13:00");
        Arrays.fill(times,24,34,"2026-12-22");
        for (int i=10;i<126;i+=5) expected[i]=13;
        for (int i=129;i<166;i+=4) expected[i]=2;
        int[] actual=new int[179], plan=new int[179];
        String[] labels=Mini.readForecast(source,false,0,1,actual,times);
        assert Arrays.equals(labels,Mini.weatherReport(expected,false,0,1,plan));
        assert Arrays.equals(actual,plan) && Arrays.equals(source,expected);
        times[33]="invalid";
        assert Mini.readForecast(source,false,0,1,actual,times)==null;
    }

    public static void main(String[] args) throws Exception {
        System.loadLibrary("glassyass");
        search();
        strip();
        weather();
        boolean[] flags=new boolean[9];
        for (int owner=0;owner<3;owner++) for (int controls=-1;controls<=2;controls++)
        for (int mask=0;mask<16;mask++) {
            int action=Mini.taskTransition((mask&1)!=0,owner,(mask&2)!=0,0,mask&4,
                (mask&8)!=0,2,controls,flags);
            assert flags[5]==(action==0) && flags[6]==(action==64);
            assert flags[7]==(action==32 || action==128) && flags[8]==(action==128);
        }
        var init=Calculator.class.getDeclaredMethod("newState");
        init.setAccessible(true);
        byte[] state=(byte[])init.invoke(null);
        byte[] history=Mini.historyBuffer(null);
        String[] face=new String[2];
        boolean[] changed=new boolean[4];
        for (char key:"\000123+4=CC5~<9/0=".toCharArray()) {
            int changes=Mini.bindKey(state,history,key,face,changed);
            if (changes>=0) for (int i=0;i<4;i++) assert changed[i]==((changes&(1<<i))!=0);
        }
        boolean[] extended=new boolean[8];
        for (char key:"C7+*/-5=8+<".toCharArray()) {
            assert Mini.bindKey(state,history,key,face,extended)>=0;
            for (int i=0;i<4;i++) assert extended[4+i]==(key=="/*-+".charAt(i));
        }
        float[] photo=new float[26];
        photo[2]=720;
        photo[3]=1280;
        assert Gallery.photoFrame(photo,0,1,720,1280)==0;
        assert photo[15]==1 && photo[16]==1 && photo[25]==1280;
        System.out.println("Builtin activity batches passed");
    }
}
