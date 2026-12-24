// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import android.content.SharedPreferences;
import java.lang.reflect.Proxy;
import java.util.HashMap;
import java.util.Map;

/** Run with -ea, android.jar and the compiled launcher on the host classpath. */
public final class ControlEntryTest {
    public static void main(String[] args) {
        Map<String, Boolean> flags = new HashMap<>();
        SharedPreferences prefs = (SharedPreferences) Proxy.newProxyInstance(
            SharedPreferences.class.getClassLoader(), new Class<?>[]{SharedPreferences.class},
            (self, method, values) -> {
                switch (method.getName()) {
                    case "getBoolean": return flags.getOrDefault(values[0], (Boolean)values[1]);
                    case "contains": return flags.containsKey(values[0]);
                    default: throw new AssertionError(method);
                }
            });
        assert ControlPosition.entry(prefs) == ControlPosition.Entry.SETUP;
        flags.put("cc_enabled", false);
        assert ControlPosition.entry(prefs) == ControlPosition.Entry.DISABLED;
        flags.put("cc_setup_done", true);
        flags.put("cc_overlay", true);
        assert ControlPosition.entry(prefs) == ControlPosition.Entry.DISABLED;
        flags.put("cc_enabled", true);
        assert ControlPosition.entry(prefs) == ControlPosition.Entry.PANEL;
        flags.remove("cc_setup_done"); // Existing installs from before the setup wizard.
        assert ControlPosition.entry(prefs) == ControlPosition.Entry.PANEL;
        System.out.println("Control Center disable, setup and re-enable passed.");
    }
}
