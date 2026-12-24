// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.Manifest;
import android.app.*;
import android.content.*;
import android.content.pm.PackageManager;
import android.hardware.camera2.*;
import android.media.AudioManager;
import android.net.Uri;
import android.net.wifi.WifiManager;
import android.os.*;
import android.provider.*;
import android.view.*;
import android.widget.Toast;

// System controls are always reconciled against Android, never persisted as
// pretend switches. Protected network controls open the OS confirmation UI.
final class ControlActions {
    private static final int TORCH = 912;
    private static final String MODE = Settings.System.ACCELEROMETER_ROTATION;
    private static final String WAIT = Settings.System.SCREEN_OFF_TIMEOUT;
    private static final String LEVEL = Settings.System.SCREEN_BRIGHTNESS;
    private CameraManager camera;
    private String flash;
    private boolean torch;
    private final CameraManager.TorchCallback callback = new CameraManager.TorchCallback() {
        @Override public void onTorchModeChanged(String id, boolean enabled) {
            if (id.equals(flash)) torch = enabled;
        }
        @Override public void onTorchModeUnavailable(String id) {
            if (id.equals(flash)) torch = false;
        }
    };

    static boolean active(Home h, String id) {
        ContentResolver r = h.getContentResolver();
        try {
            switch (id) {
            case "airplane": return Settings.Global.getInt(r,Settings.Global.AIRPLANE_MODE_ON,0) == 1;
            case "wifi": {
                WifiManager wifi = h.getApplicationContext().getSystemService(WifiManager.class);
                return wifi != null && wifi.isWifiEnabled();
            }
            case "bluetooth": return Settings.Global.getInt(r, "bluetooth_on",0) == 1;
            case "data": return Settings.Global.getInt(r, "mobile_data",0) == 1
                && Settings.Global.getInt(r,Settings.Global.AIRPLANE_MODE_ON,0) == 0;
            case "sync": return ContentResolver.getMasterSyncAutomatically();
            case "rotation": return Settings.System.getInt(r,MODE,1) == 0;
            case "silent": return h.getSystemService(AudioManager.class).getRingerMode()
                    != AudioManager.RINGER_MODE_NORMAL;
            case "flash": return h.controlActions.torch;
            case "battery": return h.getSystemService(PowerManager.class).isPowerSaveMode();
            case "appearance": return ControlPosition.dark(h);
            }
        } catch (SecurityException | UnsupportedOperationException ignored) {}
        return false;
    }

    private static void settings(Home h, Intent page) {
        h.close();
        Runnable action = () -> {
            try { h.owner().startActivity(page); }
            catch (ActivityNotFoundException | SecurityException e) { h.safe(new Intent(Settings.ACTION_SETTINGS)); }
        };
        if (h.guard.locked.contains("com.android.settings")) h.guard.authenticate(action);
        else action.run();
    }
    private static void settings(Home h, String action) { settings(h,new Intent(action)); }

    private static void note(Home h,String message) {
        Toast.makeText(h,message,Toast.LENGTH_SHORT).show();
    }

    // Use a window override until the user grants the Android special access.
    // A drag must never pop a permission screen over a moving finger.
    static void brightness(Home h, int n) {
        n = Math.min(255,Math.max(1,n));
        if (h.popup == null) return;
        Window window = h.popup.getWindow();
        WindowManager.LayoutParams params = window.getAttributes();
        params.screenBrightness = n/255f;
        window.setAttributes(params);
        if (Settings.System.canWrite(h) && !h.guard.locked.contains("com.android.settings")) {
            try { Settings.System.putInt(h.getContentResolver(),LEVEL,n); }
            catch (SecurityException ignored) {}
        }
    }
    static int level(Home h) {
        if (h.popup != null) {
            float n = h.popup.getWindow().getAttributes().screenBrightness;
            if (n >= 0) return Math.round(100*n);
        }
        return Settings.System.getInt(h.getContentResolver(),LEVEL,102)*100/255;
    }
    private static void prompt(Home h, AlertDialog.Builder builder) {
        if (h.popup == null) return;
        AlertDialog dialog = builder.show();
        h.popup.getWindow().getDecorView().addOnAttachStateChangeListener(new View.OnAttachStateChangeListener() {
            @Override public void onViewAttachedToWindow(View v) {}
            @Override public void onViewDetachedFromWindow(View v) {
                if (dialog.isShowing()) dialog.dismiss();
                v.removeOnAttachStateChangeListener(this);
            }
        });
    }
    private static void display(Home h,String id) {
        if (h.guard.locked.contains("com.android.settings")) {
            settings(h,Settings.ACTION_DISPLAY_SETTINGS);
            return;
        }
        if (!Settings.System.canWrite(h)) {
            prompt(h,new AlertDialog.Builder(h.owner()).setTitle("Display controls")
                .setMessage("Allow GlassyAss to change brightness, rotation lock and screen timeout across apps. Without access, brightness applies only in Control Center.")
                .setNegativeButton(android.R.string.cancel,null)
                .setNeutralButton("Display settings",(d,i) -> settings(h,Settings.ACTION_DISPLAY_SETTINGS))
                .setPositiveButton("Manage access",(d,i) -> settings(h,new Intent(Settings.ACTION_MANAGE_WRITE_SETTINGS,
                    Uri.parse("package:"+h.getPackageName())))));
            return;
        }
        if (id.equals("rotation")) {
            write(h,MODE,active(h,id)?1:0);
        } else if (id.equals("timeout")) {
            int[] times = {15,30,60,120,300,600,1800};
            String[] labels = {"15 seconds","30 seconds","1 minute","2 minutes","5 minutes","10 minutes","30 minutes"};
            int current = Settings.System.getInt(h.getContentResolver(), WAIT,-1)/1000, selected = -1;
            for (int i=0;i<times.length;i++) if (times[i]==current) selected=i;
            prompt(h,new AlertDialog.Builder(h.owner()).setTitle("Screen Timeout")
                .setSingleChoiceItems(labels,selected,(d,i) -> { d.dismiss(); write(h,WAIT,times[i]*1000); })
                .setNegativeButton(android.R.string.cancel,null));
        } else settings(h,Settings.ACTION_DISPLAY_SETTINGS);
    }
    private static void write(Home h,String key,int value) {
        try { if (Settings.System.putInt(h.getContentResolver(),key,value)) return; }
        catch (SecurityException ignored) {}
        settings(h,Settings.ACTION_DISPLAY_SETTINGS);
    }

    void stop() {
        if (camera != null) camera.unregisterTorchCallback(callback);
        flash = null;
        camera = null;
        torch = false;
    }
    private void flashlight(Home h) {
        if (!h.getPackageManager().hasSystemFeature(PackageManager.FEATURE_CAMERA_FLASH)) {
            note(h,"This device has no flashlight");
            return;
        }
        if (h.checkSelfPermission(Manifest.permission.CAMERA) != PackageManager.PERMISSION_GRANTED) {
            h.owner().requestPermissions(new String[] {Manifest.permission.CAMERA}, TORCH);
            return;
        }
        try {
            if (camera == null) {
                CameraManager manager = h.getSystemService(CameraManager.class);
                for (String id : manager.getCameraIdList()) {
                    CameraCharacteristics info = manager.getCameraCharacteristics(id);
                    if (Boolean.TRUE.equals(info.get(CameraCharacteristics.FLASH_INFO_AVAILABLE))
                            && Integer.valueOf(CameraCharacteristics.LENS_FACING_BACK)
                                    .equals(info.get(CameraCharacteristics.LENS_FACING))) {
                        flash = id;
                        manager.registerTorchCallback(callback,h.ui);
                        camera = manager;
                        break;
                    }
                }
            }
            if (camera != null) {
                camera.setTorchMode(flash,!torch);
                return;
            }
        } catch (CameraAccessException | IllegalArgumentException | SecurityException | UnsupportedOperationException ignored) {}
        note(h,"Flashlight unavailable");
    }
    void permission(Home h, int code, int[] result) {
        if (code != TORCH || h.popup == null || !h.popup.isShowing()) return;
        if (result.length == 1 && result[0] == PackageManager.PERMISSION_GRANTED) flashlight(h);
        else note(h,"Camera permission is needed for the flashlight");
    }

    static void run(Home h,String id,View source) {
        if (h.prefs.getBoolean("cc_vibration",false) && h.popup != null)
            h.popup.getWindow().getDecorView().performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY);
        switch (id) {
        case "flash": h.controlActions.flashlight(h); return;
        case "calculator": h.close(); h.safe(new Intent(h, Calculator.class)); return;
        case "settings": settings(h,Settings.ACTION_SETTINGS); return;
        case "battery": settings(h,Settings.ACTION_BATTERY_SAVER_SETTINGS); return;
        case "wifi": settings(h,Build.VERSION.SDK_INT>=29?Settings.Panel.ACTION_WIFI:Settings.ACTION_WIFI_SETTINGS);return;
        case "bluetooth": settings(h,Settings.ACTION_BLUETOOTH_SETTINGS); return;
        case "data": settings(h,Build.VERSION.SDK_INT>=29?Settings.Panel.ACTION_INTERNET_CONNECTIVITY:Settings.ACTION_DATA_ROAMING_SETTINGS);return;
        case "airplane": settings(h,Settings.ACTION_AIRPLANE_MODE_SETTINGS); return;
        case "hotspot": settings(h,"android.settings.TETHER_SETTINGS"); return;
        case "sync": settings(h,Settings.ACTION_SYNC_SETTINGS); return;
        case "appearance": settings(h,Settings.ACTION_DISPLAY_SETTINGS);return;
        case "timeout": case "rotation": case "brightness": display(h,id);return;
        case "silent":
            try {
                AudioManager audio = h.getSystemService(AudioManager.class);
                int mode = active(h,id) ? AudioManager.RINGER_MODE_NORMAL : AudioManager.RINGER_MODE_SILENT;
                if (!h.guard.locked.contains("com.android.settings")) {
                    audio.setRingerMode(mode);
                    if (audio.getRingerMode() == mode) return;
                }
            } catch (SecurityException ignored) {}
            settings(h,Settings.ACTION_SOUND_SETTINGS); return;
        case "sound": settings(h,Settings.ACTION_SOUND_SETTINGS);return;
        }
        String pkg = h.prefs.getString("cc_recorder","");
        for (Home.Item item : h.apps) {
            if (item.component == null || !h.visible(item)) continue;
            String name = item.component.getPackageName();
            if (id.equals("record") && name.equals(pkg) || id.equals("camera") && "camera_icon".equals(item.style)
                    || id.equals("voice") && "voice_icon".equals(item.style)
                    || id.startsWith("app:") && id.length() == item.key.length()+4 && id.startsWith(item.key,4)) {
                h.launchFrom(item, source);
                return;
            }
            if (id.equals("alarm") && "ic_clock_adaptive".equals(item.style)) {
                Home.Launch icon = h.capture(source);
                h.close();
                Intent alarms = new Intent(AlarmClock.ACTION_SHOW_ALARMS).setPackage(name);
                if (alarms.resolveActivity(h.getPackageManager()) == null) h.launch(item,icon);
                else if (h.guard.requires(item)) h.guard.authenticate(() -> h.safe(alarms,icon));
                else h.safe(alarms,icon);
                return;
            }
        }
        if (id.equals("record")) ControlSettings.recorder(h);
        else note(h,"No available app for "+ControlEditor.label(h,id));
    }
}
