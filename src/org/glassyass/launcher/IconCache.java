// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.content.pm.ActivityInfo;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.content.pm.ResolveInfo;
import android.content.res.Configuration;
import android.graphics.Bitmap;
import android.os.Build;
import java.io.File;

// Owned by one scan on Home's icons executor. Cache app and built-in
// shortcut artwork, before live overlays, badges or any user-visible labels are added.
final class IconCache implements AutoCloseable {
    private static final int RENDER_VERSION = 1;
    private final int edge;
    private long handle;
    private Bitmap spare;

    private static native long open(String directory, int edge, long context);
    private static native boolean transfer(long handle, long activity, long revision, boolean shortcut,
        Bitmap image, boolean put);
    private static native void finish(long handle);

    IconCache(Home h, int edge, boolean usePack) {
        this.edge = edge;
        try {
            File dir = h.getCacheDir();
            if (dir == null)
                return;
            PackageInfo pkg = h.getPackageManager().getPackageInfo(h.getPackageName(), 0);
            Configuration c = h.getResources().getConfiguration();
            // Ignore the volatile configuration sequence number. Include the
            // host APK update so replacing local artwork invalidates old pixels.
            String context = RENDER_VERSION + "/" + pkg.lastUpdateTime + "/" + pkg.versionCode
                + "/" + Build.VERSION.SDK_INT + "/" + Build.VERSION.INCREMENTAL
                + "/" + usePack + "/" + h.art.local + "/" + c.densityDpi + "/" + c.uiMode
                + "/" + c.getLocales().toLanguageTags() + "/" + c.screenLayout + "/" + c.colorMode
                + "/" + c.orientation + "/" + c.screenWidthDp + "/" + c.screenHeightDp
                + "/" + c.smallestScreenWidthDp + "/" + c.mcc + "/" + c.mnc + "/" + c.fontScale;
            handle = open(dir.getAbsolutePath(), edge, hash(0, context));
        } catch (PackageManager.NameNotFoundException | SecurityException ignored) {
            // A failed cache open leaves the normal renderer available.
        }
    }

    // Length-delimit every field. Only numeric fingerprints cross JNI.
    private static long hash(long seed, String value) {
        long h = (seed ^ (value == null ? -1 : value.length())) * 0x100000001b3L;
        if (value != null)
            for (int i = 0; i < value.length(); i++)
                h = (h ^ value.charAt(i)) * 0x100000001b3L;
        return h;
    }

    private Bitmap application(ResolveInfo ri, String style, long stamp, Bitmap icon) {
        if (handle == 0 || stamp <= 0 || ri == null)
            return null;
        ActivityInfo a = ri.activityInfo;
        if (a == null || a.applicationInfo == null || a.packageName == null || a.name == null)
            return null;
        // If a different APK supplies the drawable its update time is unknown.
        if (ri.resolvePackageName != null && !ri.resolvePackageName.equals(a.packageName))
            return null;
        long id = hash(hash(0xcbf29ce484222325L, a.packageName), a.name);
        long version = hash(hash(stamp, a.name), a.packageName);
        version = hash(hash(version, ri.resolvePackageName), style);
        version = version * 0x100000001b3L + ri.icon;
        version = version * 0x100000001b3L + a.icon;
        version = version * 0x100000001b3L + a.applicationInfo.icon;
        version = version * 0x100000001b3L + a.applicationInfo.uid;
        return access(id, version, false, icon);
    }

    private Bitmap shortcut(String id, String style, Bitmap icon) {
        if (handle == 0 || id == null || id.isEmpty())
            return null;
        // Host update, pack, rendering config and edge are checked on open.
        // A style change replaces this shortcut without evicting other IDs.
        long identity = hash(0xcbf29ce484222325L, id);
        long version = hash(hash(RENDER_VERSION, style), id);
        return access(identity, version, true, icon);
    }

    // A non-null source is a put. Otherwise read into a reusable destination.
    private Bitmap access(long id, long version, boolean shortcut, Bitmap source) {
        if (source != null) {
            if (!source.isRecycled() && source.getConfig() == Bitmap.Config.ARGB_8888)
                transfer(handle, id, version, shortcut, source, true);
            return null;
        }
        // A cold scan needs only one spare, never a new destination per miss.
        if (spare == null) {
            spare = Bitmap.createBitmap(edge, edge, Bitmap.Config.ARGB_8888);
            spare.setDensity(Bitmap.DENSITY_NONE);
        }
        if (!transfer(handle, id, version, shortcut, spare, false))
            return null;
        Bitmap hit = spare;
        spare = null;
        return hit;
    }

    Bitmap get(ResolveInfo ri, String style, long stamp) {
        return application(ri, style, stamp, null);
    }

    void put(ResolveInfo ri, String style, long stamp, Bitmap icon) {
        if (icon != null)
            application(ri, style, stamp, icon);
    }

    Bitmap get(String id, String style) {
        return shortcut(id, style, null);
    }

    void put(String id, String style, Bitmap icon) {
        if (icon != null)
            shortcut(id, style, icon);
    }

    @Override public void close() {
        if (spare != null) {
            spare.recycle();
            spare = null;
        }
        if (handle != 0) {
            finish(handle);
            handle = 0;
        }
    }
}
