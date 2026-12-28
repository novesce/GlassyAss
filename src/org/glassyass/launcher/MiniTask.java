// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.*;
import android.content.Intent;
import android.graphics.*;
import android.graphics.drawable.ColorDrawable;
import android.os.*;
import android.view.*;
import java.lang.ref.WeakReference;
import java.util.ArrayList;
import java.util.WeakHashMap;

// Android owns the task stack. The six launcher tools keep using the same live
// catalog, settings and C scene. None starts a second widget host or Home scan.
public abstract class MiniTask extends LauncherActivity {
    public static final class Settings extends MiniTask {}
    public static final class Themes extends MiniTask {}
    public static final class Lock extends MiniTask {}
    public static final class Games extends MiniTask {}
    public static final class Controls extends MiniTask {}
    public static final class Apps extends MiniTask {}

    private static WeakReference<Home> live=new WeakReference<>(null);
    private static final WeakHashMap<MiniTask,Boolean> tasks=new WeakHashMap<>();
    private static Intent waiting;
    private Bundle settingsPage;
    private Home home;
    private Dialog parked;
    private boolean opened;
    private int revision;

    static Class<? extends Activity> component(String id) {
        switch (id) {
            case "Calculator": return Calculator.class;
            case "Gallery": return Gallery.class;
            case "Forecast": return Weather.class;
            case "HomeSettings": return Settings.class;
            case "Themes": return Themes.class;
            case "Security": return Lock.class;
            case "GamePicks": return Games.class;
            case "Controls": return Controls.class;
            case "Library": return Apps.class;
            default: return null;
        }
    }

    static void ready(Home h) {
        live=new WeakReference<>(h);
        if (waiting!=null && !h.apps.isEmpty() && h.hasWindowFocus()) {
            Intent next=waiting;
            waiting=null;
            h.safe(next);
        }
    }
    static void forget(Home h) {
        if (live.get()==h) live.clear();
        for (MiniTask t:new ArrayList<>(tasks.keySet()))
            if (t.home==h) t.release();
    }
    static void closeControls(Home h) {
        // A singleTask panel can still own a parked dialog in Recents.
        for (MiniTask t:new ArrayList<>(tasks.keySet()))
            if (t instanceof Controls && t.home==h) {
                t.release();
                t.finishAndRemoveTask();
            }
    }
    static void refresh(Home.Item item) {
        Class<? extends Activity> target=component(item.component.getClassName());
        for (MiniTask t:new ArrayList<>(tasks.keySet()))
            if (t.getClass()==target && !t.isFinishing() && !t.isDestroyed()) describe(t);
    }
    static void begin(Activity page) {
        // New tasks on Android 12+ may get a system splash even with the
        // preview disabled. Hand off directly to our first content frame.
        if (Build.VERSION.SDK_INT>=31)
            page.getSplashScreen().setOnExitAnimationListener(splash -> splash.remove());
        describe(page);
    }
    private static void describe(Activity page) {
        Home h=live.get();
        if (h==null) return;
        for (Home.Item item:h.apps) {
            if (!item.mini || component(item.component.getClassName())!=page.getClass()) continue;
            if (item.image!=null)
                page.setTaskDescription(new ActivityManager.TaskDescription(item.name,item.image,Color.BLACK));
            break;
        }
    }

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (this instanceof Settings)
            settingsPage=state==null ? getIntent().getBundleExtra("settingsPage") : state.getBundle("settingsPage");
        tasks.put(this,Boolean.TRUE);
        getWindow().setBackgroundDrawable(new ColorDrawable(Color.BLACK));
        if (this instanceof Lock) getWindow().addFlags(WindowManager.LayoutParams.FLAG_SECURE);
        begin(this);
    }
    @Override protected void onSaveInstanceState(Bundle state) {
        super.onSaveInstanceState(state);
        if (this instanceof Settings) {
            if (home!=null && home.tool==this) settingsPage=SettingsHub.save(home.popup);
            state.putBundle("settingsPage",settingsPage);
        }
    }
    // Matches mini_action. Android alone holds Home, Activity and Dialog references.
    private static final int PARK=0, RELEASE=1, ATTACH=2, RESTORE=3, REOPEN=4,
        WAIT=5, CLOSE=6, OPEN=7, SETUP=8;
    private final boolean[] flags=new boolean[9];

    private boolean acquire(boolean resume) {
        Home h=live.get();
        boolean ready=h!=null && !h.isFinishing() && !h.isDestroyed() && !h.apps.isEmpty();
        int controls=-1;
        if (ready && resume && this instanceof Controls) {
            ControlPosition.Entry entry=ControlPosition.entry(h.prefs);
            controls=entry==ControlPosition.Entry.DISABLED ? 0 : entry==ControlPosition.Entry.SETUP ? 1 : 2;
        }
        Mini.taskTransition(ready,h==null || h.tool==null ? 0 : h.tool==this ? 1 : 2,
            home==h,h==null?0:h.revision,revision,opened,
            parked==null ? 0 : parked.isShowing() ? 2 : 1,controls,flags);
        if (flags[PARK]) h.tool.park();
        if (flags[RELEASE]) release();
        if (flags[ATTACH]) {
            home=h;
            revision=h.revision;
            h.tool=this;
            if (flags[RESTORE]) h.popup=parked;
            parked=null;
            if (flags[REOPEN]) opened=false;
        }
        return !flags[WAIT];
    }
    @Override protected void onResume() {
        super.onResume();
        if (!acquire(true)) {
            // A cold restore from Recents needs the launcher model first.
            waiting=new Intent(this,getClass());
            if (settingsPage!=null) waiting.putExtra("settingsPage",settingsPage);
            startActivity(new Intent(this,Home.class).setAction(Intent.ACTION_MAIN)
                .addCategory(Intent.CATEGORY_HOME).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
            finish();
            return;
        }
        if (flags[CLOSE]) {
            release();
            finishAndRemoveTask();
            return;
        }
        if (flags[OPEN]) {
            opened=true;
            if (flags[SETUP]) ControlSettings.setup(home);
            else if (this instanceof Controls) home.controls();
            else if (this instanceof Settings) {
                if (settingsPage==null) home.settings();
                else new SettingsHub(home).restore(settingsPage);
                settingsPage=null;
            }
            else if (this instanceof Themes) home.glass.panel();
            else if (this instanceof Lock) home.guard.panel();
            else if (this instanceof Games) {
                ArrayList<Home.Item> games=new ArrayList<>();
                for (Home.Item item:home.apps)
                    if (item.game && home.visible(item)) games.add(item);
                Mini.games(home,games);
            } else if (this instanceof Apps) Mini.apps(home);
        }
    }
    // Keep a stopped task's window separate from whichever task now owns the
    // launcher actions. Locked content must always authenticate again on return.
    private void park() {
        if (home==null || home.tool!=this) return;
        parked=home.popup;
        // Home can be released before Android asks this task for its state.
        if (this instanceof Settings) settingsPage=SettingsHub.save(parked);
        home.popup=null;
        home.tool=null;
        if (parked instanceof LockPanel) {
            parked.dismiss();
            parked=null;
            opened=false;
        }
    }
    @Override protected void onPause() {
        park();
        super.onPause();
    }
    private void release() {
        park();
        if (parked!=null) parked.dismiss();
        parked=null;
        home=null;
        opened=false;
    }
    @Override protected void onDestroy() {
        tasks.remove(this);
        release();
        super.onDestroy();
    }
    @Override public void onWindowFocusChanged(boolean focus) {
        super.onWindowFocusChanged(focus);
        if (focus) getWindow().getDecorView().post(() -> {
            if (home==null || home.tool!=this || !hasWindowFocus() || !opened) return;
            if ((home.popup==null || !home.popup.isShowing()) && home.guard.pending==null)
                finishAndRemoveTask();
        });
    }
    @Override protected void onActivityResult(int code,int result,Intent data) {
        super.onActivityResult(code,result,data);
        if (acquire(false)) home.toolResult(code,result,data);
    }
    @Override public void onRequestPermissionsResult(int code,String[] names,int[] result) {
        super.onRequestPermissionsResult(code,names,result);
        if (acquire(false)) home.controlActions.permission(home,code,result);
    }
}
