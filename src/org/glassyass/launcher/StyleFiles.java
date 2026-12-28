// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.Activity;
import android.app.Dialog;
import android.content.ContentResolver;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Process;
import android.provider.DocumentsContract;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.util.function.Consumer;

// One ASCII GA1 record. Look's native codec owns the version and value ranges.
final class StyleFiles {
    private static final int EXPORT=920, IMPORT=921, LIMIT=1500;
    // A keyed tag on each Home's Surface keeps the callback with its editor.
    // A static map could retain Home through the callback even with weak keys.
    private static final int PENDING=R.style.Home;
    private final Activity owner;
    private final Dialog editor;
    private final Look snapshot;
    private final Consumer<Look> done;
    private boolean running;

    private StyleFiles(Home h,Look snapshot,Consumer<Look> done) {
        owner=h.owner();
        editor=h.popup;
        this.snapshot=snapshot;
        this.done=done;
    }
    static void exportLook(Home h,Look look) {
        new StyleFiles(h,look.copy(),null).pick(h);
    }
    static void importLook(Home h,Consumer<Look> done) {
        new StyleFiles(h,null,done).pick(h);
    }
    private void pick(Home h) {
        if (h.ptr==0 || owner.isFinishing() || owner.isDestroyed()) return;
        StyleFiles pending=(StyleFiles)h.surface.getTag(PENDING);
        if (pending!=null && !pending.owner.isDestroyed() && !pending.owner.isFinishing()) {
            h.slots.message("A look transfer is already in progress.");
            return;
        }
        boolean save=snapshot!=null;
        Intent intent=new Intent(save?Intent.ACTION_CREATE_DOCUMENT:Intent.ACTION_OPEN_DOCUMENT)
            .addCategory(Intent.CATEGORY_OPENABLE).setType("text/plain")
            .putExtra(Intent.EXTRA_LOCAL_ONLY,true);
        if (save) intent.putExtra(Intent.EXTRA_TITLE,"GlassyAss Look.txt");
        h.surface.setTag(PENDING,this);
        try {
            owner.startActivityForResult(intent,save?EXPORT:IMPORT);
        } catch (RuntimeException e) {
            h.surface.setTag(PENDING,null);
            h.slots.message("No document picker available.");
        }
    }
    static boolean result(Home h,int code,int result,Intent data) {
        if (code!=EXPORT && code!=IMPORT) return false;
        if (h.ptr==0) return true;
        StyleFiles pending=(StyleFiles)h.surface.getTag(PENDING);
        if (pending==null || pending.running || (pending.snapshot!=null)!=(code==EXPORT)) return true;
        if (result!=Activity.RESULT_OK || h.owner()!=pending.owner) {
            h.surface.setTag(PENDING,null);
            return true;
        }
        Uri uri=data==null?null:data.getData();
        pending.running=true;
        h.icons.execute(()->pending.transfer(h,uri));
        return true;
    }
    private void transfer(Home h,Uri uri) {
        boolean save=snapshot!=null;
        int grant=save?Intent.FLAG_GRANT_WRITE_URI_PERMISSION:Intent.FLAG_GRANT_READ_URI_PERMISSION;
        try {
            if (uri==null || !ContentResolver.SCHEME_CONTENT.equals(uri.getScheme())
                    || DocumentsContract.isTreeUri(uri) || !DocumentsContract.isDocumentUri(h,uri)
                    || h.checkUriPermission(uri,Process.myPid(),Process.myUid(),grant)
                        !=PackageManager.PERMISSION_GRANTED) throw new IOException();
            ContentResolver resolver=h.getContentResolver();
            if (save) {
                String code=portable(snapshot).encode();
                if (Look.read(code)==null) throw new IOException();
                try (OutputStream out=resolver.openOutputStream(uri,"wt")) {
                    if (out==null) throw new IOException();
                    out.write(code.getBytes(StandardCharsets.US_ASCII));
                }
                h.ui.post(()->finish(h,null,"Look exported."));
            } else {
                Look look;
                try (InputStream in=resolver.openInputStream(uri)) {
                    if (in==null) throw new IOException();
                    look=read(in);
                }
                h.ui.post(()->finish(h,look,null));
            }
        } catch (IOException | RuntimeException e) {
            h.ui.post(()->finish(h,null,save?"Could not export this look.":"Choose a valid GlassyAss look file."));
        }
    }
    private void finish(Home h,Look look,String message) {
        if (h.ptr==0 || h.surface.getTag(PENDING)!=this) return;
        h.surface.setTag(PENDING,null);
        if (message!=null) h.slots.message(message);
        else if (h.owner()==owner && !owner.isFinishing() && !owner.isDestroyed()
                && h.popup==editor && (editor==null || editor.isShowing())) done.accept(look);
    }
    private static Look read(InputStream in) throws IOException {
        byte[] bytes=new byte[LIMIT+1];
        int size=0;
        while (size<bytes.length) {
            int n=in.read(bytes,size,bytes.length-size);
            if (n<0) break;
            if (n==0) throw new IOException();
            size+=n;
        }
        if (size>LIMIT) throw new IOException();
        if (size>0 && bytes[size-1]=='\n') {
            size--;
            if (size>0 && bytes[size-1]=='\r') size--;
        }
        Look look=Look.read(new String(bytes,0,size,StandardCharsets.US_ASCII));
        if (look==null) throw new IOException();
        return portable(look);
    }
    // Only touch detached snapshots. A built-in pattern can still have an old
    // PHOTO id, and using Look.set on a linked surface would unlink it.
    private static Look portable(Look look) {
        for (int i=0;i<Look.surfaces.length;i++) {
            int base=Look.start(i);
            look.v[base+Look.PHOTO]=0;
            if (look.v[base+Look.PATTERN]==Look.IMAGE) look.v[base+Look.PATTERN]=0;
        }
        return look;
    }
}
