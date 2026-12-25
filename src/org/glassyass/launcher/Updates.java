// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.PendingIntent;
import android.app.job.*;
import android.content.*;
import android.content.pm.*;
import android.net.Uri;
import android.os.*;
import android.provider.Settings;
import android.widget.Toast;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.*;
import org.json.JSONObject;

/** Only official releases follow the signed main channel. */
public final class Updates extends JobService {
    private static final String CERT = "f03e71488ba5bf47dce383cc83566446106a219356e06b1e87af3c93344bbc26";
    private static final int JOB = 0x47415353;
    static final String AUTO = "autoUpdates";
    private static final ExecutorService IO = new ThreadPoolExecutor(0, 1, 15, TimeUnit.SECONDS,
        new LinkedBlockingQueue<>());
    private static final Handler MAIN = new Handler(Looper.getMainLooper());
    private static volatile Boolean official;
    private Future<?> running;
    private JobParameters active;

    static SharedPreferences state(Context c) {
        return c.getSharedPreferences("updates", MODE_PRIVATE);
    }

    private static boolean enabled(Context c) {
        return c.getSharedPreferences("home", MODE_PRIVATE).getBoolean(AUTO, true);
    }

    private static int flags() {
        return Build.VERSION.SDK_INT >= 28 ? PackageManager.GET_SIGNING_CERTIFICATES
                                          : PackageManager.GET_SIGNATURES;
    }

    private static boolean trusted(PackageInfo info) {
        if (info == null) return false;
        Signature[] signatures = Build.VERSION.SDK_INT >= 28
            ? (info.signingInfo == null ? null : info.signingInfo.getApkContentsSigners())
            : info.signatures;
        return signatures != null && signatures.length == 1
            && CERT.equals(UpdateFeed.hex(UpdateFeed.digest().digest(signatures[0].toByteArray())));
    }

    static boolean official(Context c) {
        if (official == null) {
            try { official = trusted(c.getPackageManager().getPackageInfo(c.getPackageName(), flags())); }
            catch (PackageManager.NameNotFoundException e) { return false; }
        }
        return official;
    }

    private static long version(PackageInfo p) {
        return Build.VERSION.SDK_INT >= 28 ? p.getLongVersionCode() : p.versionCode;
    }

    private static long installed(Context c) throws PackageManager.NameNotFoundException {
        return version(c.getPackageManager().getPackageInfo(c.getPackageName(), 0));
    }

    static void schedule(Context context) {
        Context c = context.getApplicationContext();
        IO.execute(() -> {
            if (!official(c)) return;
            JobScheduler jobs = c.getSystemService(JobScheduler.class);
            if (!enabled(c)) {
                jobs.cancel(JOB);
                return;
            }
            try {
                if (installed(c) >= state(c).getInt("ready", Integer.MAX_VALUE)) clear(c, "Up to date");
                if (jobs.getPendingJob(JOB) == null) {
                    JobInfo job = new JobInfo.Builder(JOB, new ComponentName(c, Updates.class))
                        .setPeriodic(TimeUnit.HOURS.toMillis(1))
                        .setRequiredNetworkType(JobInfo.NETWORK_TYPE_UNMETERED)
                        .setRequiresBatteryNotLow(true).setRequiresDeviceIdle(true).build();
                    if (jobs.schedule(job) != JobScheduler.RESULT_SUCCESS)
                        status(c, "Android could not schedule updates. Check manually.");
                }
            } catch (PackageManager.NameNotFoundException | RuntimeException e) {
                status(c, "Automatic checks unavailable. Check manually.");
            }
        });
    }

    @Override public boolean onStartJob(JobParameters params) {
        active = params;
        running = IO.submit(() -> {
            if (enabled(this)) check(this, true);
            if (!Thread.currentThread().isInterrupted())
                MAIN.post(() -> {
                    if (active == params) {
                        active = null;
                        running = null;
                        jobFinished(params, false);
                    }
                });
        });
        return true;
    }

    @Override public boolean onStopJob(JobParameters params) {
        active = null;
        if (running != null) running.cancel(true);
        running = null;
        return false;
    }

    static void checkNow(Home h) {
        Context c = h.getApplicationContext();
        IO.execute(() -> check(c, false));
    }

    static void announce(Home h) {
        SharedPreferences p = state(h);
        int build = p.getInt("ready", 0);
        if (build <= p.getInt("announced", 0) || !enabled(h)) return;
        try {
            if (build <= installed(h)) return;
        } catch (PackageManager.NameNotFoundException e) { return; }
        p.edit().putInt("announced", build).apply();
        Toast.makeText(h, "GlassyAss update ready in Settings → Launcher updates", Toast.LENGTH_LONG).show();
    }

    static void installNow(Home h) {
        if (!official(h)) return;
        if (state(h).getInt("ready", 0) == 0) {
            checkNow(h);
            return;
        }
        if (!h.getPackageManager().canRequestPackageInstalls()) {
            try {
                h.startActivity(new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,
                    Uri.parse("package:" + h.getPackageName())));
                status(h, "Allow installs from GlassyAss, then tap Install update again.");
            } catch (ActivityNotFoundException | SecurityException e) {
                status(h, "Allow installs from GlassyAss in Android settings.");
            }
            return;
        }
        Context c = h.getApplicationContext();
        IO.execute(() -> {
            try {
                UpdateFeed feed = parse(state(c).getString("feed", ""));
                if (!verified(c, feed)) {
                    clear(c, "Check again to download the latest verified build.");
                    return;
                }
                install(c, feed, false);
            } catch (Exception e) {
                status(c, "Could not start the installer. Check again.");
            }
        });
    }

    private static void status(Context c, String message) {
        state(c).edit().putString("status", message).apply();
    }

    private static File apk(Context c) {
        return new File(c.getCacheDir(), "launcher-update.apk");
    }

    private static void clear(Context c, String message) {
        apk(c).delete();
        state(c).edit().clear().putString("status", message).apply();
    }

    private static UpdateFeed parse(String json) throws Exception {
        JSONObject o = new JSONObject(json);
        return new UpdateFeed(o.getString("commit"), o.getInt("versionCode"),
            o.getString("sha256"), o.getInt("size"));
    }

    private static boolean verified(Context c, UpdateFeed feed) throws Exception {
        File file = apk(c);
        if (feed.version <= installed(c) || !feed.matches(file)) return false;
        PackageInfo p = c.getPackageManager().getPackageArchiveInfo(file.getAbsolutePath(), flags());
        return trusted(p) && c.getPackageName().equals(p.packageName) && version(p) == feed.version;
    }

    private static void check(Context c, boolean auto) {
        if (!official(c)) return;
        File tmp = new File(c.getCacheDir(), "launcher-update.part");
        try {
            status(c, "Checking GitHub…");
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            UpdateFeed.fetch(UpdateFeed.LATEST, out, 4096);
            String json = new String(out.toByteArray(), StandardCharsets.UTF_8);
            UpdateFeed feed = parse(json);
            if (feed.version <= installed(c)) {
                clear(c, "Up to date");
                return;
            }
            if (!verified(c, feed)) {
                status(c, "Downloading build " + feed.version + "…");
                try (OutputStream file = new FileOutputStream(tmp)) {
                    UpdateFeed.fetch(feed.url(), file, feed.size);
                }
                if (!tmp.renameTo(apk(c)) || !verified(c, feed)) {
                    clear(c, "Update verification failed. Nothing installed.");
                    return;
                }
            }
            if (Thread.currentThread().isInterrupted()) return;
            SharedPreferences prefs = state(c);
            prefs.edit().putString("feed", json).putInt("ready", feed.version)
                .putString("status", "Build " + feed.version + " is ready to install.").apply();
            if (auto && enabled(c) && Build.VERSION.SDK_INT >= 31
                    && c.getPackageManager().canRequestPackageInstalls()
                    && prefs.getInt("confirm", 0) != feed.version)
                install(c, feed, true);
        } catch (Exception e) {
            status(c, "Update check failed. Try again later.");
        } finally {
            tmp.delete();
        }
    }

    private static void install(Context c, UpdateFeed feed, boolean auto) throws Exception {
        PackageInstaller installer = c.getPackageManager().getPackageInstaller();
        PackageInstaller.SessionParams p = new PackageInstaller.SessionParams(
            PackageInstaller.SessionParams.MODE_FULL_INSTALL);
        p.setAppPackageName(c.getPackageName());
        p.setSize(feed.size);
        if (Build.VERSION.SDK_INT >= 31)
            p.setRequireUserAction(auto ? PackageInstaller.SessionParams.USER_ACTION_NOT_REQUIRED
                                        : PackageInstaller.SessionParams.USER_ACTION_REQUIRED);
        int id = installer.createSession(p);
        boolean submitted = false;
        try (PackageInstaller.Session session = installer.openSession(id)) {
            try (InputStream in = new FileInputStream(apk(c));
                    OutputStream out = session.openWrite("base.apk", 0, feed.size)) {
                if (UpdateFeed.copy(in, out, feed.size) != feed.size) throw new EOFException();
                session.fsync(out);
            }
            if (auto && (!enabled(c) || Thread.currentThread().isInterrupted())) return;
            Intent result = new Intent(c, Result.class).putExtra("auto", auto).putExtra("version", feed.version);
            int flags = PendingIntent.FLAG_UPDATE_CURRENT;
            if (Build.VERSION.SDK_INT >= 31) flags |= PendingIntent.FLAG_MUTABLE;
            status(c, "Waiting for Android…");
            session.commit(PendingIntent.getBroadcast(c, id, result, flags).getIntentSender());
            submitted = true;
        } finally {
            if (!submitted) installer.abandonSession(id);
        }
    }

    public static final class Result extends BroadcastReceiver {
        @Override public void onReceive(Context c, Intent result) {
            int code = result.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE);
            if (code == PackageInstaller.STATUS_SUCCESS) {
                clear(c, "Up to date");
                return;
            }
            int version = result.getIntExtra("version", 0);
            if (version != state(c).getInt("ready", 0)) return;
            state(c).edit().putInt("confirm", version).apply();
            if (code == PackageInstaller.STATUS_PENDING_USER_ACTION) {
                // Never pop Android's confirmation UI over another app.
                if (!result.getBooleanExtra("auto", true)) {
                    Intent prompt = result.getParcelableExtra(Intent.EXTRA_INTENT);
                    if (prompt != null) {
                        try {
                            c.startActivity(prompt.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
                            return;
                        } catch (ActivityNotFoundException | SecurityException ignored) {}
                    }
                }
                try {
                    c.getPackageManager().getPackageInstaller().abandonSession(
                        result.getIntExtra(PackageInstaller.EXTRA_SESSION_ID, -1));
                } catch (RuntimeException ignored) {}
            }
            status(c, "Build " + version + " needs approval. Tap Install update.");
        }
    }
}
