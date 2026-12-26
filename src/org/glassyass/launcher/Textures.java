// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.Activity;
import android.content.Intent;
import android.graphics.*;
import android.net.Uri;
import android.util.SparseArray;
import android.widget.Toast;
import java.io.*;
import java.util.function.IntConsumer;

// App-private collection, shared by all looks. Imported tiles never enter a
// shared storage or saved look data. A look references a local tile ID.
final class Textures {
    static final int PICK=915;
    private static final int LIMIT=8;
    final Matrix transform=new Matrix(); // Shader.setLocalMatrix copies this UI scratch.
    private final Bitmap[] tiles=new Bitmap[Look.IMAGE];
    final SparseArray<Bitmap> images=new SparseArray<>();
    private IntConsumer waiting;
    private static native int sampleSize(int width,int height);
    private static native int[] tile(int id,int side);

    Bitmap get(int type, int sizeOrId) {
        if (type==Look.IMAGE) return images.get(sizeOrId);
        if (tiles[type]==null) {
            int[] pixels=tile(type,sizeOrId);
            tiles[type]=Bitmap.createBitmap(pixels,sizeOrId,pixels.length/sizeOrId,Bitmap.Config.ARGB_8888);
        }
        return tiles[type];
    }
    // The four overlay families have one cache slot each. Match exact
    // fractional Canvas coverage, share the bitmap, rotate each shader locally.
    private static final int METAL_COLUMN=-1, METAL=0, DOTS=2, GRID=3;
    private final Bitmap[] strokes=new Bitmap[4];
    private final int[] strokeColors=new int[4];
    Bitmap lines(int slot,int px,int color,float line,float x,float y) {
        Bitmap tile=strokes[slot];
        if (tile!=null && tile.getHeight()==px && strokeColors[slot]==color)
            return tile;
        // Only metal uses whole pixel rows. Keep fractional coverage on Canvas.
        if (slot==METAL)
            return strokes[slot]=Bitmap.createBitmap(tile(METAL_COLUMN,px),1,px,Bitmap.Config.ARGB_8888);
        tile=Bitmap.createBitmap(px,px,Bitmap.Config.ARGB_8888);
        Canvas canvas=new Canvas(tile);
        Paint brush=new Paint(Paint.ANTI_ALIAS_FLAG);
        brush.setColor(color);
        if(slot==DOTS) canvas.drawCircle(x,y,line,brush);
        else {
            canvas.drawRect(0,0,px,line,brush);
            if(slot==GRID) canvas.drawRect(0,0,line,px,brush);
        }
        strokeColors[slot]=color;
        return strokes[slot]=tile;
    }
    private File dir(Home h) { return new File(h.getFilesDir(),"textures"); }
    void restore(Home h) {
        if (!h.prefs.getBoolean("hasTextures",false)) return;
        h.optics.execute(() -> {
            File[] files=dir(h).listFiles();
            if (files==null) return;
            SparseArray<Bitmap> saved=new SparseArray<>();
            for (File f:files) {
                if (saved.size()==LIMIT) break;
                try {
                    int id=Integer.parseInt(f.getName());
                    Bitmap bitmap=BitmapFactory.decodeFile(f.getPath());
                    if (id>0 && bitmap!=null) saved.put(id,bitmap);
                } catch(NumberFormatException ignored) {}
            }
            h.ui.post(() -> {
                if (h.ptr==0) return;
                for (int i=0;i<saved.size();i++) images.put(saved.keyAt(i),saved.valueAt(i));
                if (saved.size()>0) h.surface.layoutScene(false);
            });
        });
    }
    void remove(Home h,int id) {
        images.remove(id);
        h.optics.execute(() -> new File(dir(h),String.valueOf(id)).delete());
        h.surface.layoutScene(false);
    }
    void pick(Home h,IntConsumer then) {
        if (images.size()>=LIMIT) {
            Toast.makeText(h,"Remove a texture to make space for another.",Toast.LENGTH_LONG).show();
            return;
        }
        waiting=then;
        try {
            h.owner().startActivityForResult(new Intent(Intent.ACTION_GET_CONTENT)
                .setType("image/*").addCategory(Intent.CATEGORY_OPENABLE), PICK);
        } catch(android.content.ActivityNotFoundException ex) {
            waiting=null;
            Toast.makeText(h,"No image picker available",Toast.LENGTH_SHORT).show();
        }
    }
    void result(Home h,int result,Intent data) {
        IntConsumer then=waiting;
        waiting=null;
        Uri uri=data==null?null:data.getData();
        if (result!=Activity.RESULT_OK || uri==null || !"content".equals(uri.getScheme())) return;
        h.optics.execute(() -> {
            File input=null;
            try {
                // Read once to bound both the encoded bytes and sampled pixels
                // even when a provider supplies a different file on each open.
                input=File.createTempFile("import-", ".tmp", h.getCacheDir());
                try (InputStream in=h.getContentResolver().openInputStream(uri);
                     FileOutputStream out=new FileOutputStream(input)) {
                    if (in==null) throw new IOException();
                    byte[] buffer=new byte[16384];
                    int count=0;
                    for (int n;(n=in.read(buffer))>0;) {
                        count+=n;
                        if (count>12*1024*1024) throw new IOException();
                        out.write(buffer,0,n);
                    }
                }
                BitmapFactory.Options o=new BitmapFactory.Options();
                o.inJustDecodeBounds=true;
                BitmapFactory.decodeFile(input.getPath(),o);
                o.inSampleSize=sampleSize(o.outWidth,o.outHeight);
                if (o.inSampleSize==0) throw new IOException();
                o.inJustDecodeBounds=false;
                Bitmap image=BitmapFactory.decodeFile(input.getPath(),o);
                if (image==null) throw new IOException();
                float scale=Math.min(1,192f/Math.max(image.getWidth(),image.getHeight()));
                Bitmap small=Bitmap.createScaledBitmap(image,Math.max(1,Math.round(image.getWidth()*scale)),
                    Math.max(1,Math.round(image.getHeight()*scale)),true);
                File folder=dir(h);
                if (!folder.isDirectory() && !folder.mkdirs()) throw new IOException();
                File temp=new File(folder,"pending");
                try (FileOutputStream stream=new FileOutputStream(temp)) {
                    if (!small.compress(Bitmap.CompressFormat.PNG,100,stream)) throw new IOException();
                }
                int id=java.util.concurrent.ThreadLocalRandom.current().nextInt(1,Integer.MAX_VALUE);
                File file=new File(folder,String.valueOf(id));
                if (file.exists() || !temp.renameTo(file)) throw new IOException();
                h.prefs.edit().putBoolean("hasTextures",true).apply();
                h.ui.post(() -> {
                    if (h.ptr==0) return;
                    images.put(id,small);
                    if (then!=null) then.accept(id);
                });
            } catch (IOException | RuntimeException | OutOfMemoryError ex) {
                h.ui.post(() -> Toast.makeText(h,"Choose a readable image up to 12 MB.",Toast.LENGTH_LONG).show());
            } finally {
                if (input!=null) input.delete();
            }
        });
    }
}
