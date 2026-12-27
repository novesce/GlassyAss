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
    private static native byte[] restore(byte[] saved,String[] face,boolean[] changed);
    private static native String press(byte[] state, char key);
    private final String[] face=new String[2];
    private byte[] state;
    private static final int EXPRESSION=0, VALUE=1, CLEAR=2, ALL_CLEAR=3;
    private final boolean[] changed=new boolean[8];
    private boolean motionEnabled;
    private final android.view.animation.DecelerateInterpolator ease =
        new android.view.animation.DecelerateInterpolator(1.6f);
    private static final int HISTORY_LIMIT=50;
    private byte[] history;
    private final TextView[] keys = new TextView[20];
    private TextView expression, value;
    private Dialog historyDialog;

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        MiniTask.describe(this);
        motionEnabled=Mini.motion(this);
        getWindow().setBackgroundDrawable(new ColorDrawable(Color.BLACK));
        state=restore(b==null?null:b.getByteArray("state"),face,changed);
        ArrayList<String> lines=b==null?null:b.getStringArrayList("lines");
        byte[][] saved=lines==null?null:new byte[Math.min(HISTORY_LIMIT,lines.size())][];
        if (saved!=null) for (int i=0;i<saved.length;i++) saved[i]=b.getByteArray("at"+i);
        history=Mini.historyBuffer(saved);
        FrameLayout root = new FrameLayout(this);
        root.addView(new Keypad(),MATCH_PARENT,MATCH_PARENT);
        Mini.insets(getWindow(),root,false);
        setContentView(root);
        update();
        if (b!=null && b.getBoolean("history")) history();
    }
    @Override protected void onResume() {
        super.onResume();
        motionEnabled=Mini.motion(this);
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
    private void key(char ch) {
        if (Mini.bindKey(state,history,ch,face,changed)<0) return;
        update();
        if (!motionEnabled) return;
        if (changed[EXPRESSION] && !face[0].isEmpty()) reveal(expression,5,145);
        if (ch=='=' && (changed[VALUE] || changed[EXPRESSION])) reveal(value,12,220);
        else if (changed[VALUE]) {
            // Digits always land immediately, even mid-transition.
            value.animate().cancel();
            value.setTranslationY(0);
            value.setAlpha(1);
        }
    }

    private void reveal(View v,int offset,int duration) {
        v.animate().cancel();
        v.setTranslationY(Mini.dp(this,offset));
        v.setAlpha(.55f);
        v.animate().translationY(0).alpha(1).setDuration(duration).setInterpolator(ease).start();
    }

    private boolean pressMotion(View key,MotionEvent e) {
        if (!motionEnabled) return false;
        int action=e.getActionMasked();
        if (action==MotionEvent.ACTION_DOWN || action==MotionEvent.ACTION_CANCEL || action==MotionEvent.ACTION_UP) {
            boolean down=action==MotionEvent.ACTION_DOWN;
            float scale=down ? .91f : 1;
            key.animate().scaleX(scale).scaleY(scale).setDuration(down ? 75 : 175).setInterpolator(ease).start();
        }
        return false;
    }
    private void update() {
        for (int i=0;i<4;++i) keys[i*4+3].setSelected(changed[4+i]);
        if (changed[EXPRESSION]) expression.setText(face[0]);
        if (changed[VALUE]) value.setText(face[1]);
        if (changed[CLEAR]) {
            boolean all=changed[ALL_CLEAR];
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
                java.util.Arrays.fill(history,(byte)0); dialog.dismiss();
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
                Mini.recall(history,at,state,face);
                Mini.bindKey(state,history,(char)0,face,changed);
                update();
                dialog.dismiss();
            });
            row.setOnLongClickListener(v -> { copy(Mini.recall(history,at,null,null)); return true; });
            list.addView(row);
        }
        scroll.addView(list); page.addView(scroll);
        dialog.setContentView(root);
        dialog.getWindow().setWindowAnimations(0);
        dialog.show(); dialog.getWindow().setLayout(-1,-1);
        if (motionEnabled) reveal(page,38,250);
    }

    private final class Keypad extends ViewGroup {
        // First bind the key styles, then reuse the space for specs and edges.
        final int[] boxes=new int[22*6];
        final float[] sizes=new float[keys.length];
        int measuredWidth=-1, measuredHeight=-1;
        final float density=getResources().getDisplayMetrics().density;
        Keypad() {
            super(Calculator.this);
            setLayoutDirection(LAYOUT_DIRECTION_LTR);
            String[] labels=Mini.keyStyles(boxes);
            int at=0;
            int[][] selection={{android.R.attr.state_selected},{}};
            for (int i=0; i<keys.length; ++i) {
                char key=(char)boxes[at++], hold=(char)boxes[at++];
                TextView v=keys[i]=Mini.text(getContext(),labels[i],36,Color.WHITE,false);
                int fill=boxes[at++];
                GradientDrawable bg=Mini.glass(getContext(),fill,200);
                if (i%4==3 && key!='=') {
                    bg.setColor(new ColorStateList(selection,new int[]{Color.WHITE,fill}));
                    v.setTextColor(new ColorStateList(selection,new int[]{0xffc86400,Color.WHITE}));
                }
                v.setOnTouchListener(Calculator.this::pressMotion);
                bg.setStroke(1,boxes[at++]);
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
            for (int i=0,at=0;i<getChildCount();i++) {
                if (i<keys.length && keys[i].getTextSize()!=sizes[i])
                    keys[i].setTextSize(TypedValue.COMPLEX_UNIT_PX,sizes[i]);
                getChildAt(i).measure(boxes[at++],boxes[at++]);
            }
        }
        @Override protected void onLayout(boolean changed,int l,int t,int r,int b) {
            for (int i=0,at=22*2;i<getChildCount();i++)
                getChildAt(i).layout(boxes[at++],boxes[at++],boxes[at++],boxes[at++]);
        }
    }
}
