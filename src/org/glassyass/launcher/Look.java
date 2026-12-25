// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import java.util.Arrays;

// A look contains only presentation preferences. Never include app identities,
// wallpaper URIs, permissions, or the user's arrangement in a saved look.
final class Look {
    static final int SIZE=0, LABELS=1, FONT=2, WEIGHT=3, SHADOW=4, ICON_MODE=5,
        WASH=6, TRANSITION=7, REDUCED=8, UP=9, DOWN=10, INK=11, ICON=12, SKY=13,
        PEBBLE=14, DOT=15, LIBRARY=16, FOLDER=17, RESULT=18, ACCENT=19, SWITCH=20,
        RADIO=21, METER=22, MONTH=23, HAND=24, CLOCK=25, DAY=26, WEEKEND=27,
        PANEL=28, CARD=29, TEXT=30, SUB=31, SHADE=32, FACE=33, MARK=34, TODAY=35,
        WIDGET_INK=36, DIAL=37, SECONDS=38, FRAME=39, CAPTIONS=40, OFFSET=41;
    // Zero means use the original theme. An explicit color is always opaque.
    static final int[] colors = {0xffffffff,0xff9aedff,0xff000000,0xfff8faff,0xffffffff,
        0xffffffff,0xffffffff,0xffffffff,0xff007aff,0xff34c759,0xff0020d3,0xffffffff,
        0xffff4539,0xffff9600,0xff161619,0xffffffff,0xffabaeb6,0xff18191d,0xff29292e,
        0xffffffff,0xffaaaab3,0xff000000,0xffffffff,0xff111111,0xffffffff,0xffffffff};
    static final int ALL=0, DOCK=1, SEARCH=2, FOLDERS=3, SHELF=4, CONTROL=5, MENU=6,
        LEFT=7, RIGHT=8;
    static final String[] surfaces = {"All surfaces","Dock","Search","Folders","App Library","Control Center","Menus",
        "Widget 1","Widget 2"};
    static final int MODE=0, TINT=1, END=2, OPACITY=3, ANGLE=4, SHINE=5, EDGE=6, STROKE=7,
        GRAIN=8, CURVE=9, PATTERN=10, DEPTH=11, PHOTO=12, PIGMENT=13, LIGHT=14, STRIDE=15;
    static final int ORIGINAL=0, GLASS=1, MATTE=2, GRADIENT=3, GLOSS=4, METAL=5, PEARL=6,
        STRIPE=7, DOTS=8, GRID=9, OUTLINE=10, BARE=11, CLAY=12;
    static final String[] finishes = {"Original","Tinted glass","Solid","Gradient","Gloss","Brushed metal",
        "Pearl","Stripes","Dots","Grid","Outline","Bare","Clay"};
    static final String[] patterns = {"None","Linen","Twill","Paper","Terrazzo","Checks","Waves",
        "Diamonds","Herringbone","Carbon","Pinholes","Wood","Marble","Honeycomb","Custom image"};
    static final int IMAGE=14;
    static final String[] presets = {"Original","Lagoon","Dusk","Ink","Orchid","Blueprint","Pottery"};
    private static final int[] lo={80,0,80,0,0,0,0,1,0,0,0}, hi={120,1,115,2,3,2,100,5,1,6,6};
    private static final int[] ranges={CLAY,-1,-1,100,360,100,-1,50,128,100,IMAGE,100,Integer.MAX_VALUE,-1,-1};
    private static final int[] base={ORIGINAL,0xff257eaa,0xff6436ad,38,135,0,0xffffffff,0,14,100,0,35,0,0,0};
    final int[] v = new int[OFFSET + STRIDE * surfaces.length];
    Look() {
        v[SIZE]=v[FONT]=100;
        v[LABELS]=v[SHADOW]=v[TRANSITION]=1;
        v[SECONDS]=v[CAPTIONS]=1;
        v[FRAME]=6;
        System.arraycopy(base,0,v,OFFSET,STRIDE);
        for (int i=1;i<surfaces.length;i++) v[start(i)]=-1;
    }
    Look copy() {
        Look result = new Look();
        System.arraycopy(v,0,result.v,0,v.length);
        return result;
    }
    int color(int key, int fallback) { return v[key]==0 ? fallback : v[key]; }
    int color(int key) { return color(key, colors[key-INK]); }
    int wash() { return (color(SKY) & 0xffffff) | (v[WASH]*255/100 << 24); }
    boolean darkSurface(int area,boolean fallback) {
        int mode=get(area,MODE);
        if (mode==ORIGINAL || mode==BARE || mode==OUTLINE || get(area,OPACITY)<64) return fallback;
        int light=brightness(get(area,TINT));
        if (mode>=GRADIENT && mode<=GRID) light=(light+brightness(get(area,END)))/2;
        return light<142;
    }
    private static int brightness(int c) {
        return (54*(c>>16&255)+183*(c>>8&255)+19*(c&255))>>8;
    }
    int settingsInk(int fallback) {
        if (v[TEXT]!=0) return v[TEXT];
        if (v[CARD]==0 && v[PANEL]==0) return fallback;
        return brightness(color(CARD,v[PANEL]))<142?0xffffffff:0xff101219;
    }
    int settingsBg(int key,int fallback) {
        // Setting a single background should leave the list and page legible.
        int other=key==CARD?PANEL:CARD;
        if (v[key]!=0 || v[other]==0) return color(key,fallback);
        if ((brightness(v[other])<142)==(brightness(fallback)<142)) return fallback;
        return brightness(v[other])<142 ? (key==CARD?0xff292931:0xff141418)
                                        : (key==CARD?0xffffffff:0xfff2f1f6);
    }
    static int start(int area) { return OFFSET + area*STRIDE; }
    boolean linked(int area) { return area!=ALL && v[start(area)]<0; }
    int get(int area,int key) { return v[(linked(area)?OFFSET:start(area))+key]; }
    void set(int area,int key,int value) {
        int at=start(area);
        if (linked(area)) System.arraycopy(v,OFFSET,v,at,STRIDE);
        v[at+key]=value;
    }
    void link(int area) {
        if (area==ALL) return;
        int at=start(area);
        Arrays.fill(v,at,at+STRIDE,0);
        v[at]=-1;
    }
    void accent(int color) {
        for (int key : new int[]{ACCENT,SWITCH,RADIO,METER,MONTH,HAND,DOT}) v[key]=color;
    }
    void finish(int area, int mode) {
        set(area,MODE,mode);
        set(area,OPACITY,mode==GLASS ? 38 : 100);
        set(area,SHINE,mode==GLOSS ? 62 : mode==PEARL ? 35 : mode==CLAY ? 58 : 0);
        set(area,STROKE,mode==OUTLINE ? 15 : 0);
    }
    static Look preset(int index) {
        Look look = new Look();
        if (index==0) return look;
        if (index==6) {
            look.accent(0xffffab7c);
            look.v[MONTH]=0xff70291a;
            look.v[WEEKEND]=0xffffe2c9;
            look.v[SKY]=0xff593132; look.v[WASH]=49;
            look.finish(ALL,CLAY);
            look.set(ALL,TINT,0xffb86854); look.set(ALL,PATTERN,3); look.set(ALL,DEPTH,14);
            return look;
        }
        int[] a = {0,0xff42edd2,0xffffb274,0xffd3d9ec,0xffef9cff,0xff6ed1ff};
        int[] b = {0,0xff09667a,0xff982d58,0xff17191d,0xff783989,0xff14315e};
        int[] e = {0,0xff142d59,0xff5b348a,0xff485061,0xff313275,0xff5099dc};
        int[] m = {0,GLASS,GRADIENT,MATTE,PEARL,GRID};
        look.accent(a[index]);
        look.v[SKY]=b[index]; look.v[WASH]=index==3 ? 68 : 27;
        look.v[ICON]=a[index];
        if (index==3) look.v[ICON_MODE]=1;
        look.finish(ALL,m[index]);
        look.set(ALL,TINT,b[index]); look.set(ALL,END,e[index]);
        look.set(ALL,EDGE,a[index]); look.set(ALL,STROKE,8);
        return look;
    }
    String encode() {
        StringBuilder out = new StringBuilder("GA1");
        for (int value:v) out.append(',').append(value);
        return out.toString();
    }
    static Look read(String code) {
        if (code==null || code.length()>1500 || !code.startsWith("GA1,")) return null;
        Look result = new Look();
        String[] parts=code.split(",",-1);
        if (parts.length!=result.v.length+1) return null;
        try {
            for (int i=0;i<result.v.length;i++) {
                int n=Integer.parseInt(parts[i+1]);
                if (i<INK) {
                    if (n<lo[i] || n>hi[i]) return null;
                } else if (i<DIAL) {
                    if (n!=0 && n>>>24!=255) return null;
                } else if (i<OFFSET) {
                    if (n<0 || n>(i==FRAME?16:i==DIAL?2:1)) return null;
                } else {
                    int area=(i-OFFSET)/STRIDE, key=(i-OFFSET)%STRIDE;
                    if (key==MODE && n==-1 && area>0) { result.link(area); continue; }
                    if (key!=MODE && result.linked(area)) continue;
                    if ((key==PIGMENT || key==LIGHT) && n==0) { result.v[i]=0; continue; }
                    int max=ranges[key];
                    if (max<0 ? n>>>24!=255 : n<0 || n>max || (key==GRAIN && n<3)) return null;
                }
                result.v[i]=n;
            }
            return result;
        } catch(NumberFormatException ignored) { return null; }
    }
}
