// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher.legacy;

import android.content.Context;
import android.view.View;
import android.view.inputmethod.InputMethodManager;

// API 1 and 2 have no input method service. Keep its types out of Workspace.
public final class SoftKeys implements Workspace.Keyboard {
    public void set(View field, boolean show) {
        InputMethodManager ime = (InputMethodManager)field.getContext()
                .getSystemService(Context.INPUT_METHOD_SERVICE);
        if (ime == null) return;
        if (show) ime.showSoftInput(field, InputMethodManager.SHOW_IMPLICIT);
        else ime.hideSoftInputFromWindow(field.getWindowToken(), 0);
    }
}
