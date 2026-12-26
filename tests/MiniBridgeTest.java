// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import java.util.ArrayList;
import java.util.Arrays;
import java.util.Objects;
import java.util.Random;

final class MiniBridgeTest {
    private static String display(String s) {
        return s.replace('*','×').replace('/','÷').replace('-','−');
    }

    private static void keypad() {
        int[] styles=new int[80], boxes=new int[88];
        int[] original=new int[88];
        float[] sizes=new float[20];
        String[] labels=Mini.keyStyles(styles);
        assert String.join("",labels).equals("⌫AC%÷789×456−123+±0.=");
        for (int side=0;side<=2400;side+=7) {
            Mini.keypadPlan(side,1550,2.625f,boxes,sizes);
            Mini.keypad(side,1550,2.625f,original);
            assert Arrays.equals(boxes,original);
            for (int i=0;i<20;i++) {
                assert styles[i*4]=="<C%/789*456-123+~0.=".charAt(i);
                assert styles[i*4+1]==(i<2?'!':i==17?'Z':0);
                assert styles[i*4+2]==(i%4==3?0xffff9200:i<3?0xff5a5a5a:0xff2f2f2f);
                assert styles[i*4+3]==(i%4==3?0x65ffffff:0x22ffffff);
                assert sizes[i]==boxes[4*i+2]*(i%4==3?.6f:i<2?.36f:.46f);
            }
        }
        Mini.keypadPlan(0,0,2,boxes,sizes);
        assert Arrays.equals(boxes,new int[88]) && Arrays.equals(sizes,new float[20]);
    }

    private static void photos() {
        int[] hits=new int[Gallery.BLOCK];
        for (int n:new int[]{1,17,Gallery.BLOCK}) {
            for (String prefix:new String[]{"IMG","İΣΟΣ😀"}) {
                Gallery.Names block=new Gallery.Names(n);
                StringBuilder text=new StringBuilder();
                String[] files=new String[n], folders=new String[n];
                for (int i=0;i<n;i++) {
                    files[i]=i%3==1?"":prefix+i+".JPG";
                    folders[i]=i%7<4?"Camera":"ΟΣ";
                    if (prefix.equals("IMG")) folders[i]="Camera";
                    text.append(files[i]);
                    block.ends[i*2]=text.length();
                    block.ends[i*2+1]=i>0 && folders[i]==folders[i-1]?-1:text.append(folders[i]).length();
                }
                block.text=text.toString();
                for (String needle:new String[]{"img","i\u0307","ος","camera","4.jpg","jpgc","😀",""}) {
                    int size=block.search(needle,512,hits), used=0;
                    for (int i=0;i<n;i++) {
                        assert block.name(i+512).equals(files[i]);
                        if (files[i].toLowerCase(java.util.Locale.ROOT).contains(needle) ||
                            folders[i].toLowerCase(java.util.Locale.ROOT).contains(needle))
                            assert hits[used++]==512+i;
                    }
                    assert used==size;
                }
                assert (block.folded==null)==prefix.equals("IMG");
            }
        }
        Gallery.Names dense=new Gallery.Names(512);
        StringBuilder names=new StringBuilder();
        for (int i=0;i<512;i++) {
            dense.ends[2*i]=names.append("ΟΣ").length();
            dense.ends[2*i+1]=i==0?names.append("CAR").length():-1;
        }
        dense.text=names.toString();
        assert dense.search("ος",0,hits)==512 && dense.offsets==dense.ends;
        assert dense.search("car",0,hits)==512 && dense.search("σ",0,hits)==0;
        assert dense.append("car",512,new int[0],new int[3]).length>=512;
        assert Gallery.searchBlock("İ",new int[]{1,1},"i\u0307",0,false,hits)==-2;
        assert Gallery.searchBlock("",new int[]{0,-1},"",0,false,hits)==-1;
        assert Gallery.searchBlock("",new int[]{0,0},"",0,false,new int[0])==-1;
    }

    public static void main(String[] args) throws Exception {
        keypad();
        photos();
        int[] bounds = {1, 2, 4, 6};
        assert Mini.photoMatches("ababab".toCharArray(), 6, bounds, 2, "ab", 0) == 1 && bounds[0] == 1;
        int[] ids={3,5,7,5,6,3,3};
        assert Arrays.equals(Mini.albums(ids,true,5),new int[]{1,3});
        assert Arrays.equals(Mini.albums(ids,true,3),new int[]{0,5,6});
        assert Arrays.equals(ids,new int[]{3,5,7,5,6,3,3});
        int[] strip=new int[11];
        float[] style=new float[10], viewport=new float[10];
        Arrays.fill(viewport,3);
        assert Gallery.selectPhoto(90,320,0,1,false,strip,style,viewport).equals("2 of 90");
        assert Arrays.equals(strip,new int[]{5,0,1,1,3,1,0,1,2,3,4});
        assert style[0]==.74f && style[5]==.83f && style[6]==1 && style[1]==1;
        assert viewport[0]==1 && viewport[1]==0 && viewport[2]==0 && viewport[3]==3;
        assert Gallery.selectPhoto(90,320,1,1,false,strip,style,viewport)==null;
        assert Gallery.selectPhoto(1,320,-1,0,true,strip,style,viewport).equals("Photos");
        assert strip[0]==0;
        assert Mini.photoDecode(1025, 300, 128, true)[0] == 8;
        float[] view = new float[10];
        Mini.photoEvent(view, 0, 0, 0, 0, 100, 100);
        assert view[0] == 1;
        assert Mini.taskPlan(false, 2, true, 1, 0, false, 0, -1) == 0;
        assert Arrays.equals(Mini.cityOrder(new long[]{1, 2, 3}, 2, -1), new int[]{-1, -1, 0, 2});
        double[] raw = new double[166];
        for (int i = 129; i < raw.length; i += 4) raw[i] = 7;
        int[] plan=new int[179];
        String[] report = Mini.weatherReport(raw, false, 0, 0, plan);
        assert report.length == 107 && report[4].equals("Now") && report[29].equals("Sun");
        assert report[1].equals("H:0° L:0°");
        assert plan[175]==3 && plan[176]==1 && plan[177]==0x4d11182f && plan[178]==0xf123395d;
        assert report[38].equals("0°") && report[83]==null;
        Random weather=new Random(1);
        for (int i=0;i<500;i++) {
            raw[0]=weather.nextInt(401)-200;
            raw[3]=i%2;
            for (int k=6;k<126;k+=5) {
                raw[k]=weather.nextFloat()*400-200;
                raw[k+1]=weather.nextInt(100);
                raw[k+3]=weather.nextInt(121);
            }
            for (int k=126;k<166;k+=4) {
                raw[k]=-weather.nextInt(201);
                raw[k+1]=weather.nextInt(201);
            }
            report=Mini.weatherReport(raw,i%3==0,0,i*4500L,plan);
            int mask=0;
            assert report[38].equals(plan[0]+"°");
            for (int j=0;j<34;j++) {
                int at=5*(j+1);
                mask|=1<<plan[at+2];
                assert report[39+j].equals(plan[at]+"°");
                if (j<24) assert Objects.equals(report[83+j],plan[at+3]>0?plan[at+3]+"%":null);
                else assert report[73+j-24].equals(plan[at+1]+"°");
            }
            assert plan[175]==mask;
            int[] changed=plan.clone();
            String[] switched=report.clone();
            assert Mini.weatherUnits(raw,i%3!=0,0,i*4500L,changed,switched);
            int[] full=new int[179];
            assert Arrays.equals(switched,Mini.weatherReport(raw,i%3!=0,0,i*4500L,full));
            assert Arrays.equals(changed,full);
        }

        // The old single-key path is an independent oracle for clear-key
        // selection, frame formatting and the state saved after every tap.
        var init = Calculator.class.getDeclaredMethod("newState");
        var press = Calculator.class.getDeclaredMethod("press", byte[].class, char.class);
        init.setAccessible(true);
        press.setAccessible(true);
        byte[] original = (byte[])init.invoke(null);
        byte[] state = original.clone(), ring = Mini.historyBuffer(null);
        String[] face=new String[2];
        String frame = Mini.calculate(state,null,(char)0,face);
        assert frame.equals("C\n0") && face[0].isEmpty() && face[1].equals("0");
        byte[] uiState=original.clone(), uiHistory=Mini.historyBuffer(null);
        String[] uiFace=new String[2];
        assert Mini.keyChanges(uiState,null,(char)0,uiFace)==15 && Arrays.equals(face,uiFace);
        ArrayList<String> history = new ArrayList<>();
        Random rnd = new Random(14);
        String keys = "0123456789+*-/.C<=%~ZZ===";
        for (int i = 0; i < 30_000; i++) {
            char key = keys.charAt(rnd.nextInt(keys.length()));
            String expected = (String)press.invoke(null, original, key == 'C' ? frame.charAt(0) : key);
            String next = Mini.calculate(state, ring, key, face);
            assert Objects.equals(next, expected) && Arrays.equals(original, state) : i + " " + key;
            String expression=uiFace[0], value=uiFace[1];
            int mask=Mini.keyChanges(uiState,uiHistory,key,uiFace);
            assert Arrays.equals(uiState,state) && Arrays.equals(uiFace,face);
            assert (mask<0)==(next==null);
            if (next == null) continue;
            assert ((mask&1)!=0)==!expression.equals(face[0]);
            assert ((mask&2)!=0)==!value.equals(face[1]);
            assert ((mask&4)!=0)==(frame.charAt(0)!=next.charAt(0));
            assert ((mask&8)!=0)==(next.charAt(0)=='C');
            if ((mask&1)==0) assert expression==uiFace[0];
            if ((mask&2)==0) assert value==uiFace[1];
            frame = next;
            int cut=frame.indexOf('\n');
            assert face[0].equals(display(frame.substring(1,cut)));
            assert face[1].equals(display(frame.substring(cut+1)));
            if (key == '=' && frame.contains("=") && !frame.endsWith("Error")) {
                if (history.size() == 50) history.remove(0);
                history.add(frame);
            }
        }
        assert Arrays.equals(uiHistory,ring);
        byte[][] saved = new byte[50][];
        assert history.size() == saved.length;
        assert history.equals(Arrays.asList(Mini.historyRows(ring, saved)));
        assert history.equals(Arrays.asList(Mini.historyRows(Mini.historyBuffer(saved), saved)));
        String[] visible=Mini.historyRows(ring,null);
        for (int i=0;i<saved.length;i++) {
            String line=history.get(i);
            assert visible[i].equals(display(line.substring(1)));
            assert Mini.recall(ring,i,null,null).equals(line.substring(line.indexOf('\n')+1));
            assert Mini.recall(ring,i,state,face).equals(line) && Arrays.equals(saved[i],state);
            assert visible[i].equals(face[0]+"\n"+face[1]);
        }
        assert Mini.recall(ring,50,state,face)==null;
        System.out.println("Mini Apps bridge and 30,000 calculator key comparisons passed");
    }
}
