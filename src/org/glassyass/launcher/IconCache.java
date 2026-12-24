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

    // One reusable window per scan, matching READ_BATCH in icon_cache_jni.c.
    private static final int BATCH = 12;
    // The last pair is private to scalar writes, outside the queued read keys.
    private final long[] keys = new long[2 * (BATCH + 1)];
    private final Bitmap[] destinations = new Bitmap[BATCH];
    private final Home.Item[] entries = new Home.Item[BATCH];
    private final ResolveInfo[] activities = new ResolveInfo[BATCH];
    private final String[] styles = new String[BATCH];
    private final long[] stamps = new long[BATCH];
    private int count, requested;
    private boolean warm;

    interface Miss {
        void enqueue(Home.Item entry, ResolveInfo info, String style, long stamp);
    }

    private static native long open(String directory, int edge, long context);
    private static native int readBatch(long handle, long[] keys, int requested,
        Bitmap[] destinations, int capacity);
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

    private boolean applicationKey(ResolveInfo ri, String style, long stamp, int index) {
        if (handle == 0 || stamp <= 0 || ri == null)
            return false;
        ActivityInfo a = ri.activityInfo;
        if (a == null || a.applicationInfo == null || a.packageName == null || a.name == null)
            return false;
        // If a different APK supplies the drawable its update time is unknown.
        if (ri.resolvePackageName != null && !ri.resolvePackageName.equals(a.packageName))
            return false;
        long id = hash(hash(0xcbf29ce484222325L, a.packageName), a.name);
        long version = hash(hash(stamp, a.name), a.packageName);
        version = hash(hash(version, ri.resolvePackageName), style);
        version = version * 0x100000001b3L + ri.icon;
        version = version * 0x100000001b3L + a.icon;
        version = version * 0x100000001b3L + a.applicationInfo.icon;
        version = version * 0x100000001b3L + a.applicationInfo.uid;
        keys[2 * index] = id;
        keys[2 * index + 1] = version;
        return true;
    }

    void queue(Home.Item entry, ResolveInfo info, String style, long stamp, Miss miss) {
        int i = count++;
        entries[i] = entry;
        activities[i] = info;
        styles[i] = style;
        stamps[i] = stamp;
        if (applicationKey(info, style, stamp, i))
            requested |= 1 << i;
        if (count == BATCH)
            flush(miss);
    }

    private Bitmap destination() {
        Bitmap image = Bitmap.createBitmap(edge, edge, Bitmap.Config.ARGB_8888);
        image.setDensity(Bitmap.DENSITY_NONE);
        return image;
    }

    private void flush(Miss miss) {
        while (requested != 0) {
            // Until the first hit, reuse one bitmap across every miss. Only
            // that first successful probe can require a second call for a tail.
            int capacity = warm ? Integer.bitCount(requested) : 1;
            for (int i = 0; i < capacity; i++)
                if (destinations[i] == null)
                    destinations[i] = destination();
            int hits = readBatch(handle, keys, requested, destinations, capacity);
            if (hits == 0)
                break;
            int used = 0;
            for (int bits = hits; bits != 0; bits &= bits - 1) {
                entries[Integer.numberOfTrailingZeros(bits)].image = destinations[used];
                // Ownership passes to the item. Never recycle a published hit.
                destinations[used++] = null;
            }
            if (warm)
                break;
            warm = true;
            requested &= ~((hits << 1) - 1); // One hit; earlier keys already missed.
        }
        // Include bypassed activities in their original positions. Keeping
        // this order preserves the offscreen decode queue on partial hits.
        for (int i = 0; i < count; i++) {
            if (entries[i].image == null)
                miss.enqueue(entries[i], activities[i], styles[i], stamps[i]);
            entries[i] = null;
            activities[i] = null;
            styles[i] = null;
        }
        count = requested = 0;
    }

    void finishReads(Miss miss) {
        flush(miss);
        // Only the original single spare is needed by the shortcut reads.
        releaseDestinations(true);
    }

    private void releaseDestinations(boolean keepSpare) {
        for (int i = 0; i < BATCH; i++) {
            Bitmap image = destinations[i];
            if (image == null) continue;
            if (keepSpare && spare == null) spare = image;
            else image.recycle();
            destinations[i] = null;
        }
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
        if (spare == null)
            spare = destination();
        if (!transfer(handle, id, version, shortcut, spare, false))
            return null;
        Bitmap hit = spare;
        spare = null;
        return hit;
    }

    void put(ResolveInfo ri, String style, long stamp, Bitmap icon) {
        if (icon != null && applicationKey(ri, style, stamp, BATCH))
            access(keys[2 * BATCH], keys[2 * BATCH + 1], false, icon);
    }

    Bitmap get(String id, String style) {
        return shortcut(id, style, null);
    }

    void put(String id, String style, Bitmap icon) {
        if (icon != null)
            shortcut(id, style, icon);
    }

    @Override public void close() {
        // A cancelled scan can leave a partial batch. Do not flush it.
        releaseDestinations(false);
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
