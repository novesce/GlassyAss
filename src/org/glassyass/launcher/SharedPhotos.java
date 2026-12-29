// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.Activity;
import android.content.*;
import android.net.Uri;
import android.os.Build;
import android.provider.MediaStore;
import android.widget.Toast;
import java.util.LinkedHashSet;
import org.json.JSONArray;

// Gallery's explicit picker selection is independent of MediaStore access.
// Android owns cloud authentication and content. Never request an account token.
final class SharedPhotos {
    static final int PICK = 201;
    private static final int MAX = 50, READ = Intent.FLAG_GRANT_READ_URI_PERMISSION;
    private static final String KEY = "linkedImages";
    static void choose(Activity activity) {
        if (Build.VERSION.SDK_INT >= 33) {
            try {
                int limit = Math.min(MAX, MediaStore.getPickImagesMaxLimit());
                activity.startActivityForResult(new Intent(MediaStore.ACTION_PICK_IMAGES)
                    .setType("image/*").putExtra(MediaStore.EXTRA_PICK_IMAGES_MAX,limit),PICK);
                return;
            } catch (ActivityNotFoundException | SecurityException ignored) {}
        }
        try {
            activity.startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT)
                .addCategory(Intent.CATEGORY_OPENABLE).setType("image/*")
                .putExtra(Intent.EXTRA_ALLOW_MULTIPLE,true),PICK);
        } catch (ActivityNotFoundException | SecurityException e) {
            Toast.makeText(activity,"No photo picker is available",Toast.LENGTH_SHORT).show();
        }
    }

    static Uri[] saved(Activity activity) {
        try {
            JSONArray data = new JSONArray(activity.getPreferences(0).getString(KEY,"[]"));
            Uri[] links = new Uri[Math.min(data.length(),MAX)];
            for (int i=0;i<links.length;i++) links[i]=Uri.parse(data.getString(i));
            return links;
        } catch (org.json.JSONException invalid) { return new Uri[0]; }
    }

    static Uri[] link(Activity activity,Intent data) {
        LinkedHashSet<Uri> selected=new LinkedHashSet<>();
        ClipData clip=data.getClipData();
        int n=clip!=null ? clip.getItemCount() : 1;
        for (int i=0;i<Math.min(MAX,n);i++) {
            Uri uri=clip==null ? data.getData() : clip.getItemAt(i).getUri();
            if (uri!=null && "content".equals(uri.getScheme())) selected.add(uri);
        }
        if (selected.isEmpty()) return null;
        JSONArray retained=new JSONArray();
        for (Uri uri:selected) {
            try {
                activity.getContentResolver().takePersistableUriPermission(uri,READ);
                retained.put(uri.toString());
            } catch (SecurityException ignored) {} // Some providers grant only session access.
        }
        if (retained.length()>0) {
            for (Uri old:saved(activity)) if (!selected.contains(old)) release(activity,old);
            activity.getPreferences(0).edit().putString(KEY,retained.toString()).apply();
        }
        if (retained.length()!=selected.size() || n>MAX)
            Toast.makeText(activity,"Some photos are temporary. Select up to 50 at a time.",Toast.LENGTH_LONG).show();
        return selected.toArray(new Uri[0]);
    }
    private static void release(Activity activity, Uri uri) {
        try { activity.getContentResolver().releasePersistableUriPermission(uri,READ); }
        catch (SecurityException ignored) {} // Already revoked.
    }
    static void disconnect(Activity activity) {
        for (Uri uri:saved(activity)) release(activity,uri);
        activity.getPreferences(0).edit().remove(KEY).apply();
    }
}
