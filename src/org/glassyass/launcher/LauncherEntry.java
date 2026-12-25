// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;

/** Launch the same workspace from an app icon without forwarding external extras. */
public final class LauncherEntry extends Activity {
    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        startActivity(new Intent(this, Home.class).setAction(Intent.ACTION_MAIN)
            .addCategory(Intent.CATEGORY_HOME)
            .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_RESET_TASK_IF_NEEDED));
        finish();
    }
}
