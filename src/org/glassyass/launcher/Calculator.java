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
    private final String[] face=new String[2];
    private byte[] state;
    private static final int EXPRESSION=1, VALUE=2, CLEAR=4, ALL_CLEAR=8;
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
        int changes=Mini.keyChanges(state,null,(char)0,face);
        if (changes<0) {
            state=newState();
            changes=Mini.keyChanges(state,null,(char)0,face);
        }
        ArrayList<String> lines=b==null?null:b.getStringArrayList("lines");
        byte[][] saved=new byte[lines==null?0:Math.min(HISTORY_LIMIT,lines.size())][];
        for (int i=0;i<saved.length;i++) saved[i]=b.getByteArray("at"+i);
        history=Mini.historyBuffer(saved);
        FrameLayout root = new FrameLayout(this);
        root.addView(new Keypad(),MATCH_PARENT,MATCH_PARENT);
        Mini.insets(getWindow(),root,false);
        setContentView(root);
        update(changes);
        if (b!=null && b.getBoolean("history")) history();
    }
    @Override protected void onSaveInstanceState(Bundle b) {
        super.onSaveInstanceState(b);
        b.putByteArray("state",state);
        b.putString("frame",frame());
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
    private String frame() { return Mini.calculate(state,null,(char)0,null); }
    private void key(char ch) { update(Mini.keyChanges(state,history,ch,face)); }
    private void update(int changes) {
        if (changes<0) return;
        if ((changes&EXPRESSION)!=0) expression.setText(face[0]);
        if ((changes&VALUE)!=0) value.setText(face[1]);
        if ((changes&CLEAR)!=0) {
            boolean all=(changes&ALL_CLEAR)!=0;
            keys[1].setText(all?"AC":"C");
            keys[1].setContentDescription(all?"All clear":"Clear entry");
        }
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
        String[] lines=Mini.historyRows(history,null);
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
            TextView row=Mini.text(this,lines[i],24,Color.WHITE,false);
            row.setGravity(Gravity.END);
            row.setPadding(0,pad,0,pad);
            row.setOnClickListener(v -> {
                Mini.recall(history,at,state,face); update(EXPRESSION|VALUE|CLEAR|ALL_CLEAR); dialog.dismiss();
            });
            row.setOnLongClickListener(v -> { copy(Mini.recall(history,at,null,null)); return true; });
            list.addView(row);
        }
        scroll.addView(list); page.addView(scroll);
        dialog.setContentView(root);
        dialog.show(); dialog.getWindow().setLayout(-1,-1);
    }

    private final class Keypad extends ViewGroup {
        final int[] boxes=new int[22*4];
        final float[] sizes=new float[keys.length];
        int measuredWidth=-1, measuredHeight=-1;
        final float density=getResources().getDisplayMetrics().density;
        Keypad() {
            super(Calculator.this);
            setLayoutDirection(LAYOUT_DIRECTION_LTR);
            int[] style=new int[keys.length*4];
            String[] labels=Mini.keyStyles(style);
            for (int i=0; i<keys.length; ++i) {
                int at=i*4;
                char key=(char)style[at], hold=(char)style[at+1];
                TextView v=keys[i]=Mini.text(getContext(),labels[i],36,Color.WHITE,false);
                GradientDrawable bg=Mini.glass(getContext(),style[at+2],200);
                bg.setStroke(1,style[at+3]);
                v.setBackground(new RippleDrawable(ColorStateList.valueOf(0x66ffffff),bg,null));
                v.setOnClickListener(b -> key(key));
                v.setFocusable(true);
                if (i==0) v.setContentDescription("Delete digit");
                if (hold!=0) v.setOnLongClickListener(b -> { key(hold); return true; });
                addView(v);
            }
            LinearLayout output=Mini.column(getContext());
            output.setGravity(Gravity.BOTTOM);
            expression=Mini.text(getContext(),"",35,0xffc7c7cc,false);
            value=Mini.text(getContext(),"0",80,Color.WHITE,false);
            value.setAccessibilityLiveRegion(ACCESSIBILITY_LIVE_REGION_POLITE);
            value.setOnLongClickListener(v -> { String frame=frame(); copy(frame.substring(frame.indexOf('\n')+1)); return true; });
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
            if (w!=measuredWidth || h!=measuredHeight) {
                Mini.keypadPlan(w,h,density,boxes,sizes);
                measuredWidth=w;
                measuredHeight=h;
            }
            for (int i=0;i<getChildCount();i++) {
                int b=i*4;
                if (i<keys.length && keys[i].getTextSize()!=sizes[i])
                    keys[i].setTextSize(TypedValue.COMPLEX_UNIT_PX,sizes[i]);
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
