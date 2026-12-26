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

    public static void main(String[] args) throws Exception {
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
