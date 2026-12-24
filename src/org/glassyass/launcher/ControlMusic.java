// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.NotificationManager;
import android.content.ComponentName;
import android.content.Context;
import android.media.MediaMetadata;
import android.media.session.MediaController;
import android.media.session.MediaSessionManager;
import android.media.session.PlaybackState;
import android.os.Build;
import android.os.PowerManager;
import android.os.SystemClock;
import android.provider.Settings;
import android.service.notification.NotificationListenerService;
import android.view.KeyEvent;
import java.util.List;

// This component only establishes eligibility for Android's media session API.
public final class ControlMusic extends NotificationListenerService {
    public static boolean granted(Context context) {
        return granted(context, new ComponentName(context, ControlMusic.class));
    }

    private static boolean granted(Context context, ComponentName component) {
        try {
            if (Build.VERSION.SDK_INT >= 27) {
                NotificationManager manager = context.getSystemService(NotificationManager.class);
                return manager != null && manager.isNotificationListenerAccessGranted(component);
            }
            // Android 8.0 stores flattened components, including possible short class names.
            String enabled = Settings.Secure.getString(context.getContentResolver(), "enabled_notification_listeners");
            if (enabled != null) for (String name : enabled.split(":"))
                if (component.equals(ComponentName.unflattenFromString(name))) return true;
        } catch (RuntimeException unavailable) {}
        return false;
    }

    // Owned by one focused Control Center dialog. All callbacks run on its UI thread.
    static final class Player extends MediaController.Callback
            implements MediaSessionManager.OnActiveSessionsChangedListener {
        private final Home h;
        private final ComponentName component;
        private MediaSessionManager manager;
        private MediaController controller;
        private PlaybackState state;
        String title, artist;
        long duration;

        Player(Home home) {
            h = home;
            component = new ComponentName(h, ControlMusic.class);
        }

        private boolean allowed() {
            if (!granted(h, component)) return false;
            try {
                PowerManager power = h.getSystemService(PowerManager.class);
                return power != null && power.isInteractive() && h.guard.km != null
                    && !h.guard.km.isKeyguardLocked() && !h.guard.km.isDeviceLocked();
            } catch (RuntimeException unavailable) { return false; }
        }

        void start() {
            if (manager != null || !allowed()) return;
            try {
                manager = h.getSystemService(MediaSessionManager.class);
                if (manager == null) return;
                manager.addOnActiveSessionsChangedListener(this, component);
                select(manager.getActiveSessions(component));
            } catch (RuntimeException unavailable) { stop(); }
        }

        void stop() {
            clear();
            if (manager == null) return;
            try { manager.removeOnActiveSessionsChangedListener(this); }
            catch (RuntimeException ignored) {}
            manager = null;
        }

        private void clear() {
            if (controller != null) {
                try { controller.unregisterCallback(this); }
                catch (RuntimeException ignored) {}
            }
            controller = null;
            state = null;
            title = artist = null;
            duration = 0;
        }

        @Override public void onActiveSessionsChanged(List<MediaController> sessions) {
            if (manager == null) return;
            if (!allowed()) { stop(); return; }
            try { select(sessions); }
            catch (RuntimeException unavailable) { stop(); }
        }

        private void select(List<MediaController> sessions) {
            if (sessions == null || sessions.isEmpty()) { clear(); return; }
            // Android orders sessions by priority. Prefer current playback over a paused app.
            MediaController best = sessions.get(0);
            if (sessions.size() > 1) for (MediaController candidate : sessions) {
                PlaybackState s = candidate.getPlaybackState();
                if (s != null && s.getState() == PlaybackState.STATE_PLAYING) {
                    best = candidate;
                    break;
                }
            }
            if (controller != null && controller.getSessionToken().equals(best.getSessionToken())) return;
            clear();
            String pkg = best.getPackageName();
            if (h.guard.locked.contains(pkg)) return;
            String prefix = pkg + "/";
            for (String key : h.concealed) if (key.startsWith(prefix)) return;
            controller = best;
            controller.registerCallback(this);
            state = controller.getPlaybackState();
            onMetadataChanged(controller.getMetadata());
        }

        @Override public void onSessionDestroyed() { clear(); }
        @Override public void onPlaybackStateChanged(PlaybackState value) {
            if (controller != null) state = value;
        }

        private static String label(MediaMetadata data, String key, String fallback) {
            String text = data.getString(key);
            if (text == null || text.isEmpty()) text = data.getString(fallback);
            if (text == null || text.isEmpty()) return null;
            return text.length() > 256 ? text.substring(0, 256) : text;
        }

        @Override public void onMetadataChanged(MediaMetadata data) {
            if (controller == null) return;
            try {
                title = data == null ? null : label(data, MediaMetadata.METADATA_KEY_TITLE,
                    MediaMetadata.METADATA_KEY_DISPLAY_TITLE);
                artist = data == null ? null : label(data, MediaMetadata.METADATA_KEY_ARTIST,
                    MediaMetadata.METADATA_KEY_DISPLAY_SUBTITLE);
                duration = data == null ? 0 : data.getLong(MediaMetadata.METADATA_KEY_DURATION);
            } catch (RuntimeException malformed) { clear(); }
        }

        void checkAccess() {
            if (manager != null && !allowed()) stop();
        }

        boolean hasState() { return state != null; }

        boolean playing() {
            return state.getState() == PlaybackState.STATE_PLAYING
                || state.getState() == PlaybackState.STATE_BUFFERING;
        }

        long position() {
            if (state == null || state.getPosition() < 0) return -1;
            long ms = state.getPosition(), then = state.getLastPositionUpdateTime();
            if (state.getState() == PlaybackState.STATE_PLAYING && then > 0)
                ms += (long)(Math.max(0, SystemClock.elapsedRealtime() - then) * state.getPlaybackSpeed());
            return Math.max(0, duration > 0 ? Math.min(ms, duration) : ms);
        }

        boolean key(int code) {
            checkAccess();
            if (state == null) return false;
            long action = code == KeyEvent.KEYCODE_MEDIA_PREVIOUS ? PlaybackState.ACTION_SKIP_TO_PREVIOUS
                : code == KeyEvent.KEYCODE_MEDIA_NEXT ? PlaybackState.ACTION_SKIP_TO_NEXT
                : playing() ? PlaybackState.ACTION_PAUSE : PlaybackState.ACTION_PLAY;
            if ((state.getActions() & action) == 0) return false;
            try {
                MediaController.TransportControls controls = controller.getTransportControls();
                if (action == PlaybackState.ACTION_SKIP_TO_PREVIOUS) controls.skipToPrevious();
                else if (action == PlaybackState.ACTION_SKIP_TO_NEXT) controls.skipToNext();
                else if (action == PlaybackState.ACTION_PAUSE) controls.pause();
                else controls.play();
                return true;
            } catch (RuntimeException unavailable) { stop(); return false; }
        }
    }
}
