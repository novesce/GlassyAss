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
import java.util.Objects;

// Owned by one scan on Home's icons executor. Cache app and built-in
// shortcut artwork, before live overlays, badges or any user-visible labels are added.
final class IconCache implements AutoCloseable {
    private static final int RENDER_VERSION = 4;
    private final Home home;
    private final int revision;
    private final int edge;
    private long handle;
    private Bitmap spare;

    // One reusable window per scan, matching READ_BATCH in icon_cache_jni.c.
    private static final int BATCH = 12;
    private final long[] keys = new long[2 * BATCH];
    private final String[] names = new String[3 * BATCH];
    private final int[] fields = new int[5 * BATCH];
    private final long[] shortcuts = new long[2 * (Artwork.Roles.shortcuts.length / 3 + 1)];
    private final Bitmap[] destinations = new Bitmap[BATCH];
    private final Home.Item[] entries = new Home.Item[BATCH];
    private final ResolveInfo[] activities = new ResolveInfo[BATCH];
    private final long[] stamps = new long[BATCH];
    private int count, requested, window, available;
    private boolean warm;

    // Home decodes the front page first, then the other misses in scan order.
    // Index the original keys by ResolveInfo identity so neither path needs
    // another string pass. No table on a warm scan or objects per miss.
    private ResolveInfo[] pending;
    private String[] pendingStyles;
    private long[] pendingKeys; // stamp, identity, revision
    private int size;

    interface Miss {
        void enqueue(Home.Item entry, ResolveInfo info, String style, long stamp);
    }

    private static native boolean configure(String context, String[] shortcuts, int version,
        int edge, long heap, long[] result);
    private static native int applicationKeys(String[] names, int[] fields, long[] stamps,
        int requested, long[] keys);
    private static native long open(String directory, int edge, long context, long heap);
    private static native int readBatch(long handle, long[] keys, int requested,
        Bitmap[] destinations, int capacity);
    private static native boolean transfer(long handle, long activity, long revision, boolean shortcut,
        Bitmap image, boolean put);
    private static native void finish(long handle, boolean commit);

    IconCache(Home h, int edge, boolean usePack, int revision) {
        home = h;
        this.revision = revision;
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
            long heap = Runtime.getRuntime().maxMemory();
            if (configure(context, Artwork.Roles.shortcuts, RENDER_VERSION, edge, heap, shortcuts)) {
                window = (int) shortcuts[shortcuts.length - 1];
                handle = open(dir.getAbsolutePath(), edge, shortcuts[shortcuts.length - 2], heap);
            }
        } catch (PackageManager.NameNotFoundException | SecurityException ignored) {
            // A failed cache open leaves the normal renderer available.
        }
    }

    // Snapshot the framework fields once per queued row. Only package-local
    // resources have a known lastUpdateTime. Hash eligible rows as a batch.
    private boolean collect(ResolveInfo ri, String style, long stamp, int i) {
        names[3 * i + 2] = style;
        stamps[i] = stamp;
        if (handle == 0 || stamp <= 0 || ri == null)
            return false;
        ActivityInfo a = ri.activityInfo;
        if (a == null || a.applicationInfo == null || a.packageName == null || a.name == null)
            return false;
        if (ri.resolvePackageName != null && !ri.resolvePackageName.equals(a.packageName))
            return false;
        names[3 * i] = a.packageName;
        names[3 * i + 1] = a.name;
        fields[5 * i] = ri.icon;
        fields[5 * i + 1] = a.icon;
        fields[5 * i + 2] = a.applicationInfo.icon;
        fields[5 * i + 3] = a.applicationInfo.uid;
        fields[5 * i + 4] = ri.resolvePackageName == null ? 0 : 1;
        return true;
    }

    void queue(Home.Item entry, ResolveInfo info, String style, long stamp, Miss miss) {
        int i = count++;
        entries[i] = entry;
        activities[i] = info;
        if (collect(info, style, stamp, i))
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
        if (requested != 0)
            requested = applicationKeys(names, fields, stamps, requested, keys);
        int eligible = requested;
        while (requested != 0 && window > 0) {
            // Until the first hit, reuse one bitmap across every miss.
            int capacity = warm ? Math.min(window, Integer.bitCount(requested)) : 1;
            while (available < capacity) {
                try {
                    destinations[available] = destination();
                    available++;
                } catch (OutOfMemoryError pressure) {
                    // Fall back to ordinary misses if even one plane won't fit.
                    window = capacity = available;
                    break;
                }
            }
            if (capacity == 0) break;
            int hits = readBatch(handle, keys, requested, destinations, capacity);
            if (hits == 0)
                break;
            int used = 0;
            for (int bits = hits; bits != 0; bits &= bits - 1) {
                entries[Integer.numberOfTrailingZeros(bits)].image = destinations[used];
                // Ownership passes to the item. Never recycle a published hit.
                used++;
            }
            // Reuse the unused tail first, even for a smaller next batch.
            available -= used;
            if (available > 0)
                System.arraycopy(destinations, used, destinations, 0, available);
            for (int i = available; i < available + used; i++) destinations[i] = null;
            warm = true;
            if (used < capacity)
                break;
            // A full window stops exactly at the last hit, including when
            // there are bypassed rows or misses between hits.
            requested &= ~((Integer.highestOneBit(hits) << 1) - 1);
        }
        // Include bypassed activities in their original positions. Keeping
        // this order preserves the offscreen decode queue on partial hits.
        for (int i = 0; i < count; i++) {
            if (entries[i].image == null) {
                if ((eligible & (1 << i)) != 0)
                    remember(activities[i], names[3 * i + 2], stamps[i], keys[2 * i], keys[2 * i + 1]);
                miss.enqueue(entries[i], activities[i], names[3 * i + 2], stamps[i]);
            }
            entries[i] = null;
            activities[i] = null;
            names[3 * i] = names[3 * i + 1] = names[3 * i + 2] = null;
        }
        count = requested = 0;
    }

    void finishReads(Miss miss) {
        flush(miss);
        // Only the original single spare is needed by the shortcut reads.
        releaseDestinations(true);
    }

    private void releaseDestinations(boolean keepSpare) {
        while (available > 0) {
            int i = --available;
            Bitmap image = destinations[i];
            if (keepSpare && spare == null) spare = image;
            else image.recycle();
            destinations[i] = null;
        }
    }

    private Bitmap shortcut(String id, String style, Bitmap source) {
        if (handle == 0 || id == null || id.isEmpty())
            return null;
        // Home passes the role table's ID/style pairs. Never substitute a
        // cached style for an unknown override.
        String[] table = Artwork.Roles.shortcuts;
        int row = 0;
        while (row < table.length && !(id.equals(table[row]) && table[row + 2].equals(style)))
            row += 3;
        long[] pairs = shortcuts;
        if (row == table.length) {
            // Preserve standalone calls for non-table IDs and style overrides.
            pairs = new long[4];
            if (!configure("", new String[] {id, null, style}, RENDER_VERSION, edge, 0, pairs))
                return null;
            row = 0;
        }
        int at = 2 * (row / 3);
        long identity = pairs[at], version = pairs[at + 1];
        if (source != null) {
            if (!source.isRecycled() && source.getConfig() == Bitmap.Config.ARGB_8888)
                transfer(handle, identity, version, true, source, true);
            return null;
        }
        // A cold scan needs only one spare, never a new destination per miss.
        if (spare == null) {
            if (window == 0) return null;
            try {
                spare = destination();
            } catch (OutOfMemoryError pressure) {
                window = 0;
                return null;
            }
        }
        if (!transfer(handle, identity, version, true, spare, false))
            return null;
        Bitmap hit = spare;
        spare = null;
        return hit;
    }

    private int slot(ResolveInfo ri) {
        int mask = pending.length - 1;
        int i = System.identityHashCode(ri) & mask;
        while (pending[i] != null && pending[i] != ri)
            i = (i + 1) & mask;
        return i;
    }

    private void remember(ResolveInfo ri, String style, long stamp, long id, long revision) {
        if (pending == null || size * 2 == pending.length) {
            ResolveInfo[] old = pending;
            String[] styles = pendingStyles;
            long[] values = pendingKeys;
            int capacity = old == null ? 32 : old.length * 2;
            pending = new ResolveInfo[capacity];
            pendingStyles = new String[capacity];
            pendingKeys = new long[3 * capacity];
            if (old != null) {
                for (int i = 0; i < old.length; i++) {
                    if (old[i] == null)
                        continue;
                    int j = slot(old[i]);
                    pending[j] = old[i];
                    pendingStyles[j] = styles[i];
                    System.arraycopy(values, 3 * i, pendingKeys, 3 * j, 3);
                }
            }
        }
        int i = slot(ri);
        if (pending[i] == null)
            ++size;
        pending[i] = ri;
        pendingStyles[i] = style;
        pendingKeys[3 * i] = stamp;
        pendingKeys[3 * i + 1] = id;
        pendingKeys[3 * i + 2] = revision;
    }

    void put(ResolveInfo ri, String style, long stamp, Bitmap icon) {
        if (handle == 0 || ri == null || stamp <= 0 || icon == null || icon.isRecycled()
                || icon.getConfig() != Bitmap.Config.ARGB_8888)
            return;
        if (pending != null) {
            int i = slot(ri);
            if (pending[i] == ri && pendingKeys[3 * i] == stamp && Objects.equals(style, pendingStyles[i])) {
                transfer(handle, pendingKeys[3 * i + 1], pendingKeys[3 * i + 2], false, icon, true);
                return;
            }
        }
        // Standalone writes can borrow the next free row. Home normally
        // reaches this path only for ineligible (e.g. foreign-package) jobs.
        int i = count;
        if (i < BATCH && collect(ri, style, stamp, i)
                && applicationKeys(names, fields, stamps, 1 << i, keys) != 0)
            transfer(handle, keys[2 * i], keys[2 * i + 1], false, icon, true);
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
            // A newer inventory or shutdown can interrupt decoding after
            // the first page. Leave the last complete cache intact.
            finish(handle, count == 0 && home.revision == revision && !Thread.currentThread().isInterrupted());
            handle = 0;
        }
    }
}
