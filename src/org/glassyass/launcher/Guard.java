// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;
import android.app.*;
import android.content.*;
import android.widget.*;
import java.util.*;

// Only gate actions initiated in GlassyAss. Android owns authentication.
final class Guard {
    static final int AUTH = 317;
    final Home h;
    final KeyguardManager km;
    final HashSet<String> locked = new HashSet<>();
    // Distinct request codes prevent late results from satisfying a newer action.
    private static int nextRequest = AUTH;
    private int request = AUTH, revision;
    private long started;
    Runnable pending;
    private final Application.ActivityLifecycleCallbacks returning =
        new Application.ActivityLifecycleCallbacks() {
            // Android delivers an activity result before resuming Home. Returning by
            // any other route invalidates a still outstanding action.
            public void onActivityResumed(Activity a) {
                if (a == h)
                    cancelPending();
            }
            public void onActivityDestroyed(Activity a) {
                if (a == h)
                    cancelPending();
            }
            public void onActivityCreated(Activity a, android.os.Bundle b) {}
            public void onActivityStarted(Activity a) {}
            public void onActivityPaused(Activity a) {}
            public void onActivityStopped(Activity a) {}
            public void onActivitySaveInstanceState(Activity a, android.os.Bundle b) {}
        };
    Guard(Home home) {
        h = home;
        km = h.getSystemService(KeyguardManager.class);
        locked.addAll(h.prefs.getStringSet("guard", Collections.emptySet()));
    }
    boolean requires(Home.Item item) {
        return locked.contains(item.component.getPackageName());
    }
    void authenticate(Runnable success) {
        if (pending != null)
            return;
        h.close();
        Intent prompt = km == null ? null
                                   : km.createConfirmDeviceCredentialIntent(
                                         "GlassyAss", "Confirm your device unlock to continue");
        if (prompt == null) {
            Toast.makeText(h, "Set a screen lock in Android settings first", Toast.LENGTH_LONG).show();
            return;
        }
        request = nextRequest++;
        if (nextRequest > 0xffff)
            nextRequest = AUTH;
        revision = h.revision;
        started = android.os.SystemClock.elapsedRealtime();
        pending = success;
        h.getApplication().registerActivityLifecycleCallbacks(returning);
        try {
            h.owner().startActivityForResult(prompt, request);
        } catch (ActivityNotFoundException | SecurityException e) {
            cancelPending();
            Toast.makeText(h, "Device unlock unavailable", Toast.LENGTH_SHORT).show();
        }
    }
    void cancelPending() {
        if (pending != null) {
            pending = null;
            h.getApplication().unregisterActivityLifecycleCallbacks(returning);
        }
    }
    boolean result(int code, int result) {
        if (code != request)
            return false;
        Runnable done = pending;
        cancelPending();
        if (done != null && result == Activity.RESULT_OK && h.revision == revision &&
            android.os.SystemClock.elapsedRealtime() - started < 90000 && !h.isDestroyed() &&
            !h.isFinishing() && km != null && km.isDeviceSecure())
            done.run();
        return true;
    }
    void store() {
        h.prefs.edit().putStringSet("guard", new HashSet<>(locked)).apply();
    }
    void change(Home.Item item) {
        authenticate(() -> {
            String pkg = item.component.getPackageName();
            if (!locked.remove(pkg))
                locked.add(pkg);
            store();
        });
    }
    void panel() {
        if (km == null || !km.isDeviceSecure()) {
            h.close();
            new LockPanel(this, false).show();
            return;
        }
        authenticate(() -> new LockPanel(this, true).show());
    }
}
