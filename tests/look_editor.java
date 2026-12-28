// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import java.lang.reflect.Method;
import java.util.Arrays;
import static org.glassyass.launcher.Look.*;

// Host JNI regression. Uses the compiled launcher classes and android.jar for
// type resolution only. No Activity, platform state, renderer or device.
final class LookEditorTest {
    static void galleryChecks() {
        String[] codes=new String[8];
        for (int i=0;i<8;i++) codes[i]=Look.preset(i%7).encode();
        for (int i=0;i<7;i++) {
            Look look=Look.preset(i);
            look.v[SIZE]=111;
            Look.Gallery page=look.new Gallery(codes);
            assert page.selected==i && page.empty==-1;
            assert Arrays.equals(page.styles[i].v,look.v);
            for (int j=0;j<8;j++) assert codes[j].equals(page.saved[j].encode());
        }
        codes[1]=codes[1].replace('0','０');
        codes[2]=codes[2]+",";
        codes[4]=null;
        codes[5]="GA1,";
        Look custom=new Look();
        custom.v[INK]=0xffba1256;
        Look.Gallery page=custom.new Gallery(codes);
        assert page.selected==-1 && page.empty==2;
        assert page.saved[1].encode().equals(Look.preset(1).encode());
        assert page.saved[2]==null && page.saved[4]==null && page.saved[5]==null;
        assert page.saved[7].encode().equals(codes[7]);
    }

    static void bindings() throws Exception {
        Method plan=Customize.class.getDeclaredMethod("planControls",int[].class,int[].class,
            int.class,int.class,int.class,int.class,int.class,boolean.class,int[].class,
            String[].class,int.class,boolean.class,String[].class);
        plan.setAccessible(true);
        int[] draft=new Look().v;
        String[] first={null,"Original uses","Quick palette","Clock","Icon Packs","Swipe up","Home"};
        String[] last={null,"Liquid Ass optics","Reset these colors","Add a widget","Grid & spacing",
            "App launch animations","General settings"};
        for(int page=1;page<=6;++page) {
            int[] out=new int[273], cached=new int[out.length];
            String[] titles=new String[32], labels=new String[DIAL];
            int a=(int)plan.invoke(null,out,draft,0,0,0,page,0,false,colors,labels,3,false,titles);
            int b=(int)plan.invoke(null,cached,draft,0,0,0,page,0,false,colors,labels,3,false,null);
            assert a==b && Arrays.equals(out,cached);
            int at=a>>>16, n=out[at];
            assert n>0 && n<=titles.length;
            assert titles[out[at+1]>>>16].startsWith(first[page]);
            assert titles[out[at+n]>>>16].startsWith(last[page]);
        }
    }

    public static void main(String[] args) throws Exception {
        bindings();
        galleryChecks();
        Method edit=Customize.class.getDeclaredMethod("applyDraft",int[].class,int[].class,int[].class,
            int[].class,int.class,int.class,int.class,int.class,int.class,int.class,
            boolean.class,boolean.class,int[].class);
        edit.setAccessible(true);
        Look before=new Look(), draft=before.copy();
        int[] history=new int[HISTORY_WORDS], session=new int[12];
        session[1]=-1;
        for(int i=101;i<=120;i++)
            edit.invoke(null,draft.v,before.v,history,session,4,0,0,11,SIZE,i,i>101,false,null);
        assert session[0]==0x10001 && (session[3]&3)==3 && draft.v[SIZE]==120;
        edit.invoke(null,draft.v,before.v,history,session,4,0,0,15,0,0,false,false,null);
        assert session[0]==0x100 && (session[3]&3)==0 && Arrays.equals(draft.v,before.v);
        edit.invoke(null,draft.v,before.v,history,session,4,0,0,16,0,0,false,false,null);
        assert draft.v[SIZE]==120 && before.v[SIZE]==100;
        edit.invoke(null,draft.v,before.v,history,session,2,0,0,11,LIBRARY,0xff01abcd,false,true,null);
        assert session[1]==LIBRARY && session[2]==SHELF && session[5]==1 && session[6]==0xff01abcd;
        assert ColorPicker.code(session[6]).equals("#01ABCD");
        Look saved=Look.preset(6);
        edit.invoke(null,draft.v,before.v,history,session,0,0,0,13,0,0,false,false,saved.v);
        assert Arrays.equals(draft.v,saved.v);
        edit.invoke(null,draft.v,before.v,history,session,0,0,0,15,0,0,false,false,null);
        assert draft.v[LIBRARY]==0xff01abcd && saved.v[LIBRARY]==0;
        System.out.println("Gallery slots, legacy digits, drag undo, redo and draft isolation passed");
    }
}
