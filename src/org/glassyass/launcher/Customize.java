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
    private final int accent, muted, card, ink, backdrop, selection;
    private final boolean dark;
    private final Home h;
    private final SettingsHub hub;
    private final Look before;
    private final Look look;
    // One native transaction per edit. Keep the arrays local to this sheet.
    private static final int GLOBAL=11, REPLACE=13, PLAN=14, UNDO=15, REDO=16;
    private static final int FOCUS=1, TARGET=2, FLAGS=3, OVERRIDES=4, COUNT_RECENT=5, RECENT=6;
    private static final int DIRTY=1, REFLOW=2, LINKED=4, PALETTE=8,
        EDGES=32, RADIUS=64, TILE_SIZE=128, HAS_TEXTURE=256, CLOCK_FACE=512,
        WIDGET_NAMES=2048, LABEL_HINT=4096, ICON_NAMES=16384,
        CONTROLS=65536, TINTED=131072, RAISED=262144, IMAGE_PATTERN=524288,
        CAN_UNDO=1048576, CAN_REDO=2097152;
    private final int[] session=new int[RECENT+6];
    private int[] slots;
    private static final int FINISH_MODE=0, PHOTO_ID=2, ACTIONS=3, SLIDERS=4,
        PROMPT_COLORS=1, PROMPT_TEXTURE=2, LINK_ONE=4, LINK_EVERY=8;
    private static final int S_OPACITY=0, S_SHINE=1, S_ANGLE=2, S_CURVE=3, S_STROKE=4,
        S_DEPTH=5, S_GRAIN=6, S_WASH=7, S_FRAME=8, S_SIZE=9, S_FONT=10, SLIDER_WORDS=5;
    private static final int SWATCHES=SLIDERS+(S_FONT+1)*SLIDER_WORDS;
    private String[] swatchLabels;
    private static native int planControls(int[] out,int[] draft,int area,int flags,int overrides,
        int page,int slot,boolean active,int[] defaults,String[] labels,int columns);
    private static native int[] applyDraft(int[] draft,int[] before,int[] slots,int[] session,
        int page,int area,int slot,int op,int key,int value,boolean continuing,boolean remember,int[] replacement);
    private final TextView[] headings=new TextView[tabs.length];
    private TextView back,forward,apply;
    private LookPreview preview;
    private final LookPreview.Chips chips=new LookPreview.Chips();
    private LinearLayout body;
    private ScrollView scroll;
    private HorizontalScrollView nav;
    private int page,area,slot;
    private int columns;
    private static native void measureEditor(int[] out,int width,int height,int insets,float density,float fontScale);
    Customize(Home h) {
        this.h=h;
        hub=new SettingsHub(h);
        int[] colors=new int[19];
        dark=SettingsHub.readMode(h,colors);
        ink=colors[0]; backdrop=colors[1]; card=colors[2]; muted=colors[3];
        accent=dark?0xff70bbff:0xff0062cc;
        selection=dark?0xff203b57:0xffdeedff;
        before=h.look.copy();
        before.v[SIZE]=h.percent;
        before.v[LABELS]=h.labels?1:0;
        before.v[TRANSITION]=h.prefs.getInt("transition",1);
        before.v[REDUCED]=h.prefs.getBoolean("reduced",false)?1:0;
        look=before.copy();
    }
    void materials() { page=MATERIALS; show(); }
    void widget(int index) { page=WIDGETS; slot=index; show(); }
    private AlertDialog.Builder alert() {
        return new AlertDialog.Builder(h.owner(),dark?android.R.style.Theme_Material_Dialog_Alert:
            android.R.style.Theme_Material_Light_Dialog_Alert);
    }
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
    private TextView plainButton(String name, Runnable tap) {
        TextView b=label(name,14,ink);
        b.setGravity(Gravity.CENTER);
        b.setPadding(dp(6),dp(8),dp(6),dp(8));
        b.setMinHeight(dp(42));
        b.setOnClickListener(v->tap.run());
        SpringMotion.press(b,.045f);
        b.setFocusable(true);
        return b;
    }
    private TextView button(String name,Runnable tap) {
        TextView b=plainButton(name,tap);
        b.setBackground(new RippleDrawable(ColorStateList.valueOf(0x33ffffff),h.rounded(card,13),null));
        return b;
    }
    void show() {
        LinearLayout shell=h.column(), header=bar();
        TextView cancel=plainButton("Cancel",h::close);
        cancel.setTextColor(accent);
        header.addView(cancel,dp(64),-2);
        TextView title=label("Customize",19,ink);
        title.setTypeface(h.art.bold);
        title.setGravity(Gravity.CENTER);
        flex(header,title,1);
        apply=plainButton("Apply",()->commit(h::close));
        apply.setTextColor(dark?0xff071628:Color.WHITE);
        apply.setTypeface(h.art.bold);
        apply.setBackground(h.rounded(accent,18));
        header.addView(apply,dp(68),dp(40));
        shell.addView(header);
        preview=new LookPreview(h,null);
        preview.setContentDescription("Look preview");
        int[] layout=controls;
        measureEditor(layout,h.surface.getWidth(),h.surface.getHeight(),h.surface.top+h.surface.bottom,
            h.density,h.getResources().getConfiguration().fontScale);
        columns=layout[0];
        boolean pinned=layout[1]!=0;
        if (pinned) {
            LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(-1,layout[2]);
            p.topMargin=dp(8); shell.addView(preview,p);
        }
        LinearLayout history=bar();
        back=button("Undo",()->restore(false));
        forward=button("Redo",()->restore(true));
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
        nav=new SpringScroll.Row(h);
        nav.setHorizontalScrollBarEnabled(false);
        LinearLayout strip=bar();
        strip.setPadding(dp(3),dp(3),dp(3),dp(3));
        strip.setBackground(h.rounded(card,20));
        for(int i=0;i<tabs.length;i++) {
            int k=i;
            TextView tab=headings[i]=plainButton(tabs[i],()->select(k));
            tab.setPadding(dp(10),dp(6),dp(10),dp(6));
            strip.addView(tab);
        }
        nav.addView(strip);
        LinearLayout sections=bar();
        sections.addView(nav,new LinearLayout.LayoutParams(0,-2,1));
        TextView jump=button("•••",()->alert().setTitle("Customize")
            .setItems(tabs,(dialog,which)->select(which)).show());
        jump.setContentDescription("All customization sections");
        sections.addView(jump,dp(42),-2);
        shell.addView(sections);
        scroll=new SpringScroll(h);
        LinearLayout content=h.column();
        if (!pinned) { content.addView(preview,-1,layout[2]); content.addView(history); }
        body=h.column();
        content.addView(body);
        scroll.addView(content);
        shell.addView(scroll,new LinearLayout.LayoutParams(-1,0,1));
        select(page);
        h.sheet(shell,true,null);
        shell.setBackground(h.rounded(backdrop,28));
    }
    private void select(int k) {
        int direction=Integer.compare(k,page);
        page=k; session[FOCUS]=-1;
        for(int i=0;i<tabs.length;i++) {
            TextView v=headings[i];
            v.setSelected(k==i);
            v.setTextColor(k==i?accent:muted);
            v.setTypeface(k==i?h.art.bold:h.art.font);
            v.setBackground(k==i?h.rounded(selection,18):null);
        }
        nav.post(()->nav.smoothScrollTo(headings[k].getLeft()-(nav.getWidth()-headings[k].getWidth())/2,0));
        render(0);
        if (direction!=0) transition.slide(direction);
    }
    private final PageTransition transition=new PageTransition();
    private final class PageTransition {
        SpringMotion spring;
        void slide(int direction) {
            if (spring==null) spring=new SpringMotion(body,SpringMotion.CRISP,p->{
                body.setTranslationX(p);
                body.setAlpha(Math.max(.45f,1-Math.abs(p)/Math.max(1,dp(60))));
            });
            spring.displace(direction*dp(24));
        }
    }
    private boolean has(int flag) { return (session[FLAGS]&flag)!=0; }
    private void commit(Runnable next) {
        if (h.ptr==0) return;
        if (has(DIRTY)) {
            h.look=look.copy();
            h.percent=look.v[SIZE];
            h.labels=look.v[LABELS]!=0;
            h.prefs.edit().putString("look",look.encode()).putInt("size",h.percent)
                .putBoolean("labels",h.labels).putInt("transition",look.v[TRANSITION])
                .putBoolean("reduced",look.v[REDUCED]!=0).apply();
            h.refreshMotion();
            h.surface.changeLook(has(REFLOW));
        }
        next.run();
    }
    private void leave(Runnable next) {
        if (!has(DIRTY)) { next.run(); return; }
        alert().setTitle("Apply your changes first?")
            .setPositiveButton("Apply and open",(d,w)->commit(next))
            .setNegativeButton("Stay here",null).show();
    }
    private void transact(int op,int key,int value,boolean continuing,boolean remember,Look source) {
        slots=applyDraft(look.v,before.v,slots,session,page,area,slot,op,key,value,continuing,remember,
            source==null?null:source.v);
    }
    private void restore(boolean redo) { edit(redo?REDO:UNDO,0,0); }
    private void edit(int op,int key,int value) { edit(op,key,value,false,null); }
    private void edit(int op,int key,int value,boolean remember,Look source) {
        transact(op,key,value,false,remember,source);
        populate(scroll.getScrollY());
    }
    private void sample(Look draft) {
        preview.update(draft,session[TARGET],session[FOCUS]);
    }
    private void refreshActions() {
        back.setEnabled(has(CAN_UNDO));
        forward.setEnabled(has(CAN_REDO));
        back.setAlpha(back.isEnabled()?1:.45f); forward.setAlpha(forward.isEnabled()?1:.45f);
        String caption=has(DIRTY)?"Apply":"Done";
        if (!caption.contentEquals(apply.getText())) apply.setText(caption);
    }
    private void render(int y) {
        transact(PLAN,0,0,false,false,null);
        populate(y);
    }
    private void populate(int y) {
        body.removeAllViews();
        textureTitle=paletteTitle=edgesTitle=null;
        boolean active=page==WIDGETS && h.slots.active(slot);
        if (has(CONTROLS) || page==MOTION) {
            if (swatchLabels==null) {
                controls=new int[240];
                swatchLabels=new String[DIAL];
            }
            gridAt=planControls(controls,look.v,area,session[FLAGS],session[OVERRIDES],
                page,slot,active,Look.colors,swatchLabels,columns);
        }
        switch(page) {
        case LOOKS: looks(); break;
        case MATERIALS: surfaces(); break;
        case COLORS: colors(); break;
        case WIDGETS: widgets(active); break;
        case ICONS: icons(); break;
        case MOTION: motion(); break;
        case MORE: more(); break;
        }
        sample(look);
        refreshActions();
        body.addView(new Space(h),-1,dp(16));
        scroll.post(()->scroll.scrollTo(0,y));
    }
    private TextView section(String name) {
        TextView t=label(name,17,ink);
        t.setTypeface(h.art.bold);
        t.setPadding(dp(3),dp(15),0,dp(6));
        body.addView(t);
        return t;
    }
    private void note(String name) {
        TextView t=label(name,13,muted);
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
    // One cursor for the page. Listeners only capture the emitted values.
    private int[] controls=new int[presets.length*5];
    private int gridAt;
    private static native void planGrid(int[] out,int size,int columns,int selected,int sampleBase);
    private interface Cell {
        View create(int index,boolean active,int background,int sample);
    }
    private void grid(int size,Cell cell) {
        LinearLayout row=null;
        int at=gridAt;
        for(int i=0;i<size;i++) {
            if(controls[at++]!=0) { row=bar(); body.addView(row); }
            int spacer=controls[at++];
            flex(row,cell.create(i,controls[at++]!=0,controls[at++],controls[at++]),1);
            if(spacer!=0) flex(row,new Space(h),spacer);
        }
        gridAt=at;
    }
    private void choices(String[] names,IntConsumer change) {
        grid(names.length,(i,active,background,value)->{
            TextView b=plainButton(names[i],()->{if (value>=0) change.accept(value);});
            b.setSelected(active);
            b.setBackground(h.rounded(active?selection:card,14));
            b.setTextColor(active?accent:ink);
            b.setTypeface(active?h.art.bold:h.art.font);
            return b;
        });
    }
    private void options(String name,int key,String... names) {
        section(name);
        choices(names,i->edit(GLOBAL,key,i));
    }
    private void slider(String name,int id,String unit) {
        int at=SLIDERS+id*SLIDER_WORDS;
        int op=controls[at], key=controls[at+1], min=controls[at+2], value=controls[at+4];
        LinearLayout row=bar();
        flex(row,label(name,14,ink),1);
        TextView number=label(value+unit,14,accent);
        row.addView(number);
        body.addView(row);
        SeekBar seek=new SeekBar(h);
        seek.setMax(controls[at+3]); seek.setProgress(value-min);
        seek.setContentDescription(name);
        seek.setProgressTintList(ColorStateList.valueOf(accent));
        GradientDrawable thumb=h.rounded(Color.WHITE,14);
        thumb.setSize(dp(27),dp(24));
        thumb.setStroke(1,0x30000000);
        seek.setThumb(thumb);
        seek.setThumbOffset(dp(13));
        seek.setProgressBackgroundTintList(ColorStateList.valueOf(dark?0xff4a4a4f:0xffd1d1d6));
        seek.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
            boolean drag,recorded;
            public void onStartTrackingTouch(SeekBar v) { drag=true; recorded=false; }
            public void onStopTrackingTouch(SeekBar v) { drag=false; }
            public void onProgressChanged(SeekBar v,int progress,boolean user) {
                if(!user) return;
                int flags=session[FLAGS];
                transact(op,key,min+progress,drag && recorded,false,null);
                recorded=true;
                number.setText((min+progress)+unit);
                preview.updateSlider(look,session[TARGET],session[FOCUS],op==SET);
                if(((flags^session[FLAGS])&(CAN_UNDO|CAN_REDO|DIRTY))!=0) refreshActions();
            }
        });
        body.addView(seek,-1,dp(40));
    }
    private void ink(String name,int key) {
        int at=SWATCHES+3*key;
        int value=controls[at], op=controls[at+1], reset=controls[at+2];
        if (op==0) return;
        String code=swatchLabels[key];
        LinearLayout row=bar();
        row.setBackground(h.rounded(card,13));
        row.setPadding(dp(10),dp(7),dp(10),dp(7));
        row.setMinimumHeight(dp(48));
        View chip=new View(h);
        GradientDrawable bg=h.rounded(value,10); bg.setStroke(1,0x66ffffff);
        chip.setBackground(bg);
        row.addView(chip,dp(35),dp(31));
        TextView title=label(name,14,ink);
        title.setPaddingRelative(dp(8),0,dp(2),0);
        flex(row,title,1);
        row.addView(label(code==null?"Auto":code,13,muted));
        SpringMotion.press(row,.02f);
        row.setFocusable(true);
        row.setOnClickListener(v->new ColorPicker(h,name,value,
            Arrays.copyOfRange(session,RECENT,RECENT+session[COUNT_RECENT]),
            c->edit(op,key,c,true,null),()->edit(reset,key,0)));
        body.addView(row);
        body.addView(new Space(h),-1,dp(4));
    }
    private void tiles(String[] names,Coating.Samples samples,int size,IntConsumer change) {
        grid(size,(i,active,background,sample)->{
            LinearLayout tile=h.column();
            GradientDrawable bg=h.rounded(active?selection:card,16);
            if (active) bg.setStroke(dp(1.5f),accent);
            tile.setBackground(bg);
            SpringMotion.press(tile,.045f);
            tile.setFocusable(true); tile.setSelected(active);
            tile.setPadding(dp(4),dp(4),dp(4),dp(7));
            tile.setOnClickListener(v->{if (sample>=0) change.accept(i);});
            tile.addView(new LookPreview(h,chips,samples,sample<0?i:sample),-1,dp(45));
            TextView name=label(names[i],13,active?accent:ink);
            name.setGravity(Gravity.CENTER);
            name.setMinHeight(dp(22));
            tile.addView(name);
            return tile;
        });
    }
    private void looks() {
        LinearLayout share=bar();
        flex(share,button("Import look",()->StyleFiles.importLook(h,source->{
            if (body.isAttachedToWindow()) mix("Imported look",source);
        })),1);
        flex(share,button("Export look",()->StyleFiles.exportLook(h,look.copy())),1);
        body.addView(share);
        section("Start with a look");
        String[] codes=new String[8];
        for(int i=0;i<codes.length;i++) codes[i]=h.prefs.getString("look."+i,null);
        Look.Gallery gallery=look.new Gallery(codes);
        Coating.Samples samples=new Coating.Samples(h,gallery);
        planGrid(controls,presets.length,columns,gallery.selected,0);
        gridAt=0;
        tiles(presets,samples,presets.length,i->edit(STYLE_SAMPLE,0,i));
        note("Looks change colors and finishes. Your layout, swipes and widget choices stay in place.");
        body.addView(button("Choose parts of a look…",()->alert().setTitle("Mix a look")
            .setItems(presets,(d,i)->mix(presets[i],Look.preset(i))).show()));
        section("My looks");
        for(int i=0;i<gallery.saved.length;i++) {
            int id=i;
            Look l=gallery.saved[i];
            if (l==null) continue;
            String name=h.prefs.getString("lookName."+i,"My look");
            LinearLayout row=bar();
            row.addView(new LookPreview(h,chips,samples,presets.length+i),dp(58),dp(42));
            flex(row,button(name,()->edit(REPLACE,0,0,false,l)),1);
            TextView manage=button("•••",()->alert().setTitle(name)
                .setItems(new String[]{"Choose parts","Export","Replace with current draft","Delete saved look"},(d,which)->{
                    if(which==0) { mix(name,l); return; }
                    if(which==1) { StyleFiles.exportLook(h,l); return; }
                    if(which==2) save(id,name);
                    else alert().setTitle("Delete saved look?")
                        .setNegativeButton("Cancel",null).setPositiveButton("Delete",(dialog,w)->{
                            h.prefs.edit().remove("look."+id).remove("lookName."+id).apply();
                            render(scroll.getScrollY());
                        }).show();
                }).show());
            manage.setContentDescription("Manage "+name);
            row.addView(manage,dp(46),-2);
            body.addView(row);
        }
        int id=gallery.empty;
        if(id>=0) body.addView(button("＋  Save this draft",()->save(id,"Look "+(id+1))),-1,-2);
        note("Save up to eight looks, including icon sizes, widget styling and gestures. Tap a name to try it.");
        section("Start over");
        body.addView(button("Reset customization",()->edit(PRESET,0,0)),-1,-2);
        note("Reset only changes this draft. Saved looks, textures, apps and widget positions are kept.");
    }
    private void save(int id,String name) {
        EditText field=new EditText(h.owner());
        field.setSingleLine();
        field.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(32)});
        field.setText(name); field.selectAll();
        alert().setTitle("Save look").setView(field).setNegativeButton("Cancel",null)
            .setPositiveButton("Save",(d,w)->{
                String title=field.getText().toString().trim();
                h.prefs.edit().putString("look."+id,look.encode())
                    .putString("lookName."+id,title.isEmpty()?name:title).apply();
                render(scroll.getScrollY());
            }).show();
    }
    private void mix(String title,Look source) {
        int[] bits={MIX_COLORS,MIX_MATERIALS,MIX_ICONS,MIX_WIDGETS,MIX_MOTION};
        boolean[] selected={true,true,false,false,false};
        alert().setTitle(title).setMultiChoiceItems(new String[]{"Colors","Materials and textures",
            "Icons and labels","Widget style","Swipes and motion"},selected,(d,i,on)->selected[i]=on)
            .setNegativeButton("Cancel",null).setPositiveButton("Preview",(d,i)->{
                int mask=0;
                for(int at=0;at<bits.length;at++) if(selected[at]) mask|=bits[at];
                if(mask!=0) edit(REPLACE,0,0,false,look.mix(source,mask));
            }).show();
    }
    private void copyMaterial() {
        String[] names=targets();
        boolean[] checked=new boolean[names.length];
        alert().setTitle("Copy finish to").setMultiChoiceItems(names,checked,(d,i,on)->checked[i]=on)
            .setNegativeButton("Cancel",null).setPositiveButton("Copy",(d,i)->{
                int mask=0;
                for(int k=0;k<checked.length;k++) if(checked[k] && k!=area) mask|=1<<k;
                if(mask!=0) edit(REPLACE,0,0,false,look.copySurfaces(area,mask));
            }).show();
    }
    private void materialRecipes() {
        String[] names={"Sea glass","Blush ceramic","Graphite weave","Pearl waves","Honey oak","Blue linen"};
        alert().setTitle("Quick finishes").setItems(names,(d,i)->
            edit(REPLACE,0,0,false,look.finishRecipe(area,i))).show();
    }
    private String[] targets() {
        String[] names=surfaces.clone();
        for(int i=0;i<2;i++) names[LEFT+i]+=" · "+h.slots.label(i);
        return names;
    }
    private void surfaces() {
        String[] names=targets();
        TextView target=button(names[area]+"    ▾",()->alert()
            .setTitle("Apply finish to").setItems(names,(d,i)->{area=i;render(0);}).show());
        target.setTextColor(accent);
        body.addView(target,-1,-2);
        if (has(LINKED)) note("Uses All surfaces. Edit here to give this one its own finish.");
        else if ((controls[ACTIONS]&LINK_ONE)!=0)
            body.addView(button("Use All surfaces again",()->edit(LINK,0,0)),-1,-2);
        else if ((controls[ACTIONS]&LINK_EVERY)!=0)
            body.addView(button("Link all surfaces again ("+session[OVERRIDES]+" custom)",()->edit(LINK_ALL,0,0)),-1,-2);
        else note("Choose a surface above to customize it separately.");
        int mode=controls[FINISH_MODE];
        LinearLayout shortcuts=bar();
        flex(shortcuts,button("Colors",()->jump(false)),1);
        flex(shortcuts,button("Texture",()->jump(true)),1);
        flex(shortcuts,button("Edges",()->jump(false,true)),1);
        body.addView(shortcuts);
        LinearLayout quick=bar();
        flex(quick,button("Quick finishes",this::materialRecipes),1);
        flex(quick,button("Copy finish",this::copyMaterial),1);
        body.addView(quick);
        body.addView(button("Import texture…",()->h.textures.pick(h,id->{
            if (!body.isAttachedToWindow()) return;
            Look v=look.copy();
            if(!has(PALETTE)) v.finish(area,GLASS);
            v.picture(area,id);
            edit(REPLACE,0,0,false,v);
            jumpTo(textureTitle);
        })));
        section("Finish");
        Coating.Samples samples=new Coating.Samples(h,look,area,has(PALETTE));
        tiles(finishes,samples,finishes.length,i->edit(FINISH,0,i));
        if(!has(EDGES)) {
            note(mode==BARE?"Hides the plate. Icons and controls keep their touch areas."
                :"Original uses your rendering settings. Choose Tinted glass to layer color or texture over it.");
            body.addView(button("Add a texture",()->jump(true)),-1,-2);
            link("Liquid Ass optics & rendering",h.glass::panel);
            return;
        }
        if(has(PALETTE)) {
            paletteTitle=section(has(TINTED)?"Glass tint":"Palette");
            ink("Base color",TINT);
            ink("Second color",END);
            if(has(TINTED)) note("Tint overlays your current material. Full rendering with Liquid Ass enabled keeps refraction.");
        }
        slider(has(TINTED)?"Tint strength":"Opacity",S_OPACITY,"%");
        if(has(PALETTE)) {
            textures(samples);
            section("Lighting");
            ink("Highlight color",LIGHT);
            slider(has(RAISED)?"Raised edge":"Shine",S_SHINE,"%");
            slider("Direction",S_ANGLE,"°");
        }
        edgesTitle=section("Edges");
        if(!has(PALETTE)) paletteTitle=edgesTitle;
        if(has(RADIUS)) slider("Corner radius",S_CURVE,"%");
        ink("Rim color",EDGE);
        slider("Rim width",S_STROKE," × 0.1 dp");
        link("Liquid Ass optics & rendering",h.glass::panel);
    }
    private View textureTitle, paletteTitle, edgesTitle;
    private void jumpTo(View title) {
        if (title!=null) scroll.post(()->scroll.scrollTo(0,body.getTop()+title.getTop()));
    }
    private void jump(boolean texture) {
        jump(texture,false);
    }
    private void jump(boolean texture,boolean edges) {
        if((controls[ACTIONS] & (texture?PROMPT_TEXTURE:PROMPT_COLORS))!=0) {
            alert().setTitle("Start with tinted glass?")
                .setMessage("Try a colored layer over the original finish for "+targets()[area]+". You can switch materials before applying.")
                .setNegativeButton("Cancel",null).setPositiveButton("Try it",(d,w)->{
                    edit(FINISH,0,GLASS);
                    jumpTo(edges?edgesTitle:texture?textureTitle:paletteTitle);
                }).show();
        } else jumpTo(edges?edgesTitle:texture?textureTitle:paletteTitle);
    }
    private void photo(int id) {
        if(!body.isAttachedToWindow()) return;
        edit(PICTURE,0,id);
    }
    private void textures(Coating.Samples samples) {
        textureTitle=section("Texture");
        int photo=controls[PHOTO_ID];
        tiles(patterns,samples,IMAGE,i->edit(TEXTURE,0,i));
        section("My textures");
        if (has(IMAGE_PATTERN) && h.textures.images.get(photo)==null)
            note("This texture is missing. Choose an image below.");
        LinearLayout row=null;
        for(int i=0;i<h.textures.images.size();i++) {
            if(i%4==0) { row=bar(); body.addView(row); }
            int id=h.textures.images.keyAt(i);
            ImageView image=new ImageView(h);
            image.setImageBitmap(h.textures.images.valueAt(i));
            image.setScaleType(ImageView.ScaleType.CENTER_CROP);
            image.setBackground(h.rounded(has(IMAGE_PATTERN) && id==photo?accent:card,12));
            image.setPadding(dp(3),dp(3),dp(3),dp(3));
            image.setClipToOutline(true);
            image.setContentDescription("Texture "+(i+1));
            image.setOnClickListener(v->photo(id));
            image.setOnLongClickListener(v->{
                alert().setTitle("Delete this texture?")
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
        if(has(HAS_TEXTURE)) {
            ink(has(IMAGE_PATTERN)?"Image tint":"Texture color",PIGMENT);
            slider("Texture strength",S_DEPTH,"%");
        }
        if(has(TILE_SIZE))
            slider("Tile size",S_GRAIN," dp");
    }
    private void colors() {
        body.addView(button("Material colors & glass tint   ›",()->{
            select(MATERIALS);
            jump(false);
        }),-1,-2);
        section("Quick palette");
        ink("Match accents",0);
        note("Sets highlights, switches, dots, Control Center, calendar and second hand together. Fine-tune them below.");
        section("Home");
        ink("Wallpaper wash",SKY);
        slider("Wash strength",S_WASH,"%");
        ink("Icon names",INK); ink("Label shadow",SHADE);
        ink("Search pill",PEBBLE); ink("Page dots",DOT);
        ink("Folder title",FOLDER); ink("Library labels",LIBRARY); ink("Search results",RESULT);
        section("Control Center");
        ink("Active radios",RADIO); ink("Slider fill",METER);
        section("Settings");
        ink("Accent",ACCENT); ink("Switches",SWITCH); ink("Background",PANEL);
        ink("Cards",CARD); ink("Headings & text",TEXT); ink("Secondary text",SUB);
        note("Auto follows the current theme. Reset any color in its picker.");
        body.addView(button("Reset these colors",()->edit(RESET_COLORS,0,0)),-1,-2);
    }
    private void widgets(boolean active) {
        String[] names={h.slots.label(0),h.slots.label(1)};
        choices(new String[]{"1 · "+names[0],"2 · "+names[1]},i->{slot=i;render(0);});
        section("Widget finish");
        body.addView(button("Material, texture & corners   ›",()->{
            area=session[TARGET];
            select(MATERIALS);
        }),-1,-2);
        LinearLayout direct=bar();
        flex(direct,button("Material colors",()->{ area=session[TARGET]; select(MATERIALS); jump(false); }),1);
        flex(direct,button("Texture",()->{ area=session[TARGET]; select(MATERIALS); jump(true); }),1);
        body.addView(direct);
        if (active) {
            note("Change the frame here. Open Widget options for size, shape and interaction settings.");
            slider("Frame padding",S_FRAME," dp");
        } else if(slot==0) {
            options("Clock",DIAL,"Analog","Minimal","Digital");
            if (has(CLOCK_FACE)) {
                ink("Face",FACE); ink("Dial markings",MARK); ink("Hands",CLOCK);
                options("Second hand",SECONDS,"Off","On");
                ink("Second hand color",HAND);
                if (h.lite()) note("Lightweight rendering pauses the second hand.");
            } else ink("Time",CLOCK);
        } else {
            section("Calendar");
            ink("Month & highlight",MONTH); ink("Today’s number",TODAY);
            ink("Dates",DAY); ink("Weekends",WEEKEND);
        }
        options("Widget names",CAPTIONS,"Hidden","Show");
        if (has(WIDGET_NAMES)) {
            if(has(LABEL_HINT)) note("Turn on icon names to make room for widget names.");
            ink("Widget names",WIDGET_INK);
        }
        link("Widget options",()->h.slots.options(slot));
        section("Placement");
        link("Move, resize or replace",()->h.slots.change(slot));
        link("Add a widget",h.slots::addWidget);
    }
    private void icons() {
        link("Icon Packs",()->InstalledIcons.open(h));
        link("Fonts",()->LauncherFonts.open(h));
        section("Icon size");
        slider("Size",S_SIZE,"%");
        options("Icon colors",ICON_MODE,"Original","Mono","Tint");
        ink("Icon tint",ICON);
        options("Icon names",LABELS,"Hidden","Show");
        if (has(ICON_NAMES)) {
            slider("Text size",S_FONT,"%");
            options("Weight",WEIGHT,"Default","Regular","Bold");
            ink("Text color",INK);
            options("Shadow",SHADOW,"Off","Soft","Strong","Glow");
            ink("Shadow color",SHADE);
        }
        section("Apps");
        link("Change individual icons",()->hub.choose(true));
        link("Rename apps",()->hub.choose(false));
        link("Grid & spacing",hub::grid);
    }
    private void motion() {
        String[] actions={"Default","Library","Search","Controls","Customize","Settings","Today"};
        options("Swipe up",UP,actions);
        options("Swipe down",DOWN,actions);
        note("On Home, the default downward swipe opens Search. Widgets and the Control Center edge keep their own gestures.");
        options("Page transition",TRANSITION,"Default","Rotate","Flip","Zoom","Fade");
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
