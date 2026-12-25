// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;
import android.app.AlertDialog;
import android.content.res.ColorStateList;
import android.graphics.*;
import android.graphics.drawable.*;
import android.view.*;
import android.widget.*;
import java.util.*;
import java.util.function.IntConsumer;
import static org.glassyass.launcher.Look.*;

// A single draft, independent of the active launcher. Slider drags are one
// edit each. Neither Cancel nor Undo has to roll back a renderer or a grid.
final class Customize {
    private static final int LOOKS=0, MATERIALS=1, COLORS=2, WIDGETS=3, ICONS=4, MOTION=5, MORE=6;
    private static final String[] tabs={"Looks","Surfaces","Colors","Widgets","Icons","Swipes","More"};
    private static final int MINT=0xff99f3d8, MUTED=0xffbdc7da, TILE=0xff2b2f3c;
    private final Home h;
    private final SettingsHub hub;
    private final Look before;
    private Look look;
    private final ArrayDeque<Look> undo=new ArrayDeque<>(), redo=new ArrayDeque<>();
    private final LinkedHashSet<Integer> recent=new LinkedHashSet<>();
    private final TextView[] headings=new TextView[tabs.length];
    private TextView back,forward,apply;
    private LookPreview preview;
    private LinearLayout body;
    private ScrollView scroll;
    private HorizontalScrollView nav;
    private int page,area,slot,focus=-1;
    private boolean pinned;
    private final int columns;
    Customize(Home h) {
        this.h=h;
        hub=new SettingsHub(h);
        before=h.look.copy();
        before.v[SIZE]=h.percent;
        before.v[LABELS]=h.labels?1:0;
        before.v[TRANSITION]=h.prefs.getInt("transition",1);
        before.v[REDUCED]=h.prefs.getBoolean("reduced",false)?1:0;
        look=before.copy();
        columns=h.surface.getWidth()<h.dp(340) || h.getResources().getConfiguration().fontScale>1.2 ? 2:3;
    }
    void materials() { page=MATERIALS; show(); }
    void widget(int index) { page=WIDGETS; slot=index; show(); }
    private int dp(float n) { return h.dp(n); }
    private TextView label(String name,int size,int color) {
        TextView v=h.title(name,size);
        v.setTextColor(color);
        return v;
    }
    private LinearLayout bar() {
        LinearLayout row=new LinearLayout(h);
        row.setGravity(Gravity.CENTER_VERTICAL);
        return row;
    }
    private void flex(LinearLayout row,View child,float weight) {
        LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(0,-2,weight);
        p.setMargins(dp(2),dp(3),dp(2),dp(3));
        row.addView(child,p);
    }
    private TextView button(String name, Runnable tap) {
        TextView b=label(name,14,Color.WHITE);
        b.setGravity(Gravity.CENTER);
        b.setPadding(dp(6),dp(8),dp(6),dp(8));
        b.setMinHeight(dp(42));
        b.setBackground(new RippleDrawable(ColorStateList.valueOf(0x33ffffff),h.rounded(TILE,13),null));
        b.setOnClickListener(v->tap.run());
        b.setFocusable(true);
        return b;
    }
    private void active(TextView b,boolean selected) {
        b.setSelected(selected);
        b.setBackground(h.rounded(selected?0xff224c48:TILE,13));
        b.setTextColor(selected?MINT:Color.WHITE);
        b.setTypeface(selected?h.art.bold:h.art.font);
    }
    void show() {
        LinearLayout shell=h.column(), header=bar();
        TextView cancel=button("Cancel",h::close);
        cancel.setBackground(null);
        header.addView(cancel,dp(64),-2);
        TextView title=label("Customize",19,Color.WHITE);
        title.setGravity(Gravity.CENTER);
        flex(header,title,1);
        apply=button("Apply",()->commit(h::close));
        apply.setTextColor(0xff12312c);
        apply.setTypeface(h.art.bold);
        apply.setBackground(h.rounded(MINT,18));
        header.addView(apply,dp(68),dp(40));
        shell.addView(header);
        preview=new LookPreview(h,false);
        preview.setContentDescription("Look preview");
        pinned=h.surface.getHeight()-h.surface.top-h.surface.bottom>=dp(490);
        if (pinned) {
            LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(-1,
                Math.min(dp(132),h.surface.getHeight()/6));
            p.topMargin=dp(8); shell.addView(preview,p);
        }
        LinearLayout history=bar();
        back=button("Undo",()->restore(undo,redo));
        forward=button("Redo",()->restore(redo,undo));
        flex(history,back,1); flex(history,forward,1);
        TextView compare=button("Hold to compare",()->{});
        compare.setOnTouchListener((v,e)->{
            int action=e.getActionMasked();
            if(action==MotionEvent.ACTION_DOWN) sample(before);
            if(action==MotionEvent.ACTION_CANCEL || action==MotionEvent.ACTION_UP) sample(look);
            return false;
        });
        flex(history,compare,1.6f);
        if (pinned) shell.addView(history);
        nav=new HorizontalScrollView(h);
        nav.setHorizontalScrollBarEnabled(false);
        LinearLayout strip=bar();
        for(int i=0;i<tabs.length;i++) {
            int k=i;
            TextView tab=headings[i]=button(tabs[i],()->select(k));
            tab.setPadding(dp(10),dp(6),dp(10),dp(6));
            strip.addView(tab);
        }
        nav.addView(strip);
        LinearLayout sections=bar();
        sections.addView(nav,new LinearLayout.LayoutParams(0,-2,1));
        TextView jump=button("•••",()->new AlertDialog.Builder(h.owner()).setTitle("Customize")
            .setItems(tabs,(dialog,which)->select(which)).show());
        jump.setContentDescription("All customization sections");
        sections.addView(jump,dp(42),-2);
        shell.addView(sections);
        scroll=new ScrollView(h);
        LinearLayout content=h.column();
        if (!pinned) { content.addView(preview,-1,dp(106)); content.addView(history); }
        body=h.column();
        content.addView(body);
        scroll.addView(content);
        shell.addView(scroll,new LinearLayout.LayoutParams(-1,0,1));
        select(page);
        h.sheet(shell,true,null);
    }
    private void select(int k) {
        page=k; focus=-1;
        for(int i=0;i<tabs.length;i++) {
            TextView v=headings[i];
            v.setSelected(k==i);
            v.setTextColor(k==i?MINT:MUTED);
            v.setTypeface(k==i?h.art.bold:h.art.font);
            v.setBackground(k==i?h.rounded(0xff224c48,14):null);
        }
        nav.post(()->nav.smoothScrollTo(headings[k].getLeft()-(nav.getWidth()-headings[k].getWidth())/2,0));
        render(0);
    }
    private boolean dirty() { return !Arrays.equals(look.v,before.v); }
    private void commit(Runnable next) {
        if (h.ptr==0) return;
        if (dirty()) {
            h.look=look.copy();
            h.percent=look.v[SIZE];
            h.labels=look.v[LABELS]!=0;
            h.prefs.edit().putString("look",look.encode()).putInt("size",h.percent)
                .putBoolean("labels",h.labels).putInt("transition",look.v[TRANSITION])
                .putBoolean("reduced",look.v[REDUCED]!=0).apply();
            h.refreshMotion();
            h.surface.changeLook(before.v[SIZE]!=h.percent || before.v[LABELS]!=look.v[LABELS]);
        }
        next.run();
    }
    private void leave(Runnable next) {
        if (!dirty()) { next.run(); return; }
        new AlertDialog.Builder(h.owner()).setTitle("Apply your changes first?")
            .setPositiveButton("Apply and open",(d,w)->commit(next))
            .setNegativeButton("Stay here",null).show();
    }
    private void mark() {
        if (undo.size()>=40) undo.removeFirst();
        undo.addLast(look.copy());
        redo.clear();
    }
    private void restore(ArrayDeque<Look> from, ArrayDeque<Look> to) {
        if (from.isEmpty()) return;
        to.addLast(look);
        look=from.removeLast();
        render(scroll.getScrollY());
    }
    private void edit(Runnable change) {
        mark();
        change.run();
        render(scroll.getScrollY());
    }
    private void sample(Look draft) {
        int target=page==MATERIALS?area:page==WIDGETS?LEFT+slot:DOCK;
        if (page==COLORS) {
            if (focus==PEBBLE || focus==DOT || focus==RESULT) target=SEARCH;
            if (focus==FOLDER) target=FOLDERS;
            if (focus==LIBRARY) target=SHELF;
        }
        preview.update(draft,target,focus);
    }
    private void refresh() {
        sample(look);
        back.setEnabled(!undo.isEmpty()); forward.setEnabled(!redo.isEmpty());
        back.setAlpha(undo.isEmpty()?.45f:1); forward.setAlpha(redo.isEmpty()?.45f:1);
        apply.setText(dirty()?"Apply":"Done");
    }
    private void render(int y) {
        body.removeAllViews();
        switch(page) {
        case LOOKS: looks(); break;
        case MATERIALS: surfaces(); break;
        case COLORS: colors(); break;
        case WIDGETS: widgets(); break;
        case ICONS: icons(); break;
        case MOTION: motion(); break;
        case MORE: more(); break;
        }
        refresh();
        body.addView(new Space(h),-1,dp(16));
        scroll.post(()->scroll.scrollTo(0,y));
    }
    private void section(String name) {
        TextView t=label(name,17,Color.WHITE);
        t.setTypeface(h.art.bold);
        t.setPadding(dp(3),dp(15),0,dp(6));
        body.addView(t);
    }
    private void note(String name) {
        TextView t=label(name,13,MUTED);
        t.setPadding(dp(4),dp(6),dp(3),dp(6));
        body.addView(t);
    }
    private void link(String name,Runnable next) {
        TextView b=button(name+"   ›",()->leave(next));
        b.setGravity(Gravity.START|Gravity.CENTER_VERTICAL);
        b.setPaddingRelative(dp(14),dp(10),dp(12),dp(10));
        body.addView(b,-1,-2);
        body.addView(new Space(h),-1,dp(4));
    }
    private void choices(String[] names,int selected,int count,IntConsumer change) {
        LinearLayout row=null;
        for(int i=0;i<names.length;i++) {
            if (i%count==0) { row=bar(); body.addView(row); }
            int k=i;
            TextView b=button(names[i],()->{if (k!=selected) change.accept(k);});
            active(b,i==selected);
            flex(row,b,1);
        }
        if(row!=null && names.length%count!=0)
            flex(row,new Space(h),count-names.length%count);
    }
    private void options(String name,int key,String... names) {
        section(name);
        choices(names,look.v[key],Math.min(names.length,columns),i->edit(()->look.v[key]=i));
    }
    private void slider(String name,int min,int max,int value,String unit,IntConsumer set) {
        LinearLayout row=bar();
        flex(row,label(name,14,Color.WHITE),1);
        TextView number=label(value+unit,14,MINT);
        row.addView(number);
        body.addView(row);
        SeekBar seek=new SeekBar(h);
        seek.setMax(max-min); seek.setProgress(value-min);
        seek.setContentDescription(name);
        seek.setProgressTintList(ColorStateList.valueOf(MINT));
        seek.setThumbTintList(ColorStateList.valueOf(MINT));
        seek.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
            boolean drag,recorded;
            public void onStartTrackingTouch(SeekBar v) { drag=true; recorded=false; }
            public void onStopTrackingTouch(SeekBar v) { drag=false; }
            public void onProgressChanged(SeekBar v,int progress,boolean user) {
                if(!user) return;
                if(!drag || !recorded) { mark(); recorded=true; }
                set.accept(min+progress);
                number.setText((min+progress)+unit);
                refresh();
            }
        });
        body.addView(seek,-1,dp(40));
    }
    private void color(String name,int value,boolean auto,IntConsumer set,Runnable reset) {
        LinearLayout row=bar();
        row.setBackground(h.rounded(TILE,13));
        row.setPadding(dp(10),dp(7),dp(10),dp(7));
        row.setMinimumHeight(dp(48));
        View chip=new View(h);
        GradientDrawable bg=h.rounded(value,10); bg.setStroke(1,0x66ffffff);
        chip.setBackground(bg);
        row.addView(chip,dp(35),dp(31));
        TextView title=label(name,14,Color.WHITE);
        title.setPaddingRelative(dp(8),0,dp(2),0);
        flex(row,title,1);
        row.addView(label(auto?"Auto":ColorPicker.code(value),13,MUTED));
        row.setFocusable(true);
        row.setOnClickListener(v->new ColorPicker(h,name,value,recent.stream().mapToInt(x->x).toArray(),
            c->{recent.add(c); if(recent.size()>6) recent.remove(recent.iterator().next()); edit(()->set.accept(c));},
            ()->edit(reset)));
        body.addView(row);
        body.addView(new Space(h),-1,dp(4));
    }
    private void ink(String name,int key) {
        color(name,look.color(key),look.v[key]==0,c->{focus=key;look.v[key]=c;},
            ()->{focus=key;look.v[key]=0;});
    }
    private void tiles(String[] names,Look[] samples,int target,int selected,IntConsumer change) {
        LinearLayout row=null;
        for(int i=0;i<names.length;i++) {
            if(i%columns==0) { row=bar(); body.addView(row); }
            int k=i;
            LinearLayout tile=h.column();
            GradientDrawable bg=h.rounded(i==selected?0xff224c48:TILE,14);
            if (i==selected) bg.setStroke(dp(1.5f),MINT);
            tile.setBackground(bg);
            tile.setFocusable(true); tile.setSelected(i==selected);
            tile.setPadding(dp(4),dp(4),dp(4),dp(7));
            tile.setOnClickListener(v->change.accept(k));
            LookPreview mini=new LookPreview(h,true);
            mini.update(samples[i],target,-1);
            tile.addView(mini,-1,dp(45));
            TextView name=label(names[i],13,i==selected?MINT:Color.WHITE);
            name.setGravity(Gravity.CENTER);
            name.setMinHeight(dp(22));
            tile.addView(name);
            flex(row,tile,1);
        }
        if(row!=null && names.length%columns!=0) flex(row,new Space(h),columns-names.length%columns);
    }
    private void looks() {
        section("Start with a look");
        Look[] samples=new Look[presets.length];
        int selected=-1;
        for(int i=0;i<samples.length;i++) {
            Look l=samples[i]=Look.preset(i);
            for(int k:new int[]{UP,DOWN,REDUCED,TRANSITION,SIZE,LABELS,FONT,WEIGHT,SHADOW,
                        DIAL,SECONDS,CAPTIONS,FRAME}) l.v[k]=look.v[k];
            if(Arrays.equals(l.v,look.v)) selected=i;
        }
        tiles(presets,samples,ALL,selected,i->edit(()->look=samples[i]));
        note("Looks change colors and finishes. Your layout, swipes and widget choices stay in place.");
        section("My looks");
        int empty=-1;
        for(int i=0;i<8;i++) {
            int id=i;
            Look l=Look.read(h.prefs.getString("look."+i,null));
            if (l==null) { if (empty<0) empty=i; continue; }
            String name=h.prefs.getString("lookName."+i,"My look");
            LinearLayout row=bar();
            LookPreview mini=new LookPreview(h,true);
            mini.update(l,DOCK,-1);
            row.addView(mini,dp(58),dp(42));
            flex(row,button(name,()->edit(()->look=l.copy())),1);
            TextView manage=button("•••",()->new AlertDialog.Builder(h.owner()).setTitle(name)
                .setItems(new String[]{"Replace with current draft","Delete saved look"},(d,which)->{
                    if(which==0) save(id,name);
                    else new AlertDialog.Builder(h.owner()).setTitle("Delete saved look?")
                        .setNegativeButton("Cancel",null).setPositiveButton("Delete",(dialog,w)->{
                            h.prefs.edit().remove("look."+id).remove("lookName."+id).apply();
                            render(scroll.getScrollY());
                        }).show();
                }).show());
            manage.setContentDescription("Manage "+name);
            row.addView(manage,dp(46),-2);
            body.addView(row);
        }
        int id=empty;
        if(id>=0) body.addView(button("＋  Save this draft",()->save(id,"Look "+(id+1))),-1,-2);
        note("Save up to eight looks, including icon sizes, widget styling and gestures. Tap a name to try it.");
        section("Start over");
        body.addView(button("Reset customization",()->edit(()->look=new Look())),-1,-2);
        note("Reset only changes this draft. Saved looks, textures, apps and widget positions are kept.");
    }
    private void save(int id,String name) {
        EditText field=new EditText(h.owner());
        field.setSingleLine();
        field.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(32)});
        field.setText(name); field.selectAll();
        new AlertDialog.Builder(h.owner()).setTitle("Save look").setView(field).setNegativeButton("Cancel",null)
            .setPositiveButton("Save",(d,w)->{
                String title=field.getText().toString().trim();
                h.prefs.edit().putString("look."+id,look.encode())
                    .putString("lookName."+id,title.isEmpty()?name:title).apply();
                render(scroll.getScrollY());
            }).show();
    }
    private String[] targets() {
        String[] names=surfaces.clone();
        for(int i=0;i<2;i++) names[LEFT+i]+=" · "+h.slots.label(i);
        return names;
    }
    private void surfaces() {
        String[] names=targets();
        TextView target=button(names[area]+"    ▾",()->new AlertDialog.Builder(h.owner())
            .setTitle("Apply finish to").setItems(names,(d,i)->{area=i;render(0);}).show());
        target.setTextColor(MINT);
        body.addView(target,-1,-2);
        if (area!=ALL) {
            if (look.linked(area)) note("Uses All surfaces. Edit here to give this one its own finish.");
            else body.addView(button("Use All surfaces again",()->edit(()->look.link(area))),-1,-2);
        } else {
            int overrides=0;
            for(int i=1;i<names.length;i++) if(!look.linked(i)) overrides++;
            if(overrides>0)
                body.addView(button("Link all surfaces again ("+overrides+" custom)",()->edit(()->{
                    for(int i=1;i<names.length;i++) look.link(i);
                })),-1,-2);
            else note("Choose a surface above to customize it separately.");
        }
        int mode=look.get(area,MODE);
        LinearLayout shortcuts=bar();
        flex(shortcuts,button("Colors",()->jump(false)),1);
        flex(shortcuts,button("Texture",()->jump(true)),1);
        flex(shortcuts,button("Edges",()->jump(false,true)),1);
        body.addView(shortcuts);
        section("Finish");
        Look[] samples=new Look[finishes.length];
        for(int i=0;i<samples.length;i++) {
            samples[i]=look.copy();
            samples[i].finish(area,i);
        }
        tiles(finishes,samples,area,mode,i->{ if(i!=mode) edit(()->look.finish(area,i)); });
        if(mode==ORIGINAL || mode==BARE) {
            note(mode==BARE?"Hides the plate. Icons and controls keep their touch areas."
                :"Original uses your rendering settings. Choose Tinted glass to layer color or texture over it.");
            body.addView(button("Add a texture",()->jump(true)),-1,-2);
            link("Liquid Ass optics & rendering",h.glass::panel);
            return;
        }
        if(mode!=OUTLINE) {
            section(mode==GLASS?"Glass tint":"Palette");
            paletteTitle=body.getChildAt(body.getChildCount()-1);
            finishColor("Base color",TINT);
            if(mode!=GLASS && mode!=MATTE && mode!=CLAY) finishColor("Second color",END);
            if(mode==GLASS) note("Tint overlays your current material. Full rendering with Liquid Ass enabled keeps refraction.");
        }
        adjust(mode==GLASS?"Tint strength":"Opacity",OPACITY,0,100,"%");
        if(mode!=OUTLINE) {
            textures();
            section("Lighting");
            lightColor("Highlight color",LIGHT);
            adjust(mode==CLAY?"Raised edge":"Shine",SHINE,0,100,"%");
            adjust("Direction",ANGLE,0,360,"°");
        }
        section("Edges");
        edgesTitle=body.getChildAt(body.getChildCount()-1);
        if(mode==OUTLINE) paletteTitle=edgesTitle;
        if(mode!=GLASS) adjust("Corner radius",CURVE,0,100,"%");
        finishColor("Rim color",EDGE);
        adjust("Rim width",STROKE,mode==OUTLINE?1:0,50," × 0.1 dp");
        link("Liquid Ass optics & rendering",h.glass::panel);
    }
    private void finishColor(String name,int field) {
        color(name,look.get(area,field),false,c->look.set(area,field,c),
            ()->look.set(area,field,new Look().get(ALL,field)));
    }
    private void lightColor(String name,int field) {
        int current=look.get(area,field);
        color(name,current==0?Color.WHITE:current,current==0,c->look.set(area,field,c),
            ()->look.set(area,field,0));
    }
    private void adjust(String name,int field,int low,int high,String unit) {
        slider(name,low,high,look.get(area,field),unit,i->look.set(area,field,i));
    }
    private View textureTitle, paletteTitle, edgesTitle;
    private void jumpTo(View title) {
        if (title!=null) scroll.post(()->scroll.scrollTo(0,body.getTop()+title.getTop()));
    }
    private void jump(boolean texture) {
        jump(texture,false);
    }
    private void jump(boolean texture,boolean edges) {
        int mode=look.get(area,MODE);
        if(mode==ORIGINAL || mode==BARE || (texture && mode==OUTLINE)) {
            new AlertDialog.Builder(h.owner()).setTitle("Start with tinted glass?")
                .setMessage("Try a colored layer over the original finish for "+targets()[area]+". You can switch materials before applying.")
                .setNegativeButton("Cancel",null).setPositiveButton("Try it",(d,w)->{
                    edit(()->look.finish(area,GLASS));
                    jumpTo(edges?edgesTitle:texture?textureTitle:paletteTitle);
                }).show();
        } else jumpTo(edges?edgesTitle:texture?textureTitle:paletteTitle);
    }
    private void photo(int id) {
        if(!body.isAttachedToWindow()) return;
        edit(()->{
            look.set(area,PATTERN,IMAGE);
            look.set(area,PHOTO,id);
            look.set(area,GRAIN,72);
            look.set(area,DEPTH,90);
        });
    }
    private void textures() {
        section("Texture");
        textureTitle=body.getChildAt(body.getChildCount()-1);
        int current=look.get(area,PATTERN);
        Look[] samples=new Look[IMAGE];
        for(int i=0;i<IMAGE;i++) {
            samples[i]=look.copy();
            samples[i].set(area,PATTERN,i);
            samples[i].set(area,DEPTH,85);
            samples[i].set(area,GRAIN,30);
        }
        tiles(Arrays.copyOf(patterns,IMAGE),samples,area,current,i->edit(()->{
            look.set(area,PATTERN,i);
            if(current==IMAGE || current==0) {
                look.set(area,DEPTH,50); look.set(area,GRAIN,32);
            }
        }));
        section("My textures");
        if (current==IMAGE && h.textures.images.get(look.get(area,PHOTO))==null)
            note("This texture is missing. Choose an image below.");
        LinearLayout row=null;
        for(int i=0;i<h.textures.images.size();i++) {
            if(i%4==0) { row=bar(); body.addView(row); }
            int id=h.textures.images.keyAt(i);
            ImageView image=new ImageView(h);
            image.setImageBitmap(h.textures.images.valueAt(i));
            image.setScaleType(ImageView.ScaleType.CENTER_CROP);
            image.setBackground(h.rounded(current==IMAGE && id==look.get(area,PHOTO)?MINT:TILE,12));
            image.setPadding(dp(3),dp(3),dp(3),dp(3));
            image.setClipToOutline(true);
            image.setContentDescription("Texture "+(i+1));
            image.setOnClickListener(v->photo(id));
            image.setOnLongClickListener(v->{
                new AlertDialog.Builder(h.owner()).setTitle("Delete this texture?")
                    .setMessage("Removes this image from all saved and active looks, even if you cancel the draft.")
                    .setNegativeButton("Keep",null).setPositiveButton("Delete",(d,w)->{
                        h.textures.remove(h,id);
                        render(scroll.getScrollY());
                    }).show();
                return true;
            });
            LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(0,dp(60),1);
            p.setMargins(dp(2),dp(3),dp(2),dp(4));
            row.addView(image,p);
        }
        body.addView(button("＋  Import texture",()->h.textures.pick(h,this::photo)),-1,-2);
        note("Add up to eight images. Small private copies stay here. Press and hold one to delete it.");
        if(current!=0) {
            lightColor(current==IMAGE?"Image tint":"Texture color",PIGMENT);
            adjust("Texture strength",DEPTH,0,100,"%");
        }
        if(current!=0 || look.get(area,MODE)>=METAL && look.get(area,MODE)<=GRID)
            adjust("Tile size",GRAIN,3,128," dp");
    }
    private void colors() {
        body.addView(button("Material colors & glass tint   ›",()->{
            select(MATERIALS);
            jump(false);
        }),-1,-2);
        section("Quick palette");
        color("Match accents",look.color(ACCENT),false,c->{look.accent(c);focus=ACCENT;},
            ()->{look.accent(0); focus=ACCENT;});
        note("Sets highlights, switches, dots, Control Center, calendar and second hand together. Fine-tune them below.");
        section("Home");
        ink("Wallpaper wash",SKY);
        slider("Wash strength",0,100,look.v[WASH],"%",i->look.v[WASH]=i);
        ink("Icon names",INK); ink("Label shadow",SHADE);
        ink("Search pill",PEBBLE); ink("Page dots",DOT);
        ink("Folder title",FOLDER); ink("Library labels",LIBRARY); ink("Search results",RESULT);
        section("Control Center");
        ink("Active radios",RADIO); ink("Slider fill",METER);
        section("Settings");
        ink("Accent",ACCENT); ink("Switches",SWITCH); ink("Background",PANEL);
        ink("Cards",CARD); ink("Headings & text",TEXT); ink("Secondary text",SUB);
        note("Auto follows the current theme. Reset any color in its picker.");
        body.addView(button("Reset these colors",()->edit(()->{
            for (int k:new int[]{SKY,INK,SHADE,PEBBLE,DOT,FOLDER,LIBRARY,RESULT,RADIO,METER,ACCENT,SWITCH,
                    PANEL,CARD,TEXT,SUB,WASH}) look.v[k]=0;
        })),-1,-2);
    }
    private void widgets() {
        String[] names={h.slots.label(0),h.slots.label(1)};
        choices(new String[]{"1 · "+names[0],"2 · "+names[1]},slot,2,i->{slot=i;render(0);});
        section("Widget finish");
        body.addView(button("Material, texture & corners   ›",()->{
            area=LEFT+slot;
            select(MATERIALS);
        }),-1,-2);
        LinearLayout direct=bar();
        flex(direct,button("Material colors",()->{ area=LEFT+slot; select(MATERIALS); jump(false); }),1);
        flex(direct,button("Texture",()->{ area=LEFT+slot; select(MATERIALS); jump(true); }),1);
        body.addView(direct);
        if (h.slots.active(slot)) {
            note("A finish frames your photo or installed widget. Apps control the contents inside their frames.");
            slider("Frame padding",0,16,look.v[FRAME]," dp",i->look.v[FRAME]=i);
        } else if(slot==0) {
            options("Clock",DIAL,"Analog","Minimal","Digital");
            if (look.v[DIAL]!=2) {
                ink("Face",FACE); ink("Dial markings",MARK); ink("Hands",CLOCK);
                options("Second hand",SECONDS,"Off","On");
                if (look.v[SECONDS]!=0) ink("Second hand color",HAND);
                if (h.lite()) note("Lightweight rendering pauses the second hand.");
            } else ink("Time",CLOCK);
        } else {
            section("Calendar");
            ink("Month & highlight",MONTH); ink("Today’s number",TODAY);
            ink("Dates",DAY); ink("Weekends",WEEKEND);
        }
        options("Widget names",CAPTIONS,"Hidden","Show");
        if (look.v[CAPTIONS]!=0) {
            if(look.v[LABELS]==0) note("Turn on icon names to make room for widget names.");
            ink("Widget names",WIDGET_INK);
        }
        section("Placement");
        link("Move, resize or replace",()->h.slots.change(slot));
        link("Add a widget",h.slots::addWidget);
    }
    private void icons() {
        section("Icon size");
        slider("Size",80,120,look.v[SIZE],"%",i->look.v[SIZE]=i);
        options("Icon colors",ICON_MODE,"Original","Mono","Tint");
        if (look.v[ICON_MODE]==2) ink("Icon tint",ICON);
        options("Icon names",LABELS,"Hidden","Show");
        if (look.v[LABELS]!=0) {
            slider("Text size",80,115,look.v[FONT],"%",i->look.v[FONT]=i);
            options("Weight",WEIGHT,"Default","Regular","Bold");
            ink("Text color",INK);
            options("Shadow",SHADOW,"Off","Soft","Strong","Glow");
            if (look.v[SHADOW]!=0) ink("Shadow color",SHADE);
        }
        section("Apps");
        if(!h.art.bundled) link("Local icon packs",hub::localIcons);
        if(h.themed || h.whiteSur) link("Change individual icons",()->hub.choose(true));
        link("Rename apps",()->hub.choose(false));
        link("Grid & spacing",hub::grid);
    }
    private void motion() {
        String[] actions={"Default","Library","Search","Controls","Customize","Settings","Today"};
        options("Swipe up",UP,actions);
        options("Swipe down",DOWN,actions);
        note("On Home, the default downward swipe opens Search. Widgets and the Control Center edge keep their own gestures.");
        section("Page transition");
        choices(new String[]{"Default","Rotate","Flip","Zoom","Fade"},look.v[TRANSITION]-1,columns,
            i->edit(()->look.v[TRANSITION]=i+1));
        options("Motion",REDUCED,"Normal","Reduced");
        note("System and lightweight rendering preferences can also reduce motion.");
        link("App launch animations",hub::animations);
    }
    private void more() {
        section("Home");
        link("Wallpaper & photos",h::appearance);
        link("Grid, rows & spacing",hub::grid);
        link("Widgets",h.slots::addWidget);
        link("Home style",hub::style);
        link("Liquid Ass optics & rendering",h.glass::panel);
        link("Light, dark & automatic",hub::appearance);
        section("Apps & panels");
        link("App Library",h.catalog::manage);
        link("Mini Apps",hub::miniApps);
        link("Control Center",()->ControlSettings.show(h));
        link("Search",hub::search);
        link("General settings",hub::general);
    }
}
