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
import android.provider.Settings;
import android.service.notification.NotificationListenerService;
import java.util.List;

/** Zero-UI NotificationListenerService eligibility stub for Android MediaSessionManager. */
public final class ControlMusic extends NotificationListenerService {
    public static boolean granted(Context context) {
        ComponentName component = new ComponentName(context, ControlMusic.class);
        try {
            if (Build.VERSION.SDK_INT >= 27) {
                NotificationManager manager = context.getSystemService(NotificationManager.class);
                return manager != null && manager.isNotificationListenerAccessGranted(component);
            }
            String enabled = Settings.Secure.getString(context.getContentResolver(), "enabled_notification_listeners");
            if (enabled != null) {
                for (String name : enabled.split(":")) {
                    if (component.equals(ComponentName.unflattenFromString(name))) return true;
                }
            }
        } catch (RuntimeException ignored) {}
        return false;
    }

    static MediaController activeController(Context context) {
        if (!granted(context)) return null;
        try {
            MediaSessionManager mgr = context.getSystemService(MediaSessionManager.class);
            if (mgr == null) return null;
            List<MediaController> list = mgr.getActiveSessions(new ComponentName(context, ControlMusic.class));
            if (list == null || list.isEmpty()) return null;
            for (MediaController mc : list) {
                PlaybackState st = mc.getPlaybackState();
                if (st != null && st.getState() == PlaybackState.STATE_PLAYING) return mc;
            }
            return list.get(0);
        } catch (RuntimeException ignored) {
            return null;
        }
    }

    static String[] snapshot(Context context) {
        MediaController mc = activeController(context);
        if (mc == null) return null;
        MediaMetadata md = mc.getMetadata();
        PlaybackState st = mc.getPlaybackState();
        String title = md != null ? md.getString(MediaMetadata.METADATA_KEY_TITLE) : null;
        if (title == null && md != null) title = md.getString(MediaMetadata.METADATA_KEY_DISPLAY_TITLE);
        String artist = md != null ? md.getString(MediaMetadata.METADATA_KEY_ARTIST) : null;
        if (artist == null && md != null) artist = md.getString(MediaMetadata.METADATA_KEY_DISPLAY_SUBTITLE);
        boolean playing = st != null && (st.getState() == PlaybackState.STATE_PLAYING
                                         || st.getState() == PlaybackState.STATE_BUFFERING);
        return new String[] { title != null ? title : "", artist != null ? artist : "", playing ? "1" : "0" };
    }
}
