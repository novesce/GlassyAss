// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;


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
    static { System.loadLibrary("glassyass"); }
    static final int PRESET=0, SET=1, LINK=2, MATCH=3, FINISH=4, TEXTURE=5,
        PICTURE=6, RESET_COLORS=7, LINK_ALL=8, STYLE_SAMPLE=9, TEXTURE_SAMPLE=10;
    // Colors include wash and all global swatches. Surface colors travel with materials.
    // Icons include label styling. Motion includes both swipe actions.
    static final int MIX_COLORS=1, MIX_MATERIALS=2, MIX_ICONS=4, MIX_WIDGETS=8, MIX_MOTION=16,
        MIX_ALL=MIX_COLORS|MIX_MATERIALS|MIX_ICONS|MIX_WIDGETS|MIX_MOTION;
    private static final int COUNT=OFFSET + STRIDE * surfaces.length;
    static final int HISTORY_WORDS=40*COUNT;
    private static native void mixInto(int[] v,int[] source,int mask);
    private static native void copyFinish(int[] v,int from,int mask);
    private static native void recipe(int[] v,int area,int index);
    private static native void change(int[] v,int operation,int area,int key,int value);
    private static native void variants(int[] v,int operation,int area,int[][] out);
    private static native int gallery(int[] v,int[][] styles,String[] codes,int[][] saved);
    private static native int contrast(int[] v,int key,int fallback);
    private static native boolean decode(int[] v,String code);
    private static native String serialize(int[] v);
    private static native int history(int[] v,int[] slots,int cursor,int direction);
    final int[] v;
    private Look(int[] values) { v=values; }
    Look() { this(new int[COUNT]); change(v,PRESET,ALL,0,0); }
    Look copy() { return new Look(v.clone()); }
    Look mix(Look source,int mask) {
        Look result=copy();
        if(source!=null) mixInto(result.v,source.v,mask);
        return result;
    }
    // Snapshot the effective finish, even when the source inherits from ALL.
    Look copySurfaces(int from,int mask) {
        Look result=copy();
        copyFinish(result.v,from,mask);
        return result;
    }
    Look finishRecipe(int area,int index) {
        Look result=copy();
        recipe(result.v,area,index);
        return result;
    }
    // Hot reads use the existing flat snapshot. No native calls for individual
    // colors or material properties while drawing the workspace.
    int color(int key,int fallback) { return v[key]==0 ? fallback : v[key]; }
    int color(int key) { return color(key,colors[key-INK]); }
    int wash() { return (color(SKY)&0xffffff) | (v[WASH]*255/100<<24); }
    static int start(int area) { return OFFSET+area*STRIDE; }
    boolean linked(int area) { return area!=ALL && v[start(area)]<0; }
    int get(int area,int key) { return v[(linked(area)?OFFSET:start(area))+key]; }
    boolean darkSurface(int area,boolean fallback) { return contrast(v,-1-area,fallback?1:0)!=0; }
    int settingsInk(int fallback) { return contrast(v,TEXT,fallback); }
    int settingsBg(int key,int fallback) { return contrast(v,key,fallback); }
    void set(int area,int key,int value) { change(v,SET,area,key,value); }
    void link(int area) { change(v,LINK,area,0,0); }
    void linkAll() { change(v,LINK_ALL,ALL,0,0); }
    void resetColors() { change(v,RESET_COLORS,ALL,0,0); }
    void accent(int color) { change(v,MATCH,ALL,0,color); }
    void finish(int area,int mode) { change(v,FINISH,area,0,mode); }
    void texture(int area,int type) { change(v,TEXTURE,area,0,type); }
    void picture(int area,int id) { change(v,PICTURE,area,0,id); }
    static Look preset(int index) {
        int[] values=new int[COUNT];
        change(values,PRESET,ALL,0,index);
        return new Look(values);
    }
    private Look[] samples(int op,int area,int count) {
        int[][] data=new int[count][COUNT];
        variants(v,op,area,data);
        Look[] result=new Look[count];
        for(int i=0;i<count;i++) result[i]=new Look(data[i]);
        return result;
    }
    Look[] styles() { return samples(STYLE_SAMPLE,ALL,presets.length); }
    Look[] materials(int area) { return samples(FINISH,area,finishes.length); }
    Look[] textures(int area) { return samples(TEXTURE_SAMPLE,area,IMAGE); }
    String encode() { return serialize(v); }
    static Look read(String code) {
        if(code==null || code.length()>1500 || !code.startsWith("GA1,")) return null;
        int[] values=new int[COUNT];
        if(decode(values,code)) return new Look(values);
        return localDigits(code);
    }
    private static Look localDigits(String code) {
        if(code==null || code.length()>1500 || !code.startsWith("GA1,")) return null;
        // Older imports accepted decimal digits from other scripts via parseInt.
        char[] local=null;
        for(int i=4;i<code.length();i++) if(code.charAt(i)>127) {
            int n=Character.digit(code.charAt(i),10);
            if(n<0) return null;
            if(local==null) local=code.toCharArray();
            local[i]=(char)('0'+n);
        }
        if(local==null) return null;
        int[] values=new int[COUNT];
        return decode(values,new String(local)) ? new Look(values) : null;
    }
    final class Gallery {
        final Look[] styles=new Look[presets.length], saved=new Look[8];
        final int selected;
        int empty=-1;
        Gallery(String[] codes) {
            int[][] samples=new int[styles.length][COUNT], slots=new int[saved.length][];
            selected=gallery(v,samples,codes,slots);
            for(int i=0;i<styles.length;i++) styles[i]=new Look(samples[i]);
            for(int i=0;i<saved.length;i++) {
                saved[i]=slots[i]==null ? localDigits(codes[i]) : new Look(slots[i]);
                if(saved[i]==null && empty<0) empty=i;
            }
        }
    }
    static final class History {
        private int[] slots;
        private int cursor;
        boolean canUndo() { return (cursor&255)!=0; }
        boolean canRedo() { return (cursor&0xff00)!=0; }
        void mark(Look look) {
            if(slots==null) slots=new int[HISTORY_WORDS];
            cursor=history(look.v,slots,cursor,0);
        }
        void restore(Look look,boolean redo) {
            if(redo?canRedo():canUndo()) cursor=history(look.v,slots,cursor,redo?1:-1);
        }
    }
}
