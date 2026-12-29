// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.*;
import android.content.*;
import android.database.Cursor;
import android.graphics.Typeface;
import android.net.Uri;
import android.provider.OpenableColumns;
import android.widget.*;
import java.io.*;
import java.util.UUID;

final class LauncherFonts {
    static final int PICK=916;
    private static final String KEY="localFont", DEFAULT="GNU Free Modern Sans";
    private static final int MAX=8, LIMIT=12*1024*1024;
    private static Typeface regular, heavy;
    private static int generation;
    static int generation() { return generation; }
    private static File file(Context c,String id) { return new File(c.getFilesDir(),"type-"+id); }
    private static String id(SharedPreferences prefs,int slot) {
        String value=prefs.getString("fontFile."+slot,"");
        return value.matches("[0-9a-f-]{36}") ? value : "";
    }
    static synchronized Typeface face(Context c,boolean bold) {
        if (regular==null) {
            SharedPreferences prefs=c.getSharedPreferences("home",Context.MODE_PRIVATE);
            String key=id(prefs,prefs.getInt(KEY,-1));
            if (!key.isEmpty()) {
                try { regular=new Typeface.Builder(file(c,key)).build(); }
                catch (RuntimeException ignored) {}
            }
            if (regular==null) {
                regular=c.getResources().getFont(R.font.freesans);
                heavy=c.getResources().getFont(R.font.freesans_bold);
            } else heavy=Typeface.create(regular,Typeface.BOLD);
        }
        return bold?heavy:regular;
    }
    private static void use(Home h,int slot) {
        if (slot==h.prefs.getInt(KEY,-1)) { h.close(); return; }
        h.prefs.edit().putInt(KEY,slot).apply();
        synchronized (LauncherFonts.class) {
            regular=heavy=null;
            ++generation;
        }
        h.close();
        if (h.tool!=null) h.tool.finishAndRemoveTask();
        // Replace paints, caption metrics and cached rows together.
        h.recreate();
    }
    static void open(Home h) {
        StyleSheet sheet=new StyleSheet(h,"Fonts");
        int selected=h.prefs.getInt(KEY,-1);
        TextView original=sheet.row(DEFAULT,"Bundled FreeSans",selected<0,()->use(h,-1));
        original.setTypeface(h.getResources().getFont(R.font.freesans));
        sheet.note("Choose a typeface for Home, settings and Mini Apps. Installed Android widgets keep their own fonts.");
        sheet.section("My fonts");
        int count=0;
        for(int i=0;i<MAX;i++) {
            String key=id(h.prefs,i);
            if(key.isEmpty()) continue;
            count++;
            int slot=i;
            String title=h.prefs.getString("fontName."+i,"Font");
            TextView row=sheet.row(title,"Aa  ·  0123456789",selected==i,()->preview(h,slot,key,title));
            h.icons.execute(()->{
                Typeface face;
                try { face=new Typeface.Builder(file(h,key)).build(); }
                catch (RuntimeException ignored) { return; }
                if (face!=null) h.ui.post(()->{if(row.isAttachedToWindow()) row.setTypeface(face);});
            });
        }
        if(count<MAX) sheet.row("Import font","TTF or OTF, up to 12 MiB",false,()->{
            try {
                h.owner().startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT)
                    .setType("*/*").addCategory(Intent.CATEGORY_OPENABLE),PICK);
            } catch (RuntimeException ex) { h.slots.message("No document picker available"); }
        }).setTextColor(sheet.accent);
        else sheet.note("Remove a saved font to make room for another.");
        sheet.show();
    }
    private static void preview(Home h,int slot,String key,String name) {
        StyleSheet sheet=new StyleSheet(h,"Font Preview");
        TextView sample=sheet.text("Monday\n9:41",38,sheet.colors[0]);
        sample.setPadding(h.dp(10),h.dp(22),0,h.dp(24));
        sheet.list.addView(sample);
        Typeface font=null;
        try { font=new Typeface.Builder(file(h,key)).build(); } catch (RuntimeException ignored) {}
        sample.setTypeface(font);
        if(font!=null) sheet.row("Use "+name,null,false,()->use(h,slot));
        else sheet.note("This font is unavailable.");
        sheet.row("Back to fonts",null,false,()->open(h));
        sheet.row("Remove font",null,false,()->h.editorAlert()
            .setTitle("Remove "+name+"?").setNegativeButton("Cancel",null)
            .setPositiveButton("Remove",(d,i)->{
                h.prefs.edit().remove("fontFile."+slot).remove("fontName."+slot).apply();
                file(h,key).delete();
                if(h.prefs.getInt(KEY,-1)==slot) use(h,-1); else open(h);
            }).show()).setTextColor(SettingsHub.isDark(h) ? 0xffff453a : 0xffb01320);
        sheet.show();
    }
    static void result(Home h,int result,Intent data) {
        Uri uri=data==null?null:data.getData();
        if (result!=Activity.RESULT_OK || uri==null || !"content".equals(uri.getScheme())) return;
        h.icons.execute(()->{
            String key=UUID.randomUUID().toString();
            File target=file(h,key);
            try {
                String name="Imported font";
                try(Cursor c=h.getContentResolver().query(uri,new String[]{OpenableColumns.DISPLAY_NAME},null,null,null)) {
                    if(c!=null && c.moveToFirst() && !c.isNull(0))
                        name=c.getString(0).replaceFirst("(?i)\\.(otf|ttf)$","").trim();
                } catch(RuntimeException ignored) {}
                final String title=name.substring(0,Math.min(64,name.length()));
                try(InputStream input=h.getContentResolver().openInputStream(uri);
                        OutputStream out=new FileOutputStream(target)) {
                    if(input==null || UpdateFeed.copy(input,out,LIMIT)<12) throw new IOException();
                }
                try(DataInputStream in=new DataInputStream(new FileInputStream(target))) {
                    int tag=in.readInt();
                    if(tag!=0x00010000 && tag!=0x4f54544f && tag!=0x74727565) throw new IOException();
                }
                if(new Typeface.Builder(target).build()==null) throw new IOException();
                h.ui.post(()->{
                    if(h.ptr!=0) for(int i=0;i<MAX;i++) if(id(h.prefs,i).isEmpty()) {
                        h.prefs.edit().putString("fontFile."+i,key).putString("fontName."+i,title).apply();
                        preview(h,i,key,title);
                        return;
                    }
                    target.delete();
                });
            } catch (IOException | RuntimeException e) {
                target.delete();
                h.ui.post(()->h.slots.message("Choose a readable TTF or OTF up to 12 MiB."));
            }
        });
    }
}
