// SPDX-License-Identifier: GPL-3.0-only
package org.glassyass.launcher;

import java.util.HashMap;
import java.util.Map;

/** Run with -ea, android.jar and the compiled launcher on the host classpath. */
public final class AppIconTest {
    public static void main(String[] args) {
        Map<String, String> choices = new HashMap<>();
        String settings = "org.glassyass.launcher/HomeSettings", gallery = "org.glassyass.launcher/Gallery";
        String system = "com.android.settings/com.android.settings.Settings";
        String original = "launcher_settings_icon";
        choices.put("icon." + settings, "camera_icon");
        choices.put("ws." + system, "ws:preferences-system");
        assert Artwork.chosenIcon(choices, settings, original, true, false).equals("camera_icon");
        assert Artwork.chosenIcon(choices, gallery, "photos_icon", true, true).equals("photos_icon");
        assert Artwork.chosenIcon(choices, system, "", true, true).equals("ws:preferences-system");
        assert Artwork.chosenIcon(choices, settings, original, false, false).equals(original);
        choices.put("ws." + settings, "ws:shotwell");
        assert Artwork.chosenIcon(choices, settings, original, true, true).equals("ws:shotwell");
        assert Artwork.chosenIcon(choices, settings, original, false, true).equals("ws:shotwell");
        choices.clear();
        assert Artwork.chosenIcon(choices, settings, original, true, true).equals(original);
        System.out.println("Individual shortcut and app icon selection passed.");
    }
}
