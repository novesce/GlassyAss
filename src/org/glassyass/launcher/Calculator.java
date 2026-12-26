// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.Activity;
import android.app.Dialog;
import android.content.*;
import android.content.res.ColorStateList;
import android.graphics.*;
import android.graphics.drawable.*;
import android.os.Bundle;
import android.util.TypedValue;
import android.view.*;
import android.widget.*;
import java.util.ArrayList;
import static android.view.ViewGroup.LayoutParams.*;

// C owns arithmetic, entry state, layout and bounded history. Android keeps
// the accessible controls and the original saved-instance-state format.
public final class Calculator extends Activity {
    static { System.loadLibrary("glassyass"); }
    private static native byte[] newState();
    private static native String press(byte[] state, char key);
    private static final String KEYS = "<C%/789*456-123+~0.=";
    private static final String[] LABELS = {"⌫","AC","%","÷","7","8","9","×","4","5","6","−","1","2","3","+","±","0",".","="};
    private static final int OP = 0xffff9200, NUM = 0xff2f2f2f, FN = 0xff5a5a5a;
    private byte[] state;
    private String frame;
    private static final int HISTORY_LIMIT=50;
    private byte[] history;
    private final TextView[] keys = new TextView[20];
    private TextView expression, value;
    private Dialog historyDialog;

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        MiniTask.describe(this);
        getWindow().setBackgroundDrawable(new ColorDrawable(Color.BLACK));
        state = b == null ? newState() : b.getByteArray("state");
        frame = b == null ? "C\n0" : b.getString("frame");
        ArrayList<String> lines=b==null?null:b.getStringArrayList("lines");
        byte[][] saved=new byte[lines==null?0:Math.min(HISTORY_LIMIT,lines.size())][];
        for (int i=0;i<saved.length;i++) saved[i]=b.getByteArray("at"+i);
        history=Mini.historyBuffer(saved);
        FrameLayout root = new FrameLayout(this);
        root.addView(new Keypad(),MATCH_PARENT,MATCH_PARENT);
        Mini.insets(getWindow(),root,false);
        setContentView(root);
        update();
        if (b!=null && b.getBoolean("history")) history();
    }
    @Override protected void onSaveInstanceState(Bundle b) {
        super.onSaveInstanceState(b);
        b.putByteArray("state",state);
        b.putString("frame",frame);
        byte[][] saved=new byte[HISTORY_LIMIT][];
        String[] lines=Mini.historyRows(history,saved);
        b.putStringArrayList("lines",new ArrayList<>(java.util.Arrays.asList(lines)));
        b.putBoolean("history",historyDialog!=null && historyDialog.isShowing());
        for (int i=0;i<lines.length;i++) b.putByteArray("at"+i,saved[i]);
    }
    @Override protected void onDestroy() {
        if (historyDialog!=null) historyDialog.dismiss();
        super.onDestroy();
    }
    private void key(char ch) {
        String next=Mini.calculate(state,history,ch);
        if (next==null) return;
        frame=next;
        update();
    }
    private static String display(String s) {
        return s.replace('*','×').replace('/','÷').replace('-','−');
    }
    private void update() {
        int cut=frame.indexOf('\n');
        expression.setText(display(frame.substring(1,cut)));
        value.setText(display(frame.substring(cut+1)));
        keys[1].setText(frame.charAt(0)=='C'?"AC":"C");
        keys[1].setContentDescription(frame.charAt(0)=='C'?"All clear":"Clear entry");
    }
    private void copy(String s) {
        getSystemService(ClipboardManager.class).setPrimaryClip(ClipData.newPlainText("Result",s));
        if (android.os.Build.VERSION.SDK_INT < 33)
            Toast.makeText(this,"Result copied",Toast.LENGTH_SHORT).show();
    }
    private void history() {
        Dialog dialog=new Dialog(this,android.R.style.Theme_Material_NoActionBar);
        historyDialog=dialog;
        dialog.setOnDismissListener(d -> { if (historyDialog==dialog) historyDialog=null; });
        dialog.getWindow().setBackgroundDrawable(new ColorDrawable(0xff101010));
        FrameLayout root=new FrameLayout(this);
        Mini.insets(dialog.getWindow(),root,false);
        LinearLayout page=Mini.column(this);
        int pad=Mini.dp(this,18);
        page.setPadding(pad,pad,pad,pad);
        root.addView(page);
        LinearLayout bar=new LinearLayout(this);
        bar.setGravity(Gravity.CENTER_VERTICAL);
        TextView heading=Mini.text(this,"History",32,Color.WHITE,true);
        heading.setMaxLines(1);
        heading.setAutoSizeTextTypeUniformWithConfiguration(12,32,1,TypedValue.COMPLEX_UNIT_SP);
        heading.setGravity(Gravity.START);
        bar.addView(heading,new LinearLayout.LayoutParams(0,-2,1));
        byte[][] saved=new byte[HISTORY_LIMIT][];
        String[] lines=Mini.historyRows(history,saved);
        if (lines.length>0)
            bar.addView(Mini.button(this,"Clear","Clear history",() -> {
                history=Mini.historyBuffer(null); dialog.dismiss();
            }));
        bar.addView(Mini.button(this,"×","Close history",dialog::dismiss));
        page.addView(bar);
        ScrollView scroll=new ScrollView(this);
        LinearLayout list=Mini.column(this);
        if (lines.length==0) {
            TextView empty=Mini.text(this,"No calculations yet",18,0xffadadaf,false);
            empty.setPadding(0,pad*4,0,0);
            list.addView(empty);
        }
        for (int i=lines.length-1; i>=0; --i) {
            int at=i;
            String line=lines[i];
            TextView row=Mini.text(this,display(line.substring(1)),24,Color.WHITE,false);
            row.setGravity(Gravity.END);
            row.setPadding(0,pad,0,pad);
            row.setOnClickListener(v -> {
                frame=line; state=saved[at]; update(); dialog.dismiss();
            });
            row.setOnLongClickListener(v -> { copy(line.substring(line.indexOf('\n')+1)); return true; });
            list.addView(row);
        }
        scroll.addView(list); page.addView(scroll);
        dialog.setContentView(root);
        dialog.show(); dialog.getWindow().setLayout(-1,-1);
    }

    private final class Keypad extends ViewGroup {
        final int[] boxes=new int[22*4];
        final float density=getResources().getDisplayMetrics().density;
        Keypad() {
            super(Calculator.this);
            setLayoutDirection(LAYOUT_DIRECTION_LTR);
            for (int i=0; i<20; ++i) {
                char key=KEYS.charAt(i);
                TextView v=keys[i]=Mini.text(getContext(), LABELS[i], 36, Color.WHITE,false);
                int color=i%4==3 ? OP : i<3 ? FN : NUM;
                GradientDrawable bg = Mini.glass(getContext(),color,200);
                bg.setStroke(1, i%4==3?0x65ffffff:0x22ffffff);
                v.setBackground(new RippleDrawable(ColorStateList.valueOf(0x66ffffff),bg,null));
                v.setOnClickListener(b -> key(key));
                v.setFocusable(true);
                if (i==0) v.setContentDescription("Delete digit");
                if (i<2) v.setOnLongClickListener(b -> {
                    key('!'); return true;
                });
                if (i==17) v.setOnLongClickListener(b -> { key('Z'); return true; });
                addView(v);
            }
            LinearLayout output=Mini.column(getContext());
            output.setGravity(Gravity.BOTTOM);
            expression=Mini.text(getContext(),"",35,0xffc7c7cc,false);
            value=Mini.text(getContext(),"0",80,Color.WHITE,false);
            value.setAccessibilityLiveRegion(ACCESSIBILITY_LIVE_REGION_POLITE);
            value.setOnLongClickListener(v -> { copy(frame.substring(frame.indexOf('\n')+1)); return true; });
            for (TextView v:new TextView[]{expression,value}) {
                v.setMaxLines(1);
                v.setGravity(Gravity.END|Gravity.CENTER_VERTICAL);
                v.setPadding(0,0,Mini.dp(getContext(),9),0);
                v.setAutoSizeTextTypeUniformWithConfiguration(8,v==expression?38:86,1,TypedValue.COMPLEX_UNIT_DIP);
                output.addView(v,new LinearLayout.LayoutParams(-1,0,v==expression?1:2));
            }
            addView(output);
            LinearLayout bar=new LinearLayout(getContext());
            bar.setGravity(Gravity.CENTER_VERTICAL);
            bar.addView(Mini.button(getContext(),"☷","Calculation history",Calculator.this::history));
            bar.addView(new Space(getContext()),new LinearLayout.LayoutParams(0,1,1));
            bar.addView(Mini.button(getContext(),"×","Close calculator",Calculator.this::finish));
            addView(bar);
        }
        @Override protected void onMeasure(int ws,int hs) {
            int w=MeasureSpec.getSize(ws), h=MeasureSpec.getSize(hs);
            setMeasuredDimension(w,h);
            Mini.keypad(w,h,density,boxes);
            for (int i=0;i<getChildCount();i++) {
                int b=i*4;
                if (i<20) {
                    float size=boxes[b+2]*(i%4==3?.6f:i==0||i==1?.36f:.46f);
                    if (keys[i].getTextSize()!=size) keys[i].setTextSize(TypedValue.COMPLEX_UNIT_PX,size);
                }
                getChildAt(i).measure(MeasureSpec.makeMeasureSpec(boxes[b+2],MeasureSpec.EXACTLY),
                    MeasureSpec.makeMeasureSpec(boxes[b+3],MeasureSpec.EXACTLY));
            }
        }
        @Override protected void onLayout(boolean changed,int l,int t,int r,int b) {
            for (int i=0;i<getChildCount();i++) {
                int k=4*i,x=boxes[k],y=boxes[k+1];
                getChildAt(i).layout(x,y,x+boxes[k+2],y+boxes[k+3]);
            }
        }
    }
}
