// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.Activity;
import org.glassyass.launcher.legacy.Workspace;

// Settings may be a separate task. Re-read the preference when an older
// task comes back from Recents, before its first new frame.
abstract class LauncherActivity extends Activity {
    @Override protected void onStart() {
        super.onStart();
        Workspace.applyOrientation(this);
    }
}
