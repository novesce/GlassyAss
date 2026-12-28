// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher.legacy;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.view.KeyEvent;

// Standalone compatibility entry point. All UI is shared with regular Home.
public final class Home extends Activity {
    private Workspace desktop;
    @Override public void onCreate(Bundle saved) {
        super.onCreate(saved);
        Workspace.applyOrientation(this);
        desktop = new Workspace(this, false);
        desktop.attach(R.drawable.pinned_glass, R.drawable.legacy_sky, R.layout.viewport, null, true);
    }
    private boolean returningFromStop;
    @Override protected void onStop() {
        returningFromStop = true;
        super.onStop();
    }
    @Override protected void onResume() {
        super.onResume();
        returningFromStop = false;
    }
    @Override protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
        if (!returningFromStop) desktop.reset();
    }
    @Override public boolean onKeyDown(int key, KeyEvent event) {
        if (key != KeyEvent.KEYCODE_BACK) return super.onKeyDown(key, event);
        if (event.getRepeatCount() == 0) onBackPressed();
        return true;
    }
    // Gesture navigation uses this method. API 1 only delivers key events.
    public void onBackPressed() {
        if (!desktop.back() && getIntent().hasCategory(Intent.CATEGORY_LAUNCHER)) finish();
    }
    @Override public void onLowMemory() {
        super.onLowMemory();
        desktop.trim();
    }
    @Override protected void onDestroy() {
        desktop.destroy();
        super.onDestroy();
    }
}
