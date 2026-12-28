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
import java.util.Arrays;
import java.util.List;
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

    // The six dialog hosts match route_tool. Standalone activities only
    // use the catalog mapping for launch and Recents descriptions.
    private static final List<String> IDS = Arrays.asList("HomeSettings", "Themes", "Security",
        "GamePicks", "Controls", "Library", "Calculator", "Gallery", "Forecast");
    private static final List<Class<? extends Activity>> PAGES = Arrays.asList(Settings.class, Themes.class,
        Lock.class, Games.class, Controls.class, Apps.class, Calculator.class, Gallery.class, Weather.class);
    private final int tool = PAGES.indexOf(getClass());

    static Class<? extends Activity> component(String id) {
        int slot = IDS.indexOf(id);
        return slot < 0 ? null : PAGES.get(slot);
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
        int slot=PAGES.indexOf(page.getClass());
        if (slot<0) return;
        String id=IDS.get(slot);
        for (Home.Item item:h.apps) {
            if (!item.mini || !id.equals(item.component.getClassName())) continue;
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
    // One transition returns attachment effects and a resume destination.
    private static final int PARK=2, RELEASE=4, ATTACH=8, RESTORE=16, REOPEN=32;
    private static final int WAIT=0, READY=1, CLOSE=2, SETUP=3, SETTINGS=4, THEMES=5,
        LOCK=6, GAMES=7, CONTROLS=8, APPS=9;
    private static native int taskRoute(int tool,boolean resume,boolean ready,int owner,boolean sameHome,
        int revision,int prior,boolean opened,int parked,int controls);

    private int acquire(boolean resume) {
        Home h=live.get();
        // A cold task can arrive before Home has loaded the native library.
        if (h==null) return WAIT;
        boolean ready=!h.isFinishing() && !h.isDestroyed() && !h.apps.isEmpty();
        // Entry is ordered DISABLED, SETUP, PANEL as in mini_task.
        int controls=ready && resume && this instanceof Controls ? ControlPosition.entry(h.prefs).ordinal() : -1;
        int plan=taskRoute(tool,resume,ready,h.tool==null ? 0 : h.tool==this ? 1 : 2,
            home==h,h.revision,revision,opened,parked==null ? 0 : parked.isShowing() ? 2 : 1,controls);
        if ((plan & PARK)!=0) h.tool.park();
        if ((plan & RELEASE)!=0) release();
        if ((plan & ATTACH)!=0) {
            home=h;
            revision=h.revision;
            h.tool=this;
            if ((plan & RESTORE)!=0) h.popup=parked;
            parked=null;
            if ((plan & REOPEN)!=0) opened=false;
        }
        return plan >>> 8;
    }
    @Override protected void onResume() {
        super.onResume();
        int destination=acquire(true);
        if (destination==WAIT) {
            // A cold restore from Recents needs the launcher model first.
            waiting=new Intent(this,getClass());
            if (settingsPage!=null) waiting.putExtra("settingsPage",settingsPage);
            startActivity(new Intent(this,Home.class).setAction(Intent.ACTION_MAIN)
                .addCategory(Intent.CATEGORY_HOME).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));
            finish();
            return;
        }
        if (destination==CLOSE) {
            release();
            finishAndRemoveTask();
            return;
        }
        if (destination==READY) return;
        opened=true;
        switch (destination) {
        case SETUP: ControlSettings.setup(home); break;
        case CONTROLS: home.controls(); break;
        case SETTINGS:
            if (settingsPage==null) home.settings();
            else new SettingsHub(home).restore(settingsPage);
            settingsPage=null;
            break;
        case THEMES: home.glass.panel(); break;
        case LOCK: home.guard.panel(); break;
        case GAMES:
            ArrayList<Home.Item> games=new ArrayList<>();
            for (Home.Item item:home.apps)
                if (item.game && home.visible(item)) games.add(item);
            Mini.games(home,games);
            break;
        case APPS: Mini.apps(home); break;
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
        if (acquire(false)!=WAIT) home.toolResult(code,result,data);
    }
    @Override public void onRequestPermissionsResult(int code,String[] names,int[] result) {
        super.onRequestPermissionsResult(code,names,result);
        if (acquire(false)!=WAIT) home.controlActions.permission(home,code,result);
    }
}
