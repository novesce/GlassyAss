// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.AlertDialog;
import android.graphics.*;
import android.graphics.drawable.GradientDrawable;
import android.text.*;
import android.view.*;
import android.widget.*;
import java.util.function.IntConsumer;

// No clipboard reads. The editable RGB field also supports paste and selection.
final class ColorPicker {
    private final Home h;
    // A missing previous hue forces both endpoints on the first render.
    private final float[] hsv={-1,0,0}, input=new float[3], endpoint={0,1,1};
    private static final int KEEP=0, SAMPLE=2, SATURATION=3;
    private static final int RAMP_SHIFT=36;
    private static final String[] NAMES={"Hue","Saturation","Brightness"};
    private final GradientDrawable[] tracks=new GradientDrawable[3];
    private final int[] satColors={Color.WHITE,Color.WHITE}, valueColors={Color.BLACK,Color.WHITE};
    private final GradientDrawable sample;
    private static native long editColor(float[] hsv,int channel,int value,float[] incoming);
    private static native int parseHex(String text);
    private static native void descriptions(int[] colors,String[] out);
    private final EditText hex;
    private final SeekBar[] bars=new SeekBar[3];
    private final TextView[] values=new TextView[3];
    private final AlertDialog dialog;
    private boolean updating;
    private int color;
    static native String code(int c);
    private int dp(float x) { return h.dp(x); }
    ColorPicker(Home h,String title,int initial,int[] recent,IntConsumer accept,Runnable reset) {
        this.h=h;
        int[] colors=new int[19];
        boolean dark=SettingsHub.readMode(h,colors);
        LinearLayout box=h.column();
        box.setPadding(dp(18),dp(10),dp(18),dp(8));
        LinearLayout top=new LinearLayout(h);
        top.setGravity(Gravity.CENTER_VERTICAL);
        View swatch=new View(h);
        sample=h.rounded(initial,12);
        swatch.setBackground(sample);
        top.addView(swatch,dp(66),dp(46));
        hex=h.field("#RRGGBB");
        hex.setTypeface(Typeface.MONOSPACE);
        hex.setTextColor(colors[0]);
        hex.setBackground(h.rounded(colors[2],12));
        hex.setTypeface(h.art.font);
        hex.setFilters(new InputFilter[]{new InputFilter.LengthFilter(7)});
        hex.setSelectAllOnFocus(true);
        hex.setContentDescription("Hex color");
        LinearLayout.LayoutParams field=new LinearLayout.LayoutParams(0,dp(48),1);
        field.leftMargin=dp(12);
        top.addView(hex,field);
        box.addView(top);
        for (int i=0;i<3;i++) {
            TextView label=values[i]=h.title(NAMES[i],14);
            label.setTextColor(colors[0]);
            box.addView(label,-1,dp(28));
            SeekBar bar=bars[i]=new SeekBar(h);
            bar.setContentDescription(NAMES[i]);
            bar.setMax(i==0?360:100);
            bar.setSplitTrack(false);
            bar.setThumb(h.rounded(Color.WHITE,9));
            ((GradientDrawable)bar.getThumb()).setSize(dp(16),dp(24));
            ((GradientDrawable)bar.getThumb()).setStroke(dp(2),0xff242736);
            bar.setThumbOffset(dp(8));
            int k=i;
            bar.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
                public void onStartTrackingTouch(SeekBar b) {}
                public void onStopTrackingTouch(SeekBar b) {}
                public void onProgressChanged(SeekBar b,int value,boolean user) {
                    if (!user || updating) return;
                    long changes=editColor(hsv,k,value,null);
                    setColor(Color.HSVToColor(hsv),true,changes);
                }
            });
            box.addView(bar,-1,dp(36));
        }
        ramp(0,new int[]{Color.RED,Color.YELLOW,Color.GREEN,Color.CYAN,Color.BLUE,Color.MAGENTA,Color.RED});
        ramp(1,satColors);
        ramp(2,valueColors);
        int[] swatches={0xfff9f9ff,0xffc0ccd9,0xff444858,0xff212330,0xff0e1016,0xff000000,
            0xffff555f,0xffff9661,0xffffda65,0xffa5ed74,0xff53dfa1,0xff48e5d7,
            0xff5dd8ff,0xff608fff,0xff8474ff,0xffc19aff,0xffff92dc,0xffad6a54};
        palette(box,swatches);
        if (recent.length>0) palette(box,recent);
        ScrollView scroll=new SpringScroll(h);
        scroll.addView(box);
        dialog=new AlertDialog.Builder(h.owner(),dark?android.R.style.Theme_Material_Dialog_Alert:android.R.style.Theme_Material_Light_Dialog_Alert)
            .setTitle(title).setView(scroll).setNegativeButton("Cancel",null)
            .setPositiveButton("Use color",(d,w)->accept.accept(color))
            .setNeutralButton("Reset",(d,w)->reset.run()).create();
        render(initial,true);
        hex.addTextChangedListener(new TextWatcher(){
            public void beforeTextChanged(CharSequence s,int a,int b,int c) {}
            public void onTextChanged(CharSequence s,int a,int b,int c) {}
            public void afterTextChanged(Editable text) {
                if (updating) return;
                int rgb=parseHex(text.toString());
                dialog.getButton(AlertDialog.BUTTON_POSITIVE).setEnabled(rgb!=0);
                if (rgb!=0) render(rgb,false);
            }
        });
        dialog.show();
        dialog.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN
            | WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);
    }
    private void palette(LinearLayout box,int[] colors) {
        String[] labels=new String[colors.length];
        descriptions(colors,labels);
        LinearLayout row=null;
        for(int i=0;i<colors.length;i++) {
            if (i%6==0) { row=new LinearLayout(h); box.addView(row); }
            int c=colors[i];
            View choice=new View(h);
            choice.setContentDescription(labels[i]);
            choice.setOnClickListener(v->render(c,true));
            GradientDrawable bg=h.rounded(c,10);
            bg.setStroke(1,0x80ffffff);
            choice.setBackground(bg);
            LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(0,dp(34),1);
            lp.setMargins(dp(2),dp(4),dp(2),dp(2));
            row.addView(choice,lp);
        }
        if(row!=null && colors.length%6!=0)
            row.addView(new Space(h),new LinearLayout.LayoutParams(0,1,6-colors.length%6));
    }
    private void render(int c,boolean write) {
        Color.colorToHSV(c,input);
        setColor(c,write,editColor(hsv,-1,0,input));
    }
    private void setColor(int c,boolean write,long changes) {
        updating=true;
        color=c;
        if(write) hex.setText(code(c));
        if(dialog.isShowing()) dialog.getButton(AlertDialog.BUTTON_POSITIVE).setEnabled(true);
        sample.setColor(c);
        int ramps=(int)(changes>>>RAMP_SHIFT);
        for(changes&=(1L<<RAMP_SHIFT)-1;changes!=0;changes>>>=12) {
            int i=((int)changes&7)-1;
            bars[i].setProgress(((int)changes>>>3)&511);
            values[i].setText(NAMES[i]+"   "+bars[i].getProgress()+(i==0?"°":"%"));
        }
        // Resolve saturation first. The brightness endpoint can use its
        // exact Android color when the selected saturation is 100%.
        int sat=ramps&3, value=ramps>>>2;
        if(sat!=KEEP) rampEnd(1,satColors,sat,1);
        if(value!=KEEP) rampEnd(2,valueColors,value,hsv[1]);
        updating=false;
    }
    private void rampEnd(int index,int[] colors,int source,float saturation) {
        int end;
        if(source==SAMPLE) end=color;
        else if(source==SATURATION) end=satColors[1];
        else {
            endpoint[0]=hsv[0];
            endpoint[1]=saturation;
            end=Color.HSVToColor(endpoint);
        }
        if(colors[1]==end) return;
        colors[1]=end;
        tracks[index].setColors(colors);
    }
    private void ramp(int i,int[] colors) {
        GradientDrawable track=tracks[i]=new GradientDrawable(GradientDrawable.Orientation.LEFT_RIGHT,colors);
        track.setCornerRadius(dp(8));
        track.setSize(dp(140),dp(14));
        bars[i].setProgressDrawable(track);
    }
}
