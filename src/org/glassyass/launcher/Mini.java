// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.Activity;
import android.content.Context;
import android.content.res.ColorStateList;
import android.graphics.*;
import android.graphics.drawable.*;
import android.os.Build;
import android.view.*;
import android.widget.*;
import static android.view.ViewGroup.LayoutParams.*;

final class Mini {
    static { System.loadLibrary("glassyass"); }
    static native String[] keyStyles(int[] keys);
    static native void keypad(int w, int h, float density, int[] out);
    static native void keypadPlan(int w, int h, float density, int[] out, float[] sizes);
    static native byte[] historyBuffer(byte[][] saved);
    static native int bindKey(byte[] state, byte[] history, char key, String[] face, boolean[] flags);
    static int keyChanges(byte[] state, byte[] history, char key, String[] face) {
        return bindKey(state,history,key,face,null);
    }
    static native String calculate(byte[] state, byte[] history, char key, String[] face);
    static native String recall(byte[] history, int index, byte[] state, String[] face);
    static native String[] historyRows(byte[] history, byte[][] states);
    static native int columns(int width, float density, int zoom);
    static native int[] albums(int[] ids, boolean subset, int target);
    static native int photoMatches(char[] names, int units, int[] ends, int rows, String needle, int base);
    static native boolean decodeInto(int width,int height,int edge,boolean legacy,int[] out);
    static int[] photoDecode(int width,int height,int edge,boolean legacy) {
        int[] out=new int[2];
        return decodeInto(width,height,edge,legacy,out)?out:null;
    }
    static native int photoGesture(float[] state,int event,float a,float b,float value,int width,int height,int index);
    static int photoEvent(float[] state,int event,float a,float b,float value,int width,int height) {
        return photoGesture(state,event,a,b,value,width,height,-1);
    }
    static native String forecast(float[] data, boolean fahrenheit, int[] result);
    static native String[] readForecast(double[] source,boolean fahrenheit,long fetched,long now,
                                        int[] result,String[] times);
    static String[] weatherReport(double[] source,boolean fahrenheit,long fetched,long now,int[] result) {
        return readForecast(source,fahrenheit,fetched,now,result,null);
    }
    static native boolean weatherUnits(double[] source, boolean fahrenheit, long fetched, long now,
                                        int[] result, String[] labels);
    static native int[] cityOrder(long[] ids, long selected, int removeAt);
    static native void paintWeather(Bitmap bitmap, int symbol, boolean sky);
    static native void paintWeatherBatch(Bitmap[] images, int mask, boolean sky);
    static native boolean settingIcon(Bitmap bitmap, String name);
    static int taskPlan(boolean ready, int owner, boolean sameHome, int revision, int priorRevision,
                               boolean opened, int parked, int controls) {
        return taskTransition(ready,owner,sameHome,revision,priorRevision,opened,parked,controls,null);
    }
    static native int taskTransition(boolean ready,int owner,boolean sameHome,int revision,int priorRevision,
                                     boolean opened,int parked,int controls,boolean[] flags);
    static boolean motion(Context page) {
        if (page instanceof Home && ((Home)page).reduced) return false;
        android.content.SharedPreferences prefs=page.getSharedPreferences("home",Context.MODE_PRIVATE);
        return android.animation.ValueAnimator.areAnimatorsEnabled()
            && !prefs.getBoolean("reduced",false)
            && prefs.getInt("renderProfile",PowerBudget.AUTO)!=PowerBudget.FAST;
    }
    static void handleBack(Activity page) {
        if (Build.VERSION.SDK_INT>=33)
            page.getOnBackInvokedDispatcher().registerOnBackInvokedCallback(
                android.window.OnBackInvokedDispatcher.PRIORITY_DEFAULT,page::onBackPressed);
    }
    static int dp(Context c,float value) {
        return Math.round(value*c.getResources().getDisplayMetrics().density);
    }
    static void insets(Window w, View root, boolean light) {
        w.setStatusBarColor(Color.TRANSPARENT);
        w.setNavigationBarColor(Color.TRANSPARENT);
        if (Build.VERSION.SDK_INT >= 29) w.setNavigationBarContrastEnforced(false);
        if (Build.VERSION.SDK_INT >= 30) {
            w.setDecorFitsSystemWindows(false);
            root.post(() -> {
                WindowInsetsController bars=w.getInsetsController();
                int mask=WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS |
                        WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS;
                if (bars!=null) bars.setSystemBarsAppearance(light ? mask : 0,mask);
            });
            root.setOnApplyWindowInsetsListener((v,i) -> {
                Insets s = i.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout()
                    | WindowInsets.Type.ime());
                v.setPadding(s.left,s.top,s.right,s.bottom);
                return i;
            });
        } else w.getDecorView().setSystemUiVisibility(light ?
            View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR|View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR : 0);
    }
    static TextView text(Context c, CharSequence value, int size, int color, boolean bold) {
        TextView v=label(c,value,size,color,bold);
        v.setIncludeFontPadding(false);
        return v;
    }
    static TextView label(Context c,CharSequence value,int size,int color,boolean bold) {
        TextView v=new TextView(c);
        v.setTypeface(LauncherFonts.face(c,bold));
        v.setGravity(Gravity.CENTER);
        v.setTextColor(color);
        v.setTextSize(size);
        v.setText(value);
        return v;
    }
    // Immutable after publication. Keep no Activity or Resources references.
    private static native int[] controlStyle(float density);
    private static final int OUTLINE=73, EDGE=74, BUTTON_SIZE=75, BUTTON_PAD=76, BUTTON_RADIUS=77,
        BUTTON_FILL=78, BUTTON_RIPPLE=79, BUTTON_SP=80, INK=81, GAME_MARGIN=82, GAME_TOP=83,
        GAME_SECTION=84, GAME_ROW=85, GAME_ICON=86, GAME_START=87, GAME_END=88, PLAY_WIDTH=89,
        PLAY_HEIGHT=90, PLAY_FILL=91, GAME_HINT=92;
    private static final class Style {
        final float density;
        final int[] plan;
        Style(float density) {
            this.density=density;
            plan=controlStyle(density);
        }
    }
    private static volatile Style cached;
    private static int[] style(Context c) {
        float density=c.getResources().getDisplayMetrics().density;
        Style s=cached;
        if (s==null || s.density!=density) cached=s=new Style(density);
        return s.plan;
    }
    static GradientDrawable rounded(int fill,int radiusPx,int strokePx,int edge) {
        GradientDrawable bg=new GradientDrawable();
        bg.setColor(fill);
        bg.setCornerRadius(radiusPx);
        if (strokePx>0) bg.setStroke(strokePx,edge);
        return bg;
    }
    static GradientDrawable glass(Context c,int tint,int radius) {
        int[] p=style(c);
        int px=radius>=0 && radius<OUTLINE ? p[radius] : dp(c,radius);
        return rounded(tint,px,p[OUTLINE],p[EDGE]);
    }
    // Draw symbols independently of font metrics. Keep the button's own
    // layout, ripple, accessible label and full touch target.
    static void symbol(TextView button, int resource) {
        Drawable glyph = button.getContext().getDrawable(resource).mutate();
        glyph.setTint(button.getCurrentTextColor());
        button.setText(null);
        button.setForegroundGravity(Gravity.CENTER);
        button.setForeground(glyph);
    }
    static ImageView indicator(Context c, int resource, int ink) {
        ImageView v = new ImageView(c);
        v.setImageResource(resource);
        v.setColorFilter(ink);
        v.setScaleType(ImageView.ScaleType.FIT_CENTER);
        v.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
        return v;
    }
    static TextView button(Context c,String value,String name,Runnable click) {
        int[] p=style(c);
        TextView v=text(c,value,p[BUTTON_SP],p[INK],true);
        if ("×".equals(value)) symbol(v, R.drawable.mark_close);
        else if ("☷".equals(value)) symbol(v, R.drawable.mark_recent);
        v.setContentDescription(name);
        v.setMinWidth(p[BUTTON_SIZE]);
        v.setMinHeight(p[BUTTON_SIZE]);
        v.setPadding(p[BUTTON_PAD],0,p[BUTTON_PAD],0);
        GradientDrawable bg=rounded(p[BUTTON_FILL],p[BUTTON_RADIUS],p[OUTLINE],p[EDGE]);
        v.setBackground(new RippleDrawable(ColorStateList.valueOf(p[BUTTON_RIPPLE]),bg,null));
        v.setOnClickListener(ignore -> click.run());
        SpringMotion.press(v,.065f);
        v.setFocusable(true);
        return v;
    }
    static LinearLayout column(Context c) {
        LinearLayout l=new LinearLayout(c);
        l.setOrientation(LinearLayout.VERTICAL);
        return l;
    }
    static void games(Home h, java.util.ArrayList<Home.Item> games) {
        LinearLayout page=column(h);
        int[] p=style(h);
        int margin=p[GAME_MARGIN];
        page.setPadding(margin,p[GAME_TOP],margin,0);
        LinearLayout header=new LinearLayout(h);
        header.setGravity(Gravity.CENTER_VERTICAL);
        TextView title=text(h,"Library",34,Color.WHITE,true);
        title.setGravity(Gravity.START);
        header.addView(title,new LinearLayout.LayoutParams(0,-2,1));
        header.addView(button(h,"×","Close",h::close));
        page.addView(header);
        TextView label=text(h,"Your Games",22,Color.WHITE,true);
        label.setGravity(Gravity.START);
        label.setPadding(0,p[GAME_SECTION],0,p[GAME_TOP]);
        page.addView(label);
        if (games.isEmpty()) {
            LinearLayout empty=column(h);
            empty.setGravity(Gravity.CENTER);
            empty.addView(text(h,"No Games",24,Color.WHITE,true));
            TextView hint=text(h,"Games installed on this device appear here.",16,p[GAME_HINT],false);
            hint.setPadding(0,p[GAME_END],0,margin);
            empty.addView(hint);
            empty.addView(button(h,"Browse Apps","Open App Library",() -> {h.close();h.library(false,null);}));
            ScrollView scroll=new SpringScroll(h);
            scroll.setFillViewport(true);
            scroll.addView(empty);
            page.addView(scroll,-1,-1);
        } else {
            ListView list=new ListView(h);
            SpringScroll.tune(list);
            list.setDivider(null);
            list.setAdapter(new BaseAdapter(){
                public int getCount(){return games.size();}
                public Home.Item getItem(int i){return games.get(i);}
                public long getItemId(int i){return i;}
                public View getView(int i, View old, ViewGroup parent) {
                    LinearLayout row=(LinearLayout)old;
                    if (row==null) {
                        row=new LinearLayout(h);
                        row.setGravity(Gravity.CENTER_VERTICAL);
                        row.setPadding(0,p[GAME_ROW],0,p[GAME_ROW]);
                        row.addView(h.new Tile(),p[GAME_ICON],p[GAME_ICON]);
                        TextView name=text(h,"",17,Color.WHITE,true);
                        name.setMaxLines(2);
                        name.setEllipsize(android.text.TextUtils.TruncateAt.END);
                        name.setGravity(Gravity.START);
                        name.setPadding(p[GAME_START],0,p[GAME_END],0);
                        row.addView(name,new LinearLayout.LayoutParams(0,-2,1));
                        TextView play=text(h,"Play",16,Color.WHITE,true);
                        play.setBackground(h.rounded(p[PLAY_FILL],24));
                        row.addView(play,p[PLAY_WIDTH],p[PLAY_HEIGHT]);
                    }
                    Home.Tile tile=(Home.Tile)row.getChildAt(0);
                    tile.item=getItem(i);
                    tile.invalidate();
                    ((TextView)row.getChildAt(1)).setText(tile.item.name);
                    return row;
                }
            });
            list.setOnItemClickListener((listView,row,i,id)->h.launchFrom(games.get(i),((ViewGroup)row).getChildAt(0)));
            page.addView(list,-1,-1);
        }
        full(h,page,Color.BLACK);
    }
    static void apps(Home h) {
        LinearLayout page=column(h);
        Bitmap soft=h.surface.softened;
        if (soft!=null && !soft.isRecycled()) {
            BitmapDrawable wallpaper=new BitmapDrawable(h.getResources(),soft);
            wallpaper.setColorFilter(0x88000000,PorterDuff.Mode.SRC_ATOP);
            page.setBackground(wallpaper);
        }
        LibraryShelf shelf=h.populateLibrary(page);
        android.app.Dialog dialog=full(h,page,0xff17171a);
        dialog.setOnKeyListener((d,key,e) -> {
            if (key!=KeyEvent.KEYCODE_BACK) return false;
            if (e.getAction()==KeyEvent.ACTION_UP && !e.isCanceled() &&
                !shelf.closeCategory() && !shelf.backToGroups()) dialog.dismiss();
            return true;
        });
    }
    static android.app.Dialog full(Home h, View page, int background) {
        return full(h,page,background,false);
    }
    static android.app.Dialog full(Home h, View page, int background, boolean light) {
        h.close();
        android.app.Dialog dialog = new android.app.Dialog(h.owner(),light ?
            android.R.style.Theme_Material_Light_NoActionBar : android.R.style.Theme_Material_NoActionBar);
        h.popup = dialog;
        Window w = dialog.getWindow();
        w.setBackgroundDrawable(new ColorDrawable(background));
        FrameLayout root = new FrameLayout(h);
        root.addView(page,MATCH_PARENT,MATCH_PARENT);
        insets(w,root,light);
        w.setWindowAnimations(0);
        SpringMotion.sheet(page);
        dialog.setContentView(root);
        dialog.setOnDismissListener(d -> { if (h.popup==dialog) h.popup=null; });
        dialog.show();
        w.setLayout(MATCH_PARENT,MATCH_PARENT);
        return dialog;
    }
}
